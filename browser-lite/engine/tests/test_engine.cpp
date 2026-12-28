// Unit checks for the engine. Usage: test_engine <regular.ttf>
#include "caspian/engine.h"

#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static bool has(const std::string& s, const std::string& needle)
{
    return s.find(needle) != std::string::npos;
}

// Finds the text item whose string is `text` and returns its box centre.
static bool centreOf(const std::string& json, const std::string& text, int& cx, int& cy)
{
    const std::string key = "\"s\":\"" + text + "\"";
    const size_t at = json.find(key);
    if (at == std::string::npos) return false;
    const size_t start = json.rfind("{\"t\":\"text\"", at);
    if (start == std::string::npos) return false;
    double x = 0, y = 0, w = 0, h = 0;
    std::sscanf(json.c_str() + start, "{\"t\":\"text\",\"x\":%lf,\"y\":%lf,\"w\":%lf,\"h\":%lf", &x, &y, &w, &h);
    cx = static_cast<int>(x + w / 2);
    cy = static_cast<int>(y + h / 2);
    return true;
}

static void testUrls()
{
    CHECK(caspian::resolveUrl("../a/b.css", "https://x.com/d/e/f.html") == "https://x.com/d/a/b.css");
    CHECK(caspian::resolveUrl("/root", "https://x.com/d/e") == "https://x.com/root");
    CHECK(caspian::resolveUrl("//cdn.x/y.js", "https://x.com/") == "https://cdn.x/y.js");
    CHECK(caspian::resolveUrl("?q=1", "https://x.com/a/b?z=2") == "https://x.com/a/b?q=1");
    CHECK(caspian::resolveUrl("#top", "https://x.com/a/b#c") == "https://x.com/a/b#top");
    CHECK(caspian::resolveUrl("https://o/p", "https://x") == "https://o/p");
    CHECK(caspian::resolveUrl("./c.png", "https://x.com") == "https://x.com/c.png");
    CHECK(caspian::resolveUrl("data:image/png;base64,AAA", "https://x.com/") == "data:image/png;base64,AAA");
}

static void testPage(const std::string& font)
{
    const char* html =
        "<html><head><title>Demo</title>"
        "<style>.box{background:#ff0000;width:100px;height:40px;border:2px solid #00ff00}</style>"
        "</head><body><h1>Hello</h1><div class=\"box\"></div>"
        "<p>Some <a href=\"/next\">link text</a> here.</p>"
        "<ul><li>one</li><li>two</li></ul>"
        "<img src=\"pic.png\" width=\"50\" height=\"30\"></body></html>";

    caspian::PageOptions opt;
    opt.fontRegular = font;
    opt.baseUrl = "https://example.com/dir/page.html";

    caspian::Page page;
    CHECK(page.load(html, opt).empty());
    const int height = page.layout(480, 800);
    CHECK(height > 0);

    const std::string json = page.displayListJson();
    CHECK(has(json, "\"title\":\"Demo\""));
    CHECK(has(json, "\"c\":\"#ff0000ff\""));        // background rect
    CHECK(has(json, "\"c\":\"#00ff00ff\""));        // border strip
    CHECK(has(json, "\"s\":\"Hello\""));            // heading text
    CHECK(has(json, "\"bold\":true"));              // h1 is bold (no bold face: still flagged)
    CHECK(has(json, "\"s\":\"\xE2\x80\xA2\""));     // list bullet
    CHECK(has(json, "\"src\":\"https://example.com/dir/pic.png\""));

    // The link is clickable where its text is drawn.
    int cx = 0, cy = 0;
    CHECK(centreOf(json, "link text", cx, cy));
    CHECK(page.linkAt(cx, cy) == "https://example.com/next");
    CHECK(page.linkAt(470, 790) == "");             // empty area: no link

    // Narrow viewport re-flows the text and makes the page taller.
    const int narrow = page.layout(120, 800);
    CHECK(narrow > height);
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_engine <regular.ttf>\n");
        return 2;
    }
    testUrls();
    testPage(argv[1]);
    if (failures == 0) std::printf("all engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
