#!/usr/bin/env python3
"""What the menu's controller models are built with (tools/pad_*.py) and how they are written out
(tools/make_pads.py): a Model of vertices, faces, feature lines and parts, in millimeters.

Model coordinates: x right, y up, z toward the player (the face plate looks along +z).
A face is a polygon, counter-clockwise seen from outside. A line is a polyline drawn on the model,
with the normal it is seen from (hidden when that looks away). A part is a control (a button, a
stick, a trigger): its faces and lines move and light together.
"""
import math

import numpy as np

# The controls every model names its parts by (src/parts/menu_pad.ipp has the same list).
CONTROLS = ["body", "l1", "l2", "r1", "r2", "triangle", "circle", "cross", "square", "dup", "dright", "ddown", "dleft",
            "lstick", "rstick", "touchpad", "create", "options", "home", "mute", "light"]
KINDS = {"none": 0, "button": 1, "stick": 2, "trigger": 3}
LINE_KINDS = ["crease", "sign", "seam", "detail", "foot", "light"]


def smoothstep(a, b, v):
    u = np.clip((np.asarray(v, dtype=float) - a) / (b - a), 0.0, 1.0)
    return u * u * (3 - 2 * u)


def catmull(points, per=24, closed=False):
    """A smooth curve through the points (centripetal Catmull-Rom), `per` steps a span."""
    p = np.asarray(points, dtype=float)
    n = len(p)
    idx = (lambda i: i % n) if closed else (lambda i: min(max(i, 0), n - 1))
    out = []
    spans = n if closed else n - 1
    for i in range(spans):
        p0, p1, p2, p3 = p[idx(i - 1)], p[idx(i)], p[idx(i + 1)], p[idx(i + 2)]
        t0 = 0.0
        t1 = t0 + max(np.linalg.norm(p1 - p0), 1e-6) ** 0.5
        t2 = t1 + max(np.linalg.norm(p2 - p1), 1e-6) ** 0.5
        t3 = t2 + max(np.linalg.norm(p3 - p2), 1e-6) ** 0.5
        for j in range(per):
            t = t1 + (t2 - t1) * j / per
            a1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            a2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            a3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2
            b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
            out.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
    if not closed:
        out.append(p[-1])
    return np.array(out)


def mirror(points):
    """A right half (first and last on the middle line) made whole: a closed loop."""
    p = list(points)
    return p + [(-x, y) for x, y in reversed(p[1:-1])]


def circle(r, sides=14, phase=0.0):
    return [(r * math.cos(phase + 2 * math.pi * k / sides), r * math.sin(phase + 2 * math.pi * k / sides)) for k in range(sides)]


def pill(w, h, sides=5):
    """A stadium, w across and h tall."""
    r = min(w, h) / 2
    out = []
    if h >= w:
        c = h / 2 - r
        for k in range(sides + 1):
            a = math.pi * k / sides
            out.append((r * math.cos(a), c + r * math.sin(a)))
        for k in range(sides + 1):
            a = math.pi + math.pi * k / sides
            out.append((r * math.cos(a), -c + r * math.sin(a)))
    else:
        c = w / 2 - r
        for k in range(sides + 1):
            a = -math.pi / 2 + math.pi * k / sides
            out.append((c + r * math.cos(a), r * math.sin(a)))
        for k in range(sides + 1):
            a = math.pi / 2 + math.pi * k / sides
            out.append((-c + r * math.cos(a), r * math.sin(a)))
    return out


def scaled(poly, k):
    return [(a * k, b * k) for a, b in poly]


def scaled_about(poly, k):
    c = np.mean(np.array(poly), axis=0)
    return [(c[0] + (a - c[0]) * k, c[1] + (b - c[1]) * k) for a, b in poly]


class Model:
    def __init__(self, name):
        self.name = name
        self.verts = []
        self.faces = []   # dict(v=[...], part=control, group=name, fixed=bool)
        self.lines = []   # dict(p=[[x,y,z]...], n=[nx,ny,nz] or None, part=control, kind=str, closed=bool, fixed=bool)
        self.parts = {}   # control -> dict(kind, pivot, axis, anchor)
        # Parts of its own after the controls, by name (a keyboard's keys, "KeyW"; a mouse's buttons,
        # "MouseLeft": OpenRAC's names for them), in the order they are written.
        self.extra = []

    def part(self, name, kind, pivot, axis, anchor):
        """A part (a control's, or one of its own: added to `extra`)."""
        if name not in CONTROLS and name not in self.extra:
            self.extra.append(name)
        self.parts[name] = {"kind": kind, "pivot": list(pivot), "axis": list(axis), "anchor": list(anchor)}

    def index(self, name):
        return CONTROLS.index(name) if name in CONTROLS else len(CONTROLS) + self.extra.index(name)

    def v(self, p):
        self.verts.append([float(p[0]), float(p[1]), float(p[2])])
        return len(self.verts) - 1

    def face(self, idx, part, group=None, fixed=False):
        """`fixed`: a piece that goes with the part's place on the pad but neither moves nor lights
        with it (a stick's well)."""
        idx = [i for k, i in enumerate(idx) if i != idx[k - 1]]
        if len(idx) < 3:
            return
        p = np.array([self.verts[i] for i in idx])
        n = np.zeros(3)
        for k in range(len(p)):
            n += np.cross(p[k], p[(k + 1) % len(p)])
        if np.linalg.norm(n) < 0.02:
            return
        self.faces.append({"v": idx, "part": part, "group": group or part, "fixed": fixed})

    def line(self, pts, part, kind="crease", n=None, closed=False, fixed=False):
        self.lines.append({"p": [list(map(float, q)) for q in pts], "n": None if n is None else list(map(float, n)),
                           "part": part, "kind": kind, "closed": closed, "fixed": fixed})

    def prism(self, frame, rings, part, top_line=True, bottom_line=False, group=None, fixed=False):
        """Stacked outlines about a frame (origin, u, v, n): rings = [(poly2d, h), ...] bottom to
        top, closed by a top cap."""
        o, u, v, n = frame
        group = group or part
        idx = [[self.v(o + a * u + b * v + h * n) for a, b in poly] for poly, h in rings]
        cnt = len(idx[0])
        for r in range(len(idx) - 1):
            for k in range(cnt):
                k2 = (k + 1) % cnt
                self.face([idx[r][k], idx[r][k2], idx[r + 1][k2], idx[r + 1][k]], part, group + ".side", fixed)
        self.face(idx[-1], part, group + ".top", fixed)
        if top_line:
            self.line([self.verts[i] for i in idx[-1]], part, "crease", n, closed=True, fixed=fixed)
        if bottom_line:
            self.line([self.verts[i] for i in idx[0]], part, "foot", n, closed=True, fixed=fixed)
        return idx

    def orient(self, reference):
        """Every face counter-clockwise seen from outside: `reference(face, middle, normal)` gives
        a direction that points out of the model there (None: leave it)."""
        verts = np.array(self.verts)
        for f in self.faces:
            p = verts[f["v"]]
            nrm = np.zeros(3)
            for k in range(len(p)):
                nrm += np.cross(p[k], p[(k + 1) % len(p)])
            ref = reference(f, p.mean(axis=0), nrm)
            if ref is not None and np.dot(nrm, ref) < 0:
                f["v"] = f["v"][::-1]


# ------------------------------------------------------------------------------------------------
# Written out for the mod
# ------------------------------------------------------------------------------------------------
UNIT = 0.01      # millimeters a vertex unit
CREASE = 42.0    # degrees: faces of a piece that meet more sharply keep their own shading
LINE_OFF = 0.05  # millimeters: a line's point is left out when the line passes this near it without it


def thinned(pts, off=LINE_OFF):
    """The polyline without the points it does not need (Ramer-Douglas-Peucker): none of those left
    out is further than `off` from the line drawn."""
    pts = np.asarray(pts, dtype=float)
    keep = np.zeros(len(pts), dtype=bool)
    keep[0] = keep[-1] = True
    spans = [(0, len(pts) - 1)]
    while spans:
        a, b = spans.pop()
        if b - a < 2:
            continue
        ab = pts[b] - pts[a]
        length = np.linalg.norm(ab)
        rel = pts[a + 1:b] - pts[a]
        if length < 1e-9:
            away = np.linalg.norm(rel, axis=1)
        else:
            along = np.clip(rel @ ab / length ** 2, 0.0, 1.0)
            away = np.linalg.norm(rel - along[:, None] * ab, axis=1)
        k = int(np.argmax(away))
        if away[k] > off:
            keep[a + 1 + k] = True
            spans += [(a, a + 1 + k), (a + 1 + k, b)]
    return pts[keep]


def pack(model):
    """The model as the mod draws it: vertices joined by place, faces of three or four corners with
    a normal a corner (smooth where its faces meet gently), the edges between two faces (the
    outline is drawn from those), the lines, the parts by control."""
    verts = np.array(model.verts)
    canon_of, canon, pos = {}, [], []
    for i, p in enumerate(np.round(verts / UNIT).astype(int)):
        key = tuple(int(c) for c in p)
        if key not in canon_of:
            canon_of[key] = len(pos)
            pos.append(key)
        canon.append(canon_of[key])
    faces = []
    for f in model.faces:
        v = [canon[i] for i in f["v"]]
        v = [i for k, i in enumerate(v) if i != v[k - 1]]
        if len(set(v)) < 3:
            continue
        # A polygon of more than four corners as a fan of four-cornered pieces (it is convex).
        k = 1
        while k < len(v) - 1:
            piece = [v[0]] + v[k:k + 3]
            faces.append({"v": piece, "part": f["part"], "group": f["group"], "fixed": f["fixed"]})
            k += 2
    p = np.array(pos, dtype=float) * UNIT
    normal, area = [], []
    for f in faces:
        q = p[f["v"]]
        n = np.zeros(3)
        for k in range(len(q)):
            n += np.cross(q[k], q[(k + 1) % len(q)])
        ln = np.linalg.norm(n)
        normal.append(n / ln if ln > 1e-9 else np.array([0.0, 0.0, 1.0]))
        area.append(ln / 2)
    faces = [f for f, a in zip(faces, area) if a > 1e-4]
    normal = [n for n, a in zip(normal, area) if a > 1e-4]
    area = [a for a in area if a > 1e-4]
    # A normal a corner: the faces of the same piece round the corner that meet this one gently.
    at_vert = {}
    for k, f in enumerate(faces):
        for i in f["v"]:
            at_vert.setdefault(i, []).append(k)
    cos_crease = math.cos(math.radians(CREASE))
    normals, normal_of = [], {}
    for k, f in enumerate(faces):
        f["n"] = []
        for i in f["v"]:
            n = np.zeros(3)
            for g in at_vert[i]:
                if faces[g]["part"] == f["part"] and faces[g]["fixed"] == f["fixed"] and float(np.dot(normal[g], normal[k])) >= cos_crease:
                    n += normal[g] * area[g]
            n /= np.linalg.norm(n)
            key = tuple(int(round(c * 127)) for c in n)
            if key not in normal_of:
                normal_of[key] = len(normals)
                normals.append(key)
            f["n"].append(normal_of[key])
    # The edges two faces of a piece share.
    edge_faces = {}
    for k, f in enumerate(faces):
        v = f["v"]
        for a in range(len(v)):
            e = (min(v[a], v[(a + 1) % len(v)]), max(v[a], v[(a + 1) % len(v)]))
            if e[0] != e[1]:
                edge_faces.setdefault(e, []).append(k)
    edges = []
    for (a, b), ks in sorted(edge_faces.items()):
        ks = sorted(set(ks))
        if len(ks) == 2 and faces[ks[0]]["part"] == faces[ks[1]]["part"]:
            # Faces in one plane (a cap's fan) never have the outline between them.
            if float(np.dot(normal[ks[0]], normal[ks[1]])) < 0.9999:
                edges.append((a, b, ks[0], ks[1]))
    lines, line_pts = [], []
    for ln in model.lines:
        pts = list(ln["p"])
        if ln["closed"] and pts[0] != pts[-1]:
            pts.append(pts[0])
        q = [tuple(int(round(c / UNIT)) for c in pt) for pt in thinned(pts)]
        n = ln["n"]
        if n is not None:
            n = np.asarray(n, dtype=float)
            n = tuple(int(round(c * 127)) for c in n / np.linalg.norm(n))
        lines.append({"first": len(line_pts), "count": len(q), "n": n, "part": ln["part"], "kind": ln["kind"], "fixed": ln["fixed"]})
        line_pts.extend(q)
    return {"name": model.name, "pos": pos, "normals": normals, "faces": faces, "edges": edges, "lines": lines,
            "line_pts": line_pts, "parts": model.parts, "extra": list(model.extra)}


def write(packed, out):
    """One model's tables, as C++."""
    name = packed["name"]
    w = out.append
    extra = packed["extra"]

    def index_of(part):
        return CONTROLS.index(part) if part in CONTROLS else len(CONTROLS) + extra.index(part)
    w(f"// ---- {name}: {len(packed['pos'])} vertices, {len(packed['faces'])} faces, {len(packed['edges'])} edges, "
      f"{len(packed['lines'])} lines ----")
    w(f"namespace {name} {{")

    def table(decl, rows, per):
        w(f"constexpr {decl} = {{")
        for k in range(0, len(rows), per):
            w("    " + " ".join(r + "," for r in rows[k:k + per]))
        w("};")

    table("std::int16_t kVerts[][3]", ["{%d,%d,%d}" % q for q in packed["pos"]], 12)
    table("std::int8_t kNormals[][3]", ["{%d,%d,%d}" % q for q in packed["normals"]], 14)
    rows = []
    for f in packed["faces"]:
        v, n = list(f["v"]), list(f["n"])
        if len(v) == 3:
            v.append(v[2])
            n.append(n[2])
        rows.append("{{%d,%d,%d,%d},{%d,%d,%d,%d},%d,%d}" % (*v, *n, index_of(f["part"]), 1 if f["fixed"] else 0))
    table("Face kFaces[]", rows, 5)
    table("Edge kEdges[]", ["{%d,%d,%d,%d}" % e for e in packed["edges"]], 10)
    table("std::int16_t kLinePts[][3]", ["{%d,%d,%d}" % q for q in packed["line_pts"]], 12)
    rows = []
    for ln in packed["lines"]:
        n = ln["n"] or (0, 0, 0)
        flags = (1 if ln["n"] is not None else 0) | (2 if ln["fixed"] else 0)
        rows.append("{%d,%d,{%d,%d,%d},%d,%d,%d}" % (ln["first"], ln["count"], *n, index_of(ln["part"]),
                                                    LINE_KINDS.index(ln["kind"]), flags))
    table("Line kLines[]", rows, 6)
    rows = []
    names = CONTROLS + packed["extra"]
    for c in names:
        part = packed["parts"].get(c)
        if part is None:
            rows.append("{0,{0,0,0},{0,0,1},{0,0,0}}")
            continue
        f3 = lambda q: "{%s}" % ",".join("%.2ff" % c_ for c_ in q)  # noqa: E731
        rows.append("{%d,%s,%s,%s}" % (KINDS[part["kind"]], f3(part["pivot"]), "{%s}" % ",".join("%.4ff" % c_ for c_ in part["axis"]),
                                       f3(part["anchor"])))
    table(f"Part kParts[{len(names)}]", rows, 1)
    if packed["extra"]:
        table("const char* kNames[]", ['"%s"' % c for c in names], 8)
    names_ref = "kNames" if packed["extra"] else "nullptr"
    w(f"constexpr Mesh kMesh = {{kVerts, {len(packed['pos'])}, kNormals, {len(packed['normals'])}, kFaces, {len(packed['faces'])}, "
      f"kEdges, {len(packed['edges'])}, kLinePts, kLines, {len(packed['lines'])}, kParts, {len(names)}, {names_ref}, {UNIT}f}};")
    w(f"}}  // namespace {name}")
    w("")
