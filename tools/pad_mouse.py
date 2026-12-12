#!/usr/bin/env python3
"""The mouse the menu shows beside the keyboard: an ordinary one, its two buttons cut from its top,
its wheel in a slot between them, and two thumb buttons (Mouse 4, back, behind Mouse 5, forward).
Its parts are named as OpenRAC names them: "MouseLeft", "MouseRight", "MouseMiddle", "MouseBack",
"MouseForward". A right hand's (its thumb buttons on its left side), and a left hand's, the same
turned over.

On the desk as the keyboard is: x right, y away from the player (its front), z up.
"""
import math

import numpy as np

from pad_model import Model, catmull, pill

# Its outline seen from above (the right half, back to front: x, y) and its height along it (y, z).
OUTLINE = [(0.0, -59.5), (14.0, -57.0), (24.0, -48.0), (29.5, -30.0), (31.0, -14.0), (29.6, 4.0), (28.0, 22.0),
           (27.4, 38.0), (25.0, 50.0), (17.0, 57.0), (0.0, 59.5)]
HEIGHT = [(-59.5, 7.0), (-55.0, 17.0), (-46.0, 27.0), (-33.0, 35.0), (-18.0, 38.5), (-4.0, 37.0), (12.0, 32.5),
          (28.0, 27.0), (42.0, 21.5), (52.0, 16.5), (57.0, 12.5), (59.5, 9.0)]
RINGS = [-59.5, -58.3, -56.0, -52.0, -46.0, -38.0, -29.0, -20.0, -11.0, -3.0, 4.0, 8.0, 13.0, 19.0, 25.0, 31.0, 37.0,
         43.0, 48.5, 53.0, 56.5, 58.6, 59.5]
SEAM_Y = 8.0       # the buttons' back edge
TIP_Y = 56.5       # their front edge
OUTER_T = 0.76     # their outer edge: where across the top (of pi, from the right foot) it is
SLOT = (14.0, 36.0)  # the wheel's slot along y
POWER = 2.0 / 3.0  # the cross-section's: a superellipse (flat on top, steep at the sides)


def table(points, at):
    p = np.array(points)
    return float(np.interp(at, p[:, 0], p[:, 1]))


def half_width(y):
    curve = catmull(OUTLINE, per=16)
    return max(float(np.interp(y, curve[:, 1], curve[:, 0])), 3.0)  # (its ends a small ring, capped)


def height(y):
    curve = catmull(HEIGHT, per=16)
    return float(np.interp(y, curve[:, 0], curve[:, 1]))


def groove(y):
    """Half the gap between the buttons along the middle: wide where the wheel is."""
    a, b = SLOT
    ramp = np.clip(min(y - (a - 4.0), (b + 4.0) - y) / 4.0, 0.0, 1.0)
    return 1.4 + 3.0 * float(ramp)


def surface(y, t):
    """The point across the body at `t` (0 its right foot, pi its left, pi/2 the top)."""
    w, h = half_width(y), height(y)
    c, s = math.cos(t), math.sin(t)
    return np.array([w * math.copysign(abs(c) ** POWER, c), y, h * abs(s) ** POWER])


def t_at_x(y, x):
    """The t on the top where the body is at `x` (near the middle)."""
    w = max(half_width(y), 1e-3)
    c = (min(abs(x) / w, 1.0)) ** (1.0 / POWER)
    t = math.acos(c)
    return t if x >= 0 else math.pi - t


def normal(y, t, e=0.02):
    a = surface(y, t + e) - surface(y, t - e)
    b = surface(y + 0.5, t) - surface(y - 0.5, t)
    n = np.cross(b, a)
    return n / np.linalg.norm(n)


# Across the body, right foot to left foot: the t's, the groove's edges among them (by name).
ACROSS = [0.0, 0.06, 0.14, 0.24, 0.34, 0.42, "gR", "gL", 0.58, 0.66, 0.76, 0.86, 0.94, 1.0]


def build_one(name):
    m = Model(name)
    rows = []
    for y in RINGS:
        row = []
        for a in ACROSS:
            if a == "gR":
                t = t_at_x(y, groove(y))
            elif a == "gL":
                t = t_at_x(y, -groove(y))
            else:
                t = a * math.pi
            row.append(m.v(surface(y, t)))
        rows.append(row)
    gR, gL = ACROSS.index("gR"), ACROSS.index("gL")

    def part_of(i, k):
        """The part a cell (between rings i, i+1 and columns k, k+1) is of."""
        if not (RINGS[i] >= SEAM_Y and RINGS[i + 1] <= TIP_Y):
            return "body"
        right_edge = ACROSS.index(1 - OUTER_T)
        if right_edge <= k < gR:
            return "MouseRight"
        if gL <= k < ACROSS.index(OUTER_T):
            return "MouseLeft"
        return "body"

    for i in range(len(RINGS) - 1):
        for k in range(len(ACROSS) - 1):
            m.face([rows[i][k], rows[i][k + 1], rows[i + 1][k + 1], rows[i + 1][k]], part_of(i, k), "shell")
    # Its ends capped (each a small arch on the floor).
    m.face(rows[0], "body", "end")
    m.face(rows[-1][::-1], "body", "end")
    # The foot: the body's floor.
    foot = [rows[i][0] for i in range(len(RINGS))] + [rows[i][-1] for i in range(len(RINGS) - 1, -1, -1)]
    m.face(foot, "body", "bottom")
    # The buttons' edges, as seams (lit with their button).
    first = next(i for i, y in enumerate(RINGS) if y >= SEAM_Y)
    last = next(i for i, y in enumerate(RINGS) if y >= TIP_Y)
    for part, inner, outer in (("MouseRight", gR, ACROSS.index(1 - OUTER_T)), ("MouseLeft", gL, ACROSS.index(OUTER_T))):
        step = 1 if outer > inner else -1
        loop = [rows[first][k] for k in range(inner, outer + step, step)]
        loop += [rows[i][outer] for i in range(first + 1, last + 1)]
        loop += [rows[last][k] for k in range(outer - step, inner - step, -step)]
        loop += [rows[i][inner] for i in range(last - 1, first, -1)]
        pts = [np.array(m.verts[v]) + np.array([0, 0, 0.15]) for v in loop]
        m.line(pts, part, "crease", (0.0, 0.25, 1.0), closed=True)
        mid_y = (SEAM_Y + TIP_Y) / 2 + 4
        x = 0.5 * (groove(mid_y) + half_width(mid_y) * abs(math.cos(OUTER_T * math.pi)) ** POWER)
        x = x if part == "MouseRight" else -x
        top = surface(mid_y, t_at_x(mid_y, x))
        m.part(part, "button", top, normal(mid_y, t_at_x(mid_y, x)), top + np.array([0, 0, 0.6]))
    # The wheel: the part of it above the slot, its tread across it.
    wy = (SLOT[0] + SLOT[1]) / 2
    top_z = height(wy)
    r = 9.5
    cz = top_z + 2.6 - r
    cut = top_z - 1.2
    arc = [a for a in np.linspace(0, math.pi, 25) if cz + r * math.sin(a) >= cut]
    a0 = math.asin(np.clip((cut - cz) / r, -1, 1))
    seg = [(r * math.cos(a), cut - cz) for a in (a0,)] + [(r * math.cos(a), r * math.sin(a)) for a in arc] \
        + [(r * math.cos(math.pi - a0), cut - cz)]
    o = np.array([-2.6, wy, cz])
    frame = (o, np.array([0.0, 1.0, 0.0]), np.array([0.0, 0.0, 1.0]), np.array([1.0, 0.0, 0.0]))
    idx = m.prism(frame, [(seg, 0.0), (seg, 5.2)], "MouseMiddle", top_line=True, bottom_line=False)
    m.face(idx[0][::-1], "MouseMiddle", "MouseMiddle.top")
    m.line([m.verts[i] for i in idx[0]], "MouseMiddle", "crease", (-1.0, 0.0, 0.0), closed=True)
    for a in np.linspace(0.25 * math.pi, 0.75 * math.pi, 7):
        p0 = o + np.array([0.3, -r * math.cos(a), r * math.sin(a) + 0.1])
        if p0[2] < cut + 0.4:
            continue
        m.line([p0, p0 + np.array([4.6, 0, 0])], "MouseMiddle", "detail", (0.0, -math.cos(a), math.sin(a)))
    m.part("MouseMiddle", "button", (0.0, wy, cz), (0, 0, 1), (0.0, wy, top_z + 3.2))
    # The thumb buttons on its left side: Mouse 4 (back) behind Mouse 5 (forward).
    t_side = 0.9 * math.pi
    for part, y in (("MouseBack", -3.0), ("MouseForward", 17.5)):
        p0 = surface(y, t_side)
        n = normal(y, t_side)
        u = np.array([0.0, 1.0, 0.0])
        u = u - n * float(np.dot(u, n))
        u /= np.linalg.norm(u)
        v = np.cross(n, u)
        frame = (p0 - n * 0.4, u, v, n)
        shape = pill(17.0, 5.6, sides=4)
        m.prism(frame, [(shape, 0.0), (shape, 1.4), ([(a * 0.9, b * 0.8) for a, b in shape], 2.0)], part)
        m.part(part, "button", p0, n, p0 + n * 2.2)
    m.part("body", "none", (0, 0, 0), (0, 0, 1), (0, -20.0, 38.0))

    def outward(f, mid, nrm):
        if f["group"] == "bottom":
            return np.array([0.0, 0.0, -1.0])
        if f["group"] == "end":
            return np.array([0.0, mid[1], 0.0])
        if f["part"] in ("MouseMiddle", "MouseBack", "MouseForward"):
            c = np.array(m.parts[f["part"]]["pivot"]) if f["part"] != "MouseMiddle" else np.array([0.0, wy, cz])
            if f["part"] == "MouseMiddle":
                return mid - c
            return None
        return np.array([mid[0], mid[1] * 0.35, mid[2] - 10.0])
    m.orient(outward)
    return m


def mirrored(m, name):
    """The mouse turned over left for right: its thumb buttons on its right side."""
    out = Model(name)
    out.verts = [[-x, y, z] for x, y, z in m.verts]
    out.faces = [dict(f, v=f["v"][::-1]) for f in m.faces]
    out.lines = [dict(ln, p=[[-x, y, z] for x, y, z in ln["p"]], n=None if ln["n"] is None else [-ln["n"][0], ln["n"][1], ln["n"][2]])
                 for ln in m.lines]
    flip = lambda q: [-q[0], q[1], q[2]]  # noqa: E731
    swap = {"MouseLeft": "MouseRight", "MouseRight": "MouseLeft"}
    for f in out.faces:
        f["part"] = swap.get(f["part"], f["part"])
    for ln in out.lines:
        ln["part"] = swap.get(ln["part"], ln["part"])
    for k in m.extra:
        p = m.parts[k]
        out.part(swap.get(k, k), p["kind"], flip(p["pivot"]), flip(p["axis"]), flip(p["anchor"]))
    out.parts["body"] = m.parts["body"]
    return out


def build_both():
    right = build_one("mouse")
    return [right, mirrored(right, "mouse_left")]


if __name__ == "__main__":
    for model in build_both():
        print(model.name, len(model.verts), "vertices,", len(model.faces), "faces,", model.extra)
