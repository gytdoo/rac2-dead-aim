#!/usr/bin/env python3
"""The menu page's header art (src/header_art.hpp): our emblem with the DEAD AIM wordmark beside
it, from docs/images/emblem.png and wordmark.png (tools/make_logo.py's), 96 pixels tall, as a
palette PNG the mod decodes (stb_image) for its page's title. And the two glows the page animates
over it, as the showcase's title has them: the crosshair's and the visor's (the V), each part of
make_logo's emblem drawn alone in emblem.png's frame, its bright strokes blurred into a cyan glow,
on a canvas GLOW_PAD wider all round than the emblem so the glow is not cut at its edges.

    python3 tools/make_header.py   (with shapely, for make_logo, and rsvg-convert)
"""
import io
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageFilter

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

# The glows. make_logo's emblem split into its elements as the showcase's title splits it
# (dev showcase title/make_layers.py): the visor is elements 11-12, the crosshair 13 on.
sys.path.insert(0, str(ROOT / "tools"))
import make_logo as ml  # noqa: E402

em = ml.emblem()
head, inner = em.split(">", 1)
head += ">"
inner = inner[: -len("</g>")]
elements = re.findall(r"<(?:path|circle)\b[^>]*/>", inner)
assert "".join(elements) == inner, "make_logo's emblem has elements this split does not know"
PARTS = {"crosshair": elements[13:], "visor": elements[11:13]}
GLOW_PAD = 18  # pixels round the emblem (96 tall) the glow canvas reaches past it


def part_image(els):
    """The part alone, in emblem.png's frame and size, then cropped and scaled as the emblem is."""
    with tempfile.TemporaryDirectory() as tmp:
        svg = Path(tmp) / "part.svg"
        svg.write_text(ml.svg(1000, 668, "0 30 1000 668", head + "".join(els) + "</g>"))
        subprocess.run(["rsvg-convert", "-w", "1000", "-o", str(Path(tmp) / "part.png"), str(svg)], check=True)
        img = Image.open(Path(tmp) / "part.png").convert("RGBA")
    return img.crop(box).resize((ew, eh), Image.LANCZOS)


def electric(img, radii, color=(120, 225, 255)):
    """The showcase title's glow (title.py electric): the bright strokes only, tinted the logo's cyan,
    blurred at a few reaches and summed, on the padded canvas."""
    r, g, b, a = img.split()
    lum = Image.merge("RGB", (r, g, b)).convert("L")
    strokes = ImageChops.multiply(a, lum.point(lambda v: max(0, min(255, int((v - 110) * 2.2)))))
    base = Image.new("L", (img.width + 2 * GLOW_PAD, img.height + 2 * GLOW_PAD))
    base.paste(strokes, (GLOW_PAD, GLOW_PAD))
    total = Image.new("L", base.size)
    for rr, k in radii:
        total = ImageChops.add(total, base.filter(ImageFilter.GaussianBlur(rr)).point(lambda v, k=k: min(255, int(v * k))))
    glow = Image.new("RGBA", base.size, color + (0,))
    glow.putalpha(total)
    return glow


box = Image.open(ROOT / "docs/images/emblem.png").convert("RGBA").getbbox()

# The wordmark in two, for the page's laser: its letters (slit and all) and its scan line (the glow
# and the core reaching past the word's ends, make_logo's last two rects), each drawn in
# wordmark.png's frame, cropped and scaled as the header's wordmark is, on a header-size canvas.
wsvg, wwid, whei = ml.wordmark(lambda w: 60, 60, 1.75, "word")
rects = [m.start() for m in re.finditer(r"<rect ", wsvg)]
scan_from = rects[-2]
scan_svg = wsvg[: wsvg.index(">") + 1] + wsvg[scan_from: -len("</g>")] + "</g>"
letters_svg = wsvg[:scan_from] + "</g>"
word_box = Image.open(ROOT / "docs/images/wordmark.png").convert("RGBA").getbbox()


def word_part(body):
    W_, H_ = int(wwid + 120), int(whei + 90)
    with tempfile.TemporaryDirectory() as tmp:
        f = Path(tmp) / "word.svg"
        f.write_text(ml.svg(W_, H_, f"0 0 {W_} {H_}", body))
        subprocess.run(["rsvg-convert", "-w", str(W_), "-o", str(Path(tmp) / "word.png"), str(f)], check=True)
        img = Image.open(Path(tmp) / "word.png").convert("RGBA")
    canvas = Image.new("RGBA", out.size, (0, 0, 0, 0))
    canvas.alpha_composite(img.crop(word_box).resize((ww, wh), Image.LANCZOS), (ew + gap, (HEIGHT - wh) // 2 + round(HEIGHT * 0.04)))
    return canvas


letters_img, scan_img = word_part(letters_svg), word_part(scan_svg)
scan_alpha = scan_img.getchannel("A")
scan_rows = [sum(scan_alpha.crop((0, y, out.width, y + 1)).getdata()) for y in range(out.height)]
scan_y = max(range(out.height), key=lambda y: scan_rows[y])
scan_l, _, scan_r, _ = scan_alpha.getbbox()
# Each part again, crisp, on the same padded canvas: drawn over its glow so the glow lights round its
# lines instead of filling between them (at 96 pixels the crosshair's rings are two apart).
parts = {name: part_image(els) for name, els in PARTS.items()}
glows = {
    "crosshair": electric(parts["crosshair"], ((2.0, 1.9), (5.0, 1.7), (11.0, 1.4))),
    "visor": electric(parts["visor"], ((1.5, 2.2), (4.0, 1.7), (8.0, 1.1))),
}
crisp = {}
for name, img in parts.items():
    c = Image.new("RGBA", (img.width + 2 * GLOW_PAD, img.height + 2 * GLOW_PAD), (0, 0, 0, 0))
    c.alpha_composite(img, (GLOW_PAD, GLOW_PAD))
    crisp[name] = c


def png_bytes(img, colours=256):
    # A palette with its alpha: a small file.
    q = img.quantize(colours, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    buf = io.BytesIO()
    q.save(buf, "PNG", optimize=True)
    return buf.getvalue()


def array(name, data):
    rows_ = [", ".join(f"0x{b:02X}" for b in data[i:i + 24]) for i in range(0, len(data), 24)]
    return [f"inline const unsigned char {name}[{len(data)}] = {{"] + ["    " + r + "," for r in rows_] + ["};", ""]


data = png_bytes(out)
text = ["// Made by tools/make_header.py from docs/images/emblem.png and wordmark.png (and make_logo's emblem",
        "// for the glows): do not edit.", "#pragma once", "",
        f"// {out.width} x {out.height}: the emblem (x 0 to {ew}), then the wordmark (from x {ew + gap}).", *array("kHeaderPng", data),
        f"constexpr int kHeaderEmblemW = {ew}, kHeaderWordX = {ew + gap};",
        "// The wordmark in two, on header-size canvases: its letters, and its scan line (its middle at",
        "// row kHeaderScanY, from x kHeaderScanL to kHeaderScanR).",
        f"constexpr int kHeaderScanY = {scan_y}, kHeaderScanL = {scan_l}, kHeaderScanR = {scan_r};",
        *array("kHeaderLettersPng", png_bytes(letters_img)), *array("kHeaderScanPng", png_bytes(scan_img)),
        f"// The glows over the emblem ({ew} x {eh} at the header's left), each on a canvas {GLOW_PAD} pixels wider",
        "// all round: the crosshair's and the visor's (the V), and each part itself, crisp, to draw over its glow.",
        f"constexpr int kHeaderGlowPad = {GLOW_PAD};"]
for name, key in (("crosshair", "kHeaderGlowCrosshairPng"), ("visor", "kHeaderGlowVisorPng")):
    gd = png_bytes(glows[name])
    text += array(key, gd)
    print(name, "glow", glows[name].size, len(gd), "bytes")
for name, key in (("crosshair", "kHeaderCrosshairPng"), ("visor", "kHeaderVisorPng")):
    pd = png_bytes(crisp[name])
    text += array(key, pd)
    print(name, "part", crisp[name].size, len(pd), "bytes")
(ROOT / "src/header_art.hpp").write_text("\n".join(text))
# A look at it: the header on the menu's dark, the glows at full.
look = Image.new("RGBA", (out.width + 2 * GLOW_PAD, out.height + 2 * GLOW_PAD), (8, 18, 30, 255))
look.alpha_composite(out, (GLOW_PAD, GLOW_PAD))
for name in glows:
    look.alpha_composite(glows[name], (0, 0))
    look.alpha_composite(crisp[name], (0, 0))
look.save(Path(tempfile.gettempdir()) / "dead-aim-header-look.png")
print(out.size, len(data), "bytes")
