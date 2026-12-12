#!/usr/bin/env python3
"""A DualShock 4 as a model of our own for the menu, built from measurements (millimeters) read off
reference photos of the real controller: its outline, where each control sits, how deep it is.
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
# The outline seen from the front, from the top's middle clockwise to the bottom's middle: the top
# corner under the bumper, the long grip, its inner side up to the stick's round housing, which
# stands below the middle's lower edge.
OUTLINE = [
    (0.0, 0.0), (13, 0.0), (26, 0.05), (35, 0.2), (43, 0.6), (49.5, 1.2), (54.5, 2.1), (58.3, 3.4), (61.5, 5.2),
    (64.3, 7.6), (67.3, 11.2), (70.0, 15.8), (72.1, 22.9), (74.2, 31.4), (76.6, 41.8), (78.4, 54.0), (79.9, 66.0),
    (80.8, 75.5), (80.8, 80.5), (79.9, 85.0), (77.6, 89.0), (74.2, 92.2), (70.0, 94.4), (65.5, 95.4), (61.5, 95.4),
    (57.5, 94.6), (54.2, 92.8), (51.0, 90.0), (48.6, 86.4), (46.4, 82.6), (43.6, 74.0), (41.1, 66.7), (39.4, 62.4),
    (37.3, 59.7), (34.0, 61.2), (30.3, 62.8), (26.2, 63.4), (22.1, 62.8), (18.4, 61.2), (15.6, 59.2), (13.0, 58.9),
    (0.0, 58.9)]
# The touch pad's right half, from its top's middle round to its lower edge's middle.
TOUCHPAD = [(0, -0.2), (26.0, -0.2), (26.0, 8), (26.0, 16), (26.0, 24.3), (25.0, 26.9), (22.6, 28.0), (18, 28.0), (0, 28.0)]
# Where the grip's end piece meets the rest of the shell, on the face.
GRIP_SEAM = [(46.4, 82.7), (49.9, 84.1), (55.8, 85.3), (65.3, 83.8), (73.5, 80.2), (79.4, 76.1), (80.6, 71.4)]
STICK = (26.2, 44.7)
HOUSING = (26.2, 47.6)   # the round post under each stick: its middle (15.7 across to the outline)
FACE = (50.8, 23.2)      # the four buttons' middle; each 12.0 out
FACE_OUT, FACE_D = 12.0, 10.2
DPAD = (-50.6, 23.2)
WING_R = 18.8            # the round plate each set of four sits on
SMALL = (33.4, 7.5)      # Share (left) and Options (right)
HOME = (0.0, 46.4)
LIGHT_Z, LIGHT_W, LIGHT_H = -15.0, 22.0, 4.4   # the light bar along the top edge: its middle's depth, half its length, its height


class Shell(pad_shell.Shell):
    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(py):
        return smoothstep(45, 96, py)

    def thick(self, x, py):
        return 12.8 + 1.0 * self.grip(py)

    def round_r(self, py):
        """The edge's rounding, its most at each py (the corners; the middle's top edge is boxier:
        round_xy)."""
        t = 12.8 + 1.0 * self.grip(py)
        return 9.0 + (t - 9.0) * smoothstep(26, 72, py)

    def round_xy(self, x, py):
        """The rounding at each place: the touch pad's top edge square, the sticks' housings (round
        posts under the middle) squarer, the corners and grips round."""
        x = np.abs(np.asarray(x, dtype=float))
        middle = smoothstep(34, 24, x) * (1 - smoothstep(18, 36, py))
        post = smoothstep(18.5, 16.0, np.hypot(x - HOUSING[0], py - HOUSING[1])) * smoothstep(46, 52, py)
        base = self.round_r(py)
        return base - (base - 4.5) * middle - (base - 6.0) * post

    def _profile(self, x, py, d, r):
        # (As pad_shell.Shell's, the rounding read at x as well as py: our own.)
        x = np.asarray(x, dtype=float)
        py = np.asarray(py, dtype=float)
        if d is None:
            d = self.depth(np.stack([x.ravel(), py.ravel()], axis=1)).reshape(x.shape)
        r = self.round_xy(x, py)
        u = np.clip(d / r, 0, 1)
        return x, py, r, np.sqrt(np.clip(1 - (1 - u) ** 2, 0, 1))

    def mid(self, x, py):
        x = np.asarray(x, dtype=float)
        return -12.8 - 0.0022 * np.maximum(np.abs(x) - 28, 0) ** 2 - 15.0 * self.grip(py) ** 1.25

    def belly(self, x, py, prof):
        return 2.5 * prof * (1 - self.grip(py)) * smoothstep(58, 20, np.abs(x))


def top_at(sh, x, z):
    """The body's top surface over (x, z): its py (as the outline's)."""
    top = catmull(sh.outline, per=40)
    lo = float(np.interp(abs(x), top[:int(np.argmax(top[:, 0] > 75)), 0], top[:int(np.argmax(top[:, 0] > 75)), 1])) - 1.0
    hi = lo
    while not sh.inside(x, hi, z):
        lo, hi = hi, hi + 0.5
    for _ in range(24):
        mid = (lo + hi) / 2
        lo, hi = (lo, mid) if sh.inside(x, mid, z) else (mid, hi)
    return hi


def turned_prism(m, frame, rings, part, **kw):
    """m.prism, each face then turned out by the profile it lies on (a dished top keeps its dish
    facing up, which a turn from the part's middle can miss), and kept so by finish."""
    o, u, v, n = frame
    first = len(m.faces)
    idx = m.prism(frame, rings, part, **kw)
    ring_of = {i: r for r, ring in enumerate(idx) for i in ring}
    prof = [(math.hypot(*poly[0]), h) for poly, h in rings]
    V = lambda i: np.array(m.verts[i])
    for f in m.faces[first:]:
        p = [V(i) for i in f["v"]]
        nrm = sum((np.cross(p[k], p[(k + 1) % len(p)]) for k in range(len(p))), np.zeros(3))
        rs = sorted({ring_of[i] for i in f["v"]})
        if len(rs) == 1:  # (the top)
            way = n
        else:
            (r0, h0), (r1, h1) = prof[rs[0]], prof[rs[-1]]
            mid = np.mean(p, axis=0) - o
            out = mid - (mid @ n) * n
            out /= np.linalg.norm(out)
            way = out * (h1 - h0) - n * (r1 - r0)
        if np.dot(nrm, way) < 0:
            f["v"] = f["v"][::-1]
        f["oriented"] = True
    return idx


def stick(m, sh, name, x, py, well, stalk, cap, rim):
    """pad_shell.stick, its faces turned by their profile (turned_prism)."""
    fr = frame_at(sh, x, py)
    turned_prism(m, fr, [(circle(r, 16), h) for r, h in well], name, top_line=True, bottom_line=True, group=name + ".well", fixed=True)
    turned_prism(m, fr, [(circle(r, 10), h) for r, h in stalk], name, top_line=False)
    turned_prism(m, fr, [(circle(r, 16), h) for r, h in cap], name, top_line=True)
    o, u, v, n = fr
    m.line([o + a * u + b * v + rim[1] * n for a, b in circle(rim[0], 16)], name, "crease", n, closed=True)
    m.parts[name] = part_of(fr, "stick", anchor_up=rim[1], pivot_down=5.0)


def build_parts(m, sh):
    to_model = sh.to_model
    # The sticks (dished caps), the face buttons with their signs, the directional buttons: four
    # houses pointing in, each set on its round plate.
    for side, name in ((-1, "lstick"), (1, "rstick")):
        stick(m, sh, name, side * STICK[0], STICK[1], well=[(13.6, -0.6), (12.6, 1.2), (10.9, 1.4)], stalk=[(5.4, 1.3), (5.0, 9.0)],
              cap=[(6.2, 8.6), (10.0, 10.6), (10.0, 12.4), (9.3, 13.8), (6.6, 12.9)], rim=(9.3, 13.8))
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, pad_shell.SHAPES)
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-4.7, 13.3), (4.7, 13.3), (4.7, 6.2), (0.0, 2.4), (-4.7, 6.2)])
    for cx, cy in (FACE, DPAD):
        draped(m, sh, [(cx + WING_R * math.cos(a), cy + WING_R * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 29)[:-1]],
               "body", "seam", lift=0.2, closed=True)
    # The touch pad: a plate from the top edge down, following the face (over the top edge's rounding).
    tp = [tuple(q) for q in catmull(TOUCHPAD[1:-1], per=3)]
    rows = [0.3, 1.4, 3.2, 6.5, 12.0, 18.5, 24.3, 28.0]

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
        grid.append([m.v(to_model(c * w, py, float(sh.front(c * w, py)) + 0.7)) for c in cols])
    for r in range(len(rows) - 1):
        for c in range(len(cols) - 1):
            m.face([grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]], "touchpad", "touchpad.top")
    loop = [(x, max(y, 0.3)) for x, y in [(0.0, 0.3)] + tp + [(0.0, 28.0)]]
    whole = loop + [(-x, y) for x, y in reversed(loop[1:-1])]
    draped(m, sh, whole, "touchpad", "crease", lift=0.8, closed=True)
    m.parts["touchpad"] = part_of(frame_at(sh, 0, 15), "button", anchor_up=1.0)
    # The light bar: a strip along the top edge, behind the touch pad, its ends drawn in.
    bar = []
    for a in np.linspace(0, 2 * math.pi, 29)[:-1]:
        x = LIGHT_W * math.cos(a)
        z = LIGHT_Z + 0.5 * LIGHT_H * math.sin(a) * (1.0 - 0.45 * abs(math.cos(a)) ** 6)
        bar.append(to_model(x, top_at(sh, x, z) - 0.25, z))
    m.line(bar, "light", "light", [0.0, 1.0, 0.0], closed=True)
    m.parts["light"] = {"kind": "none", "pivot": to_model(0, 0, LIGHT_Z).tolist(), "axis": [0.0, 1.0, 0.0],
                        "anchor": to_model(0, -0.3, LIGHT_Z).tolist()}
    # Share and Options.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(pill(4.4, 8.0), -0.2), (pill(4.4, 8.0), 0.5), (scaled(pill(4.4, 8.0), 0.85), 0.8)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    # The middle button (a plain round of ours where the real pad has its maker's mark).
    fr = frame_at(sh, HOME[0], HOME[1])
    m.prism(fr, [(circle(4.1, 14), -0.2), (circle(4.1, 14), 0.6), (circle(3.6, 14), 0.9)], "home")
    m.parts["home"] = part_of(fr, "button", anchor_up=1.0)
    # The speaker's holes.
    for py, xs in ((34.8, (-5.8, -2.9, 0, 2.9, 5.8)), (36.9, (-4.35, -1.45, 1.45, 4.35)), (39.0, (-2.9, 0, 2.9))):
        for x in xs:
            draped(m, sh, [(x + 0.7 * math.cos(a), py + 0.7 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 7)], "body", "detail")
    # The grips' end pieces.
    seam = catmull(GRIP_SEAM, per=3)
    for side in (-1, 1):
        draped(m, sh, [(side * x, y) for x, y in seam], "body", "seam", lift=0.2)


# The bumpers and triggers, as the pad's: L1 a short rounded bar over the top corner, its top level
# across; L2 right behind it, as wide and lined up with it, its top running on from the bumper's and
# curving down into a tongue that hangs behind the back, narrowing to a round tip.
class UpEdge(pad_shell.Edge):
    """pad_shell.Edge, the way out of the body leaned toward straight up (our own): a piece over the
    top corner stands up off it as a level bar, not bent round it."""

    lean = 0.5

    def at(self, s):
        p, n = super().at(s)
        n = n * (1.0 - self.lean) + np.array([0.0, -1.0]) * self.lean
        return p, n / np.linalg.norm(n)


EDGE = UpEdge(Shell())


def narrowed(m, rows, narrow):
    """A piece's rows drawn in across (x only) toward the piece's middle, each by its factor; each
    outer vertex's inner one (made right after it) with it."""
    mid_x = np.mean([m.verts[i][0] for i in rows[0]])
    for row, f in zip(rows, narrow):
        if f == 1.0:
            continue
        for i in row:
            for j in (i, i + 1):
                m.verts[j][0] = mid_x + (m.verts[j][0] - mid_x) * f


def drawn_up(m, rows, spec):
    """A tongue's hanging rows drawn in back toward the lip by spec.foot (our own): pad_shell's foot()
    lifts a column's hang (y) only, so its sides still reach as far back (z) as its middle and, seen
    from above the back, stand out past the tip as spikes. Each outer vertex's inner one with it."""
    first = next(r for r, row in enumerate(spec.rows) if row[2] == "down")
    for k, c in enumerate(spec.cols):
        z_lip = m.verts[rows[first - 1][k]][2]
        g = spec.foot(c)
        for row in rows[first:]:
            dz = (m.verts[row[k]][2] - z_lip) * (g - 1.0)
            for j in (row[k], row[k] + 1):
                m.verts[j][2] += dz


def plate(m, rows, part, first, depth):
    """A tongue as a plate (our own): pad_shell.edge_piece takes each inner vertex (made right after
    its outer one) in until it is inside the body, which for a tongue hanging free of the body makes
    long walls that stand out past it as fins. From row `first` on, the inner vertices only `depth`
    under the top, and the plate's underside drawn across them."""
    V = lambda i: np.array(m.verts[i])
    for row in rows[first:]:
        for i in row:
            way = V(i + 1) - V(i)
            n = float(np.linalg.norm(way))
            if n > depth:
                m.verts[i + 1] = (V(i) + way * (depth / n)).tolist()
    for a in range(first - 1, len(rows) - 1):
        for k in range(len(rows[0]) - 1):
            o = [rows[a][k], rows[a][k + 1], rows[a + 1][k + 1], rows[a + 1][k]]
            q = [i + 1 for i in o]
            p = [V(i) for i in q]
            nrm = sum((np.cross(p[c], p[(c + 1) % 4]) for c in range(4)), np.zeros(3))
            if np.dot(nrm, np.mean(p, axis=0) - np.mean([V(i) for i in o], axis=0)) < 0:
                q = q[::-1]
            before = len(m.faces)
            m.face(q, part, part + ".under")
            if len(m.faces) > before:
                m.faces[-1]["oriented"] = True


def walls_out(m, rows, part):
    """A piece's faces (pad_shell.edge_piece's: each outer vertex's inner one made right after it)
    turned out again: where a tongue's sides hang far less than its middle, its top turns sideways
    there and a face turned by its inner corners (or a wall by its neighbor's middle) can face in.
    Its top: one winding over the whole grid, the way most of it faces out by its inner corners. Its
    walls: each by the way past the piece's edge there (an end wall's from its row's middle)."""
    V = lambda i: np.array(m.verts[i])
    last_r, last_c = len(rows) - 1, len(rows[0]) - 1
    at = {i: (a, k) for a, row in enumerate(rows) for k, i in enumerate(row)}
    tops, vote = [], 0.0
    for f in m.faces:
        if f["part"] != part or not f["group"].endswith(".top") or not all(i in at for i in f["v"]):
            continue
        a = min(at[i][0] for i in f["v"])
        k = min(at[i][1] for i in f["v"])
        q = [rows[a][k], rows[a][k + 1], rows[a + 1][k + 1], rows[a + 1][k]]
        f["v"] = [i for c, i in enumerate(q) if i != q[c - 1]]
        p = [V(i) for i in f["v"]]
        nrm = sum((np.cross(p[c], p[(c + 1) % len(p)]) for c in range(len(p))), np.zeros(3))
        vote += float(np.dot(nrm, np.mean(p, axis=0) - np.mean([V(i + 1) for i in f["v"]], axis=0)))
        tops.append(f)
    if vote < 0:
        for f in tops:
            f["v"] = f["v"][::-1]
    way_of = {}
    for a, row in enumerate(rows):
        for k, i in enumerate(row):
            w = np.zeros(3)
            if k in (0, last_c):  # (from the row's middle: the end column can sit above its neighbor)
                w += V(i) - V(row[len(row) // 2])
            if a == 0:
                w += V(i) - V(rows[1][k])
            if a == last_r:
                w += V(i) - V(rows[-2][k])
            if np.any(w):
                way_of[i] = way_of[i + 1] = w
    for f in m.faces:
        if f["part"] != part or not f["group"].endswith(".side") or not all(i in way_of for i in f["v"]):
            continue
        w = sum((way_of[i] for i in set(f["v"])), np.zeros(3))
        p = [V(i) for i in f["v"]]
        nrm = sum((np.cross(p[k], p[(k + 1) % len(p)]) for k in range(len(p))), np.zeros(3))
        if np.dot(nrm, w) < 0:
            f["v"] = f["v"][::-1]


def shoulders(m, sh, bumper_spec, trigger_spec, hinge, trigger_axis, edge_cls=None):
    """pad_shell.edge_shoulders with the edge above (UpEdge, or `edge_cls`), the trigger's tongue
    narrowed, drawn up and made a plate (trigger_spec.narrow, foot, plate_from), and the walls turned
    by walls_out; the face not domed. (pad_dualshock3.py's as well.)"""
    edge = (edge_cls or UpEdge)(sh)
    fall = lambda x: 0.0  # noqa: E731
    for side, bumper, trigger in ((1, "r1", "r2"), (-1, "l1", "l2")):
        rows = pad_shell.edge_piece(m, sh, edge, bumper, side, bumper_spec, fall)
        walls_out(m, rows, bumper)
        way = pad_shell.top_way(m, rows)
        pad_shell.rim_line(m, bumper, rows, way)
        mid = rows[len(rows) // 2][len(rows[0]) // 2]
        m.parts[bumper] = {"kind": "button", "pivot": m.verts[mid], "axis": way.tolist(), "anchor": m.verts[mid]}
        rows = pad_shell.edge_piece(m, sh, edge, trigger, side, trigger_spec, fall)
        narrowed(m, rows, trigger_spec.narrow)
        drawn_up(m, rows, trigger_spec)
        plate(m, rows, trigger, trigger_spec.plate_from, trigger_spec.plate_depth)
        walls_out(m, rows, trigger)
        face_rows = rows[:trigger_spec.face_rows]
        pad_shell.rim_line(m, trigger, face_rows, trigger_axis)
        c = np.mean(np.array([m.verts[i] for row in face_rows for i in row]), axis=0)
        s_in, s_out = trigger_spec.ends(0)
        p, _ = edge.at((s_in + s_out) / 2)
        m.parts[trigger] = {"kind": "trigger", "pivot": [side * p[0], sh.y0 - (p[1] + hinge[0]), hinge[1]],
                            "axis": list(trigger_axis), "anchor": c.tolist()}


def level(c):
    """How much of its height a shoulder piece keeps across (0 its inner end, 1 its outer): its top
    nearly level over the top corner, where the outline falls away (so more at the outer end), and
    both ends rounded over."""
    return (0.8 + 0.6 * c) * (1.0 - 0.45 * abs(2.0 * c - 1.0) ** 8)


class Bumper(pad_shell.EdgePiece):
    # (Its rear row on the outline, the top edge's flat there: so it is not rounded in plan, and meets
    # the trigger along a straight line.)
    rows = [(-3.6, 0.9, "surface"), (-4.6, 2.1, "surface"), (-6.8, 2.7, "surface"), (-10.0, 2.8, "surface"),
            (-13.2, 2.5, "outline")]
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.89, 0.96, 1.0]
    corner = -4.0   # (pad_shell's corner pushes the front row's ends forward; drawn back here, the front is round in plan)
    core = (10.0, -10.0)

    def ends(self, r):
        return EDGE.at_x(39.5), EDGE.at_x(59.5)

    def drop(self, c):
        return level(c)


class Trigger(pad_shell.EdgePiece):
    rows = [(-13.8, 2.5, "outline"), (-16.5, 2.9, "outline"), (-19.2, 3.0, "outline"),          # its top, on from the bumper's
            (-22.0, 2.8, "outline"), (-24.6, 2.1, "outline"), (-27.0, 0.8, "outline"),          # curving over
            (-29.0, -1.2, "outline"), (-30.4, -3.7, "outline"),                                 # and down
            (-32.2, 2.4, "down"), (-34.6, 5.2, "down"), (-36.8, 8.2, "down"), (-38.6, 11.2, "down"),
            (-39.8, 14.0, "down")]                                                              # its tongue, hanging back
    face_rows = 8
    cols = [0.0, 0.05, 0.14, 0.27, 0.42, 0.58, 0.73, 0.86, 0.95, 1.0]   # (pad_shell's, even: no sliver at the ends)
    corner = 0.0
    core = (11.0, -21.0)
    # (Where each row's ends are, in from the bumper's: the tongue narrowing as it curves down.)
    taper = [0.0, 0.0, 0.0, 0.0, 0.2, 0.5, 0.8, 1.1]
    # (And its hanging rows drawn in across, toward the piece's middle: the tongue narrowing to its tip.)
    narrow = [1.0] * 5 + [0.98, 0.95, 0.92, 0.88, 0.84, 0.79, 0.74, 0.69]
    # (The tongue a plate, from where it leaves the body: see plate().)
    plate_from, plate_depth = 7, 4.5

    def ends(self, r):
        t = self.taper[min(r, len(self.taper) - 1)]
        return EDGE.at_x(39.5 + t), EDGE.at_x(59.5 - t)

    def drop(self, c):
        return level(c)

    def foot(self, c):
        # (A tongue: its tip broad and round, the sides drawn up into it.)
        return 1.0 - 0.6 * abs(2.0 * c - 1.0) ** 2.5


def build():
    sh = Shell()
    m = Model("dualshock4")
    pad_shell.build_shell(m, sh)
    build_parts(m, sh)
    shoulders(m, sh, Bumper(), Trigger(), hinge=(3.5, -14.5), trigger_axis=(0.0, 0.94, -0.34))
    return pad_shell.finish(m, sh, None)
