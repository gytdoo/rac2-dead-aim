#!/usr/bin/env python3
"""A Switch Pro-style controller (offset sticks, a plus-shaped directional pad, Nintendo's letters) as
a model of our own for the menu, built from measurements (millimeters) read off reference photos of
the real controller. (tools/pad_shell.py has the coordinates and what the models share.)
"""
import math

import numpy as np

import pad_shell
from pad_model import Model, circle, pill, scaled, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle.
OUTLINE = [
    (0.0, 1.6), (20, 1.6), (35, 1.4), (45, 1.6), (51, 2.4), (57.5, 5.0), (62.3, 9.0), (66.2, 14.0), (69.0, 20.6), (71.4, 28.3),
    (72.9, 36), (74.3, 43), (75.7, 53.2), (76.4, 66.6), (76.4, 81), (75.7, 90.6), (73.8, 99.2), (70, 105), (65.2, 108.3),
    (60.4, 108.8), (55.6, 106.9), (51.8, 102.1), (48.9, 95.4), (46.5, 87.7), (43.6, 81), (40.7, 77.7), (36.4, 76.2),
    (19, 75.9), (0, 75.9)]
# Where a grip meets the body, on the face.
GRIP = [(74.0, 36.5), (66, 46.5), (57, 58), (48, 69.5), (41.2, 78)]
LSTICK = (-45.4, 28.4)
RSTICK = (24.3, 52.7)
FACE = (45.4, 29.6)      # the four buttons' middle; each 12.2 out
FACE_OUT, FACE_D = 12.2, 12.0
DPAD = (-24.3, 52.6)
SMALL = (20.0, 17.7)     # Minus (left) and Plus (right)
CAPTURE = (-11.8, 30.2)
HOME = (11.8, 29.8)


class Shell(pad_shell.Shell):
    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(48, 109, py)

    def thick(self, x, py):
        return 13.5 + 2.2 * self.grip(py)

    def round_r(self, py):
        """The top edge is boxier, the grips fully round."""
        t = 13.5 + 2.2 * self.grip(py)
        return 9.0 + (t - 9.0) * smoothstep(24, 68, py)

    def mid(self, x, py):
        x = np.asarray(x, dtype=float)
        return -13.5 - 0.0016 * np.maximum(np.abs(x) - 30, 0) ** 2 - 24.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 2.5 * prof * (1 - self.grip(py)) * smoothstep(55, 18, np.abs(x))


# The bumpers and triggers, as the pad's: L a band along the top from over the stick round the top
# corner, ZL behind it, and one diagonal cut across the inner ends of both: from L's front (21 out
# from the middle) back and outward over ZL to its lip (44 out), the two ends one line as seen from
# above. Each outer end rounded over the corner, ZL's top rising to a hump at its rear.
EDGE = pad_shell.Edge(Shell())


def cut_x(z):
    """The diagonal's place across at depth z (L's part, then ZL's)."""
    if z > -11.6:
        return 23.5 + (min(z, -3.4) - -3.4) / (-11.0 - -3.4) * (30.0 - 23.5)
    return 32.0 + (max(z, -33.4) - -12.2) / (-33.4 - -12.2) * (44.0 - 32.0)


class Bumper(pad_shell.EdgePiece):
    rows = [(-3.4, 0.5, "surface"), (-4.4, 1.15, "surface"), (-6.5, 1.4, "surface"), (-9.0, 1.35, "surface"),
            (-11.0, 1.2, "surface")]
    cols = [0.0, 0.03, 0.09, 0.18, 0.3, 0.42, 0.54, 0.65, 0.75, 0.84, 0.91, 0.96, 1.0]
    corner = 1.0
    core = (10.0, -9.0)

    def ends(self, r):
        return EDGE.at_x(cut_x(self.rows[r][0])), EDGE.at_py(9.0)

    def drop(self, c):
        # (The cut end crisp, only its edge eased; the outer end rounded over down the side.)
        return min(1.0, 0.6 + 10.0 * c) * (1.0 - 0.6 * pad_shell.smoothstep(0.7, 1.0, c))


class Trigger(pad_shell.EdgePiece):
    rows = [(-12.2, 0.9, "outline"), (-15.5, 1.0, "outline"), (-19.5, 1.1, "outline"), (-23.5, 1.2, "outline"),
            (-27.5, 1.4, "outline"), (-30.8, 1.5, "outline"),                       # its top, a low hump just under the bumper's
            (-32.6, 1.3, "outline"), (-33.4, 0.6, "outline"),                       # round the lip
            (-33.2, 3.0, "down"), (-32.4, 7.0, "down"), (-31.0, 11.0, "down"), (-29.6, 14.0, "down")]  # its rear face
    face_rows = 7
    cols = [0.0, 0.03, 0.1, 0.2, 0.32, 0.45, 0.58, 0.7, 0.8, 0.88, 0.94, 0.98, 1.0]
    corner = 0.0
    core = (13.0, -21.0)

    def ends(self, r):
        return EDGE.at_x(cut_x(self.rows[r][0])), EDGE.at_py(9.0)

    def drop(self, c):
        return min(1.0, 0.65 + 10.0 * c) * (1.0 - 0.6 * pad_shell.smoothstep(0.6, 1.0, c))

    def reach(self, c):
        # (Its rear corner at the outer end rounded in plan.)
        t = max(0.0, (c - 0.55) / 0.45)
        return 0.45 + 0.55 * math.sqrt(1.0 - t * t)


def build_parts(m, sh):
    # The sticks (the left one up by the shoulder, the right one low), the face buttons with their
    # letters, the directional buttons: a plus.
    for name, at in (("lstick", LSTICK), ("rstick", RSTICK)):
        pad_shell.stick(m, sh, name, at[0], at[1], well=[(12.0, -0.6), (11.1, 1.2), (9.6, 1.4)], stalk=[(4.8, 1.3), (4.4, 10.0)],
                        cap=[(5.6, 9.6), (8.5, 11.6), (8.5, 13.6), (7.9, 15.2), (5.6, 14.6)], rim=(7.9, 15.2))
    letters = pad_shell.LETTERS
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, {"triangle": letters["X"], "circle": letters["A"], "cross": letters["B"],
                                                          "square": letters["Y"]}, sides=16)
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.45, 12.85), (4.45, 12.85), (4.45, 4.45), (0.0, 0.3), (-4.45, 4.45)],
                   arrow=((-1.3, 9.2), (0, 10.6), (1.3, 9.2), (-1.3, 9.2)), rise=(1.6, 2.2), sign_up=2.3)
    # Minus and Plus, Capture (a square) and Home.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(circle(3.2, 12), -0.2), (circle(3.2, 12), 0.6), (circle(2.7, 12), 0.9)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, CAPTURE[0], CAPTURE[1])
    square = [(-3.1, -3.1), (3.1, -3.1), (3.1, 3.1), (-3.1, 3.1)]
    m.prism(fr, [(square, -0.2), (square, 0.5), (scaled(square, 0.86), 0.8)], "mute")
    m.parts["mute"] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, HOME[0], HOME[1])
    m.prism(fr, [(circle(3.8, 14), -0.2), (circle(3.8, 14), 0.5), (circle(3.2, 14), 0.8)], "home")
    o, u, v, n = fr
    m.line([o + a * u + b * v + 0.1 * n for a, b in circle(5.0, 16)], "home", "foot", n, closed=True)
    m.parts["home"] = part_of(fr, "button", anchor_up=1.0)
    # Where each grip meets the body.
    for side in (-1, 1):
        draped(m, sh, [(side * x, y) for x, y in GRIP], "body", "seam", lift=0.2)


def build():
    sh = Shell()
    m = Model("switchpro")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    pad_shell.edge_shoulders(m, sh, Bumper(), Trigger(), hinge=(3.5, -14.5), trigger_axis=(0.0, 0.94, -0.34))
    return pad_shell.finish(m, sh, None)
