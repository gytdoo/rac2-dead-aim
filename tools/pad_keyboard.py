#!/usr/bin/env python3
"""The keyboard the menu shows for keyboard and mouse play: a full-size one (ANSI, 104 keys), each
key a part of its own named as OpenRAC names it ("KeyW", "ShiftLeft", "Numpad4"), so any key a
player binds can light.

Lying on the desk: x right, y away from the player (the function keys' row), z up (the keys' tops
look along +z). Its case is tiled (a cell about a key across), so the menu can fade the keys no
one plays with away at its sides, a cell at a time.
"""
import math

import numpy as np

from pad_model import Model

U = 19.05          # a key's pitch, millimeters
GAP = 0.45         # between a key's foot and its place's edge, each side
SKIRT = 2.9        # how far a key's top is in from its foot
TOP = 8.6          # a key's top above the deck
FOOT = 0.4         # a key's foot above the deck
BEZEL = 9.0        # the case round the keys
CORNER = 7.0       # the case's corners' radius
FRONT_H, BACK_H = 17.0, 27.0  # the case's depth under the deck at the front and the back

# The keys by row (y in key pitches down from the function row): (name, x, width) and, for the
# numeric keypad's tall ones, a height.
ROWS = [
    (0.0, [("Escape", 0, 1)] + [(f"F{i + 1}", 2 + i + (i // 4) * 0.5, 1) for i in range(12)]
     + [("PrintScreen", 15.25, 1), ("ScrollLock", 16.25, 1), ("Pause", 17.25, 1)]),
    (1.5, [("Backquote", 0, 1)] + [(f"Digit{(i + 1) % 10}", 1 + i, 1) for i in range(10)]
     + [("Minus", 11, 1), ("Equal", 12, 1), ("Backspace", 13, 2), ("Insert", 15.25, 1), ("Home", 16.25, 1),
        ("PageUp", 17.25, 1), ("NumLock", 18.5, 1), ("NumpadDivide", 19.5, 1), ("NumpadMultiply", 20.5, 1),
        ("NumpadSubtract", 21.5, 1)]),
    (2.5, [("Tab", 0, 1.5)] + [("Key" + c, 1.5 + i, 1) for i, c in enumerate("QWERTYUIOP")]
     + [("BracketLeft", 11.5, 1), ("BracketRight", 12.5, 1), ("Backslash", 13.5, 1.5), ("Delete", 15.25, 1),
        ("End", 16.25, 1), ("PageDown", 17.25, 1), ("Numpad7", 18.5, 1), ("Numpad8", 19.5, 1), ("Numpad9", 20.5, 1),
        ("NumpadAdd", 21.5, 1, 2)]),
    (3.5, [("CapsLock", 0, 1.75)] + [("Key" + c, 1.75 + i, 1) for i, c in enumerate("ASDFGHJKL")]
     + [("Semicolon", 10.75, 1), ("Quote", 11.75, 1), ("Enter", 12.75, 2.25), ("Numpad4", 18.5, 1), ("Numpad5", 19.5, 1),
        ("Numpad6", 20.5, 1)]),
    (4.5, [("ShiftLeft", 0, 2.25)] + [("Key" + c, 2.25 + i, 1) for i, c in enumerate("ZXCVBNM")]
     + [("Comma", 9.25, 1), ("Period", 10.25, 1), ("Slash", 11.25, 1), ("ShiftRight", 12.25, 2.75), ("ArrowUp", 16.25, 1),
        ("Numpad1", 18.5, 1), ("Numpad2", 19.5, 1), ("Numpad3", 20.5, 1), ("NumpadEnter", 21.5, 1, 2)]),
    (5.5, [("ControlLeft", 0, 1.25), ("MetaLeft", 1.25, 1.25), ("AltLeft", 2.5, 1.25), ("Space", 3.75, 6.25),
           ("AltRight", 10, 1.25), ("MetaRight", 11.25, 1.25), ("ContextMenu", 12.5, 1.25), ("ControlRight", 13.75, 1.25),
           ("ArrowLeft", 15.25, 1), ("ArrowDown", 16.25, 1), ("ArrowRight", 17.25, 1), ("Numpad0", 18.5, 2),
           ("NumpadDecimal", 20.5, 1)]),
]
WIDE, TALL = 22.5, 6.5  # the keys' reach, in key pitches


def keys():
    """Every key: (name, x0, y0, x1, y1) in millimeters, the keyboard's middle at the origin."""
    out = []
    for row_y, row in ROWS:
        for key in row:
            name, x, w = key[:3]
            h = key[3] if len(key) > 3 else 1
            x0, x1 = (x - WIDE / 2) * U, (x + w - WIDE / 2) * U
            y1 = (TALL / 2 - row_y) * U
            out.append((name, x0, y1 - h * U, x1, y1))
    return out


def rounded_rect(x0, y0, x1, y1, r, per=3):
    """A rectangle's outline with round corners, counter-clockwise seen from above."""
    pts = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for k in range(per + 1):
            a = math.radians(a0 + 90 * k / per)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def build_key(m, name, x0, y0, x1, y1):
    """A keycap: its foot on the deck, its sides sloping in to its top."""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    fx0, fy0, fx1, fy1 = x0 + GAP - cx, y0 + GAP - cy, x1 - GAP - cx, y1 - GAP - cy
    foot = rounded_rect(fx0, fy0, fx1, fy1, 1.6, per=2)
    top = rounded_rect(fx0 + SKIRT, fy0 + SKIRT * 1.15, fx1 - SKIRT, fy1 - SKIRT * 0.85, 2.2, per=2)
    frame = (np.array([cx, cy, 0.0]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0]))
    m.prism(frame, [(foot, FOOT), (top, TOP)], name)
    m.part(name, "button", (cx, cy, 0.0), (0, 0, 1), (cx, cy + 0.15 * SKIRT, TOP + 0.4))


def build_case(m):
    """The case: its deck under the keys (tiled, a cell a key's pitch across), its walls, its foot."""
    x0, x1 = -WIDE / 2 * U - BEZEL, WIDE / 2 * U + BEZEL
    y0, y1 = -TALL / 2 * U - BEZEL, TALL / 2 * U + BEZEL
    # The cells' edges: each key pitch across (from the keys' left), each row's edge down.
    xs = sorted(set([x0, x1] + [(-WIDE / 2 + k) * U for k in range(0, int(WIDE) + 1)]))
    ys = sorted(set([y0, y1] + [(TALL / 2 - r) * U for r in (0, 1.25, 2.5, 3.5, 4.5, 5.5, 6.5)]))
    grid = {}

    def at(i, j):
        if (i, j) not in grid:
            grid[(i, j)] = m.v((xs[i], ys[j], 0.0))
        return grid[(i, j)]

    corner_cells = {(0, 0): (x0 + CORNER, y0 + CORNER, 180), (len(xs) - 2, 0): (x1 - CORNER, y0 + CORNER, 270),
                    (len(xs) - 2, len(ys) - 2): (x1 - CORNER, y1 - CORNER, 0), (0, len(ys) - 2): (x0 + CORNER, y1 - CORNER, 90)}
    arcs = {}
    for (i, j), (cx, cy, a0) in corner_cells.items():
        arcs[(i, j)] = [m.v((cx + CORNER * math.cos(math.radians(a0 + 90 * k / 4)),
                             cy + CORNER * math.sin(math.radians(a0 + 90 * k / 4)), 0.0)) for k in range(5)]
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            loop = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]  # counter-clockwise from above
            if (i, j) in arcs:
                # The corner's point replaced by its arc.
                which = {(0, 0): 0, (len(xs) - 2, 0): 1, (len(xs) - 2, len(ys) - 2): 2, (0, len(ys) - 2): 3}[(i, j)]
                loop = loop[:which] + arcs[(i, j)] + loop[which + 1:]
            m.face(loop, "body", "deck")
    # The deck's rim, counter-clockwise from above: the bottom edge left to right, and round.
    rim = []
    nx, ny = len(xs) - 1, len(ys) - 1
    rim += [at(i, 0) for i in range(1, nx)]
    rim += arcs[(nx - 1, 0)]
    rim += [at(nx, j) for j in range(1, ny)]
    rim += arcs[(nx - 1, ny - 1)]
    rim += [at(i, ny) for i in range(nx - 1, 0, -1)]
    rim += arcs[(0, ny - 1)]
    rim += [at(0, j) for j in range(ny - 1, 0, -1)]
    rim += arcs[(0, 0)]
    # (each arc's ends are the cells' points next to it: drop the repeats)
    ring = []
    for v in rim:
        if not ring or ring[-1] != v:
            ring.append(v)
    if ring[0] == ring[-1]:
        ring.pop()
    pts = np.array([m.verts[v] for v in ring])
    # Down the walls: a soft bevel out, then straight down to the foot (deeper at the back).
    def depth(y):
        return FRONT_H + (BACK_H - FRONT_H) * (y - y0) / (y1 - y0)

    def grown(p, d):
        # Out from the deck's rim by d, along the rim's own outward way there.
        q = np.array(p[:2])
        cx = np.clip(q[0], x0 + CORNER, x1 - CORNER)
        cy = np.clip(q[1], y0 + CORNER, y1 - CORNER)
        way = q - np.array([cx, cy])
        n = np.linalg.norm(way)
        way = way / n if n > 1e-6 else np.array([0.0, -1.0])
        return q + way * d

    bevel = [m.v((*grown(p, 1.6), -2.4)) for p in pts]
    foot = [m.v((*grown(p, 2.4), -depth(p[1]))) for p in pts]
    cnt = len(ring)
    for k in range(cnt):
        k2 = (k + 1) % cnt
        m.face([ring[k], bevel[k], bevel[k2], ring[k2]], "body", "wall")
        m.face([bevel[k], foot[k], foot[k2], bevel[k2]], "body", "wall")
    m.face(foot[::-1], "body", "bottom")
    # (The deck's edge a line a cell's side: a line's straight run is drawn as one piece, and the menu
    # fades the case a piece at a time.)
    for k in range(cnt):
        m.line([m.verts[ring[k]], m.verts[ring[(k + 1) % cnt]]], "body", "crease", None)


def build():
    m = Model("keyboard")
    build_case(m)
    for name, x0, y0, x1, y1 in keys():
        build_key(m, name, x0, y0, x1, y1)
    m.part("body", "none", (0, 0, 0), (0, 0, 1), (0, 0, 0))

    def outward(f, mid, nrm):
        if f["part"] != "body":
            return None
        if f["group"] == "deck":
            return np.array([0.0, 0.0, 1.0])
        if f["group"] == "bottom":
            return np.array([0.0, 0.0, -1.0])
        return np.array([mid[0] * 0.3, mid[1], 0.0])
    m.orient(outward)
    return m


if __name__ == "__main__":
    model = build()
    print(len(model.verts), "vertices,", len(model.faces), "faces,", len(model.extra), "keys")
