#!/usr/bin/env python3
"""Valve's Steam Deck (the handheld: its controls either side of the screen) as a model of our own for
the menu, built from measurements (millimeters) read off reference pictures of the real one: Valve's
press renderings (front, top edge, back, three-quarter views) and photos.
(tools/pad_shell.py has the coordinates and what the models share.)

Its body is not pad_shell.build_shell's (that one has no hole for the screen and one rounding for
the front and the back): `build_body` here makes a flat face with the screen set into it, a thin
middle, and grips that stand out behind; `Shell` gives the same surface to the shared pieces.
"""
import math

import numpy as np
import shapely
from shapely.geometry import MultiPoint, Point, Polygon
from shapely.geometry.polygon import orient

import pad_shell
from pad_model import Model, catmull, circle, pill, scaled, smoothstep
from pad_shell import draped, frame_at, part_of

# ------------------------------------------------------------------------------------------------
# Measurements (right half; mirrored)
# ------------------------------------------------------------------------------------------------
# The outline seen from the front, from the top's middle clockwise to the bottom's middle: 298 by 118.
OUTLINE = [
    (0.0, 0.0), (60, 0.0), (110, 0.0), (125, 0.1), (130.2, 0.3), (137, 1.8), (141.3, 3.5), (144.9, 6.8), (146.9, 10.1),
    (148.6, 16.6), (149, 22), (149, 45), (148.7, 59), (148.2, 72), (147.0, 85), (144.0, 98.2), (140.9, 104.7),
    (134.3, 111.2), (127.3, 114.5), (118, 116.6), (105, 117.6), (90, 117.8), (45, 117.8), (0, 117.8)]
SCREEN = (88.2, 4.7, 113.2, 2.5)        # the screen's glass: half across, top, bottom, its corners' rounding
ACTIVE = (77.3, 10.7, 107.2)            # the picture's part of it: half across, top, bottom
STICK = (106.5, 23.1)
FACE = (133.7, 18.8)                    # the four buttons' middle (Y, B, A, X), each 8.9 out, 9.4 across
FACE_OUT, FACE_D = 8.9, 9.4
DPAD = (-132.8, 18.2)                   # 21.4 across, each arm 7.5 wide
SMALL = (116.8, 6.2)                    # View (left) and Menu (right)
PAD = (107.4, 57.5)                     # each trackpad's middle; 33.6 square, its corners rounded 3.3
PAD_SIDE, PAD_R = 33.6, 3.3
BIG = (99.1, 83.3)                      # the Steam button (left) and the "..." button (right): 17.0 by 7.0
# The speakers' slots under those buttons: rows of (py, [(x from, x to), ...]), 1.5 tall.
GRILLE = [(93.5, [(90.9, 94.4), (95.4, 98.8), (100.0, 103.4), (104.6, 108.0)]),
          (96.7, [(90.9, 96.6), (97.3, 100.9), (102.0, 105.6)]),
          (100.0, [(90.9, 94.4), (95.4, 98.8), (100.0, 103.4)])]
# The seam where the grip's shell meets the face plate: in from the side over the trackpad, down
# beside it and aslant to the bottom.
GRIP_SEAM = [(149.0, 41.2), (141.0, 41.4), (137.2, 41.7), (135.0, 43.5), (134.1, 47.1), (133.9, 58.0), (133.5, 68.8),
             (132.1, 74.6), (128.4, 81.1), (122.7, 90.6), (115.4, 101.4), (108.2, 110.8), (104.2, 117.8)]
# The top edge's own: the power button, its light and the USB-C port on the right, the fan's vent,
# the headphone socket and the volume buttons on the left, as (x, z) on the top edge (the vent:
# from x, to x).
POWER, LED, USB = (79.8, -8.7), (66.6, -8.7), (52.6, -8.7)
VENT = (-28.9, 27.6, -8.7)
JACK, VOL_UP, VOL_DOWN = (-52.9, -8.7), (-73.5, -8.7), (-84.5, -8.7)
# The back's seam down each grip's inner side, from under the trigger to the bottom edge, (x, py).
BACK_SEAM = [(126.5, 22.5), (118.0, 30.0), (110.0, 38.0), (106.5, 48.0), (106.0, 70.0), (106.5, 95.0), (108.5, 110.0),
             (111.0, 116.5)]
# The back's grip buttons (L4, L5 / R4, R5): rounded squares on each grip's inner flank, (x, py) middles.
BACK_BUTTONS = [(96.0, 58.0), (96.0, 78.0)]
BACK_W, BACK_H = 15.0, 18.0

MIDDLE_T = 19.8      # the thin middle, front to back
RF = 3.5             # the face's edge rounding
SINK = 0.9           # how far the screen sits under the face


def split(ax):
    """Where the bumper ends and the trigger begins, on the top edge (z), by |x|: aslant, further back
    at the inner end."""
    return -22.2 + 4.6 * float(np.clip((ax - 119.5) / 29.2, 0.0, 1.0))


class Shell(pad_shell.Shell):
    """The Deck's body: the face flat (its edge rounded RF), 19.8 thick in the middle, the grips
    standing out behind to about 38 (rounded more at their edge)."""

    y0 = 50.0                        # (its middle at the model's y = -9, as the pads')
    box = (151.0, -1.0, 120.0)

    def __init__(self):
        super().__init__(OUTLINE)

    @staticmethod
    def grip(x):
        return smoothstep(95.0, 119.0, np.abs(np.asarray(x, dtype=float)))

    def deep(self, x, py):
        """The back's z inside its rounding."""
        py = np.asarray(py, dtype=float)
        g = np.interp(py, [0, 12, 25, 38, 50, 85, 105, 118], [10.5, 11.5, 14.0, 16.8, 18.0, 18.0, 16.0, 13.0])
        return -MIDDLE_T - self.grip(x) * g

    def r_back(self, x):
        return 5.0 + 7.0 * self.grip(x)

    def round_r(self, py):
        return np.full_like(np.asarray(py, dtype=float), RF)

    def _d(self, x, py, d):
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
        x, py, d = self._d(x, py, d)
        return -RF + RF * self._round(d, RF)

    def back(self, x, py, d=None, r=None):
        x, py, d = self._d(x, py, d)
        rb = self.r_back(x)
        return self.deep(x, py) + rb - rb * self._round(d, rb)

    def thick(self, x, py):
        return -self.deep(x, py) / 2

    def mid(self, x, py):
        return self.deep(x, py) / 2


# ------------------------------------------------------------------------------------------------
# The body
# ------------------------------------------------------------------------------------------------
def _face(m, ids, out_way, group):
    """A body face, turned so its normal points `out_way` (and kept from finish()'s turning)."""
    p = [np.array(m.verts[i]) for i in ids]
    nrm = sum((np.cross(p[k], p[(k + 1) % len(p)]) for k in range(len(p))), np.zeros(3))
    if np.dot(nrm, out_way) < 0:
        ids = ids[::-1]
    before = len(m.faces)
    m.face(list(ids), "body", group)
    if len(m.faces) > before:
        m.faces[-1]["oriented"] = True


def _ribs(sh):
    """Places along the whole outline for the rim (photo coordinates) and the way in at each: closer
    on the grips and round the corners, far apart along the middle's straight top and bottom."""
    half = catmull(sh.outline, per=40)
    seg = np.diff(half, axis=0)
    length = np.linalg.norm(seg, axis=1)
    ang = np.arctan2(seg[:, 1], seg[:, 0])
    picks = [0]
    acc_l = acc_a = 0.0
    for i in range(1, len(half) - 1):
        acc_l += length[i - 1]
        acc_a += abs((ang[i] - ang[i - 1] + math.pi) % (2 * math.pi) - math.pi)
        step = 30.0 if abs(half[i][0]) < 80 else 8.5
        if acc_l >= step or acc_a >= math.radians(17) or (acc_l >= 1.4 and acc_a >= math.radians(12)):
            picks.append(i)
            acc_l = acc_a = 0.0
    if len(half) - 1 - picks[-1] < 8:
        picks.pop()
    picks.append(len(half) - 1)
    right = half[picks]
    tangent = np.gradient(half, axis=0)[picks]
    tangent /= np.linalg.norm(tangent, axis=1)[:, None]
    inward = np.stack([-tangent[:, 1], tangent[:, 0]], axis=1)
    inward[0] = [0, 1]
    inward[-1] = [0, -1]
    pts = np.concatenate([right, np.stack([-right[-2:0:-1, 0], right[-2:0:-1, 1]], axis=1)])
    nin = np.concatenate([inward, np.stack([-inward[-2:0:-1, 0], inward[-2:0:-1, 1]], axis=1)])
    return pts, nin


def _screen_loop(half_w, top, bottom, r, sides=3):
    """A rounded rectangle (photo coordinates), clockwise as seen."""
    loop = []
    for cx, cy, a0 in ((half_w - r, top + r, 270), (half_w - r, bottom - r, 0), (-(half_w - r), bottom - r, 90),
                       (-(half_w - r), top + r, 180)):
        for k in range(sides + 1):
            a = math.radians(a0 + 90 * k / sides)
            loop.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return loop


def build_body(m, sh):
    """The face (flat, the screen's glass set SINK into it), the rim round the outline (its front
    rounded RF, its back rounded more on the grips) and the back (a field of points, closer on
    the grips)."""
    tm = sh.to_model
    pts, nin = _ribs(sh)
    n = len(pts)
    f_rows = [0.0, 0.3, 1.0]
    b_rows = [0.0, 0.14, 0.42, 1.0]
    front, back = [], []
    for i in range(n):
        p, k = pts[i], nin[i]
        rb = float(sh.r_back(p[0]))
        fi = [m.v(tm(*(p + k * f * RF), float(sh.front(*(p + k * f * RF), d=np.array(f * RF))))) for f in f_rows]
        bi = [m.v(tm(*(p + k * f * rb), float(sh.back(*(p + k * f * rb), d=np.array(f * rb))))) for f in b_rows]
        front.append(fi)
        back.append(bi)
    V = lambda i: np.array(m.verts[i])
    core = lambda i: tm(*(pts[i] + nin[i] * 14.0), float(sh.mid(*(pts[i] + nin[i] * 14.0))))
    for i in range(n):
        j = (i + 1) % n
        inside = (core(i) + core(j)) / 2
        for a in range(len(f_rows) - 1):
            q = [front[i][a], front[i][a + 1], front[j][a + 1], front[j][a]]
            _face(m, q, np.mean([V(c) for c in q], axis=0) - inside, "front")
        for a in range(len(b_rows) - 1):
            q = [back[i][a], back[i][a + 1], back[j][a + 1], back[j][a]]
            _face(m, q, np.mean([V(c) for c in q], axis=0) - inside, "back")
        q = [front[i][0], front[j][0], back[j][0], back[i][0]]
        out = -(nin[i] + nin[j]) / 2
        _face(m, q, np.array([out[0], -out[1], 0.0]), "wall")
    # The face inside its rim: flat, round the screen's hole.
    hole = _screen_loop(SCREEN[0], SCREEN[1], SCREEN[2], SCREEN[3])
    rim_in = [tuple(m.verts[front[i][-1]][:2]) for i in range(n)]
    ids = {}
    for i in range(n):
        ids[(round(rim_in[i][0], 3), round(rim_in[i][1], 3))] = front[i][-1]
    up_hole, down_hole = [], []
    for x, py in hole:
        a = m.v(tm(x, py, 0.0))
        up_hole.append(a)
        down_hole.append(m.v(tm(x, py, -SINK)))
        ids[(round(m.verts[a][0], 3), round(m.verts[a][1], 3))] = a
    face = Polygon(rim_in, [[tuple(m.verts[a][:2]) for a in up_hole]])
    for tri in shapely.constrained_delaunay_triangles(face).geoms:
        c = [ids.get((round(x, 3), round(y, 3))) for x, y in list(orient(tri).exterior.coords)[:3]]
        if None not in c and len(set(c)) == 3:
            _face(m, c, np.array([0.0, 0.0, 1.0]), "front")
    # The screen: its wall down from the face, and the glass.
    hx = np.mean([m.verts[a][0] for a in up_hole])
    hy = np.mean([m.verts[a][1] for a in up_hole])
    for k in range(len(hole)):
        k2 = (k + 1) % len(hole)
        q = [up_hole[k], up_hole[k2], down_hole[k2], down_hole[k]]
        mid = np.mean([V(c) for c in q], axis=0)
        _face(m, q, np.array([hx - mid[0], hy - mid[1], 0.0]), "screen")
    glass = Polygon([tuple(m.verts[a][:2]) for a in down_hole])
    low = {(round(m.verts[a][0], 3), round(m.verts[a][1], 3)): a for a in down_hole}
    for tri in shapely.constrained_delaunay_triangles(glass).geoms:
        c = [low.get((round(x, 3), round(y, 3))) for x, y in list(orient(tri).exterior.coords)[:3]]
        if None not in c and len(set(c)) == 3:
            _face(m, c, np.array([0.0, 0.0, 1.0]), "screen")
    # The back inside its rim: the rim's inner points and a field of points, closer where it curves.
    rim_b = [tuple(m.verts[back[i][-1]][:2]) for i in range(n)]
    loop = Polygon(rim_b)
    keep_off = loop.exterior
    field = []
    for x in list(np.arange(-150, -84, 6.5)) + [-60.0, -30.0, 0.0, 30.0, 60.0] + list(np.arange(84 + 6.5 * 0.5, 150, 6.5)):
        step = 18.0 if abs(x) < 80 else 7.0
        for y in np.arange(sh.y0 - 3.0, sh.y0 - 118.0, -step):
            q = Point(x, y)
            if loop.contains(q) and keep_off.distance(q) > 2.8:
                field.append((float(x), float(y)))
    where = {}
    for i in range(n):
        where[(round(rim_b[i][0], 3), round(rim_b[i][1], 3))] = back[i][-1]
    for x, y in field:
        where[(round(x, 3), round(y, 3))] = m.v(tm(x, sh.y0 - y, float(sh.back(x, sh.y0 - y))))
    tris = shapely.delaunay_triangles(MultiPoint(rim_b + field))
    inner = loop.buffer(1e-3)
    for tri in tris.geoms:
        if not inner.contains(tri.centroid):
            continue
        c = [where.get((round(x, 3), round(y, 3))) for x, y in list(tri.exterior.coords)[:3]]
        if None not in c and len(set(c)) == 3:
            _face(m, c, np.array([0.0, 0.0, -1.0]), "back")


# ------------------------------------------------------------------------------------------------
# The bumpers and triggers, as the Deck's: each top corner's bumper a slim bar along the top edge
# from over the stick round the corner, the trigger behind it over the grip's top and down its back;
# one shoulder between them, its inner side a shared curve (the bumper's inner end wider at the
# front, in to over the stick), the line between them aslant.
# ------------------------------------------------------------------------------------------------
EDGE = pad_shell.Edge(Shell())
OUTER = 13.0     # their outer end, down the side


def _x_on(s):
    return float(EDGE.at(s)[0][0])


class Bumper(pad_shell.EdgePiece):
    rows = [(-7.9, 0.15, "surface"), (-8.6, 0.7, "surface"), (-10.2, 0.9, "surface"), (-14.0, 0.9, "surface"),
            (-16.2, 0.9, "surface"), (-17.6, 0.9, "surface"), (-19.0, 0.9, "surface"), (-20.6, 0.8, "surface"),
            (-21.9, 0.25, "surface")]
    inner = [107.8, 107.1, 106.8, 106.9, 107.6, 111.0, 115.6, 118.1, 118.9]      # each row's inner end (x)
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.9, 0.96, 1.0]
    corner = 0.8
    core = (6.0, -13.0)

    def ends(self, r):
        return EDGE.at_x(self.inner[r]), EDGE.at_py(OUTER)

    def reach(self, c):
        # (Its rear edge on the slanted line to the trigger.)
        s_in, s_out = self.ends(len(self.rows) - 1)
        x = _x_on(s_in + (s_out - s_in) * c)
        z0, z1 = self.rows[0][0], self.rows[-1][0]
        return (split(x) + 0.3 - z0) / (z1 - z0)

    def drop(self, c):
        return min(1.0, 0.6 + 10.0 * c) * (1.0 - 0.4 * smoothstep(0.8, 1.0, c))


class Trigger(pad_shell.EdgePiece):
    """A thick cap over the grip's rounded top and back: from the slanted line behind the bumper
    round to the grip's back, its outer end round the side's back corner, a lip up its inner side."""
    rows = [(-22.6, 0.3, "surface"), (-23.4, 1.0, "surface"), (-25.0, 1.3, "surface"), (-27.5, 1.3, "surface"),
            (-30.0, 1.3, "surface"), (-32.0, 1.3, "surface"), (-33.6, 1.3, "surface"), (-34.8, 1.0, "surface"),
            (-35.4, 0.3, "surface")]
    inner = [119.5, 119.9, 120.8, 121.8, 122.8, 123.6, 124.6, 125.8, 127.0]
    face_rows = len(rows)
    cols = [0.0, 0.04, 0.12, 0.24, 0.38, 0.52, 0.66, 0.79, 0.9, 0.96, 1.0]
    corner = 0.0
    core = (9.0, -26.0)

    def ends(self, r):
        return EDGE.at_x(self.inner[r]), EDGE.at_py(OUTER)

    def fall(self, x):
        return split(abs(x)) - split(119.5)

    def reach(self, c):
        # (Seen from behind its lower edge nearly level: a little shorter at the inner end, where the
        # grip's back is deep, and round the corner.)
        return float(np.interp(c, [0.0, 0.15, 0.3, 0.45, 0.7, 1.0], [0.88, 0.93, 0.97, 1.0, 0.96, 0.85]))

    def drop(self, c):
        return float(np.interp(c, [0.0, 0.04, 0.12, 0.85, 1.0], [0.9, 1.25, 1.0, 1.0, 0.6]))


def shoulders(m, sh, bumper, trigger, hinge, trigger_axis):
    """pad_shell.edge_shoulders, but the trigger set aslant (its own `fall`) to meet the bumper's
    slanted rear edge, and the bumper not."""
    edge = pad_shell.Edge(sh)
    for side, b_name, t_name in ((1, "r1", "r2"), (-1, "l1", "l2")):
        rows = pad_shell.edge_piece(m, sh, edge, b_name, side, bumper, lambda x: 0.0)
        way = pad_shell.top_way(m, rows)
        pad_shell.rim_line(m, b_name, rows, way)
        mid = rows[len(rows) // 2][len(rows[0]) // 2]
        m.parts[b_name] = {"kind": "button", "pivot": m.verts[mid], "axis": way.tolist(), "anchor": m.verts[mid]}
        rows = pad_shell.edge_piece(m, sh, edge, t_name, side, trigger, trigger.fall)
        face_rows = rows[:trigger.face_rows]
        pad_shell.rim_line(m, t_name, face_rows, trigger_axis)
        c = np.mean(np.array([m.verts[i] for row in face_rows for i in row]), axis=0)
        s_in, s_out = trigger.ends(0)
        p, _ = edge.at((s_in + s_out) / 2)
        m.parts[t_name] = {"kind": "trigger", "pivot": [side * p[0], sh.y0 - (p[1] + hinge[0]), hinge[1] + trigger.fall(p[0])],
                           "axis": list(trigger_axis), "anchor": c.tolist()}


# ------------------------------------------------------------------------------------------------
# The controls and the body's details
# ------------------------------------------------------------------------------------------------
def top_line(m, sh, pts_xz, part="body", kind="detail", closed=True, lift=0.25):
    """A line on the top edge, seen from above: (x, z) points."""
    m.line([sh.to_model(x, -lift, z) for x, z in pts_xz], part, kind, [0.0, 1.0, 0.0], closed=closed)


def back_line(m, sh, pts2d, closed=False, lift=0.3):
    """A line lying on the back (seen from behind)."""
    p = [sh.to_model(x, py, float(sh.back(x, py)) - lift) for x, py in pts2d]
    x, py = np.mean(np.array(pts2d), axis=0)
    e = 0.6
    zx = float(sh.back(x + e, py) - sh.back(x - e, py)) / (2 * e)
    zy = float(sh.back(x, py - e) - sh.back(x, py + e)) / (2 * e)  # (model y is up)
    n = np.array([zx, zy, -1.0])
    m.line(p, "body", "detail", n / np.linalg.norm(n), closed=closed)


def rounded_rect(cx, cy, w, h, r, sides=3):
    return [(cx + x, cy + y) for x, y in _screen_loop(w / 2, -h / 2, h / 2, r, sides)]


def build_parts(m, sh):
    # The sticks: a dish round each, a domed boot, the cap with its dished top.
    for side, name in ((-1, "lstick"), (1, "rstick")):
        pad_shell.stick(m, sh, name, side * STICK[0], STICK[1], well=[(15.4, -0.5), (15.4, 0.3), (13.6, 0.7)],
                        stalk=[(10.0, 0.6), (7.6, 4.2), (5.4, 6.2)],
                        cap=[(8.6, 6.4), (10.15, 7.5), (10.15, 10.3), (9.3, 11.4), (6.2, 10.6)], rim=(9.3, 11.4))
    letters = pad_shell.LETTERS
    pad_shell.face_buttons(m, sh, FACE, FACE_OUT, FACE_D, {"triangle": letters["Y"], "circle": letters["B"], "cross": letters["A"],
                                                          "square": letters["X"]})
    pad_shell.dpad(m, sh, DPAD[0], DPAD[1], [(-3.75, 10.7), (3.75, 10.7), (3.75, 3.75), (0.0, 0.3), (-3.75, 3.75)],
                   arrow=((-1.3, 7.2), (0, 8.6), (1.3, 7.2), (-1.3, 7.2)), rise=(1.5, 2.0), sign_up=2.1)
    # View and Menu; the Steam button and the "..." button under the trackpads.
    for side, name in ((-1, "create"), (1, "options")):
        fr = frame_at(sh, side * SMALL[0], SMALL[1])
        m.prism(fr, [(pill(9.4, 4.0), -0.2), (pill(9.4, 4.0), 0.6), (scaled(pill(9.4, 4.0), 0.86), 0.9)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.0)
    for side, name in ((-1, "home"), (1, "mute")):
        fr = frame_at(sh, side * BIG[0], BIG[1])
        m.prism(fr, [(pill(17.0, 7.0), -0.2), (pill(17.0, 7.0), 0.7), (scaled(pill(17.0, 7.0), 0.92), 1.0)], name)
        m.parts[name] = part_of(fr, "button", anchor_up=1.1)
    o, u, v, n = frame_at(sh, BIG[0], BIG[1])
    for k in (-1, 0, 1):
        m.line([o + (k * 2.5 + a) * u + b * v + 1.05 * n for a, b in circle(0.7, 6) + [circle(0.7, 6)[0]]], "mute", "sign", n)
    o, u, v, n = frame_at(sh, -BIG[0], BIG[1])
    m.line([o + a * u + b * v + 1.05 * n for a, b in circle(2.0, 10) + [circle(2.0, 10)[0]]], "home", "sign", n)
    # The trackpads (both the one touchpad control): flat, a little proud of the face.
    for side in (-1, 1):
        loop = rounded_rect(side * PAD[0], PAD[1], PAD_SIDE, PAD_SIDE, PAD_R)
        fr = frame_at(sh, side * PAD[0], PAD[1])
        o, u, v, nn = fr
        ring = [(x - side * PAD[0], -(py - PAD[1])) for x, py in loop]
        m.prism(fr, [(ring, -0.2), (ring, 0.35)], "touchpad", top_line=True)
    m.parts["touchpad"] = part_of(frame_at(sh, PAD[0], PAD[1]), "button", anchor_up=0.4)
    # The power light, on the top edge by the power button.
    m.line([sh.to_model(LED[0] + a, -0.25, LED[1] + b) for a, b in circle(0.9, 8)], "light", "light", [0.0, 1.0, 0.0], closed=True)
    m.parts["light"] = {"kind": "none", "pivot": sh.to_model(LED[0], 0.0, LED[1]).tolist(), "axis": [0.0, 1.0, 0.0],
                        "anchor": sh.to_model(LED[0], -0.3, LED[1]).tolist()}
    # The body's details: the screen's picture, the speakers, the grips' seams, the top edge's
    # buttons and ports, the back buttons.
    draped(m, sh, rounded_rect(0.0, (ACTIVE[1] + ACTIVE[2]) / 2, 2 * ACTIVE[0], ACTIVE[2] - ACTIVE[1], 0.8, 1),
           "body", "detail", lift=0.05 - SINK, closed=True)
    for side in (-1, 1):
        for py, slots in GRILLE:
            for a, b in slots:
                draped(m, sh, pill_pts(side * (a + b) / 2, py, b - a, 1.5), "body", "detail", lift=0.15, closed=True)
        draped(m, sh, [(side * x, py) for x, py in catmull(GRIP_SEAM, per=3)], "body", "seam", lift=0.15)
    top_line(m, sh, [(POWER[0] + a, POWER[1] + b) for a, b in circle(3.2, 12)])
    top_line(m, sh, [(USB[0] + a, USB[1] + b) for a, b in pill(8.8, 3.2, 3)])
    top_line(m, sh, [((VENT[0] + VENT[1]) / 2 + a, VENT[2] + b) for a, b in pill(VENT[1] - VENT[0], 4.6, 3)])
    for x, z in (JACK, VOL_UP, VOL_DOWN):
        top_line(m, sh, [(x + a, z + b) for a, b in circle(2.8 if (x, z) == JACK else 3.3, 12)])
    for side in (-1, 1):
        for x, py in BACK_BUTTONS:
            back_line(m, sh, [(side * a, b) for a, b in rounded_rect(x, py, BACK_W, BACK_H, 2.5, 2)], closed=True)
        back_line(m, sh, [(side * x, py) for x, py in catmull(BACK_SEAM, per=3)])
        # The grip's seam carried on from the face over its side and round to the back.
        py = GRIP_SEAM[0][1]
        z_side = float(sh.back(149.0, py, d=np.array(0.0)))
        m.line([sh.to_model(side * 149.25, py, z) for z in np.linspace(-RF, z_side, 4)], "body", "seam", [side * 1.0, 0.0, 0.0])
        rb = float(sh.r_back(149.0))
        arc = [(149.0 - d, float(sh.back(149.0 - d, py, d=np.array(d)))) for d in np.linspace(0.0, rb, 7)]
        m.line([sh.to_model(side * (x + 0.25), py, z - 0.25) for x, z in arc], "body", "seam", [side * 0.7, 0.0, -0.7])


def pill_pts(cx, cy, w, h):
    return [(cx + a, cy + b) for a, b in pill(w, h, 3)]


def build():
    sh = Shell()
    m = Model("steamdeck")
    build_body(m, sh)
    build_parts(m, sh)
    shoulders(m, sh, Bumper(), Trigger(), hinge=(6.0, -24.0), trigger_axis=(0.0, 0.6, -0.8))
    return pad_shell.finish(m, sh, None)
