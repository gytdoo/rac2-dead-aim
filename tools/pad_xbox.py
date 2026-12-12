#!/usr/bin/env python3
"""An Xbox-style controller (the kind with offset sticks and lettered buttons) as a model of our own
for the menu, built from measurements (millimeters) read off reference photos of the real
controller. (tools/pad_shell.py has the coordinates and what the models share.)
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
    (0.0, 1.5), (14, 1.5), (27, 1.6), (36, 2.3), (43, 4.2), (48.5, 7.0), (53.5, 11.0), (58, 16.5), (62, 23), (66, 32),
    (69.5, 42), (72.5, 53), (74.8, 64), (76.2, 75), (76.5, 85), (75.6, 94), (73.3, 101.5), (69.5, 107), (65, 110.2),
    (61, 111), (57.5, 109.2), (54.5, 105), (50, 99), (45, 93.2), (40.5, 88), (36, 84.5), (30, 82.6), (20, 82), (10, 82),
    (0, 82)]
# Where the face plate ends over the lower edge, between the grips.
PLATE = [(0, 77.5), (24, 77.6), (31, 78.6), (36.5, 81.5)]
LSTICK = (-46.0, 32.0)
RSTICK = (24.0, 59.5)
FACE = (45.5, 30.5)      # the four buttons' middle; each 11 out
FACE_OUT, FACE_D = 11.0, 10.6
DPAD = (-23.5, 60.5)
DPAD_R = 13.7            # its dish
SMALL = (13.1, 30.0)     # View (left) and Menu (right)
HOME = (0.0, 13.0)
SHARE = (0.0, 39.7)


class Shell(pad_shell.Shell):
    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(50, 111, py)

    def thick(self, x, py):
        return 14.5 + 2.0 * self.grip(py)

    def round_r(self, py):
        """The top edge is boxier, the grips fully round."""
        t = 14.5 + 2.0 * self.grip(py)
        return 9.0 + (t - 9.0) * smoothstep(24, 70, py)

    def mid(self, x, py):
        # (The face is a dome: lower toward its sides; the grips run back.)
        x = np.asarray(x, dtype=float)
        return -14.5 - 0.0030 * np.maximum(np.abs(x) - 22, 0) ** 2 - 24.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 4.0 * prof * (1 - self.grip(py)) * smoothstep(55, 18, np.abs(x))


# The bumpers and triggers, as the pad's: each bumper a band from beside the top's middle panel round
# the top corner and on down the side a way; the trigger behind it from a straight inner side out to
# the same corner, its top rolling over into the body's side there, so the two read as one shoulder.
EDGE = pad_shell.Edge(Shell())


class Bumper(pad_shell.EdgePiece):
    rows = [(-3.4, 0.5, "surface"), (-4.3, 1.2, "surface"), (-6.4, 1.5, "surface"), (-9.0, 1.45, "surface"),
            (-11.6, 1.3, "surface")]
    cols = [0.0, 0.03, 0.09, 0.18, 0.3, 0.42, 0.54, 0.65, 0.75, 0.84, 0.91, 0.96, 1.0]
    corner = 1.2
    core = (10.0, -9.0)

    def ends(self, r):
        return EDGE.at_x(26.0), EDGE.at_py(14.0)

    def drop(self, c):
        # (A square inner end, slightly rounded; the outer end rounded over at the corner.)
        return min(1.0, 0.55 + 9.0 * c) * (1.0 - 0.55 * pad_shell.smoothstep(0.7, 1.0, c))


class Trigger(pad_shell.EdgePiece):
    rows = [(-12.0, 1.25, "outline"), (-16.0, 1.3, "outline"), (-20.5, 1.6, "outline"), (-25.0, 2.1, "outline"),
            (-29.0, 2.7, "outline"), (-32.4, 3.3, "outline"),                       # the finger's face
            (-34.4, 3.1, "outline"), (-35.0, 2.0, "outline"),                       # round the lip
            (-34.6, 4.0, "down"), (-33.4, 8.5, "down"), (-31.8, 13.0, "down"), (-30.2, 16.5, "down")]  # its rear face
    face_rows = 7
    cols = [0.0, 0.015, 0.04, 0.08, 0.14, 0.22, 0.32, 0.45, 0.58, 0.7, 0.8, 0.88, 0.94, 0.98, 1.0]
    corner = 0.0
    core = (13.0, -23.0)

    def reach(self, c):
        # (In plan a rounded tongue, narrower at its tip than where it leaves the bumper: a wide curve at
        # the outer side, flowing on from the body's corner, and the inner side curving in to the tip.)
        t = max(0.0, (c - 0.4) / 0.6)
        return (0.3 + 0.7 * math.sqrt(1.0 - t * t)) * self.inner(c)

    @staticmethod
    def inner(c):
        return 0.62 + 0.38 * math.sin(0.5 * math.pi * min(1.0, c / 0.32))

    def core_z(self, c):
        z_first = self.rows[0][0]
        return z_first + (self.core[1] - z_first) * self.inner(c)

    def foot(self, c):
        # (Its rear face kept nearly full height at the inner side, though the tip draws in there: the
        # inner edge stands up straight as on the pad, the top rounding over to the outer side.)
        k = self.inner(c)
        return super().foot(c) * (0.85 + 0.15 * k) / k

    def ends(self, r):
        return EDGE.at_x(28.0), EDGE.at_py(14.0)

    def drop(self, c):
        # (A straight inner side; the top rolled over into the body's side at the outer end.)
        return 1.0 - 0.55 * pad_shell.smoothstep(0.6, 1.0, c)


def build_parts(m, sh):
    # The sticks (the left one up by the shoulder, the right one low), the face buttons with their
    # letters, the directional buttons: a cross in a dish.
    for name, at in (("lstick", LSTICK), ("rstick", RSTICK)):
        pad_shell.stick(m, sh, name, at[0], at[1], well=[(12.8, -0.6), (11.9, 1.2), (10.2, 1.4)], stalk=[(4.9, 1.3), (4.5, 10.8)],
                        cap=[(5.8, 10.4), (8.9, 12.5), (8.9, 14.6), (8.3, 16.2), (5.8, 15.3)], rim=(8.3, 16.2))
    letters = pad_shell.LETTERS
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, {"triangle": letters["Y"], "circle": letters["B"], "cross": letters["A"],
                                                          "square": letters["X"]})
    fr = frame_at(sh, DPAD[0], DPAD[1])
    m.prism(fr, [(circle(DPAD_R + 0.5, 20), -0.5), (circle(DPAD_R, 20), 0.45), (circle(DPAD_R - 1.1, 20), 0.15)], "dup", top_line=True,
            bottom_line=True, group="dpad.dish", fixed=True)
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.3, 12.2), (4.3, 12.2), (4.3, 4.3), (0.0, 0.3), (-4.3, 4.3)],
                   arrow=((-1.4, 8.6), (0, 10.1), (1.4, 8.6), (-1.4, 8.6)), rise=(1.3, 1.8), sign_up=1.9)
    # View and Menu, the middle button (a plain shape of ours where the real pad has its maker's
    # mark) and Share under them.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(circle(3.6, 12), -0.2), (circle(3.6, 12), 0.5), (circle(3.0, 12), 0.8)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, HOME[0], HOME[1])
    m.prism(fr, [(circle(6.9, 16), -0.2), (circle(6.9, 16), 0.6), (circle(6.0, 16), 1.0)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=1.0)
    fr = frame_at(sh, SHARE[0], SHARE[1])
    m.prism(fr, [(pill(9.6, 5.2), -0.2), (pill(9.6, 5.2), 0.4), (scaled(pill(9.6, 5.2), 0.88), 0.6)], "mute")
    m.parts["mute"] = part_of(fr, "button", anchor_up=1.0)
    # The face plate's lower edge.
    plate = [(-x, y) for x, y in reversed(PLATE[1:])] + PLATE
    draped(m, sh, plate, "body", "seam", lift=0.2)


def build():
    sh = Shell()
    m = Model("xbox")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    pad_shell.edge_shoulders(m, sh, Bumper(), Trigger(), hinge=(3.5, -15.0), trigger_axis=(0.0, 0.94, -0.34))
    return pad_shell.finish(m, sh, None)
