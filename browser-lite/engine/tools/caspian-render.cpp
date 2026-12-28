// caspian-render: lays out an HTML file and prints its display list as JSON.
//   caspian-render <page.html|-> <width> <regular.ttf> [--bold bold.ttf] [--base URL]
// Stylesheets are read from file:// URLs only; the browser shell fetches over the network.
#include "caspian/engine.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>

namespace {

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4) {
        std::cerr << "usage: caspian-render <page.html|-> <width> <regular.ttf> "
                     "[--bold bold.ttf] [--base URL]\n";
        return 2;
    }
    const std::string input = argv[1];
    const int width = std::atoi(argv[2]);

    caspian::PageOptions opt;
    opt.fontRegular = argv[3];
    for (int i = 4; i + 1 < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--bold")      opt.fontBold = argv[++i];
        else if (a == "--base") opt.baseUrl = argv[++i];
    }

    std::string html;
    if (input == "-") {
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        html = ss.str();
    } else if (!readFile(input, html)) {
        std::cerr << "cannot read " << input << "\n";
        return 1;
    }
    if (opt.baseUrl.empty() && input != "-") {
        opt.baseUrl = "file://" + std::filesystem::absolute(input).string();
    }

    opt.fetchText = [](const std::string& url, std::string& out) {
        if (url.rfind("file://", 0) != 0) return false;
        return readFile(url.substr(7), out);
    };

    caspian::Page page;
    const std::string err = page.load(html, opt);
    if (!err.empty()) {
        std::cerr << err << "\n";
        return 1;
    }
    page.layout(width, 800);
    std::cout << page.displayListJson() << "\n";
    return 0;
}
