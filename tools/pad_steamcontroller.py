#!/usr/bin/env python3
"""Valve's Steam Controller (the 2026 one: two sticks over two square trackpads) as a model of our own
for the menu, built from measurements (millimeters) read off reference pictures of the real
controller: Valve's dimensioned line drawing (front and side), its back, photos from the front.
(tools/pad_shell.py has the coordinates and what the models share.)
"""
import math

import numpy as np

import pad_shell
from pad_model import Model, catmull, circle, pill, scaled, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle.
OUTLINE = [
    (0.0, 0.0), (15, 0.05), (28, 0.3), (37, 0.9), (43, 1.5), (47.5, 2.2), (51.5, 3.0), (54.5, 4.0), (57.3, 5.5), (60, 7.6),
    (62.5, 10.2), (64.6, 13.5), (66.3, 17.0), (67.8, 21.4), (69.4, 27), (71.3, 34), (73.1, 41), (74.8, 47.9), (76.2, 52.6),
    (77.6, 59.5), (78.7, 66.5), (79.5, 73.5), (79.9, 80), (79.7, 87.4), (79.0, 92), (77.6, 96.7), (76.0, 100), (73.4, 103.7),
    (70.1, 106.5), (66, 108.5), (61.5, 109.6), (58.5, 109.8), (55.5, 109.4), (53.3, 108.5), (51.5, 107.2), (49.2, 103.7),
    (46.9, 99.1), (44.5, 95.3), (42.2, 92.8), (39.9, 90.9), (37.4, 90.15), (34, 90.0), (17, 90.0), (0, 90.0)]
STICK = (24.3, 35.5)
FACE = (49.4, 23.8)      # the four buttons' middle; each 9.5 out
FACE_OUT, FACE_D = 9.5, 9.0
DPAD = (-49.6, 24.1)
SMALL = (28.6, 12.6)     # View (left) and Menu (right)
HOME = (0.0, 24.0)       # the Steam button
LED = (0.0, 12.8)        # the status light
PAD = (30.6, 65.5)       # each trackpad's middle; 34.5 square, turned 8 degrees (its inner side lower)
PAD_SIDE, PAD_TURN = 34.5, 8.0
DOTS = (0.0, 66.2)       # the "..." button
# The tray the trackpads sit in: its upper edge, a ledge under the sticks, and its sides running
# down beside the grips.
LEDGE = [(-13.0, 40.5), (13.0, 40.5)]
TRAY = [(34.5, 40.6), (41.5, 41.4), (48.5, 43.3), (53.1, 46.7), (55.5, 51.4), (57.1, 59.5), (58.7, 71.2), (60.6, 85.1),
        (62.0, 96.7), (63.1, 109.4)]
# The back's buttons (two round ones on each grip) and the grips' touch strips, as (x, py).
BACK_BUTTONS = [((42.0, 61.0), 5.0), ((48.0, 83.0), 5.0)]


class Shell(pad_shell.Shell):
    """A chunky body: about 40 mm front to back at the top, the face flat down to the ledge under the
    sticks and the tray below it leaning back; the grips run back and down to 56 mm. The face's edge
    is rounded tighter than the back's (`front` and `back` have their own roundings)."""

    def __init__(self):
        super().__init__(OUTLINE)

    # (py, the face's z, the back's z): in the middle, and out on the grips (Valve's side view).
    MIDDLE = np.array([(0, 0.0, -37.5), (40, 0.0, -37.5), (44, -0.6, -37.5), (50, -2.0, -37.5), (60, -4.0, -37.5),
                       (70, -6.2, -37.5), (80, -8.6, -37.5), (90, -11.5, -37.5), (100, -14.0, -38.0), (112, -16.0, -38.0)])
    GRIP = np.array([(0, 0.0, -39.3), (40, 0.0, -40.5), (45, -0.6, -42.6), (55, -3.0, -47.0), (65, -5.5, -50.5),
                     (75, -8.5, -53.5), (85, -12.5, -55.6), (95, -19.5, -55.8), (105, -26.0, -54.0), (112, -30.0, -52.0)])

    @staticmethod
    def side(x):
        return smoothstep(32, 58, np.abs(np.asarray(x, dtype=float)))

    def _faces(self, x, py):
        py = np.asarray(py, dtype=float)
        w = self.side(x)
        f = (1 - w) * np.interp(py, self.MIDDLE[:, 0], self.MIDDLE[:, 1]) + w * np.interp(py, self.GRIP[:, 0], self.GRIP[:, 1])
        b = (1 - w) * np.interp(py, self.MIDDLE[:, 0], self.MIDDLE[:, 2]) + w * np.interp(py, self.GRIP[:, 0], self.GRIP[:, 2])
        dome = 0.0015 * np.maximum(np.abs(np.asarray(x, dtype=float)) - 30, 0) ** 2
        return f - dome, b - dome

    def thick(self, x, py):
        f, b = self._faces(x, py)
        return (f - b) / 2

    def mid(self, x, py):
        f, b = self._faces(x, py)
        return (f + b) / 2

    @staticmethod
    def r_front(py):
        return 6.0 + 3.0 * smoothstep(10, 40, py) + 7.0 * smoothstep(50, 95, py)

    @staticmethod
    def r_back(py):
        return 15.0 + 3.0 * smoothstep(20, 70, py)

    def round_r(self, py):
        return np.maximum(self.r_front(py), self.r_back(py))

    def _depth(self, x, py, d):
        x = np.asarray(x, dtype=float)
        py = np.asarray(py, dtype=float)
        if d is None:
            d = self.depth(np.stack([x.ravel(), py.ravel()], axis=1)).reshape(x.shape)
        return x, py, np.asarray(d, dtype=float)

    @staticmethod
    def _round(d, r):
        u = np.clip(d / r, 0, 1)
        return np.sqrt(np.clip(1 - (1 - u) ** 2, 0, 1))

    def front(self, x, py, d=None, r=None):
        x, py, d = self._depth(x, py, d)
        f, b = self._faces(x, py)
        rf = np.minimum(self.r_front(py), 0.96 * (f - b) / 2)
        return f - rf + rf * self._round(d, rf)

    # Behind the bumpers the top falls away to the back in a slope the triggers sit over: where it
    # starts (z), and how far down the back it ends.
    SLOPE_FROM, SLOPE_DOWN = -20.4, 11.0

    def back(self, x, py, d=None, r=None):
        x, py, d = self._depth(x, py, d)
        f, b = self._faces(x, py)
        rb = np.minimum(self.r_back(py), 0.96 * (f - b) / 2)
        round_ = b + rb - rb * self._round(d, rb)
        u = np.clip(d / self.SLOPE_DOWN, 0, 1)
        slope = self.SLOPE_FROM + (b - self.SLOPE_FROM) * u
        w = smoothstep(27, 34, np.abs(x)) * (1 - smoothstep(14, 24, py))
        return (1 - w) * round_ + w * np.maximum(slope, round_)


# The bumpers and triggers, as the pad's: on each top corner a bumper (a band over the top edge from
# a straight inner end round the corner) and behind it a trigger of the same width, its inner end on
# the same straight cut: seen from behind the two stack as one rounded shoulder. The trigger's finger
# face runs back over the body's rounded rear edge to a lip that hooks up past the back.
EDGE = pad_shell.Edge(Shell())
INNER, OUTER = 35.5, 9.0     # their inner end, across; their outer end, down the side


class Bumper(pad_shell.EdgePiece):
    rows = [(-5.6, 0.6, "surface"), (-6.6, 1.6, "surface"), (-9.6, 2.3, "surface"), (-14.0, 2.5, "surface"),
            (-18.2, 2.3, "surface"), (-20.2, 1.0, "surface")]
    cols = [0.0, 0.03, 0.09, 0.18, 0.3, 0.43, 0.56, 0.68, 0.79, 0.88, 0.95, 1.0]
    corner = 1.2
    core = (10.0, -12.0)

    def ends(self, r):
        return EDGE.at_x(INNER), EDGE.at_py(OUTER)

    def drop(self, c):
        # (The straight inner end crisp, its edge eased; the outer end rounded over the corner.)
        return min(1.0, 0.6 + 10.0 * c) * (1.0 - 0.5 * pad_shell.smoothstep(0.72, 1.0, c))


class Trigger(pad_shell.EdgePiece):
    rows = [(-20.7, -1.2, "outline"), (-24.0, -2.0, "outline"), (-28.0, -2.8, "outline"), (-32.0, -3.2, "outline"),
            (-35.5, -3.2, "outline"),                                                     # the finger's face, a shallow dish
            (-38.7, -2.6, "outline"), (-41.0, -2.4, "outline"), (-42.4, -4.0, "outline"),   # the lip, a little raised
            (-42.2, 3.0, "down"), (-41.4, 6.0, "down"), (-39.9, 9.0, "down")]               # its rear face
    face_rows = 8
    flare = 0.6
    cols = [0.0, 0.03, 0.09, 0.18, 0.3, 0.43, 0.56, 0.68, 0.79, 0.88, 0.95, 1.0]
    corner = 0.0
    core = (12.0, -26.0)

    def ends(self, r):
        return EDGE.at_x(INNER), EDGE.at_py(OUTER)

    def drop(self, c):
        return min(1.0, 0.65 + 10.0 * c) * (1.0 - 0.55 * pad_shell.smoothstep(0.65, 1.0, c))

    def reach(self, c):
        # (Its lip's outer corner rounded in plan.)
        t = max(0.0, (c - 0.6) / 0.4)
        return 0.7 + 0.3 * math.sqrt(1.0 - t * t)

    def foot(self, c):
        # (Seen from behind its rear face hangs lowest a little out from the middle, shorter at the
        # straight inner end.)
        return (0.75 + 0.25 * math.sin(math.pi * min(1.0, c / 0.8))) * (1.0 - 0.35 * pad_shell.smoothstep(0.8, 1.0, c))


def trackpad(m, sh, side):
    """A square trackpad lying on the tray, a little proud of it, turned so its inner side is lower."""
    cx, cy = side * PAD[0], PAD[1]
    t = math.radians(PAD_TURN) * side
    half, r = PAD_SIDE / 2, 4.5
    # Its outline: a rounded square (photo coordinates, py down).
    loop = []
    k = half - r
    for qx, qy, a0 in ((k, k, 0), (-k, k, 90), (-k, -k, 180), (k, -k, 270)):
        for k in range(4):
            a = math.radians(a0 + 90 * k / 3)
            loop.append((qx + r * math.cos(a), qy + r * math.sin(a)))
    turn = lambda a, b: (cx + a * math.cos(t) - b * math.sin(t), cy + a * math.sin(t) + b * math.cos(t))
    # Its top: a grid on the tray's surface.
    n = 4
    grid = []
    for i in range(n + 1):
        row = []
        for j in range(n + 1):
            a, b = -half + PAD_SIDE * j / n, -half + PAD_SIDE * i / n
            x, py = turn(a, b)
            row.append(m.v(sh.to_model(x, py, float(sh.front(x, py)) + 0.7)))
        grid.append(row)
    for i in range(n):
        for j in range(n):
            m.face([grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]], "touchpad", "touchpad.top")
    draped(m, sh, [turn(a, b) for a, b in loop], "touchpad", "crease", lift=0.75, closed=True)
    draped(m, sh, [turn(a * 1.08 + 0.0, b * 1.08) for a, b in loop], "body", "seam", lift=0.2, closed=True)


def build_parts(m, sh):
    # The sticks, the face buttons with their letters, the directional buttons: a cross.
    for side, name in ((-1, "lstick"), (1, "rstick")):
        pad_shell.stick(m, sh, name, side * STICK[0], STICK[1], well=[(11.2, -0.6), (10.4, 1.0), (9.4, 1.2)],
                        stalk=[(4.6, 1.1), (4.3, 5.2)], cap=[(6.2, 4.8), (8.8, 5.6), (8.9, 8.2), (8.3, 9.1), (6.8, 8.5)],
                        rim=(8.3, 9.1))
    letters = pad_shell.LETTERS
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, {"triangle": letters["Y"], "circle": letters["B"], "cross": letters["A"],
                                                          "square": letters["X"]})
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.3, 12.0), (4.3, 12.0), (4.3, 4.3), (0.0, 0.3), (-4.3, 4.3)],
                   arrow=((-1.4, 8.4), (0, 9.9), (1.4, 8.4), (-1.4, 8.4)), rise=(1.5, 2.1), sign_up=2.2)
    # View and Menu, the Steam button (a plain round button of ours where the real one has Valve's
    # mark) and the "..." button between the trackpads.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(pill(9.4, 4.0), -0.2), (pill(9.4, 4.0), 0.6), (scaled(pill(9.4, 4.0), 0.86), 0.9)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, HOME[0], HOME[1])
    m.prism(fr, [(circle(5.4, 16), -0.2), (circle(5.4, 16), 0.8), (circle(4.6, 16), 1.2)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=1.3)
    fr = frame_at(sh, DOTS[0], DOTS[1])
    m.prism(fr, [(pill(12.4, 4.8), -0.2), (pill(12.4, 4.8), 0.5), (scaled(pill(12.4, 4.8), 0.9), 0.8)], "mute")
    o, u, v, n = fr
    for k in (-1, 0, 1):
        m.line([o + (k * 2.6 + a) * u + b * v + 0.85 * n for a, b in circle(0.5, 6) + [circle(0.5, 6)[0]]], "mute", "sign", n)
    m.parts["mute"] = part_of(fr, "button", anchor_up=1.0)
    # The status light over the Steam button.
    fr = frame_at(sh, LED[0], LED[1])
    o, u, v, n = fr
    m.line([o + a * u + b * v + 0.2 * n for a, b in circle(0.8, 8)], "light", "light", n, closed=True)
    m.parts["light"] = part_of(fr, "none")
    # The trackpads (both the one touchpad control), the tray's edges.
    for side in (-1, 1):
        trackpad(m, sh, side)
    m.parts["touchpad"] = part_of(frame_at(sh, PAD[0], PAD[1]), "button", anchor_up=1.0)
    tray = catmull(TRAY, per=3)
    for side in (-1, 1):
        draped(m, sh, [(side * x, y) for x, y in tray], "body", "seam", lift=0.2)
    draped(m, sh, LEDGE, "body", "seam", lift=0.2)
    # The back's buttons: lines on the back, seen from behind.
    for side in (-1, 1):
        for (x, py), r in BACK_BUTTONS:
            ring = [(side * x + r * math.cos(a), py + r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 15)[:-1]]
            back_line(m, sh, ring, closed=True)


def back_line(m, sh, pts2d, closed=False, lift=0.3):
    """A line lying on the back (seen from behind)."""
    p = [sh.to_model(x, py, float(sh.back(x, py)) - lift) for x, py in pts2d]
    x, py = np.mean(np.array(pts2d), axis=0)
    e = 0.6
    zx = float(sh.back(x + e, py) - sh.back(x - e, py)) / (2 * e)
    zy = float(sh.back(x, py - e) - sh.back(x, py + e)) / (2 * e)  # (model y is up)
    n = np.array([zx, zy, -1.0])
    m.line(p, "body", "detail", n / np.linalg.norm(n), closed=closed)


def build():
    sh = Shell()
    m = Model("steamcontroller")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    pad_shell.edge_shoulders(m, sh, Bumper(), Trigger(), hinge=(6.0, -22.0), trigger_axis=(0.0, 0.8, -0.6))
    return pad_shell.finish(m, sh, None)
