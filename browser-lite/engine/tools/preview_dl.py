#!/usr/bin/env python3
"""Draws a caspian display list (JSON from caspian-render) to a PNG, for checking layout.

usage: preview_dl.py display.json out.png [--font regular.ttf]
Text is drawn without shaping, so Arabic/Persian letters appear disconnected here.
"""
import json, sys
from PIL import Image, ImageDraw, ImageFont

def main():
    args = sys.argv[1:]
    font_path = None
    if "--font" in args:
        i = args.index("--font"); font_path = args[i + 1]; del args[i:i + 2]
    src, dst = args[0], args[1]
    dl = json.load(open(src, encoding="utf-8"))
    img = Image.new("RGB", (dl["w"], max(dl["h"], 1)), "white")
    d = ImageDraw.Draw(img)
    cache = {}
    def font(size):
        if size not in cache:
            cache[size] = ImageFont.truetype(font_path, int(round(size))) if font_path else ImageFont.load_default()
        return cache[size]
    for it in dl["items"]:
        t = it["t"]
        if t == "rect":
            c = it["c"]
            rgba = tuple(int(c[i:i + 2], 16) for i in (1, 3, 5, 7))
            x, y, w, h = it["x"], it["y"], it["w"], it["h"]
            if rgba[3] == 255:
                d.rectangle([x, y, x + w - 1, y + h - 1], fill=rgba[:3])
        elif t == "text":
            f = font(it["size"])
            col = tuple(int(it["c"][i:i + 2], 16) for i in (1, 3, 5))
            d.text((it["x"], it["y"] + it["asc"]), it["s"], font=f, fill=col, anchor="ls")
        elif t == "img":
            d.rectangle([it["x"], it["y"], it["x"] + it["w"], it["y"] + it["h"]], outline=(160, 160, 160))
            d.text((it["x"] + 4, it["y"] + 4), "img", fill=(160, 160, 160))
    img.save(dst)
    print(f"wrote {dst} ({img.width}x{img.height}), {len(dl['items'])} items")

if __name__ == "__main__":
    main()
