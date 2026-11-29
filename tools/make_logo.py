#!/usr/bin/env python3
"""Draws the Dead Aim logo: an angular emblem after Deadlocked's DreadZone mark (near-black shards cut
apart by white over a Going Commando blue ground, one glowing visor) with Going Commando's crosshair
at its heart, over a DEAD AIM of faceted chrome letters split by a glowing scan line. Every shape is
drawn here (no font).

Writes docs/images/logo.svg and logo.png (the emblem over the wordmark), emblem.svg and emblem.png
(the emblem alone) and wordmark.svg and wordmark.png (the letters alone). Needs rsvg-convert.
Usage: python3 tools/make_logo.py"""
import math
import os
import subprocess

OUT = os.environ.get("LOGO_OUT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "images")

INK = "#03070f"     # the outlines: near black, a little blue
EDGE = "#071a3a"    # the emblem's outer rim
SHARD = "#0b2a5c"   # the shards: Going Commando's deep blue
WHITE = "#ffffff"   # the cuts between them
FIELD = "#5fb0ea"   # the open ground: a lighter Going Commando blue (its HUD's #70bfee, deeper)
CYAN = "#3fd2ff"    # the glow: its HUD's electric cyan

GRADIENTS = (
    # the crosshair and visor: white-hot at their heart to cyan
    '<linearGradient id="glow" x1="0" y1="1" x2="0" y2="0"><stop offset="0" stop-color="#ffffff"/>'
    '<stop offset="0.5" stop-color="#aef0ff"/><stop offset="1" stop-color="#36c4ff"/></linearGradient>'
    '<linearGradient id="visor" x1="0" y1="1" x2="0" y2="0"><stop offset="0" stop-color="#ffffff"/>'
    '<stop offset="0.3" stop-color="#d6f8ff"/><stop offset="0.7" stop-color="#55d4ff"/>'
    '<stop offset="1" stop-color="#1a8ff0"/></linearGradient>'
    # the visor's light: white-hot at the chin, cyan out along its arms
    '<radialGradient id="beam" cx="0.5" cy="1" r="0.75"><stop offset="0" stop-color="#ffffff"/>'
    '<stop offset="0.35" stop-color="#c8f6ff"/><stop offset="1" stop-color="#3fd2ff"/></radialGradient>'
    # the ground: lighter at the crown, deep at the point
    f'<linearGradient id="field" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#7cc4f2"/>'
    f'<stop offset="0.6" stop-color="{FIELD}"/><stop offset="1" stop-color="#3f93d8"/></linearGradient>'
    # the shards: gunmetal, lit from above
    '<linearGradient id="metal" x1="0" y1="0" x2="0.3" y2="1"><stop offset="0" stop-color="#14397a"/>'
    '<stop offset="0.6" stop-color="#0b2a5c"/><stop offset="1" stop-color="#061a3d"/></linearGradient>'
    # the letters' chrome: a bright sky down to a hard horizon, a dark band, light again from below
    '<linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">'
    '<stop offset="0" stop-color="#ffffff"/><stop offset="0.22" stop-color="#d9ecff"/>'
    '<stop offset="0.47" stop-color="#7fa9d8"/><stop offset="0.475" stop-color="#0b1c38"/>'
    '<stop offset="0.6" stop-color="#173e75"/><stop offset="0.86" stop-color="#4d8fd6"/>'
    '<stop offset="1" stop-color="#9fd3ff"/></linearGradient>'
    # their bevel: the plate's edge, dark steel lit from above
    '<linearGradient id="bevel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff"/>'
    '<stop offset="0.45" stop-color="#9cc4ee"/><stop offset="0.5" stop-color="#21426e"/>'
    '<stop offset="1" stop-color="#0a1426"/></linearGradient>'
    # the scan line: hot in its middle, fading out at its ends
    '<linearGradient id="scan" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#3fd2ff" stop-opacity="0"/>'
    '<stop offset="0.18" stop-color="#3fd2ff"/><stop offset="0.5" stop-color="#ffffff"/>'
    '<stop offset="0.82" stop-color="#3fd2ff"/><stop offset="1" stop-color="#3fd2ff" stop-opacity="0"/></linearGradient>'
    '<filter id="blur" x="-20%" y="-60%" width="140%" height="220%"><feGaussianBlur stdDeviation="9"/></filter>'
    '<filter id="soft" x="-20%" y="-60%" width="140%" height="220%"><feGaussianBlur stdDeviation="3"/></filter>'
)

# The letters, cap height 100, y down: condensed blocks, their corners cut as blades (the leading
# top and the trailing foot sharp, the others square), the A spiked.
LETTERS = {
    "D": (92, [[(14, 0), (66, 0), (92, 24), (92, 76), (70, 100), (0, 100), (0, 14)]],
          [[(28, 25), (56, 25), (64, 33), (64, 67), (56, 75), (28, 75)]]),
    "E": (80, [[(14, 0), (80, 0), (74, 23), (28, 23), (28, 39), (66, 39), (61, 59), (28, 59), (28, 77), (80, 77),
                (74, 100), (0, 100), (0, 14)]], []),
    "A": (104, [[(0, 100), (30, 8), (44, -16), (54, 0), (74, 0), (104, 100), (74, 100), (68, 81), (37, 81),
                 (31, 100)]],
          [[(43, 59), (62, 59), (55, 31), (50, 31)]]),
    "I": (32, [[(14, 0), (32, 0), (32, 86), (18, 100), (0, 100), (0, 14)]], []),
    "M": (118, [[(0, 100), (0, 14), (14, 0), (36, 0), (59, 32), (82, 0), (104, 0), (118, 14), (118, 100), (90, 100),
                 (90, 46), (68, 76), (50, 76), (28, 46), (28, 100)]], []),
}
GAP, SPACE, LEAN = 8, 34, 0.2
SCAN_Y, SCAN_H = 46, 5  # the scan line through the letters (cap height 100)


def mirror(pts, cx=500):
    return [(2 * cx - x, y) for x, y in reversed(pts)]


def offset(pts, d):
    """A simple polygon grown by d (negative: shrunk), its corners mitred."""
    n = len(pts)
    area = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n)) / 2
    sgn = 1 if area > 0 else -1
    lines = []
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        dx, dy = x1 - x0, y1 - y0
        ln = math.hypot(dx, dy) or 1
        nx, ny = sgn * dy / ln * d, -sgn * dx / ln * d
        lines.append(((x0 + nx, y0 + ny), (x1 + nx, y1 + ny)))
    out = []
    for i in range(n):
        (a0, a1), (b0, b1) = lines[i - 1], lines[i]
        d1 = (a1[0] - a0[0], a1[1] - a0[1])
        d2 = (b1[0] - b0[0], b1[1] - b0[1])
        den = d1[0] * d2[1] - d1[1] * d2[0]
        if abs(den) < 1e-9:
            out.append(b0)
            continue
        t = ((b0[0] - a0[0]) * d2[1] - (b0[1] - a0[1]) * d2[0]) / den
        out.append((a0[0] + d1[0] * t, a0[1] + d1[1] * t))
    return out


def path(pts):
    return "M" + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts) + " Z"


def shard(pts, fill="url(#metal)"):
    return (f'<path d="{path(pts)}" fill="{fill}" stroke="{WHITE}" stroke-width="12" stroke-linejoin="miter" '
            f'paint-order="stroke"/>')


def meet(a0, a1, b0, b1):
    """Where the line through a0, a1 meets the one through b0, b1."""
    d1 = (a1[0] - a0[0], a1[1] - a0[1])
    d2 = (b1[0] - b0[0], b1[1] - b0[1])
    den = d1[0] * d2[1] - d1[1] * d2[0]
    t = ((b0[0] - a0[0]) * d2[1] - (b0[1] - a0[1]) * d2[0]) / den
    return (a0[0] + d1[0] * t, a0[1] + d1[1] * t)


def arc(cx, cy, r, a0, a1, n=24):
    """Points on a circle from angle a0 to a1 (degrees, y down)."""
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def poly_paths(geom):
    """A shapely (multi)polygon as one SVG path (holes as further rings)."""
    from shapely.geometry import MultiPolygon, Polygon
    polys = [geom] if isinstance(geom, Polygon) else list(getattr(geom, "geoms", []))
    out = []
    for p in polys:
        for ring in [p.exterior] + list(p.interiors):
            out.append(path(list(ring.coords)[:-1]))
    return " ".join(out)


def emblem(tx=0, ty=0, two_tone=True):
    """The emblem in a 1000x760 box (centre x 500), moved by tx, ty, built as Deadlocked's mark is:
    a rim round the outline, a light ground inside, and on it dark pieces, each apart from the next
    and from the rim by the same light gap: the diamond in the middle holding the crosshair; under
    it the chevron body, notched round the diamond's point, with the glowing V set inside it (dark
    all round the V); and in each wing a long shard toward the tip and a slanting bar between it and
    the body. (Needs shapely.)"""
    from shapely.geometry import LineString, Point, Polygon
    from shapely.ops import unary_union
    right = [(500, 60), (548, 192), (612, 236),    # the crown: a sword's point, then its shoulder
             (924, 190), (690, 404),               # a wing, swept up and out to a sharp tip, then back in
             (652, 448), (500, 652)]               # down to the chin
    sil = right + mirror(right[1:-1])
    cx, cy, scope = 500, 352, 86
    gap, margin = 14, 18
    ground = Polygon(offset(sil, -32))
    room = ground.buffer(-margin, join_style=2)
    # The diamond: from up in the crown's neck, widest at the scope, to a point under it.
    # The crosshair is the middle, a border too: every piece kept a slim gap from it, close round it.
    ring_gap = 10
    scope_gap = Point(cx, cy).buffer(scope + 3 + ring_gap, 128)
    # The cap: the top point's inside, down to the crosshair, its underside round it.
    cap = room.intersection(Polygon([(cx, 0), (cx + 96, cy - 36), (cx - 96, cy - 36)])).difference(scope_gap)
    cap = max(getattr(cap, "geoms", [cap]), key=lambda g_: g_.area)
    diamond = cap
    # The body: a chevron from its upper outer corners down to the chin, its top running in to the
    # diamond, round whose point it is notched.
    body = room.intersection(Polygon([(cx - 196, cy + 34), (cx - 52, cy - 96), (cx + 52, cy - 96), (cx + 196, cy + 34), (cx, 1000)]))
    body = body.difference(cap.buffer(gap, join_style=2)).difference(scope_gap)
    body = max(getattr(body, "geoms", [body]), key=lambda g_: g_.area)
    # The V, inside the body, dark all round it: its outer edges `inset` in from the body's lower
    # (the chin's) edges, thickest at the chin (`band`) and narrowing to a point each side before the
    # chin's edge turns into the wing's.
    inset, band = 16, 32
    inner_body = body.buffer(-inset, join_style=2)
    v_low = max(pt[1] for g_ in getattr(inner_body, "geoms", [inner_body]) for pt in g_.exterior.coords)
    slope = (right[5][1] - right[6][1]) / (right[5][0] - right[6][0])  # the chin's edge (going out, up)
    reach = offset(sil, -32 - margin - inset)[5][0] - cx - 6  # to just short of the chin's corner
    apex = (cx, v_low)
    tips = [(cx + side * reach, v_low + slope * reach) for side in (1, -1)]
    visor = Polygon([tips[1], apex, tips[0], (cx, v_low - band)]).intersection(inner_body)
    visor = max(getattr(visor, "geoms", [visor]), key=lambda g_: g_.area)
    # The wings: the ground left of the body and diamond, cut by two lines along the body's upper
    # outer edge: a bar next to the body, then the shard out to the tip.
    pieces = []
    left_over = room.difference(body.buffer(gap, join_style=2)).difference(cap.buffer(gap, join_style=2)).difference(scope_gap)
    p1, p2 = (cx + 52, cy - 96), (cx + 196, cy + 34)
    ex, ey = p2[0] - p1[0], p2[1] - p1[1]
    n = math.hypot(ex, ey)
    nx, ny = ey / n, -ex / n  # outward, away from the body
    bar_w = 34
    def strip(d0, d1, side):
        m = lambda pt: (cx + (pt[0] - cx) * side, pt[1])
        far = 2000
        q = lambda d, t: m((p1[0] + nx * d + ex / n * t, p1[1] + ny * d + ey / n * t))
        return Polygon([q(d0, -far), q(d1, -far), q(d1, far), q(d0, far)])
    for side in (1, -1):
        half = Polygon([(cx, -100), (cx + side * 1000, -100), (cx + side * 1000, 1000), (cx, 1000)])
        wing = left_over.intersection(half)
        for d0, d1 in ((0, gap + bar_w), (gap + bar_w + gap, 2000)):
            part = wing.intersection(strip(d0, d1, side))
            for g_ in getattr(part, "geoms", [part]):
                if g_.geom_type == "Polygon" and g_.area > 400:
                    pieces.append(g_)
    g = [f'<g transform="translate({tx},{ty})">',
         # the rim: dark, a white line, a dark band, a white line, then the light ground
         f'<path d="{path(offset(sil, 10))}" fill="{EDGE}" stroke="{EDGE}" stroke-width="4"/>',
         f'<path d="{path(offset(sil, -4))}" fill="{WHITE}"/>',
         f'<path d="{path(offset(sil, -14))}" fill="{SHARD}"/>',
         f'<path d="{path(offset(sil, -26))}" fill="{WHITE}"/>',
         f'<path d="{path(offset(sil, -32))}" fill="url(#field)"/>']
    diamond_parts = [g_ for g_ in getattr(diamond, "geoms", [diamond]) if g_.area > 200]
    for piece in pieces + [body] + diamond_parts:
        g.append(f'<path d="{poly_paths(piece)}" fill="url(#metal)" fill-rule="evenodd"/>')
    # the V: glowing, set in the body
    g.append(f'<path d="{poly_paths(visor.buffer(5, join_style=2))}" fill="{CYAN}" opacity="0.5" filter="url(#soft)"/>')
    g.append(f'<path d="{poly_paths(visor)}" fill="url(#beam)"/>')
    # Going Commando's crosshair, glowing in the diamond
    g.append(f'<circle cx="{cx}" cy="{cy}" r="{scope}" fill="{SHARD}" stroke="{WHITE}" stroke-width="6" paint-order="stroke"/>')
    g.append(f'<circle cx="{cx}" cy="{cy}" r="58" fill="none" stroke="{CYAN}" stroke-width="26" opacity="0.35" filter="url(#soft)"/>')
    for r0, r1 in ((37, 52), (60, 66)):
        g.append(f'<circle cx="{cx}" cy="{cy}" r="{(r0 + r1) / 2}" fill="none" stroke="url(#glow)" stroke-width="{r1 - r0}"/>')
    for ang in (0, 90, 180, 270):
        ux_, uy_ = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        for off in (-11.0, 3.9):
            a, b, w = 68, 81, 6.3
            pts = [(cx + ux_ * a - uy_ * off, cy + uy_ * a + ux_ * off), (cx + ux_ * b - uy_ * off, cy + uy_ * b + ux_ * off),
                   (cx + ux_ * b - uy_ * (off + w), cy + uy_ * b + ux_ * (off + w)),
                   (cx + ux_ * a - uy_ * (off + w), cy + uy_ * a + ux_ * (off + w))]
            g.append(f'<path d="{path(pts)}" fill="url(#glow)"/>')
    g.append(f'<circle cx="{cx}" cy="{cy}" r="8" fill="{WHITE}"/>')
    g.append("</g>")
    return "".join(g)


def wordmark(tx, ty, unit, uid="w"):
    """DEAD AIM, leaning forward: ink, an electric rim, a bevelled steel plate, a chrome face, cut
    across by a glowing scan line. Returns (svg, width, height)."""
    outs, insets, x = [], [], 0
    lean = lambda px, py: ((x + px + (100 - py) * LEAN) * unit, py * unit)
    for c in "DEAD AIM":
        if c == " ":
            x += SPACE - GAP
            continue
        w, polys, holes = LETTERS[c]
        for poly in polys + holes:
            outs.append(path([lean(px, py) for px, py in poly]))
        for poly in polys:
            insets.append(path([lean(px, py) for px, py in offset(poly, -3.5)]))
        for poly in holes:
            insets.append(path([lean(px, py) for px, py in offset(poly, 3.5)]))
        x += w + GAP
    d, di = " ".join(outs), " ".join(insets)
    width, top, height = (x - GAP + 100 * LEAN) * unit, -16 * unit, 116 * unit
    sy, sh = SCAN_Y * unit, SCAN_H * unit
    # The scan line cuts the letters: a mask with a slit across them.
    mask = (f'<mask id="{uid}cut" maskUnits="userSpaceOnUse" x="-200" y="{top - 200}" width="{width + 400}" height="{height + 400}">'
            f'<rect x="-200" y="{top - 200}" width="{width + 400}" height="{height + 400}" fill="#fff"/>'
            f'<rect x="-200" y="{sy}" width="{width + 400}" height="{sh}" fill="#000"/></mask>')
    svg = (f'<g transform="translate({tx(width):.1f},{ty})">{mask}'
           # a cold glow round the word
           f'<path d="{d}" fill="{CYAN}" fill-rule="evenodd" stroke="{CYAN}" stroke-width="{18 * unit}" '
           f'opacity="0.35" filter="url(#blur)"/>'
           f'<g mask="url(#{uid}cut)">'
           f'<path d="{d}" fill="{INK}" fill-rule="evenodd" stroke="{INK}" stroke-width="{16 * unit}" stroke-miterlimit="3"/>'
           f'<path d="{d}" fill="{CYAN}" fill-rule="evenodd" stroke="{CYAN}" stroke-width="{3.5 * unit}" stroke-miterlimit="3"/>'
           f'<path d="{d}" fill="url(#bevel)" fill-rule="evenodd"/>'
           f'<path d="{di}" fill="url(#chrome)" fill-rule="evenodd"/>'
           # glints across the chrome: two bright slants, clipped to the letters' faces
           f'<clipPath id="{uid}face"><path d="{di}" clip-rule="evenodd"/></clipPath>'
           f'<g clip-path="url(#{uid}face)" opacity="0.55">'
           + "".join(f'<path d="{path([(gx * unit, top), ((gx + gw) * unit, top), ((gx + gw - 60) * unit, height), ((gx - 60) * unit, height)])}" fill="#ffffff"/>'
                     for gx, gw in ((150, 14), (176, 5), (540, 18), (568, 6)))
           + '</g></g>'
           # the scan line: a glow, then its core, past the word's ends
           f'<rect x="{-40 * unit}" y="{sy - 2 * unit}" width="{width + 80 * unit}" height="{sh + 4 * unit}" '
           f'fill="url(#scan)" opacity="0.6" filter="url(#soft)"/>'
           f'<rect x="{-40 * unit}" y="{sy + sh * 0.3}" width="{width + 80 * unit}" height="{sh * 0.4}" fill="url(#scan)"/>'
           f'</g>')
    return svg, width, height


def svg(width, height, view, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="{view}">'
            f'<defs>{GRADIENTS}</defs>{body}</svg>')


def write(name, text, px):
    p = os.path.join(OUT, name)
    with open(p + ".svg", "w") as f:
        f.write(text)
    subprocess.run(["rsvg-convert", "-w", str(px), "-o", p + ".png", p + ".svg"], check=True)
    print(f"{p}.svg, {p}.png")


def main():
    # The logo: the emblem with the wordmark across its point, cropped to the art.
    word, _, _ = wordmark(lambda w: (1400 - w) / 2, 680, 1.75, "logo")
    write("logo", svg(1282, 850, "59 30 1282 850", emblem(200, 0) + word), 1282)
    # The emblem alone.
    write("emblem", svg(1000, 668, "0 30 1000 668", emblem()), 1000)
    if os.environ.get("LOGO_VARIANTS"):
        write("emblem-one-tone", svg(1000, 620, "0 42 1000 620", emblem(two_tone=False)), 1000)
    # The wordmark alone.
    word, w, h = wordmark(lambda w: 60, 60, 1.75, "word")
    write("wordmark", svg(int(w + 120), int(h + 90), f"0 0 {int(w + 120)} {int(h + 90)}", word), int(w + 120))


if __name__ == "__main__":
    main()
