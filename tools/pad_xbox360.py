#!/usr/bin/env python3
"""An Xbox 360-style controller (the pad Steam Input's virtual pad mimics) as a model of our own for
the menu, built from measurements (millimeters) read off reference photos of the real controller.
(tools/pad_shell.py has the coordinates and what the models share.)
"""
import math

import numpy as np

import pad_shell
from pad_model import Model, circle, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle: the top
# low in the middle (the port's panel) and high at the shoulders, the grips round and full.
OUTLINE = [
    (0.0, 8.6), (12, 8.5), (18, 8.2), (21.5, 7.6), (25, 6.4), (28.5, 5.0), (32, 3.8), (36, 3.0), (41, 2.6), (46, 2.7),
    (50, 3.3), (53.2, 4.6), (56, 6.3), (58.2, 8.4), (60.2, 10.9), (62.0, 13.8), (64.0, 19), (66.1, 24.5), (68.3, 30.5),
    (70.4, 37), (72.4, 44), (74.2, 51.5), (75.6, 59), (76.7, 66.5), (77.5, 74), (77.9, 81), (77.9, 87), (77.4, 92.5),
    (76.3, 97.5), (74.6, 101.8), (72.2, 105.6), (69.2, 108.6), (65.8, 110.4), (62.4, 110.8), (59.2, 109.6), (56.0, 107.4),
    (52.4, 105.4), (49.1, 103.6), (46.5, 101.8), (42.5, 98.4), (38.3, 94.8), (34.2, 91.2), (30.0, 88.0), (26.0, 85.8),
    (21.0, 84.1), (14, 83.6), (0, 83.5)]
# Where the face's shell ends over the lower edge (the back's shell shows below it), grip to grip.
SEAM = [(0, 78.6), (14, 78.8), (22, 79.6), (28, 81.6), (34, 85.4), (40, 89.8), (46, 94.4), (52, 99.2), (57.5, 103.4),
        (62.5, 106.4), (67.5, 107.6)]
LSTICK = (-45.4, 27.4)
RSTICK = (22.6, 53.8)
FACE = (44.0, 26.6)      # the four buttons' middle; each 11.5 out
FACE_OUT, FACE_D = 11.5, 10.4
DPAD = (-22.0, 54.6)
DPAD_R = 12.4            # the disc
SMALL = (16.0, 27.8)     # Back (left) and Start (right)
HOME = (0.0, 27.8)       # the guide button, in its ring
# The battery pack on the back: its middle across, its ends (py), its half width, how far back its
# face is (z).
PACK = dict(top=14.0, bottom=82.5, half=20.5, z=-46.0)


class Shell(pad_shell.Shell):
    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(48, 111, py)

    def thick(self, x, py):
        return 12.0 + 7.0 * self.grip(py)

    def round_r(self, py):
        """The top edge is rounded less, the grips fully round."""
        t = 12.0 + 7.0 * self.grip(py)
        return 9.0 + (t - 9.0) * smoothstep(22, 66, py)

    def mid(self, x, py):
        # (The face is a dome: lower toward its sides; the grips run back.)
        x = np.asarray(x, dtype=float)
        return -12.0 - 0.0034 * np.maximum(np.abs(x) - 24, 0) ** 2 - 24.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 2.5 * prof * (1 - self.grip(py)) * smoothstep(55, 18, np.abs(x))


# The bumpers and triggers, as the pad's. Each bumper a glossy bar on the top edge, from beside the
# port's panel round the top corner to the side's start. Behind it the back rises into a deep round
# lobe (the trigger's housing, U-shaped seen from the top edge); the trigger, half the bumper's width,
# lies along the lobe's top from just behind the bumper and curls down its back.
EDGE = pad_shell.Edge(Shell())


class Bumper(pad_shell.EdgePiece):
    rows = [(-1.8, 0.5, "surface"), (-2.8, 1.3, "surface"), (-6.0, 1.7, "surface"), (-10.0, 1.7, "surface"),
            (-13.4, 1.4, "surface")]
    cols = [0.0, 0.03, 0.09, 0.18, 0.3, 0.42, 0.54, 0.65, 0.75, 0.84, 0.91, 0.96, 1.0]
    corner = 1.2
    core = (10.0, -8.0)

    def ends(self, r):
        return EDGE.at_x(33.5), EDGE.at_py(10.5)

    def drop(self, c):
        # (A square inner end, its edge eased; the outer end rounded over at the side.)
        return min(1.0, 0.6 + 9.0 * c) * (1.0 - 0.5 * pad_shell.smoothstep(0.75, 1.0, c))


TRIGGER_X = (39.0, 51.5)   # the trigger's ends across the top
# The trigger's housing, a deep lobe on the back behind each shoulder: where it runs along the outline
# (from its inner end on the top edge round the corner to its outer end down the side), and its profile
# where it is full: along the top (z, out from the outline) from behind the bumper round its back
# corner, then down its back (how far below the corner, how far out of the back). Toward its ends it is
# shallower and sinks into the body, as its last row does into the back.
LOBE_ENDS = (34.0, 22.0)   # (x on the top edge, py on the side)
LOBE_TOP = [(-13.5, -0.6), (-17.0, 0.0), (-23.0, 0.1), (-29.0, 0.0), (-34.0, -0.4), (-37.8, -1.6), (-40.4, -3.8),
            (-41.8, -7.0)]
LOBE_DOWN = [(5.0, 17.0), (11.0, 16.3), (17.0, 14.6), (22.0, 12.0), (26.5, 8.6), (30.5, 5.0), (34.0, 2.0), (37.5, -1.0)]


def lobe(m, sh, side):
    """One trigger's housing: a sheet whose edges all sink into the body (the body's own, not a part)."""
    s_in, s_out = EDGE.at_x(LOBE_ENDS[0]), EDGE.at_py(LOBE_ENDS[1])
    t0, t1 = ((EDGE.at_x(x) - s_in) / (s_out - s_in) for x in TRIGGER_X)
    fall = lambda x: float(sh.mid(x, 0.0) - sh.mid(0.0, 0.0))
    cols = [0.0, 0.4 * t0, 0.75 * t0, t0, (t0 + t1) / 2, t1, t1 + 0.3 * (1 - t1), t1 + 0.65 * (1 - t1), 1.0]
    z0 = LOBE_TOP[0][0]
    grid = []
    for c in cols:
        t = (t0 - c) / t0 if c < t0 else (c - t1) / (1.0 - t1) if c > t1 else 0.0
        # (1 under the trigger, 0 at its ends: steep on the inner side, as the photos show the
        # trigger's inner side, and easing out into the grip on the outer.)
        k = math.sqrt(max(0.0, 1.0 - min(t, 1.0) ** 2.2)) if c < t0 else math.cos(0.5 * math.pi * min(t, 1.0))
        p, n = EDGE.at(s_in + (s_out - s_in) * c)
        p, n = p * [side, 1], n * [side, 1]
        col = []
        for z, out in LOBE_TOP:
            q = p + n * (out - 5.0 * (1.0 - k))
            col.append((q[0], q[1], z0 + (z - z0) * k + fall(q[0])))
        lip = q
        for hang, proud in LOBE_DOWN:
            q = lip + [0.0, hang * k]
            col.append((q[0], q[1], float(sh.back(q[0], q[1])) + 1.2 - (proud + 1.2) * k))
        grid.append([m.v(sh.to_model(*q)) for q in col])
    V = lambda i: np.array(m.verts[i])
    for a in range(len(cols) - 1):
        for r in range(len(grid[0]) - 1):
            q = [grid[a][r], grid[a + 1][r], grid[a + 1][r + 1], grid[a][r + 1]]
            pts = [V(i) for i in q]
            nrm = sum((np.cross(pts[k], pts[(k + 1) % 4]) for k in range(4)), np.zeros(3))
            mid = np.mean(pts, axis=0)
            core = sh.to_model(side * LOBE_X_MID, 20.0, -24.0)
            if np.dot(nrm, mid - core) < 0:
                q = q[::-1]
            before = len(m.faces)
            m.face(q, "body", "lobe")
            if len(m.faces) > before:
                m.faces[-1]["oriented"] = True


LOBE_X_MID = (TRIGGER_X[0] + TRIGGER_X[1]) / 2


class Trigger(pad_shell.EdgePiece):
    # (Its rows the lobe's, about 1.3 proud of it.)
    rows = [(-15.0, 0.5, "outline"), (-17.5, 1.2, "outline"), (-22.0, 1.4, "outline"), (-27.0, 1.4, "outline"),
            (-31.5, 1.1, "outline"), (-35.0, 0.4, "outline"), (-38.4, -0.9, "outline"),   # the finger's face, going back
            (-41.0, -3.2, "outline"), (-42.8, -6.6, "outline"),                          # round the lobe's back corner
            (-42.8, 4.0, "down"), (-42.3, 10.0, "down"), (-40.7, 16.0, "down"), (-38.9, 20.5, "down")]  # down its back
    face_rows = 7
    cols = [0.0, 0.05, 0.16, 0.33, 0.5, 0.67, 0.84, 0.95, 1.0]
    corner = 0.0
    core = (12.0, -22.0)

    def ends(self, r):
        return EDGE.at_x(TRIGGER_X[0]), EDGE.at_x(TRIGGER_X[1])

    def drop(self, c):
        # (Its long sides rounded over.)
        return 1.0 - 0.3 * abs(2.0 * c - 1.0) ** 3

    def foot(self, c):
        # (Its tip evenly round.)
        return 1.0 - 0.3 * abs(2.0 * c - 1.0) ** 2


# ------------------------------------------------------------------------------------------------
# The pieces of ours (the 360's own: the disc d-pad, the guide button's ring, the battery pack)
# ------------------------------------------------------------------------------------------------
def slab(m, fr, poly, rings, part, walls):
    """A prism whose walls stand only on the edges marked in `walls` (edge k from poly[k] to the next);
    the others are where it meets its neighbors, so that the pieces of one disc or cross read as one.
    `rings`: [(scale about the frame's middle, height), ...] bottom to top. Lines along the walled
    edges, at its foot and round its top."""
    o, u, v, n = fr
    idx = [[m.v(o + s * a * u + s * b * v + h * n) for a, b in poly] for s, h in rings]
    cnt = len(poly)
    for r in range(len(idx) - 1):
        for k in range(cnt):
            if walls[k]:
                k2 = (k + 1) % cnt
                m.face([idx[r][k], idx[r][k2], idx[r + 1][k2], idx[r + 1][k]], part, part + ".side")
    m.face(idx[-1], part, part + ".top")
    first = walls.index(True)
    run = [k for k in range(first, cnt + first) if walls[k % cnt]]
    for ring, kind in ((idx[0], "foot"), (idx[-1], "crease")):
        pts = [m.verts[ring[run[0] % cnt]]] + [m.verts[ring[(k + 1) % cnt]] for k in run]
        m.line(pts, part, kind, n)


def disc_dpad(m, sh, x, py, r, arm_w=4.3, sides=6):
    """The directional buttons: a round disc in quarters (one each way), a raised cross on it, each
    quarter and its arm one button (each drawn without the walls between it and the next)."""
    fr = frame_at(sh, x, py)
    o, u, v, n = fr
    reach = r - 1.6
    for name, turn in (("dup", 90), ("dright", 0), ("ddown", 270), ("dleft", 180)):
        a0, a1 = math.radians(turn - 45), math.radians(turn + 45)
        rim = [(r * math.cos(a0 + (a1 - a0) * k / sides), r * math.sin(a0 + (a1 - a0) * k / sides)) for k in range(sides + 1)]
        slab(m, fr, [(0.0, 0.0)] + rim, [(1.0, -0.3), (1.0, 1.5), (0.94, 2.0)], name, [False] + [True] * sides + [False])
        # (The arm: its share of the cross's middle square, then out to the rim.)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        arm = [(0.0, 0.0), (arm_w, -arm_w), (reach, -arm_w), (reach, arm_w), (arm_w, arm_w)]
        arm = [(a * c - b * s, a * s + b * c) for a, b in arm]
        slab(m, fr, arm, [(1.0, 1.8), (1.0, 3.0), (0.97, 3.3)], name, [False, True, True, True, False])
        mid = np.mean(np.array(arm), axis=0)
        m.parts[name] = {"kind": "button", "pivot": o.tolist(), "axis": n.tolist(), "anchor": (o + mid[0] * u + mid[1] * v + 3.3 * n).tolist()}
    # Its well: a low collar round it.
    m.prism(fr, [(circle(r + 3.0, 16), -0.6), (circle(r + 2.2, 16), 1.0), (circle(r + 0.6, 16), 1.2)], "dup", top_line=True,
            bottom_line=True, group="dup.well", fixed=True)


def guide(m, sh, x, py):
    """The guide button, a big round one, in its ring (the four lights round it)."""
    fr = frame_at(sh, x, py)
    o, u, v, n = fr
    m.prism(fr, [(circle(9.4, 16), -0.4), (circle(9.4, 16), 0.6), (circle(8.0, 16), 0.9)], "home", group="home.ring", fixed=True,
            bottom_line=True)
    m.prism(fr, [(circle(6.6, 16), 0.4), (circle(6.6, 16), 1.6), (circle(5.0, 16), 2.6)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=2.6)
    # The ring's four lights.
    for q in range(4):
        a0 = math.radians(90 * q + 8)
        arc = [(8.7 * math.cos(a0 + math.radians(74) * k / 6), 8.7 * math.sin(a0 + math.radians(74) * k / 6)) for k in range(7)]
        m.line([o + a * u + b * v + 0.95 * n for a, b in arc], "light", "light", n)
    m.parts["light"] = part_of(fr, "none")


def battery_pack(m, sh):
    """The battery pack: a rounded box standing out of the back's middle, its long sides along the pad."""
    to_model = sh.to_model
    top, bottom, half, z_face = PACK["top"], PACK["bottom"], PACK["half"], PACK["z"]
    # Its plan: a rounded rectangle (x, py).
    rr = 6.0
    plan = []
    for cx, cy, a0 in ((half - rr, bottom - rr, 0), (-half + rr, bottom - rr, 90), (-half + rr, top + rr, 180), (half - rr, top + rr, 270)):
        for k in range(4):
            a = math.radians(a0 + 90 * k / 3)
            plan.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    # Rings from inside the body out to its face, the face's edge rounded.
    rings = [(1.0, None), (1.0, z_face + 3.0), (0.93, z_face + 0.6), (0.82, z_face)]
    ids = []
    for k, (s, z) in enumerate(rings):
        ring = []
        for px, py in plan:
            qx, qy = px * s, (top + bottom) / 2 + (py - (top + bottom) / 2) * s
            zz = min(float(sh.back(qx, qy)) + 2.5, -22.0) if z is None else z
            ring.append(m.v(to_model(qx, qy, zz)))
        ids.append(ring)
    V = lambda i: np.array(m.verts[i])
    middle = to_model(0.0, (top + bottom) / 2, z_face + 8.0)

    def face(q):
        p = [V(i) for i in q]
        nrm = sum((np.cross(p[k], p[(k + 1) % len(p)]) for k in range(len(p))), np.zeros(3))
        if np.dot(nrm, np.mean(p, axis=0) - middle) < 0:
            q = q[::-1]
        before = len(m.faces)
        m.face(q, "body", "pack")
        if len(m.faces) > before:
            m.faces[-1]["oriented"] = True

    cnt = len(plan)
    for r in range(len(ids) - 1):
        for k in range(cnt):
            face([ids[r][k], ids[r][(k + 1) % cnt], ids[r + 1][(k + 1) % cnt], ids[r + 1][k]])
    face(list(ids[-1]))
    face_n = np.array([0.0, 0.0, -1.0])
    m.line([m.verts[i] for i in ids[-2]], "body", "crease", face_n, closed=True)
    # Its catch, at the top end.
    cy = top + 7.0
    catch = [(6.0 * math.cos(a), cy + 2.4 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 13)]
    m.line([to_model(x, y, z_face - 0.2) for x, y in catch], "body", "detail", face_n)


def build_parts(m, sh):
    # The sticks (the left one up by the shoulder, the right one low), each in a raised collar; the
    # face buttons with their letters; the directional disc.
    for name, at in (("lstick", LSTICK), ("rstick", RSTICK)):
        pad_shell.stick(m, sh, name, at[0], at[1], well=[(15.6, -0.6), (13.4, 2.2), (11.0, 2.8)],
                        stalk=[(4.8, 2.4), (4.4, 11.5)],
                        cap=[(5.6, 11.0), (9.2, 13.0), (9.2, 15.0), (8.6, 16.6), (5.8, 15.8)], rim=(8.6, 16.6))
    letters = pad_shell.LETTERS
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, {"triangle": letters["Y"], "circle": letters["B"], "cross": letters["A"],
                                                          "square": letters["X"]}, sides=14)
    disc_dpad(m, sh, DPAD[0], DPAD[1], DPAD_R)
    # Back and Start (small, round, each with its arrow) either side of the guide button.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(circle(3.7, 12), -0.2), (circle(3.7, 12), 0.6), (circle(3.1, 12), 1.0)], name)
        o, u, v, n = fr
        tri = [(side * 1.4, 0.0), (-side * 0.9, 1.3), (-side * 0.9, -1.3), (side * 1.4, 0.0)]
        m.line([o + a * u + b * v + 1.05 * n for a, b in tri], name, "sign", n)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    guide(m, sh, HOME[0], HOME[1])
    # The face's shell's lower edge.
    seam = [(-x, y) for x, y in reversed(SEAM[1:])] + SEAM
    draped(m, sh, seam, "body", "seam", lift=0.2)
    battery_pack(m, sh)


def compact(m):
    """The model without the vertices no face uses (the pieces' walls make some it never joins)."""
    used = sorted(set(i for f in m.faces for i in f["v"]))
    new = {old: k for k, old in enumerate(used)}
    m.verts = [m.verts[i] for i in used]
    for f in m.faces:
        f["v"] = [new[i] for i in f["v"]]
    return m


def build():
    sh = Shell()
    m = Model("xbox360")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    for side in (1, -1):
        lobe(m, sh, side)
    pad_shell.edge_shoulders(m, sh, Bumper(), Trigger(), hinge=(3.0, -16.0), trigger_axis=(0.0, 0.97, -0.24))
    return compact(pad_shell.finish(m, sh, None))
