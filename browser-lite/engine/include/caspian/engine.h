// caspian-browser engine: HTML/CSS layout (litehtml) producing a display list.
// No Qt, no GTK, no WebKit. The host (shell UI) downloads the page, calls
// Page::load / layout, then draws displayListJson() and forwards clicks to linkAt().
#pragma once

#include <functional>
#include <memory>
#include <string>

namespace caspian {

struct PageOptions {
    std::string fontRegular;        // required: TTF/OTF file for body text
    std::string fontBold;           // optional: used for weight >= 600
    std::string baseUrl;            // URL of the document; resolves links, images, CSS
    int         defaultFontSize = 16;   // CSS px
    // Optional. Fetches the text of an external stylesheet (<link rel=stylesheet>, @import).
    // Return false when it cannot be fetched; the page then renders without that sheet.
    std::function<bool(const std::string& url, std::string& out)> fetchText;
};

class Page {
public:
    Page();
    ~Page();
    Page(const Page&) = delete;
    Page& operator=(const Page&) = delete;

    // Parses the HTML. Returns an empty string on success, otherwise an error message.
    std::string load(const std::string& html, const PageOptions& opt);

    // Lays out the page for a viewport of the given width (px). Returns the document height in px.
    // Must be called after load() and again whenever the width changes.
    int layout(int viewportWidth, int viewportHeight);

    // Display list for the last layout(), as one JSON object:
    //   {"w":W,"h":H,"title":"...","items":[ {"t":"rect",...}, {"t":"text",...}, ... ]}
    // Coordinates are in px, relative to the top-left corner of the document.
    std::string displayListJson() const;

    // Resolved absolute URL of the link under (x, y), or "" if there is none.
    // Uses the last layout(). Coordinates are document px (scroll offset already added).
    std::string linkAt(int x, int y);

    std::string title() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Exposed for tests and for hosts that need to resolve URLs the same way the engine does.
std::string resolveUrl(const std::string& relative, const std::string& base);

}  // namespace caspian
