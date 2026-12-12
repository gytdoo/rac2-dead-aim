#!/usr/bin/env python3
"""What the menu's controller models share (tools/pad_*.py): a body made from its outline (a Shell)
and the pieces that go on one: sticks, face buttons, directional buttons, bumpers and triggers.

Measuring coordinates ("photo"): x right from the pad's middle, py DOWN from its top edge. The model's
are x right, y up (the shell's y0 - py), z toward the player (z = 0 is the face plate around the
buttons).
"""
import math

import numpy as np
import shapely
from shapely.geometry import Polygon
from shapely.geometry.polygon import orient

from pad_model import catmull, circle, mirror, scaled_about, smoothstep


class Shell:
    """The body: the outline (its right half, from the top's middle clockwise to the bottom's
    middle), and the surface's height in front of and behind each place in it. A pad gives `thick`,
    `round_r` and `mid` (and `belly`, if its back has one)."""

    y0 = 45.0                    # the outline's py at the model's y = 0
    box = (81.0, -1.0, 113.0)    # where the body can be: |x| under the first, py between the others
    face_side = 26.0             # the longest side of a triangle in the middle of the face (it is nearly flat there)

    def __init__(self, outline):
        self.outline = outline
        self.dense = catmull(mirror(outline), per=40, closed=True)  # (M, 2) photo coordinates

    def depth(self, pts):
        """How far inside the outline each (x, py) is (to the nearest point of the dense outline)."""
        p = np.atleast_2d(np.asarray(pts, dtype=float))
        return np.sqrt(((p[:, None, :] - self.dense[None, :, :]) ** 2).sum(axis=2)).min(axis=1)

    def thick(self, x, py):
        """Half the body's thickness."""
        raise NotImplementedError

    def round_r(self, py):
        """The edge's rounding."""
        raise NotImplementedError

    def mid(self, x, py):
        """The body's middle surface: z between its front and its back."""
        raise NotImplementedError

    def belly(self, x, py, prof):
        """What the back stands out by, past the front's own shape (`prof`: 0 at the edge to 1)."""
        return 0.0

    def _profile(self, x, py, d, r):
        x = np.asarray(x, dtype=float)
        py = np.asarray(py, dtype=float)
        if d is None:
            d = self.depth(np.stack([x.ravel(), py.ravel()], axis=1)).reshape(x.shape)
        if r is None:
            r = self.round_r(py)
        u = np.clip(d / r, 0, 1)
        return x, py, r, np.sqrt(np.clip(1 - (1 - u) ** 2, 0, 1))

    def front(self, x, py, d=None, r=None):
        x, py, r, prof = self._profile(x, py, d, r)
        return self.mid(x, py) + (self.thick(x, py) - r) + r * prof

    def back(self, x, py, d=None, r=None):
        x, py, r, prof = self._profile(x, py, d, r)
        belly = self.belly(x, py, prof)
        return self.mid(x, py) - (self.thick(x, py) - r) - r * prof - belly

    def normal(self, x, py):
        """The face's outward normal at (x, py), model coordinates."""
        e = 0.6
        zx = (self.front(x + e, py) - self.front(x - e, py)) / (2 * e)
        zy = (self.front(x, py - e) - self.front(x, py + e)) / (2 * e)  # model y is up
        n = np.array([-float(zx), -float(zy), 1.0])
        return n / np.linalg.norm(n)

    def inside(self, x, py, z):
        """Whether the point is in the body."""
        if not (abs(x) < self.box[0] and self.box[1] < py < self.box[2]):
            return False
        loop = self.dense
        # (Even-odd against the outline.)
        x0, y0 = loop[:, 0], loop[:, 1]
        x1, y1 = np.roll(x0, -1), np.roll(y0, -1)
        cross = ((y0 > py) != (y1 > py)) & (x < (x1 - x0) * (py - y0) / (y1 - y0 + 1e-12) + x0)
        if int(cross.sum()) % 2 == 0:
            return False
        return float(self.back(x, py)) <= z <= float(self.front(x, py))

    def to_model(self, x, py, z):
        return np.array([x, self.y0 - py, z], dtype=float)


def build_shell(m, sh):
    """The body's faces: a rounded rim along the outline, the rest of the front and the back inside it."""
    to_model = sh.to_model
    # The ribs: outline samples (denser where it turns), each with the way in.
    half = catmull(sh.outline, per=40)
    seg = np.diff(half, axis=0)
    length = np.linalg.norm(seg, axis=1)
    ang = np.arctan2(seg[:, 1], seg[:, 0])
    picks = [0]
    acc_l = acc_a = 0.0
    for i in range(1, len(half) - 1):
        acc_l += length[i - 1]
        acc_a += abs((ang[i] - ang[i - 1] + math.pi) % (2 * math.pi) - math.pi)
        if acc_l >= 9.5 or acc_a >= math.radians(17) or (acc_l >= 1.4 and acc_a >= math.radians(12)):
            picks.append(i)
            acc_l = acc_a = 0.0
    if len(half) - 1 - picks[-1] < 8:
        picks.pop()
    picks.append(len(half) - 1)
    right = half[picks]
    tangent = np.gradient(half, axis=0)[picks]
    tangent /= np.linalg.norm(tangent, axis=1)[:, None]
    inward = np.stack([-tangent[:, 1], tangent[:, 0]], axis=1)  # the loop runs clockwise as seen (y down)
    inward[0] = [0, 1]
    inward[-1] = [0, -1]
    pts = np.concatenate([right, np.stack([-right[-2:0:-1, 0], right[-2:0:-1, 1]], axis=1)])
    nin = np.concatenate([inward, np.stack([-inward[-2:0:-1, 0], inward[-2:0:-1, 1]], axis=1)])
    n = len(pts)
    # How far in each rib runs before it meets the middle (the outline is no longer nearest).
    reach = np.zeros(n)
    steps = np.arange(0.2, 60.0, 0.2)
    for i in range(n):
        q = pts[i][None, :] + nin[i][None, :] * steps[:, None]
        d = sh.depth(q)
        bad = np.where(d < steps - 0.25)[0]
        reach[i] = steps[bad[0] - 1] if len(bad) and bad[0] > 0 else (steps[-1] if not len(bad) else 0.2)
    r_edge = sh.round_r(pts[:, 1])
    fr = [0.0, 0.14, 0.42, 1.0]
    front, back = [], []
    for i in range(n):
        fi, bi = [], []
        for f in fr:
            d = min(f * r_edge[i], reach[i])
            q = pts[i] + nin[i] * d
            zf = float(sh.front(q[0], q[1], d=np.array(d), r=np.array(r_edge[i])))
            zb = float(sh.back(q[0], q[1], d=np.array(d), r=np.array(r_edge[i])))
            fi.append(m.v(to_model(q[0], q[1], zf)))
            bi.append(m.v(to_model(q[0], q[1], zb)))
        front.append(fi)
        back.append(bi)
    # The rounded rim: a band of faces between each rib and the next. Where ribs run into one another
    # (a narrow place, a tight turn) a face would fold or lie over one already there: left out, and
    # its place taken with the rest of the face below.
    xy = lambda i: tuple(m.verts[i][:2])
    covered = Polygon()
    for i in range(n):
        j = (i + 1) % n
        for k in range(len(fr) - 1):
            ring = [front[i][k], front[i][k + 1], front[j][k + 1], front[j][k]]
            ring = [v for c, v in enumerate(ring) if math.dist(xy(v), xy(ring[c - 1])) > 1e-6]
            quad = Polygon([xy(v) for v in ring]) if len(ring) >= 3 else None
            if quad is None or not quad.is_valid or quad.area < 1e-4 or quad.intersection(covered).area > 0.02 * quad.area:
                continue
            covered = covered.union(quad)
            m.face([front[i][k], front[i][k + 1], front[j][k + 1], front[j][k]], "body", "front")
            m.face([back[i][k], back[j][k], back[j][k + 1], back[i][k + 1]], "body", "back")
        m.face([front[i][0], front[j][0], back[j][0], back[i][0]], "body", "wall")
    # The rest of the face, inside the rim: triangles on the rim's own inner points, with points added
    # (and the triangles round them turned to the better diagonal) until none has a side over face_side.
    known = {}
    for i in range(n):
        for k in range(len(fr)):
            known.setdefault((round(xy(front[i][k])[0], 3), round(xy(front[i][k])[1], 3)), (front[i][k], back[i][k]))
    at, where = [], {}

    def point(x, y):
        key = (round(x, 3), round(y, 3))
        if key not in where:
            where[key] = len(at)
            at.append((x, y))
        return where[key]

    rest = Polygon([xy(front[i][0]) for i in range(n)]).buffer(0).difference(covered.buffer(1e-6))
    tris = []
    for piece in (rest.geoms if hasattr(rest, "geoms") else [rest]):
        if piece.area < 1e-4:
            continue
        for tri in shapely.constrained_delaunay_triangles(piece).geoms:
            c = [point(x, y) for x, y in list(orient(tri).exterior.coords)[:3]]
            if len(set(c)) == 3:
                tris.append(c)
    side = lambda a, b: math.dist(at[a], at[b])

    def sides():
        """Each side's triangles: (triangle, the corner across from the side)."""
        out = {}
        for ti, tri in enumerate(tris):
            for c in range(3):
                out.setdefault(frozenset((tri[c], tri[(c + 1) % 3])), []).append((ti, tri[(c + 2) % 3]))
        return out

    def turned(a, b, c):
        return (at[b][0] - at[a][0]) * (at[c][1] - at[a][1]) - (at[b][1] - at[a][1]) * (at[c][0] - at[a][0])

    for _ in range(4000):
        shared = sides()
        long = [(side(*e), tuple(e)) for e, on in shared.items() if len(on) == 2 and side(*e) > sh.face_side]
        if long:  # the longest side shared by two triangles: a point at its middle, each triangle in two
            a, b = max(long)[1]
            mid = point((at[a][0] + at[b][0]) / 2, (at[a][1] + at[b][1]) / 2)
            for ti, across in shared[frozenset((a, b))]:
                first = tris[ti].index(across)
                p0, p1, p2 = tris[ti][first], tris[ti][(first + 1) % 3], tris[ti][(first + 2) % 3]
                tris[ti] = [p0, p1, mid]
                tris.append([p0, mid, p2])
            continue
        flipped = False
        for e, on in shared.items():  # (Delaunay's rule: a side is turned when the corners across it see it too wide)
            if len(on) != 2:
                continue
            a, b = tuple(e)
            (t0, c), (t1, d) = on
            if turned(c, a, d) * turned(c, d, b) <= 1e-9:  # (the four corners must bulge, or the turned side leaves them)
                continue
            ang = lambda o, u, v: math.acos(max(-1.0, min(1.0, ((at[u][0] - at[o][0]) * (at[v][0] - at[o][0]) + (at[u][1] - at[o][1]) * (at[v][1] - at[o][1]))
                                                              / (side(o, u) * side(o, v)))))
            if ang(c, a, b) + ang(d, a, b) <= math.pi + 1e-6:
                continue
            new0, new1 = [c, a, d], [c, d, b]
            tris[t0] = new0 if turned(*new0) > 0 else new0[::-1]
            tris[t1] = new1 if turned(*new1) > 0 else new1[::-1]
            flipped = True
            break
        if not flipped:
            break
    made = {}
    for i, (x, y) in enumerate(at):
        made[i] = known.get((round(x, 3), round(y, 3))) or (m.v(to_model(x, sh.y0 - y, float(sh.front(x, sh.y0 - y)))),
                                                           m.v(to_model(x, sh.y0 - y, float(sh.back(x, sh.y0 - y)))))
    for tri in tris:
        m.face([made[c][0] for c in tri], "body", "front")
        m.face([made[c][1] for c in tri][::-1], "body", "back")


def frame_at(sh, x, py, lift=0.0, spin=0.0):
    """A place on the face: its origin and axes (u across, v up the pad, n out), model coordinates."""
    n = sh.normal(x, py)
    u = np.cross([0, 1, 0], n)
    u /= np.linalg.norm(u)
    v = np.cross(n, u)
    if spin:
        c, s = math.cos(spin), math.sin(spin)
        u, v = c * u + s * v, -s * u + c * v
    o = sh.to_model(x, py, float(sh.front(x, py))) + n * lift
    return o, u, v, n


def draped(m, sh, pts2d, part, kind, lift=0.25, closed=False):
    """A line lying on the face."""
    p = [sh.to_model(x, py, float(sh.front(x, py)) + lift) for x, py in pts2d]
    mid = pts2d[len(pts2d) // 2]
    m.line(p, part, kind, sh.normal(mid[0], mid[1]), closed=closed)


def part_of(frame, kind, anchor_up=0.0, pivot_down=0.0):
    o, u, v, n = frame
    return {"kind": kind, "pivot": (o - pivot_down * n).tolist(), "axis": n.tolist(), "anchor": (o + anchor_up * n).tolist()}


# ------------------------------------------------------------------------------------------------
# The pieces on the face
# ------------------------------------------------------------------------------------------------
def stick(m, sh, name, x, py, well, stalk, cap, rim):
    """A stick: a well in the face, the stalk, and the cap with its dished top. Each a list of
    (radius, height above the face) from its foot up; `rim`: the cap's edge, where the label points."""
    fr = frame_at(sh, x, py)
    m.prism(fr, [(circle(r, 16), h) for r, h in well], name, top_line=True, bottom_line=True, group=name + ".well", fixed=True)
    m.prism(fr, [(circle(r, 10), h) for r, h in stalk], name, top_line=False)
    m.prism(fr, [(circle(r, 16), h) for r, h in cap], name, top_line=True)
    o, u, v, n = fr
    m.line([o + a * u + b * v + rim[1] * n for a, b in circle(rim[0], 16)], name, "crease", n, closed=True)
    m.parts[name] = part_of(fr, "stick", anchor_up=rim[1], pivot_down=5.0)


# The face buttons' signs, each a list of strokes within a button (millimeters): the four shapes, and
# the letters of a lettered pad.
SHAPES = {
    "triangle": [[(3.2 * math.cos(math.radians(a)), 3.2 * math.sin(math.radians(a)) - 0.4) for a in (90, 210, 330, 90)]],
    "circle": [circle(2.9, 14) + [circle(2.9, 14)[0]]],
    "cross": [[(-2.5, -2.5), (2.5, 2.5)], [(-2.5, 2.5), (2.5, -2.5)]],
    "square": [[(-2.5, -2.5), (2.5, -2.5), (2.5, 2.5), (-2.5, 2.5), (-2.5, -2.5)]],
}
LETTERS = {
    "A": [[(-2.2, -2.7), (0.0, 2.7), (2.2, -2.7)], [(-1.35, -0.8), (1.35, -0.8)]],
    "B": [[(-1.7, -2.7), (-1.7, 2.7), (0.5, 2.7), (1.4, 2.1), (1.4, 0.7), (0.5, 0.1), (-1.7, 0.1)],
          [(0.5, 0.1), (1.8, -0.6), (1.8, -2.0), (0.8, -2.7), (-1.7, -2.7)]],
    "X": [[(-2.1, -2.7), (2.1, 2.7)], [(-2.1, 2.7), (2.1, -2.7)]],
    "Y": [[(-2.2, 2.7), (0.0, 0.0), (2.2, 2.7)], [(0.0, 0.0), (0.0, -2.7)]],
}
# Where each control's button is among the four: (across, down) from their middle.
FACE_PLACES = {"triangle": (0, -1), "circle": (1, 0), "cross": (0, 1), "square": (-1, 0)}


def face_buttons(m, sh, middle, out, d, signs, sides=14):
    """The four face buttons, `out` from their middle, each `d` across, with its sign."""
    for name, (dx, dy) in FACE_PLACES.items():
        fr = frame_at(sh, middle[0] + dx * out, middle[1] + dy * out)
        r = d / 2
        m.prism(fr, [(circle(r, sides), -0.3), (circle(r, sides), 1.3), (circle(r - 0.7, sides), 1.9)], name, bottom_line=True)
        o, u, v, n = fr
        for stroke in signs[name]:
            m.line([o + a * u + b * v + 2.0 * n for a, b in stroke], name, "sign", n)
        m.parts[name] = part_of(fr, "button", anchor_up=2.0)


def dpad(m, sh, x, py, arm, arrow=((-1.5, 9.4), (0, 11.0), (1.5, 9.4), (-1.5, 9.4)), rise=(1.1, 1.6), sign_up=1.7):
    """The directional buttons: `arm` (the upper one's outline, from their middle) turned to each
    way, a little arrow on it (`sign_up` above the face); `rise`: its edge's and its top's height."""
    for name, turn in (("dup", 0), ("dright", -90), ("ddown", 180), ("dleft", 90)):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        poly = [(a * c - b * s, a * s + b * c) for a, b in arm]
        fr = frame_at(sh, x, py)
        m.prism(fr, [(poly, -0.3), (poly, rise[0]), (scaled_about(poly, 0.9), rise[1])], name, bottom_line=True)
        o, u, v, n = fr
        m.line([o + (a * c - b * s) * u + (a * s + b * c) * v + sign_up * n for a, b in arrow], name, "sign", n)
        mid = np.mean(np.array(poly), axis=0)
        m.parts[name] = {"kind": "button", "pivot": o.tolist(), "axis": n.tolist(),
                         "anchor": (o + mid[0] * u + mid[1] * v + rise[1] * n).tolist()}


# ------------------------------------------------------------------------------------------------
# The bumpers and the triggers
# ------------------------------------------------------------------------------------------------
class Shoulders:
    """How a pad's bumpers (along the top corners) and triggers (behind them) are made. Millimeters;
    z toward the player, `up`: above the body's top edge."""

    cx, half = 51.8, 10.3                    # the bumper's middle and half its width
    t_cx, t_half = None, None                # the trigger's (the bumper's own, unless given)
    cols = [-1.0, -0.62, 0.0, 0.62, 1.0]     # their columns, across
    seam_z, seam_up = -14.4, 1.3             # the trigger's front edge: where, and how far above the body's top edge
    side_fall = 0.7                          # their side edges rounded over: this much lower there
    # The bumper's rows: (how far from its front edge to its rear, how far above the body).
    b_rows = [(0.0, 0.55), (0.1, 1.2), (0.36, 1.5), (0.7, 1.45), (1.0, None)]  # (None: the seam's)
    b_front, b_gap = -4.0, 0.45              # its front edge; its rear edge this far short of the seam
    corner = 2.6                             # their corners rounded in plan by this
    # The trigger, (z, up) along its middle: the finger's face, round the lip, then down its rear
    # face, whose foot is rounded (lowest in the middle).
    face_prof = [(None, None), (-18.5, 1.0), (-22.5, 1.0), (-26.5, 1.4), (-30.0, 2.2), (-32.6, 3.1)]  # (None: the seam)
    lip_prof = [(-33.9, 2.8), (-34.3, 1.4)]
    rear_prof = [(-34.3, 1.4), (-33.7, -1.5), (-32.4, -5.5), (-30.9, -9.5), (-29.6, -12.5)]
    widen = 0.07                             # the trigger wider at its lip by this share
    core = (12.0, -22.0)                     # a place inside the body under them: (below the top edge, z)
    core_py = 15.0                           # (the same, as the outline's py, for telling a trigger's outside)
    axis = [0.0, 0.94, -0.34]                # the way the trigger's paddle faces
    hinge, pivot_z = 3.5, -15.5              # the trigger's hinge: below the top edge, and its z
    top_to = 75.0                            # the outline's top edge is read as far out as this
    domed = False                            # the face falls away toward the pad's sides, and they go with it


def shoulders(m, sh, spec):
    """The bumpers along the top corners and the triggers behind them."""
    to_model = sh.to_model
    # The top edge: how far down the outline is at each x.
    top = catmull(sh.outline, per=40)
    top = top[:int(np.argmax(top[:, 0] > spec.top_to))]
    top_x, top_py = top[:, 0], top[:, 1]

    def body_top(x, z):
        """The body's surface over its top edge at (x, z), seen from above: how far down it is (as
        the outline's y), and its slope there toward the face (down per unit of z)."""
        def down(zz):
            lo = float(np.interp(abs(x), top_x, top_py)) - 1.0
            hi = lo
            while not sh.inside(x, hi, zz):
                lo, hi = hi, hi + 0.5
            for _ in range(24):
                mid = (lo + hi) / 2
                lo, hi = (lo, mid) if sh.inside(x, mid, zz) else (mid, hi)
            return hi
        return down(z), (down(z + 0.3) - down(z - 0.3)) / 0.6

    fall = (lambda x: float(sh.mid(x, 0.0) - sh.mid(0.0, 0.0))) if spec.domed else (lambda x: 0.0)
    cols = spec.cols
    last, mid_col = len(cols) - 1, len(cols) // 2
    seam_z, seam_up = spec.seam_z, spec.seam_up
    for side, bumper, trigger in ((1, "r1", "r2"), (-1, "l1", "l2")):
        # The bumper and the trigger: one strip over the top corner, the bumper its front part and
        # the trigger the rest, a seam between them: the bumper's rear edge level with the trigger's
        # front.
        cx, half = side * spec.cx, spec.half
        side_drop = lambda c: spec.side_fall / seam_up * abs(c) ** 3  # (their side edges rounded over: this part lower)

        # The bumper: from the seam forward over the top edge's rounding, its front corners rounded
        # in plan, a wall down into the body all round.
        b_rows = [(u, seam_up if h is None else h) for u, h in spec.b_rows]
        b_front, b_rear = spec.b_front, seam_z + spec.b_gap
        outer, inner = [], []
        for u, h in b_rows:
            row_o, row_i = [], []
            for c in cols:
                x = cx + side * c * half
                z = b_front - spec.corner * abs(c) ** 4 + (b_rear - (b_front - spec.corner * abs(c) ** 4)) * u + fall(x)
                py, slope = body_top(x, z)
                lift = h * (1.0 - side_drop(c)) / math.hypot(1.0, slope)
                row_o.append(m.v(to_model(x, py - lift, z + lift * slope)))
                row_i.append(m.v(to_model(x, py + 1.1, z)))
            outer.append(row_o)
            inner.append(row_i)
        for a_ in range(len(outer) - 1):
            for k in range(last):
                m.face([outer[a_][k], outer[a_][k + 1], outer[a_ + 1][k + 1], outer[a_ + 1][k]], bumper, bumper + ".top")
            for k in (0, last):
                m.face([outer[a_][k], outer[a_ + 1][k], inner[a_ + 1][k], inner[a_][k]], bumper, bumper + ".side")
        for row in (0, len(outer) - 1):
            for k in range(last):
                m.face([outer[row][k], outer[row][k + 1], inner[row][k + 1], inner[row][k]], bumper, bumper + ".side")
        rim = [m.verts[c] for c in outer[0]] + [m.verts[r[-1]] for r in outer] + [m.verts[c] for c in reversed(outer[-1])] \
            + [m.verts[r[0]] for r in reversed(outer)]
        mid_row = outer[2]
        out = np.cross(np.array(m.verts[outer[3][mid_col]]) - np.array(m.verts[outer[1][mid_col]]),
                       np.array(m.verts[mid_row[mid_col + 1]]) - np.array(m.verts[mid_row[mid_col - 1]]))
        out = out / np.linalg.norm(out) * (1.0 if out[1] > 0 else -1.0)  # the way its top faces (up, mostly)
        m.line(rim, bumper, "crease", out, closed=True)
        py, _ = body_top(cx, (b_front + b_rear) / 2 + fall(cx))
        m.parts[bumper] = {"kind": "button", "pivot": to_model(cx, py, (b_front + b_rear) / 2 + fall(cx)).tolist(), "axis": out.tolist(),
                           "anchor": m.verts[mid_row[mid_col]]}
        # The trigger: a paddle along the top edge behind the bumper, following the corner's slope;
        # its far end a lip turned up past the body's back, and under the lip its rear face running
        # down into the back. Standing out of the body: its sides run in to the body's own surface.
        if spec.t_cx is not None:
            cx, half = side * spec.t_cx, spec.t_half
        face_prof = [(seam_z if z is None else z, seam_up if up is None else up) for z, up in spec.face_prof]
        rear_prof = np.array(spec.rear_prof)
        rear_s = np.linspace(0.0, 1.0, len(rear_prof))
        rows = [("face", q) for q in face_prof] + [("lip", q) for q in spec.lip_prof] + [("rear", s) for s in (0.34, 0.67, 1.0)]
        lip_row = len(face_prof) + 1  # the lip's rear edge
        outer, inner = [], []
        for j, (kind, q) in enumerate(rows):
            along = min(j / lip_row, 1.0)
            w = half * (1.0 + spec.widen * along)
            lip = float(smoothstep(0.55, 1.0, along)) * (1.0 if kind != "rear" else 0.6)
            row_o, row_i = [], []
            for c in cols:
                x = cx + side * c * w
                top = float(np.interp(abs(x), top_x, top_py))
                if kind == "rear":
                    s = q * (1.0 - 0.42 * abs(c) ** 2.5)
                    z, up = (float(np.interp(s, rear_s, rear_prof[:, k])) for k in (0, 1))
                else:
                    z, up = q
                # (Its side edges rounded over; the lip's corners rounded in plan.)
                py = top - up + spec.side_fall * abs(c) ** 3  # (as side_drop at the seam)
                zc = z + spec.corner * lip * abs(c) ** 4 + fall(x)
                core = np.array([top + spec.core[0], spec.core[1] + fall(x)])  # (py, z) inside the body
                to_core = core - np.array([py, zc])
                reach = float(np.linalg.norm(to_core))
                to_core = to_core / reach
                t = 0.0
                while t < reach and not sh.inside(x, py + to_core[0] * t, zc + to_core[1] * t):
                    t += 0.4
                t = min(t + 0.6, reach)
                row_o.append(m.v(to_model(x, py, zc)))
                row_i.append(m.v(to_model(x, py + to_core[0] * t, zc + to_core[1] * t)))
            outer.append(row_o)
            inner.append(row_i)
        for a_ in range(len(outer) - 1):
            for k in range(last):
                m.face([outer[a_][k], outer[a_][k + 1], outer[a_ + 1][k + 1], outer[a_ + 1][k]], trigger, trigger + ".top")
            for k in (0, last):
                m.face([outer[a_][k], outer[a_ + 1][k], inner[a_ + 1][k], inner[a_][k]], trigger, trigger + ".side")
        for row in (0, len(outer) - 1):
            for k in range(last):
                m.face([outer[row][k], outer[row][k + 1], inner[row][k + 1], inner[row][k]], trigger, trigger + ".side")
        face_rows = outer[:lip_row + 1]
        rim = [m.verts[c] for c in face_rows[0]] + [m.verts[r[-1]] for r in face_rows] + [m.verts[c] for c in reversed(face_rows[-1])] \
            + [m.verts[r[0]] for r in reversed(face_rows)]
        axis = list(spec.axis)  # the piece is on the eye's side when that looks at it
        m.line(rim, trigger, "crease", axis, closed=True)
        c = np.mean(np.array([m.verts[i] for row in face_rows for i in row]), axis=0)
        hinge = float(np.interp(abs(cx), top_x, top_py)) + spec.hinge
        m.parts[trigger] = {"kind": "trigger", "pivot": [cx, sh.y0 - hinge, spec.pivot_z + fall(cx)], "axis": axis, "anchor": c.tolist()}


# ------------------------------------------------------------------------------------------------
# Bumpers and triggers that run along the outline (round the top corner, where a pad's do)
# ------------------------------------------------------------------------------------------------
class Edge:
    """The outline's right half as a path from the top's middle: a place on it by its length along
    it (millimeters), with the way out of the body there (photo coordinates)."""

    def __init__(self, sh):
        half = catmull(sh.outline, per=40)
        keep = [0] + [i for i in range(1, len(half)) if math.dist(half[i], half[i - 1]) > 1e-6]
        self.p = half[keep]
        self.s = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(self.p, axis=0), axis=1))])
        t = np.gradient(self.p, axis=0)
        t /= np.linalg.norm(t, axis=1)[:, None]
        self.n = np.stack([t[:, 1], -t[:, 0]], axis=1)  # (clockwise as seen, py down: out is to the left of the way)

    def at(self, s):
        p = np.array([np.interp(s, self.s, self.p[:, k]) for k in (0, 1)])
        n = np.array([np.interp(s, self.s, self.n[:, k]) for k in (0, 1)])
        return p, n / np.linalg.norm(n)

    def at_x(self, x):
        """Where the top edge is `x` across."""
        i = int(np.argmax(self.p[:, 0] >= x))
        return float(np.interp(x, self.p[i - 1:i + 1, 0], self.s[i - 1:i + 1]))

    def at_py(self, py):
        """Where the side (past the top corner) is `py` down."""
        i = int(np.argmax((self.p[:, 1] >= py) & (self.p[:, 0] > 20)))
        return float(np.interp(py, self.p[i - 1:i + 1, 1], self.s[i - 1:i + 1]))


def surface_in(sh, p, n, z):
    """How far in from the outline at `p` (along -n) the body's surface is at depth z."""
    d = 0.0
    while d < 25.0 and not sh.inside(*(p - n * d), z):
        d += 0.25
    lo, hi = max(d - 0.25, 0.0), d
    for _ in range(16):
        mid = (lo + hi) / 2
        lo, hi = (lo, mid) if sh.inside(*(p - n * mid), z) else (mid, hi)
    return hi


class EdgePiece:
    """A bumper or a trigger as a sheet along the outline: `rows` from its front to its rear, each
    (z, out, on): `out` millimeters out from the body's surface there ("surface") or from the outline
    ("outline": a trigger's finger face, past the body's back), or ("down") that far straight down
    from the last row that was not, its rear face hanging behind the body; `ends(row)` gives each
    row's two ends as lengths along the outline (the inner end first), so an end can run aslant (a
    hanging row's are its lip's); `cols` are the places across, 0 at the inner end to 1 at the outer.
    `drop(c)`: how much of its height a place across keeps (ends rounded over or tapered); `foot(c)`:
    how much of the hang (its foot rounded); `flare`: the hanging face's outer side follows the body's
    side out this much as it widens below; `corner`: the front and rear rows' ends rounded in plan by
    this; `core`: (in from the outline, z) a place inside the body under it."""

    rows = []
    cols = [0.0, 0.05, 0.14, 0.27, 0.42, 0.58, 0.73, 0.86, 0.95, 1.0]
    corner = 1.6
    core = (12.0, -22.0)
    flare = 0.0

    def ends(self, r):
        raise NotImplementedError

    def drop(self, c):
        return 1.0

    def foot(self, c):
        return 1.0 - 0.4 * abs(2 * c - 1) ** 2.5

    def reach(self, c):
        """How much of its depth behind its first row a place across keeps: its rear end rounded in
        plan (a trigger's tip, round at the outer side)."""
        return 1.0

    def core_z(self, c):
        """The z of `core` at a place across (a piece drawn in at one end keeps its inside under it)."""
        return self.core[1]


def edge_piece(m, sh, edge, part, side, spec, fall):
    """The piece's faces (its top, and walls down into the body all round) and the crease round its
    top; each face turned outward as it is made. Returns its top's vertices (rows x cols)."""
    to_model = sh.to_model
    outer, inner = [], []
    last_row = len(spec.rows) - 1
    lip = []
    z_first = spec.rows[0][0]
    for r, (z0, out, on) in enumerate(spec.rows):
        s_in, s_out = spec.ends(r)
        row_o, row_i = [], []
        for k, c in enumerate(spec.cols):
            if on == "down":
                p, n, above = lip[k]
                at = above + [0.0, out * spec.foot(c) * spec.reach(c)]
                if spec.flare and above[1] > 4.0:  # (the outer side out with the body's, below)
                    wide = lambda py: edge.at(edge.at_py(py))[0][0]
                    at[0] += side * spec.flare * c ** 2 * (wide(at[1]) - wide(above[1]))
            else:
                p, n = edge.at(s_in + (s_out - s_in) * c)
                p, n = p * [side, 1], n * [side, 1]
            end = abs(2 * c - 1) ** 4  # (0 in the middle, 1 at an end)
            z = z_first + (z0 - z_first) * spec.reach(c) + fall(p[0]) + (spec.corner * end if r == 0 else -spec.corner * end if r == last_row and on == "surface" else 0.0)
            if on != "down":
                h = out * spec.drop(c)
                at = p + n * (h - surface_in(sh, p, n, z)) if on == "surface" else p + n * h
                if len(lip) <= k:
                    lip.append(None)
                lip[k] = (p, n, at)
            core = np.array([*(p - n * spec.core[0]), spec.core_z(c) + fall(p[0])])
            here = np.array([at[0], at[1], z])
            way = core - here
            reach = float(np.linalg.norm(way))
            way /= reach
            t = 0.0
            while t < reach and not sh.inside(*(here + way * t)):
                t += 0.4
            t = min(t + 0.6, reach)
            row_o.append(m.v(to_model(*here)))
            row_i.append(m.v(to_model(*(here + way * t))))
        outer.append(row_o)
        inner.append(row_i)
    V = lambda i: np.array(m.verts[i])

    def face(ids, out_way, group):
        """A face, turned so its normal points `out_way`."""
        p = [V(i) for i in ids]
        nrm = sum((np.cross(p[k], p[(k + 1) % len(p)]) for k in range(len(p))), np.zeros(3))
        if np.dot(nrm, out_way) < 0:
            ids = ids[::-1]
        before = len(m.faces)
        m.face(ids, part, group)
        if len(m.faces) > before:
            m.faces[-1]["oriented"] = True

    rows_n, cols_n = len(outer), len(spec.cols)
    mean = lambda ids: np.mean([V(i) for i in ids], axis=0)
    for a in range(rows_n - 1):
        for k in range(cols_n - 1):
            q = [outer[a][k], outer[a][k + 1], outer[a + 1][k + 1], outer[a + 1][k]]
            face(q, mean(q) - mean([inner[a][k], inner[a][k + 1], inner[a + 1][k + 1], inner[a + 1][k]]), part + ".top")
        for k, nb in ((0, 1), (cols_n - 1, cols_n - 2)):
            q = [outer[a][k], outer[a + 1][k], inner[a + 1][k], inner[a][k]]
            face(q, mean(q) - mean([outer[a][nb], outer[a + 1][nb], inner[a + 1][nb], inner[a][nb]]), part + ".side")
    for row, nb in ((0, 1), (rows_n - 1, rows_n - 2)):
        for k in range(cols_n - 1):
            q = [outer[row][k], outer[row][k + 1], inner[row][k + 1], inner[row][k]]
            face(q, mean(q) - mean([outer[nb][k], outer[nb][k + 1], inner[nb][k + 1], inner[nb][k]]), part + ".side")
    return outer


def rim_line(m, part, rows, way):
    """The crease round a piece's top (its first and last rows, and its ends between)."""
    rim = [m.verts[c] for c in rows[0]] + [m.verts[r[-1]] for r in rows] + [m.verts[c] for c in reversed(rows[-1])] \
        + [m.verts[r[0]] for r in reversed(rows)]
    m.line(rim, part, "crease", way, closed=True)


def top_way(m, rows):
    """The way the middle of a piece's top faces."""
    r, c = len(rows) // 2, len(rows[0]) // 2
    a = np.cross(np.array(m.verts[rows[r + 1][c]]) - np.array(m.verts[rows[r - 1][c]]),
                 np.array(m.verts[rows[r][c + 1]]) - np.array(m.verts[rows[r][c - 1]]))
    a /= np.linalg.norm(a)
    return a if a[1] > 0 else -a


def edge_shoulders(m, sh, bumper_spec, trigger_spec, hinge, trigger_axis, domed=True):
    """The bumpers and the triggers of a pad whose shoulders follow its outline round the corner.
    `hinge`: (below the top edge, z) of the trigger's hinge, at its middle across."""
    edge = Edge(sh)
    fall = (lambda x: float(sh.mid(x, 0.0) - sh.mid(0.0, 0.0))) if domed else (lambda x: 0.0)
    for side, bumper, trigger in ((1, "r1", "r2"), (-1, "l1", "l2")):
        rows = edge_piece(m, sh, edge, bumper, side, bumper_spec, fall)
        way = top_way(m, rows)
        rim_line(m, bumper, rows, way)
        mid = rows[len(rows) // 2][len(rows[0]) // 2]
        m.parts[bumper] = {"kind": "button", "pivot": m.verts[mid], "axis": way.tolist(), "anchor": m.verts[mid]}
        rows = edge_piece(m, sh, edge, trigger, side, trigger_spec, fall)
        face_rows = rows[:trigger_spec.face_rows]
        rim_line(m, trigger, face_rows, trigger_axis)
        c = np.mean(np.array([m.verts[i] for row in face_rows for i in row]), axis=0)
        s_in, s_out = trigger_spec.ends(0)
        p, _ = edge.at((s_in + s_out) / 2)
        m.parts[trigger] = {"kind": "trigger", "pivot": [side * p[0], sh.y0 - (p[1] + hinge[0]), hinge[1] + fall(p[0])],
                            "axis": list(trigger_axis), "anchor": c.tolist()}


def finish(m, sh, spec):
    """Every face turned counter-clockwise seen from outside."""
    verts = np.array(m.verts)
    middle = {}
    for f in m.faces:
        middle.setdefault((f["part"], f["fixed"]), []).extend(f["v"])
    middle = {k: verts[v].mean(axis=0) for k, v in middle.items()}

    def outward(f, mid, nrm):
        if f.get("oriented"):
            return None
        if f["part"] == "body":
            if f["group"] == "wall":
                return None
            # From the shell's own mid-surface under the face, not the whole pad's middle.
            return np.array([0.0, 0.0, mid[2] - float(sh.mid(mid[0], sh.y0 - mid[1]))])
        c = middle[(f["part"], f["fixed"])]
        if f["part"] in ("l1", "r1"):  # (a low cushion: from well under it)
            return mid - (c - 8.0 * np.array(m.parts[f["part"]]["axis"]))
        if f["part"] in ("l2", "r2"):
            if f["group"].endswith(".side") and abs(nrm[0]) > max(abs(nrm[1]), abs(nrm[2])):
                return np.array([mid[0] - c[0], 0.0, 0.0])
            return mid - np.array([c[0], sh.y0 - spec.core_py, spec.core[1]])
        return mid - c
    m.orient(outward)
    return m
