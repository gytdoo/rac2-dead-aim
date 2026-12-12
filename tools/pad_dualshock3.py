#!/usr/bin/env python3
"""A DualShock 3 as a model of our own for the menu (it stands in for the DualShock 2 as well: the
same shape), built from measurements (millimeters) read off reference photos of the real controller:
its outline, where each control sits, how deep it is. (tools/pad_shell.py has the coordinates and
what the models share; the rounding read across the face, the sticks and the bumpers and triggers
are made as pad_dualshock4.py makes them.)
"""
import math

import numpy as np

import pad_dualshock4 as ds4
import pad_shell
from pad_model import Model, circle, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle: the
# middle's straight top edge, each wing rising well above it, the round grip, its
# inner side up to the stick's round boss, which stands below the middle's lower edge.
OUTLINE = [
    (0.0, 0.0), (14, 0.0), (22, 0.0), (25.5, -0.4), (28.5, -2.2), (32, -4.4), (36.5, -6.0), (42, -6.8), (48, -7.0),
    (53.5, -6.6), (58.5, -5.4), (62.5, -3.4), (65.8, -0.8), (68.6, 2.4), (71.0, 6.4), (72.9, 11.0), (74.2, 16.0),
    (75.0, 22.5), (75.5, 29.8), (76.1, 39.4), (77.1, 49.6), (78.0, 58.5), (78.3, 64.5), (77.8, 69.5), (76.5, 74.0),
    (74.2, 77.8), (71.2, 80.6), (67.0, 83.0), (62.0, 84.3), (57.4, 83.0), (52.2, 80.0), (49.2, 77.0), (47.0, 74.0),
    (44.4, 68.6), (41.3, 62.6), (39.4, 59.3), (37.8, 57.6), (34.0, 61.1), (28.8, 63.5), (24.6, 64.1), (20.4, 63.5),
    (15.2, 61.1), (11.2, 57.1), (8.9, 52.6), (5.0, 52.5), (0.0, 52.5)]
STICK = (24.6, 47.7)     # each stick, in the middle of its round boss (16.4 across to the outline)
FACE = (48.6, 24.0)      # the four buttons' middle; each 12.6 out
FACE_OUT, FACE_D = 12.6, 10.6
DPAD = (-48.4, 23.6)
WING_R = 24.0            # the round wing each set of four sits on
ARM = 5.4                # the cross the directional buttons sit in: half its arms' width
SELECT = (-13.6, 23.8)
START = (15.2, 23.6)
HOME = (0.0, 32.8)
LEDS = (-13.0, -17.6, -22.2, -26.8)   # the four player lights along the top edge (on the pad's left)
LED_Z = -15.0


class Shell(ds4.Shell):
    box = (81.0, -9.0, 113.0)   # (the wings rise above the middle's top edge: py from -7)

    def __init__(self):
        pad_shell.Shell.__init__(self, OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(40, 84, py)

    def thick(self, x, py):
        return 11.8 + 2.4 * self.grip(py)

    def round_r(self, py):
        t = 11.8 + 2.4 * self.grip(py)
        return 7.5 + (t - 7.5) * smoothstep(20, 66, py)

    def round_xy(self, x, py):
        """The rounding at each place: the middle boxy (its top and lower edges square), the sticks'
        bosses squarer, the wings and grips round. (The boss's squarer rounding fades out round its
        outer side, well before the crotch where it meets the grip: changing there, in the few
        millimeters where the rim's ribs fan out round the corner, it twisted the rim's faces into a
        crease.)"""
        x = np.abs(np.asarray(x, dtype=float))
        middle = smoothstep(30, 22, x) * (1 - smoothstep(54, 60, py))
        dx, dy = x - STICK[0], py - STICK[1]
        below = np.degrees(np.arctan2(dy, dx))   # (how far round below level from the outer side)
        boss = smoothstep(20.0, 15.0, np.hypot(dx, dy)) * smoothstep(44, 50, py) * smoothstep(40, 75, below)
        base = self.round_r(py)
        return base - (base - 4.0) * np.maximum(middle, 0) - (base - 5.5) * boss * (1 - middle)

    def mid(self, x, py):
        x = np.asarray(x, dtype=float)
        return -11.8 - 0.002 * np.maximum(np.abs(x) - 28, 0) ** 2 - 14.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 1.5 * prof * (1 - self.grip(py)) * smoothstep(58, 20, np.abs(x))


def rounded_rect(w, h, r, k=2):
    """A rectangle w across and h tall, its corners rounded by r (k steps each)."""
    out = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for j in range(k + 1):
            a = math.radians(a0 + 90 * j / k)
            out.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return out


def build_parts(m, sh):
    to_model = sh.to_model
    # The sticks (domed caps) in their raised rings, the face buttons with their signs, the
    # directional buttons: four arrows pointing in, apart, in a cross sunk in the wing.
    for side, name in ((-1, "lstick"), (1, "rstick")):
        ds4.stick(m, sh, name, side * STICK[0], STICK[1], well=[(15.4, -0.6), (14.6, 2.0), (12.4, 2.4), (11.0, 1.2)],
                  stalk=[(5.2, 1.3), (4.8, 8.4)],
                  cap=[(6.0, 8.0), (9.6, 9.4), (9.6, 11.0), (8.7, 12.5), (6.4, 13.5), (3.2, 13.9)], rim=(9.6, 11.0))
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, pad_shell.SHAPES)
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.2, 13.6), (4.2, 13.6), (4.2, 7.2), (0.0, 3.4), (-4.2, 7.2)], rise=(1.8, 2.5), sign_up=2.6)
    reach = 14.8
    cross = [(ARM, reach), (ARM, ARM), (reach, ARM), (reach, -ARM), (ARM, -ARM), (ARM, -reach), (-ARM, -reach), (-ARM, -ARM),
             (-reach, -ARM), (-reach, ARM), (-ARM, ARM), (-ARM, reach)]
    draped(m, sh, [(DPAD[0] + a, DPAD[1] - b) for a, b in cross], "body", "seam", lift=0.2, closed=True)
    for cx, cy in (FACE, DPAD):
        draped(m, sh, [(cx + WING_R * math.cos(a), cy + WING_R * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 33)[:-1]],
               "body", "seam", lift=0.2, closed=True)
    # Select (a bar), Start (a wedge pointing right) and the middle button (a plain round of ours
    # where the real pad has its maker's mark).
    sel = rounded_rect(7.0, 3.8, 0.8)
    start = [(-3.2, 2.5), (-3.2, -2.5), (3.9, -0.5), (3.9, 0.5)]
    for name, (x, py), poly in (("create", SELECT, sel), ("options", START, start)):
        fr = frame_at(sh, x, py)
        m.prism(fr, [(poly, -0.2), (poly, 0.9), (pad_shell.scaled_about(poly, 0.88), 1.3)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.3)
    fr = frame_at(sh, HOME[0], HOME[1])
    m.prism(fr, [(circle(4.6, 14), -0.2), (circle(4.6, 14), 0.5), (circle(4.0, 14), 0.9)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=0.9)
    # The four player lights, along the top edge.
    for x in LEDS:
        pts = [(x + a, LED_Z + b) for a, b in ((-1.1, -0.6), (1.1, -0.6), (1.1, 0.6), (-1.1, 0.6))]
        m.line([to_model(a, ds4.top_at(sh, a, b) - 0.25, b) for a, b in pts], "light", "light", [0.0, 1.0, 0.0], closed=True)
    mid_x = float(np.mean(LEDS))
    m.parts["light"] = {"kind": "none", "pivot": to_model(mid_x, 0, LED_Z).tolist(), "axis": [0.0, 1.0, 0.0],
                        "anchor": to_model(mid_x, ds4.top_at(sh, mid_x, LED_Z) - 0.3, LED_Z).tolist()}


# The bumpers and triggers, as the pad's: both on the wing's top edge behind its rounded front, facing
# up and back (from the front the wing all but hides them). L1 a chunky block filling the top edge
# from the rounding to a lip over L2, its top hardly above the wing's, its ends rounded down; L2 below
# the lip, about as wide, a block standing out behind the back: its face sloping back from under the
# bumper, a short back face below, its sides drawn in a little toward its round-cornered foot.
EDGE = ds4.UpEdge(Shell())


class Bumper(pad_shell.EdgePiece):
    # (A block filling the top edge from under the hood to the lip over L2, its top a little over the
    # wing's and following it, its front and rear edges rounded off to walls down into the body: the
    # rear one its face seen from behind.)
    rows = [(-7.0, 0.15, "outline"), (-8.6, 0.8, "outline"), (-10.4, 1.05, "outline"), (-13.8, 1.15, "outline"),
            (-17.2, 1.05, "outline"), (-19.2, 0.8, "outline"), (-20.6, 1.1, "surface")]
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.89, 0.96, 1.0]
    corner = -1.2   # (the front and rear rows' ends drawn in, short of the next row: round in plan; the rear row on the surface for that)
    core = (9.0, -14.0)

    def ends(self, r):
        return EDGE.at_x(38.5), EDGE.at_x(59.8)

    def drop(self, c):
        # (Its ends rounded down.)
        return 1.0 - 1.3 * abs(2.0 * c - 1.0) ** 5


class Trigger(pad_shell.EdgePiece):
    rows = [(-23.0, -2.5, "outline"), (-25.4, -3.1, "outline"), (-28.0, -4.0, "outline"),     # its face, from under the
            (-30.4, -5.2, "outline"), (-32.4, -6.6, "outline"), (-33.9, -8.2, "outline"),    # bumper's end, sloping back
            (-34.7, -9.9, "outline"),                                                        # round its lower edge
            (-35.0, 2.4, "down"), (-34.8, 5.0, "down"), (-34.2, 7.4, "down")]                # its back, hanging
    face_rows = 7
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.89, 0.96, 1.0]
    corner = 0.0
    core = (9.0, -17.0)
    narrow = [1.0] * 4 + [0.99, 0.98, 0.96, 0.94, 0.93, 0.92]
    plate_from, plate_depth = 10, 4.0   # (no plate: a block, its walls into the body)

    def ends(self, r):
        return EDGE.at_x(38.0), EDGE.at_x(58.5)

    def drop(self, c):
        return 1.0 - 0.3 * abs(2.0 * c - 1.0) ** 6

    def foot(self, c):
        # (Its lower corners round.)
        return 1.0 - 0.3 * abs(2.0 * c - 1.0) ** 3


def build():
    sh = Shell()
    m = Model("dualshock3")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    ds4.shoulders(m, sh, Bumper(), Trigger(), hinge=(3.0, -14.0), trigger_axis=(0.0, 0.94, -0.34))
    return pad_shell.finish(m, sh, None)
