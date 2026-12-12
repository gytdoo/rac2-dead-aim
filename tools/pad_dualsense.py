#!/usr/bin/env python3
"""A DualSense as a model of our own for the menu, built from measurements (millimeters) read off
reference photos of the real controller: its outline, where each control sits, how deep it is.
(tools/pad_shell.py has the coordinates and what the models share.)
"""
import math

import numpy as np

import pad_shell
from pad_model import Model, catmull, pill, scaled, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle.
OUTLINE = [
    (0.0, 0.3), (12, 0.25), (24, 0.3), (34, 0.5), (44, 0.9), (51, 1.7), (57, 3.3), (62.5, 6.4), (67.3, 11.8),
    (71.4, 20.3), (75.4, 31.5), (78.5, 44), (80.0, 56), (80.3, 68), (79.9, 82), (78.4, 96.5), (75.2, 104.3),
    (70.2, 109.0), (65.0, 111.2), (61.0, 112.4), (58.6, 111.6), (57.2, 108.6), (54.6, 98.5), (50.4, 87.3),
    (46.6, 78.7), (43.3, 72.8), (40.0, 69.9), (35.2, 68.7), (25, 68.3), (12, 68.2), (0, 68.2)]
# Where the outer shell meets the middle piece, on the face (the two-tone line).
SEAM = [(29.9, 21.5), (30.5, 27), (33, 31.5), (36.5, 35.5), (40.5, 40.5), (45, 47.5), (50, 58), (55.5, 70),
        (59.8, 81.7), (63.2, 95), (64.0, 104), (61.5, 110.5)]
TOUCHPAD = [(0, 0.9), (31.6, 1.0), (31.0, 8), (30.3, 16), (29.5, 21), (28.4, 24.6), (26.0, 27.3), (22.4, 28.9), (18, 29.4),
            (0, 29.4)]
STICK = (26.8, 43.5)
FACE = (51.0, 24.6)      # the four buttons' middle; each 11.8 out
FACE_OUT, FACE_D = 11.8, 10.8
DPAD = (-51.0, 24.4)
SMALL = (37.8, 8.4)      # Create (left) and Options (right)
HOME = (0.0, 46.6)
MUTE = (0.0, 55.9)


class Shell(pad_shell.Shell):
    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(52, 112, py)

    def thick(self, x, py):
        return 13.5 + 0.8 * self.grip(py)

    def round_r(self, py):
        """The top edge is boxier, the grips fully round."""
        t = 13.5 + 0.8 * self.grip(py)
        return 9.5 + (t - 9.5) * smoothstep(26, 72, py)

    def mid(self, x, py):
        x = np.asarray(x, dtype=float)
        return -13.5 - 0.0022 * np.maximum(np.abs(x) - 28, 0) ** 2 - 21.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 3.0 * prof * (1 - self.grip(py)) * smoothstep(60, 20, np.abs(x))


def build_parts(m, sh):
    to_model = sh.to_model
    # The sticks, the face buttons with their signs, the directional buttons: four houses pointing in.
    for side, name in ((-1, "lstick"), (1, "rstick")):
        pad_shell.stick(m, sh, name, side * STICK[0], STICK[1], well=[(13.3, -0.6), (12.3, 1.3), (10.5, 1.5)], stalk=[(5.6, 1.4), (5.2, 9.6)],
                        cap=[(6.4, 9.2), (10.1, 11.4), (10.1, 13.4), (9.5, 15.0), (6.9, 14.2)], rim=(9.5, 15.0))
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, pad_shell.SHAPES)
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.9, 13.6), (4.9, 13.6), (4.9, 6.4), (0.0, 2.3), (-4.9, 6.4)])
    # The touch pad: a plate over the top edge, following the face.
    tp = [tuple(q) for q in catmull(TOUCHPAD[1:-1], per=3)]
    rows = [0.9, 3.2, 7.0, 13.0, 20.0, 25.0, 29.4]

    def half_width(py):
        xs = [q[0] for q in tp]
        ys = [q[1] for q in tp]
        if py <= ys[0]:
            return xs[0]
        for k in range(len(tp) - 1):
            if ys[k] <= py <= ys[k + 1] and ys[k + 1] > ys[k]:
                return xs[k] + (xs[k + 1] - xs[k]) * (py - ys[k]) / (ys[k + 1] - ys[k])
        return xs[-1]
    cols = [-1.0, -0.6, -0.2, 0.2, 0.6, 1.0]
    grid = []
    for py in rows:
        w = half_width(py)
        grid.append([m.v(to_model(c * w, py, float(sh.front(c * w, py)) + 0.8)) for c in cols])
    for r in range(len(rows) - 1):
        for c in range(len(cols) - 1):
            m.face([grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]], "touchpad", "touchpad.top")
    loop = [(0.0, 0.9)] + tp + [(0.0, 29.4)]
    whole = loop + [(-x, y) for x, y in reversed(loop[1:-1])]
    draped(m, sh, whole, "touchpad", "crease", lift=0.9, closed=True)
    m.parts["touchpad"] = part_of(frame_at(sh, 0, 15), "button", anchor_up=1.0)
    # Its light bars: along each side and round the lower corners.
    for side in (-1, 1):
        draped(m, sh, [(side * (x + 1.5), y) for x, y in tp if 2.5 <= y <= 29.0], "light", "light", lift=0.3)
    m.parts["light"] = part_of(frame_at(sh, 0, 15), "none")
    # Create and Options.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1], spin=math.radians(-11 * side))
        m.prism(fr, [(pill(4.2, 6.4), -0.2), (pill(4.2, 6.4), 0.5), (scaled(pill(4.2, 6.4), 0.85), 0.8)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    # The middle button (a plain shape of ours where the real pad has its maker's mark) and Mute.
    fr = frame_at(sh, HOME[0], HOME[1])
    home = [(5.2 * math.cos(2 * math.pi * k / 14), 4.2 * math.sin(2 * math.pi * k / 14)) for k in range(14)]
    m.prism(fr, [(home, -0.2), (home, 0.6), (scaled(home, 0.88), 0.9)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, MUTE[0], MUTE[1])
    m.prism(fr, [(pill(8.7, 2.6), -0.2), (pill(8.7, 2.6), 0.4), (scaled(pill(8.7, 2.6), 0.9), 0.6)], "mute")
    m.parts["mute"] = part_of(fr, "button", anchor_up=1.0)
    # The speaker's holes.
    for py, xs in ((34.8, (-6.6, -3.3, 0, 3.3, 6.6)), (37.4, (-4.95, -1.65, 1.65, 4.95))):
        for x in xs:
            draped(m, sh, [(x + 0.7 * math.cos(a), py + 0.7 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 7)], "body", "detail")
    # The two-tone line, each side.
    seam = catmull(SEAM, per=3)
    for side in (-1, 1):
        draped(m, sh, [(side * x, y) for x, y in seam], "body", "seam", lift=0.2)


# The bumpers and triggers, as the pad's: L1 a rounded bar over the top corner; L2 behind it a tall
# paddle set into the corner, its inner side straight, its outer side and its foot round, as seen
# from behind.
EDGE = pad_shell.Edge(Shell())


class Bumper(pad_shell.EdgePiece):
    rows = [(-6.0, 0.55, "surface"), (-6.9, 1.2, "surface"), (-8.8, 1.5, "surface"), (-11.4, 1.45, "surface"),
            (-13.8, 1.3, "surface")]
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.89, 0.96, 1.0]
    corner = 2.2
    core = (10.0, -10.0)

    def ends(self, r):
        return EDGE.at_x(42.0), EDGE.at_x(62.0)

    def drop(self, c):
        # (Both ends rounded over: a bar.)
        return 1.0 - 0.55 * abs(2.0 * c - 1.0) ** 3


class Trigger(pad_shell.EdgePiece):
    rows = [(-14.4, 0.5, "outline"), (-18.5, 0.7, "outline"), (-22.5, 0.9, "outline"), (-26.5, 1.0, "outline"),
            (-30.0, 1.0, "outline"), (-32.6, 0.8, "outline"),                       # its top, a little under the bumper's
            (-33.9, 0.3, "outline"), (-34.3, -0.6, "outline"),                      # round the lip
            (-34.0, 4.5, "down"), (-33.0, 9.5, "down"), (-31.6, 14.5, "down"), (-30.0, 18.0, "down")]  # its rear face
    face_rows = 7
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.89, 0.96, 1.0]
    corner = 0.0
    core = (12.0, -22.0)

    def ends(self, r):
        return EDGE.at_x(42.0), EDGE.at_x(62.0)

    def drop(self, c):
        return min(1.0, 0.75 + 8.0 * c) * (1.0 - 0.45 * pad_shell.smoothstep(0.6, 1.0, c))

    def reach(self, c):
        # (Its rear corners just eased in plan: seen from behind its sides are straight.)
        t = min(1.0, max(0.0, (c - 0.7) / 0.3))
        u = min(1.0, max(0.0, (0.12 - c) / 0.12))
        return (0.82 + 0.18 * math.sqrt(1.0 - t * t)) * (0.9 + 0.1 * math.sqrt(1.0 - u * u))

    def foot(self, c):
        # (Its foot evenly round.)
        return 1.0 - 0.45 * abs(2.0 * c - 1.0) ** 2


def build():
    sh = Shell()
    m = Model("dualsense")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    pad_shell.edge_shoulders(m, sh, Bumper(), Trigger(), hinge=(3.5, -15.5), trigger_axis=(0.0, 0.94, -0.34), domed=False)
    return pad_shell.finish(m, sh, None)
