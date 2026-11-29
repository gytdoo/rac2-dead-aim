#!/usr/bin/env python3
"""The menu page's header art (src/header_art.hpp): our emblem with the DEAD AIM wordmark beside
it, from docs/images/emblem.png and wordmark.png (tools/make_logo.py's), 96 pixels tall, as a
palette PNG the mod decodes (stb_image) for its page's title.

    python3 tools/make_header.py
"""
import io
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
HEIGHT = 96
emblem = Image.open(ROOT / "docs/images/emblem.png").convert("RGBA")
emblem = emblem.crop(emblem.getbbox())
word = Image.open(ROOT / "docs/images/wordmark.png").convert("RGBA")
word = word.crop(word.getbbox())
eh = HEIGHT
ew = round(emblem.width * eh / emblem.height)
wh = round(HEIGHT * 0.62)
ww = round(word.width * wh / word.height)
gap = round(HEIGHT * 0.12)
out = Image.new("RGBA", (ew + gap + ww, HEIGHT), (0, 0, 0, 0))
out.alpha_composite(emblem.resize((ew, eh), Image.LANCZOS), (0, 0))
out.alpha_composite(word.resize((ww, wh), Image.LANCZOS), (ew + gap, (HEIGHT - wh) // 2 + round(HEIGHT * 0.04)))
# A palette of 256 colours with its alpha: a small file.
q = out.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
buf = io.BytesIO()
q.save(buf, "PNG", optimize=True)
data = buf.getvalue()
rows_ = [", ".join(f"0x{b:02X}" for b in data[i:i + 24]) for i in range(0, len(data), 24)]
text = ["// Made by tools/make_header.py from docs/images/emblem.png and wordmark.png: do not edit.", "#pragma once", "",
        f"// {out.width} x {out.height}: the emblem, then the wordmark.",
        f"inline const unsigned char kHeaderPng[{len(data)}] = {{"] + ["    " + r + "," for r in rows_] + ["};", ""]
(ROOT / "src/header_art.hpp").write_text("\n".join(text))
print(out.size, len(data), "bytes")
