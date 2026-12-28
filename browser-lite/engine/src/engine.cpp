// Implementation: a litehtml document_container that records draw calls into a
// JSON display list, and measures text with FreeType. Text is not shaped here
// (no HarfBuzz yet), so widths of Arabic/Persian text are approximate.
#include "caspian/engine.h"

#include <litehtml.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <hb.h>
#include <hb-ft.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace caspian {
namespace {

// ---------- small helpers ----------------------------------------------------

std::string jsonEscape(const std::string& s)
{
    std::string o;
    o.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
        case '"':  o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n";  break;
        case '\r': o += "\\r";  break;
        case '\t': o += "\\t";  break;
        default:
            if (c < 0x20) {
                char b[8];
                std::snprintf(b, sizeof b, "\\u%04x", c);
                o += b;
            } else {
                o += static_cast<char>(c);
            }
        }
    }
    return o;
}

// litehtml::pixel_t converts to both float and int, so read it explicitly.
double px(litehtml::pixel_t v) { return static_cast<double>(v.value()); }

std::string num(double v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", v);
    return b;
}

std::string colorStr(const litehtml::web_color& c)
{
    char b[16];
    std::snprintf(b, sizeof b, "#%02x%02x%02x%02x", static_cast<unsigned>(c.red),
                  static_cast<unsigned>(c.green), static_cast<unsigned>(c.blue),
                  static_cast<unsigned>(c.alpha));
    return b;
}

// Collapses "." and ".." segments. Input must start with '/'.
std::string normalizePath(const std::string& p)
{
    std::vector<std::string> segs;
    std::string cur;
    const bool trailing = !p.empty() && p.back() == '/';
    auto flush = [&] {
        if (cur == "..") {
            if (!segs.empty()) segs.pop_back();
        } else if (!cur.empty() && cur != ".") {
            segs.push_back(cur);
        }
        cur.clear();
    };
    for (char ch : p) {
        if (ch == '/') flush();
        else cur += ch;
    }
    flush();
    std::string out = "/";
    for (size_t i = 0; i < segs.size(); ++i) {
        out += segs[i];
        if (i + 1 < segs.size() || trailing) out += '/';
    }
    return out;
}

// ---------- the container ----------------------------------------------------

// One display-list item. Serialised to JSON only when the page is read back.
struct Item {
    enum Kind { Rect, Text, Img } kind = Rect;
    double x = 0, y = 0, w = 0, h = 0;
    std::string color;            // rect fill, text colour (#rrggbbaa)
    std::string str;              // text, or image source URL
    double asc = 0, size = 0;     // text metrics
    bool bold = false, italic = false, underline = false, rtl = false;
};

std::string itemJson(const Item& it)
{
    std::ostringstream o;
    switch (it.kind) {
    case Item::Rect:
        o << "{\"t\":\"rect\",\"x\":" << num(it.x) << ",\"y\":" << num(it.y)
          << ",\"w\":" << num(it.w) << ",\"h\":" << num(it.h) << ",\"c\":\"" << it.color << "\"}";
        break;
    case Item::Img:
        o << "{\"t\":\"img\",\"x\":" << num(it.x) << ",\"y\":" << num(it.y)
          << ",\"w\":" << num(it.w) << ",\"h\":" << num(it.h)
          << ",\"src\":\"" << jsonEscape(it.str) << "\"}";
        break;
    case Item::Text:
        o << "{\"t\":\"text\",\"x\":" << num(it.x) << ",\"y\":" << num(it.y)
          << ",\"w\":" << num(it.w) << ",\"h\":" << num(it.h)
          << ",\"asc\":" << num(it.asc) << ",\"size\":" << num(it.size)
          << ",\"bold\":" << (it.bold ? "true" : "false")
          << ",\"italic\":" << (it.italic ? "true" : "false")
          << ",\"underline\":" << (it.underline ? "true" : "false")
          << ",\"rtl\":" << (it.rtl ? "true" : "false")
          << ",\"c\":\"" << it.color << "\""
          << ",\"s\":\"" << jsonEscape(it.str) << "\"}";
        break;
    }
    return o.str();
}

struct FontEntry {
    FT_Face     face      = nullptr;
    hb_font_t*  hb        = nullptr;   // HarfBuzz view of face, used for shaping widths
    double      size      = 16;
    bool        bold      = false;
    bool        italic    = false;
    bool        underline = false;
    double      ascent    = 0;
};

class DlContainer final : public litehtml::document_container {
public:
    DlContainer(FT_Face regular, FT_Face bold, const PageOptions& opt)
        : regular_(regular), bold_(bold), fetch_(opt.fetchText),
          defaultSize_(opt.defaultFontSize > 0 ? opt.defaultFontSize : 16),
          base_(opt.baseUrl)
    {
        // Handle 1 is the default font; litehtml's handle 0 means "none".
        fonts_.push_back(FontEntry{});
        fonts_.back().face = regular_;
        fonts_.back().size = defaultSize_;
        fonts_.back().ascent = metricsAscent(regular_, defaultSize_);
        fonts_.back().hb = hb_ft_font_create_referenced(regular_);
    }

    ~DlContainer() override
    {
        for (FontEntry& f : fonts_)
            if (f.hb) hb_font_destroy(f.hb);
    }

    DlContainer(const DlContainer&) = delete;
    DlContainer& operator=(const DlContainer&) = delete;

    std::vector<Item>        items;
    std::string              title;
    std::string              lastLink;
    std::string              base() const { return base_; }

    void setViewport(int w, int h) { vw_ = w; vh_ = h; }

    // ---- fonts and text ----
    litehtml::uint_ptr create_font(const litehtml::font_description& d, const litehtml::document*,
                                   litehtml::font_metrics* fm) override
    {
        const bool wantBold = d.weight >= 600 && bold_ != nullptr;
        FontEntry e;
        e.face      = wantBold ? bold_ : regular_;
        e.size      = px(d.size) > 0 ? px(d.size) : defaultSize_;
        e.bold      = d.weight >= 600;   // requested weight; the host may pick its own bold face
        e.italic    = d.style == litehtml::font_style_italic;
        e.underline = (d.decoration_line & litehtml::text_decoration_line_underline) != 0;

        setSize(e.face, e.size);
        const FT_Size_Metrics& m = e.face->size->metrics;
        e.ascent = m.ascender / 64.0;
        const double descent = -m.descender / 64.0;

        if (fm) {
            fm->font_size   = static_cast<float>(e.size);
            fm->ascent      = static_cast<float>(e.ascent);
            fm->descent     = static_cast<float>(descent);
            fm->height      = static_cast<float>(e.ascent + descent);
            fm->line_height = fm->height;
            fm->x_height    = static_cast<float>(glyphHeight(e.face, 'x'));
            fm->ch_width    = static_cast<float>(glyphAdvance(e.face, '0'));
            fm->draw_spaces = true;
            fm->sub_shift   = static_cast<float>(e.size / 3.0);
            fm->super_shift = static_cast<float>(e.size / 2.0);
        }
        e.hb = hb_ft_font_create_referenced(e.face);
        fonts_.push_back(e);
        return static_cast<litehtml::uint_ptr>(fonts_.size() - 1);
    }

    void delete_font(litehtml::uint_ptr) override {}   // fonts live as long as the page

    // Width after shaping (joining Arabic/Persian letters, kerning, script direction).
    litehtml::pixel_t text_width(const char* text, litehtml::uint_ptr hFont) override
    {
        const FontEntry& f = fontOf(hFont);
        setSize(f.face, f.size);
        hb_ft_font_changed(f.hb);            // HarfBuzz must see the size set just above
        hb_buffer_t* buf = hb_buffer_create();
        hb_buffer_add_utf8(buf, text, -1, 0, -1);
        hb_buffer_guess_segment_properties(buf);
        hb_shape(f.hb, buf, nullptr, 0);
        unsigned n = 0;
        const hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(buf, &n);
        double w = 0;
        for (unsigned i = 0; i < n; ++i) w += pos[i].x_advance / 64.0;
        hb_buffer_destroy(buf);
        return static_cast<float>(w);
    }

    void draw_text(litehtml::uint_ptr, const char* text, const litehtml::draw_text_opt& opt) override
    {
        const FontEntry& f = fontOf(opt.font);
        const bool rtl = opt.direction && *opt.direction == litehtml::css_direction_rtl;
        emitText(opt.pos, f, opt.color, text, rtl);
    }

    litehtml::pixel_t pt_to_px(float pt) const override { return pt * 96.0f / 72.0f; }
    litehtml::pixel_t get_default_font_size() const override { return static_cast<float>(defaultSize_); }
    const char*       get_default_font_name() const override { return "sans-serif"; }

    void draw_list_marker(litehtml::uint_ptr, const litehtml::list_marker& m,
                          const litehtml::clipping*) override
    {
        if (m.image_id) return;   // image markers are not supported yet
        std::string s;
        switch (m.marker_type) {
        case litehtml::list_style_type_none:   return;
        case litehtml::list_style_type_disc:   s = "\xE2\x80\xA2"; break;   // •
        case litehtml::list_style_type_circle: s = "\xE2\x97\xA6"; break;   // ◦
        case litehtml::list_style_type_square: s = "\xE2\x96\xAA"; break;   // ▪
        default:                               s = std::to_string(m.index) + "."; break;
        }
        emitText(m.pos, fontOf(m.font), m.color, s.c_str(), false);
    }

    // ---- images: the host loads them; sizes are unknown here ----
    litehtml::uint_ptr load_image(const std::string& src, const std::string& baseurl, bool) override
    {
        images_.push_back(resolve(src, baseurl));
        return static_cast<litehtml::uint_ptr>(images_.size());
    }

    void get_image_size(litehtml::uint_ptr, litehtml::size& sz) override
    {
        sz.width  = 0;
        sz.height = 0;
    }

    void draw_image(litehtml::uint_ptr, const litehtml::background_layer& layer,
                    litehtml::uint_ptr id, const litehtml::clipping*) override
    {
        if (id == 0 || id > images_.size()) return;
        const auto& b = layer.border_box;
        Item it;
        it.kind = Item::Img;
        it.x = px(b.x); it.y = px(b.y); it.w = px(b.width); it.h = px(b.height);
        it.str = images_[id - 1];
        items.push_back(it);
    }

    // ---- boxes ----
    void draw_solid_fill(litehtml::uint_ptr, const litehtml::background_layer& layer,
                         const litehtml::web_color& color, const litehtml::clipping*) override
    {
        if (color.alpha == 0) return;
        emitRect(px(layer.border_box.x), px(layer.border_box.y), px(layer.border_box.width),
                 px(layer.border_box.height), color);
    }

    // Gradients are not drawn yet (they need a gradient list in the display list).
    void draw_linear_gradient(litehtml::uint_ptr, const litehtml::background_layer&,
                              const litehtml::background_layer::linear_gradient&,
                              const litehtml::clipping*) override {}
    void draw_radial_gradient(litehtml::uint_ptr, const litehtml::background_layer&,
                              const litehtml::background_layer::radial_gradient&,
                              const litehtml::clipping*) override {}
    void draw_conic_gradient(litehtml::uint_ptr, const litehtml::background_layer&,
                             const litehtml::background_layer::conic_gradient&,
                             const litehtml::clipping*) override {}

    // Borders are drawn as solid strips (dashed/dotted styles look solid for now).
    void draw_borders(litehtml::uint_ptr, const litehtml::borders& b, const litehtml::position& pos,
                      bool, const litehtml::clipping*) override
    {
        const double x = px(pos.x), y = px(pos.y), w = px(pos.width), h = px(pos.height);
        const double top = px(b.top.width), bottom = px(b.bottom.width);
        const double left = px(b.left.width), right = px(b.right.width);
        side(b.top,    x, y, w, top);
        side(b.bottom, x, y + h - bottom, w, bottom);
        side(b.left,   x, y, left, h);
        side(b.right,  x + w - right, y, right, h);
    }

    // Form controls are not drawn yet; the host can add them later.
    void draw_combobox_marker(litehtml::uint_ptr, const litehtml::position&, const litehtml::web_color&,
                              const litehtml::clipping*) override {}
    void draw_checkbox(litehtml::uint_ptr, const litehtml::position&, bool, bool,
                       const litehtml::clipping*) override {}
    void draw_radio(litehtml::uint_ptr, const litehtml::position&, bool, bool,
                    const litehtml::clipping*) override {}

    // ---- document events ----
    void set_caption(const char* caption) override { title = caption ? caption : ""; }
    void set_base_url(const char* url) override
    {
        if (url && *url) base_ = resolve(url, base_);
    }
    void link(const std::shared_ptr<litehtml::document>&, const litehtml::element::ptr&) override {}
    void on_anchor_click(const char* url, const litehtml::element::ptr&) override
    {
        lastLink = resolve(url ? url : "", base_);
    }
    void on_mouse_event(const litehtml::element::ptr&, litehtml::mouse_event) override {}
    void set_cursor(const char*) override {}

    void transform_text(std::string& text, litehtml::text_transform tt) override
    {
        // ASCII only; non-Latin case mapping is not needed for the scripts we render first.
        switch (tt) {
        case litehtml::text_transform_uppercase:
            for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            break;
        case litehtml::text_transform_lowercase:
            for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            break;
        case litehtml::text_transform_capitalize: {
            bool start = true;
            for (char& c : text) {
                if (std::isspace(static_cast<unsigned char>(c))) { start = true; continue; }
                if (start) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                start = false;
            }
            break;
        }
        default: break;
        }
    }

    void import_css(std::string& text, const std::string& url, std::string& baseurl) override
    {
        const std::string abs = resolve(url, baseurl.empty() ? base_ : baseurl);
        text.clear();
        if (fetch_ && fetch_(abs, text)) baseurl = abs;
    }

    void get_viewport(litehtml::position& v) const override
    {
        v.x = 0;
        v.y = 0;
        v.width = vw_;
        v.height = vh_;
    }

    litehtml::element::ptr create_element(const char*, const litehtml::string_map&,
                                          const std::shared_ptr<litehtml::document>&) override
    {
        return nullptr;   // use litehtml's built-in elements
    }

    // A touch device with no hover and a coarse pointer.
    void get_media_features(litehtml::media_features& m) const override
    {
        m.type          = litehtml::media_type_screen;
        m.width         = vw_;
        m.height        = vh_;
        m.device_width  = vw_;
        m.device_height = vh_;
        m.color         = 8;
        m.color_index   = 0;
        m.monochrome    = 0;
        m.resolution    = 96;
        m.hover         = litehtml::media_hover_none;
        m.any_hover     = litehtml::media_hover_none;
        m.pointer       = litehtml::media_pointer_coarse;
        m.any_pointer   = litehtml::media_pointer_coarse;
    }

    void get_language(std::string& language, std::string& culture) const override
    {
        language = "en";
        culture  = "";
    }

private:
    FT_Face regular_;
    FT_Face bold_;
    std::function<bool(const std::string&, std::string&)> fetch_;
    double  defaultSize_;
    std::string base_;
    int     vw_ = 480;
    int     vh_ = 800;
    std::vector<FontEntry>   fonts_;
    std::vector<std::string> images_;

    const FontEntry& fontOf(litehtml::uint_ptr h) const
    {
        return fonts_[h < fonts_.size() ? h : 1];   // 0 and unknown handles -> default
    }

    std::string resolve(const std::string& url, const std::string& base) const
    {
        return resolveUrl(url, base.empty() ? base_ : base);
    }

    static void setSize(FT_Face face, double size)
    {
        FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(std::lround(size * 64.0)), 72, 72);
    }

    // The caller must have set the face size (setSize) first.
    static double glyphAdvance(FT_Face face, uint32_t cp)
    {
        if (FT_Load_Char(face, cp, FT_LOAD_NO_HINTING) != 0) return 0;
        return face->glyph->advance.x / 64.0;
    }

    static double glyphHeight(FT_Face face, uint32_t cp)
    {
        if (FT_Load_Char(face, cp, FT_LOAD_NO_HINTING) != 0) return 0;
        return face->glyph->metrics.height / 64.0;
    }

    static double metricsAscent(FT_Face face, double size)
    {
        setSize(face, size);
        return face->size->metrics.ascender / 64.0;
    }

    void emitRect(double x, double y, double w, double h, const litehtml::web_color& c)
    {
        if (w <= 0 || h <= 0) return;
        Item it;
        it.kind = Item::Rect;
        it.x = x; it.y = y; it.w = w; it.h = h;
        it.color = colorStr(c);
        items.push_back(it);
    }

    void side(const litehtml::border& e, double x, double y, double w, double h)
    {
        if (e.style == litehtml::border_style_none || e.style == litehtml::border_style_hidden ||
            px(e.width) <= 0)
            return;
        litehtml::web_color c = e.color.is_current_color ? litehtml::web_color::black : e.color;
        emitRect(x, y, w, h, c);
    }

    // Words of one line with the same style are merged into one run, so the host
    // creates one text item per run instead of one per word. Runs are merged only
    // when they touch: for LTR the new word starts where the run ends, for RTL it
    // ends where the run starts (litehtml places right-to-left words leftwards).
    void emitText(const litehtml::position& pos, const FontEntry& f, const litehtml::web_color& color,
                  const char* text, bool rtl)
    {
        const double x = px(pos.x), y = px(pos.y), w = px(pos.width), h = px(pos.height);
        const std::string col = colorStr(color);
        const std::string str = text ? text : "";
        const double tol = 0.6;
        if (!items.empty()) {
            Item& last = items.back();
            const bool sameStyle = last.kind == Item::Text && last.color == col &&
                                   last.size == f.size && last.bold == f.bold &&
                                   last.italic == f.italic && last.underline == f.underline &&
                                   last.rtl == rtl && std::fabs(last.y - y) < tol &&
                                   std::fabs(last.h - h) < tol;
            if (sameStyle && !rtl && std::fabs((last.x + last.w) - x) < tol) {
                last.str += str;
                last.w = (x + w) - last.x;
                return;
            }
            if (sameStyle && rtl && std::fabs((x + w) - last.x) < tol) {
                const double right = last.x + last.w;   // the run keeps its right edge
                last.str += str;
                last.x = x;
                last.w = right - x;
                return;
            }
        }
        Item it;
        it.kind = Item::Text;
        it.x = x; it.y = y; it.w = w; it.h = h;
        it.asc = f.ascent; it.size = f.size;
        it.bold = f.bold; it.italic = f.italic; it.underline = f.underline; it.rtl = rtl;
        it.color = col;
        it.str = str;
        items.push_back(it);
    }
};

}  // namespace

// ---------- URL resolution ----------------------------------------------------

std::string resolveUrl(const std::string& rel, const std::string& base)
{
    if (rel.empty()) return base;
    if (rel.rfind("data:", 0) == 0 || rel.find("://") != std::string::npos) return rel;

    const size_t sch = base.find("://");
    if (sch == std::string::npos) return rel;            // no usable base
    const std::string scheme = base.substr(0, sch + 1);  // "https:"
    const size_t authEnd = base.find_first_of("/?#", sch + 3);
    const std::string origin = authEnd == std::string::npos ? base : base.substr(0, authEnd);
    std::string path = authEnd == std::string::npos ? "/" : base.substr(authEnd);
    const size_t cut = path.find_first_of("?#");
    if (cut != std::string::npos) path = path.substr(0, cut);
    if (path.empty()) path = "/";

    if (rel.rfind("//", 0) == 0) return scheme + rel;
    if (rel[0] == '#') {
        std::string b = base;
        const size_t h = b.find('#');
        if (h != std::string::npos) b = b.substr(0, h);
        return b + rel;
    }

    const size_t sfx = rel.find_first_of("?#");
    const std::string rpath = sfx == std::string::npos ? rel : rel.substr(0, sfx);
    const std::string suffix = sfx == std::string::npos ? "" : rel.substr(sfx);
    if (rpath.empty()) return origin + path + suffix;     // "?query" relative to same path

    const std::string full = rel[0] == '/' ? rpath : path.substr(0, path.rfind('/') + 1) + rpath;
    return origin + normalizePath(full) + suffix;
}

// ---------- Page --------------------------------------------------------------

struct Page::Impl {
    FT_Library lib = nullptr;
    FT_Face    regular = nullptr;
    FT_Face    bold = nullptr;
    int        lastW = 0;
    int        lastH = 0;
    // Declaration order matters: the document is destroyed first, then the container.
    std::unique_ptr<DlContainer>     cont;
    litehtml::document::ptr          doc;

    Impl()
    {
        FT_Init_FreeType(&lib);
    }
    ~Impl()
    {
        doc.reset();
        cont.reset();
        if (regular) FT_Done_Face(regular);
        if (bold) FT_Done_Face(bold);
        if (lib) FT_Done_FreeType(lib);
    }
};

Page::Page() : impl_(new Impl) {}
Page::~Page() = default;

std::string Page::load(const std::string& html, const PageOptions& opt)
{
    if (!impl_->lib) return "FreeType failed to initialise";
    impl_->doc.reset();
    impl_->cont.reset();
    if (impl_->regular) { FT_Done_Face(impl_->regular); impl_->regular = nullptr; }
    if (impl_->bold)    { FT_Done_Face(impl_->bold);    impl_->bold = nullptr; }

    if (FT_New_Face(impl_->lib, opt.fontRegular.c_str(), 0, &impl_->regular) != 0)
        return "cannot open regular font: " + opt.fontRegular;
    if (!opt.fontBold.empty() && FT_New_Face(impl_->lib, opt.fontBold.c_str(), 0, &impl_->bold) != 0)
        impl_->bold = nullptr;   // a missing bold face falls back to regular

    impl_->cont = std::unique_ptr<DlContainer>(new DlContainer(impl_->regular, impl_->bold, opt));
    impl_->doc = litehtml::document::createFromString(html, impl_->cont.get());
    if (!impl_->doc) return "the page could not be parsed";
    return "";
}

int Page::layout(int viewportWidth, int viewportHeight)
{
    if (!impl_->doc) return 0;
    impl_->cont->setViewport(viewportWidth, viewportHeight);
    impl_->cont->items.clear();
    impl_->doc->render(viewportWidth);
    impl_->doc->draw(1, 0, 0, nullptr);
    impl_->lastW = viewportWidth;
    impl_->lastH = static_cast<int>(std::ceil(px(impl_->doc->height())));
    return impl_->lastH;
}

std::string Page::displayListJson() const
{
    if (!impl_->cont) return "{\"w\":0,\"h\":0,\"title\":\"\",\"items\":[]}";
    std::string out = "{\"w\":" + std::to_string(impl_->lastW) +
                      ",\"h\":" + std::to_string(impl_->lastH) +
                      ",\"title\":\"" + jsonEscape(impl_->cont->title) + "\",\"items\":[";
    const auto& items = impl_->cont->items;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) out += ",";
        out += itemJson(items[i]);
    }
    out += "]}";
    return out;
}

std::string Page::linkAt(int x, int y)
{
    if (!impl_->doc) return "";
    impl_->cont->lastLink.clear();
    auto noRedraw = [](const litehtml::position&) {};
    impl_->doc->on_lbutton_down(x, y, x, y, noRedraw);
    impl_->doc->on_lbutton_up(x, y, x, y, noRedraw);
    return impl_->cont->lastLink;
}

std::string Page::title() const
{
    return impl_->cont ? impl_->cont->title : "";
}

}  // namespace caspian
