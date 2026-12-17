// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the controller as a
// hologram. The Buttons tab's picture: the controller before the previews' floor (flat, a backdrop),
// turned to what the row under the cursor changes, a label a button, and Ratchet in a corner doing
// it. The Camera and Gameplay tabs' picture: the row's preview, the controller small in its corner
// worked as the preview plays.

// ---------------------------------------------------------------------------------------------
// The controller as a hologram
// ---------------------------------------------------------------------------------------------

// How the model is seen: turned (radians: yaw about its up, pitch its top toward the eye, roll),
// how large, and the place of it (millimeters) at the view's middle; `spin` first turns it about
// its z (a model lying on a desk, the keyboard's: about the desk's up).
struct PadView {
    float yaw = 0, pitch = 0, roll = 0, zoom = 1;
    V3 target{0, 0, 0};
    float spin = 0;
};

// How its controls are held: each 0 to 1 pressed in (a trigger pulled, a stick clicked), a stick
// pushed right and up (-1 to 1), and each control's light, 0 to 1.
struct PadPose {
    float press[padmesh::kPartMax] = {};
    float tilt_x[padmesh::kPartMax] = {}, tilt_y[padmesh::kPartMax] = {};
    float lit[padmesh::kPartMax] = {};
};

// What a drawing gives back: where each control's label points on the page, and the model's reach.
struct PadShot {
    float x[padmesh::kPartMax] = {}, y[padmesh::kPartMax] = {};
    float left = 0, right = 0, top = 0, bottom = 0;
};

// Only some of a model shown (the keyboard's keys a player plays with): all of it between x0 and
// x1 (model millimeters), none `soft` past either. A key goes by its middle, the case a piece at a time.
struct PadFade {
    float x0 = -1e9f, x1 = 1e9f, soft = 1;
    float at(float x) const {
        const float a = std::clamp((x - (x0 - soft)) / soft, 0.0f, 1.0f), b = std::clamp(((x1 + soft) - x) / soft, 0.0f, 1.0f);
        return a * a * (3 - 2 * a) * (b * b * (3 - 2 * b));
    }
};

constexpr float kPadEye = 520.0f;  // the eye's distance from the view's middle, millimeters

struct PadDraw {
    struct M3 {
        float m[9];
        V3 operator*(V3 v) const { return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z}; }
    };
    static M3 turn(const PadView& v) {
        const float cy = std::cos(v.yaw), sy = std::sin(v.yaw), cp = std::cos(v.pitch), sp = std::sin(v.pitch), cr = std::cos(v.roll), sr = std::sin(v.roll);
        // roll * pitch * yaw
        const float a[9] = {cy, 0, sy, sp * sy, cp, -sp * cy, -cp * sy, sp, cp * cy};
        return {{cr * a[0] - sr * a[3], cr * a[1] - sr * a[4], cr * a[2] - sr * a[5], sr * a[0] + cr * a[3], sr * a[1] + cr * a[4], sr * a[2] + cr * a[5],
                 a[6], a[7], a[8]}};
    }
    // A point about an axis through `pivot`, `angle` radians (Rodrigues).
    static V3 about(V3 q, V3 pivot, V3 axis, float angle) {
        const V3 d = vec::sub(q, pivot);
        const float c = std::cos(angle), s_ = std::sin(angle);
        const V3 out = vec::add(vec::add(vec::mul(d, c), vec::mul(vec::cross(axis, d), s_)), vec::mul(axis, vec::dot(axis, d) * (1 - c)));
        return vec::add(pivot, out);
    }
    static V3 v3(const float* f) { return {f[0], f[1], f[2]}; }
    // A control's piece moved as it is held.
    static V3 posed(const padmesh::Mesh& mesh, const PadPose& pose, int part, V3 q) {
        const padmesh::Part& pt = mesh.parts[part];
        const float press = pose.press[part];
        if (pt.kind == padmesh::kPartButton) return press != 0 ? vec::sub(q, vec::mul(v3(pt.axis), press * 1.3f)) : q;
        if (pt.kind == padmesh::kPartTrigger) return press != 0 ? about(q, v3(pt.pivot), {1, 0, 0}, -press * 18.0f * kDeg) : q;
        if (pt.kind == padmesh::kPartStick) {
            const float tx = pose.tilt_x[part], ty = pose.tilt_y[part], push = std::hypot(tx, ty);
            if (push > 1e-3f) {
                const V3 n = v3(pt.axis), way = {tx / push, ty / push, 0};
                const V3 axis = unit(vec::cross(n, way), {0, 1, 0});
                q = about(q, v3(pt.pivot), axis, std::fmin(push, 1.0f) * 17.0f * kDeg);
            }
            if (press != 0) q = vec::sub(q, vec::mul(v3(pt.axis), press * 1.6f));
        }
        return q;
    }
    static std::uint32_t mix(std::uint32_t a, std::uint32_t b, float k) {  // 0xRRGGBB
        std::uint32_t out = 0;
        for (int sh = 0; sh <= 16; sh += 8) {
            const float va = static_cast<float>((a >> sh) & 0xFF), vb = static_cast<float>((b >> sh) & 0xFF);
            out |= static_cast<std::uint32_t>(std::clamp(va + (vb - va) * k, 0.0f, 255.0f)) << sh;
        }
        return out;
    }
    static std::uint32_t rgba(std::uint32_t rgb, float alpha) {
        return (rgb << 8) | static_cast<std::uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    }

    // How much of it is drawn: all; small (a preview's corner: its fine lines, too fine to see there,
    // and the light round its creases and light bars left out); or nothing, only where its labels point
    // (Measure) or only how far it reaches on the page (Bounds: left, right, top, bottom).
    enum Mode { Whole, Small, Measure, Bounds };

    // The model drawn with its view's middle at (mx, my), `k` true units a millimeter (before the
    // view's zoom), inside the box. `age`: seconds since it was switched on (a scan line rises up it,
    // drawing it in). Its pieces go on far to near, each lit edge soft, light added round it all.
    static PadShot draw(const BoxPen& box, const padmesh::Mesh& mesh, const PadView& view, const PadPose& pose, float mx, float my, float k, float age,
                        Mode mode = Whole, const PadFade* fade = nullptr) {
        PadShot shot;
        const Pen& p = box.p;
        M3 r = turn(view);
        if (view.spin != 0) {  // (turned about the model's z first)
            const float c = std::cos(view.spin), s_ = std::sin(view.spin);
            const M3 t = r;
            for (int i = 0; i < 3; ++i) {
                r.m[i * 3 + 0] = t.m[i * 3 + 0] * c + t.m[i * 3 + 1] * s_;
                r.m[i * 3 + 1] = -t.m[i * 3 + 0] * s_ + t.m[i * 3 + 1] * c;
            }
        }
        const float kk = k * view.zoom;
        const V3 eye = {0, 0, kPadEye};
        const auto seen = [&](V3 model) { return r * vec::sub(model, view.target); };
        const auto on_page = [&](V3 q, float& sx, float& sy) {
            const float w = kPadEye / (kPadEye - q.z);
            sx = mx + kk * q.x * w * p.ax, sy = my - kk * q.y * w;
        };
        // Which control each vertex moves with (none: it is the body's, or a fixed piece's).
        static const padmesh::Mesh* cached = nullptr;
        static std::vector<std::uint8_t> vert_part;
        if (cached != &mesh) {
            cached = &mesh;
            vert_part.assign(mesh.vert_count, 0);
            for (int i = 0; i < mesh.face_count; ++i) {
                const padmesh::Face& f = mesh.faces[i];
                if (f.fixed || f.part == padmesh::kBody) continue;
                for (const std::uint16_t v : f.v) vert_part[v] = f.part;
            }
        }
        if (mode == Measure) {  // (only where the labels point: a trigger's is not asked for at rest)
            for (int c = 0; c < mesh.part_count; ++c) on_page(seen(posed(mesh, pose, c, v3(mesh.parts[c].anchor))), shot.x[c], shot.y[c]);
            return shot;
        }
        // How much of each piece is shown (all, without a fade): a part's by its middle, the body's
        // by its own place.
        float part_fade[padmesh::kPartMax];
        for (int c = 0; c < mesh.part_count; ++c) part_fade[c] = fade ? fade->at(mesh.parts[c].pivot[0]) : 1.0f;
        const auto shown_at = [&](int part, float x) { return !fade ? 1.0f : part == padmesh::kBody ? fade->at(x) : part_fade[part]; };
        const auto face_shown = [&](const padmesh::Face& f) {
            if (!fade) return 1.0f;
            const float x = (mesh.verts[f.v[0]][0] + mesh.verts[f.v[1]][0] + mesh.verts[f.v[2]][0] + mesh.verts[f.v[3]][0]) * 0.25f * mesh.unit;
            return shown_at(f.part, x);
        };
        static std::vector<V3> vv, nn, lp, to_eye;  // (to_eye: from each vertex, a unit)
        static std::vector<float> sx, sy, lx, ly, key_light;  // (key_light: each normal's share of the light from above)
        vv.resize(mesh.vert_count), sx.resize(mesh.vert_count), sy.resize(mesh.vert_count), to_eye.resize(mesh.vert_count);
        shot.left = shot.top = 1e9f, shot.right = shot.bottom = -1e9f;
        for (int i = 0; i < mesh.vert_count; ++i) {
            V3 q = {mesh.verts[i][0] * mesh.unit, mesh.verts[i][1] * mesh.unit, mesh.verts[i][2] * mesh.unit};
            if (vert_part[i] != 0) q = posed(mesh, pose, vert_part[i], q);
            vv[i] = seen(q);
            on_page(vv[i], sx[i], sy[i]);
            to_eye[i] = unit(vec::sub(eye, vv[i]), {0, 0, 1});
            if (fade && fade->at(mesh.verts[i][0] * mesh.unit) < 0.5f) continue;
            shot.left = std::fmin(shot.left, sx[i]), shot.right = std::fmax(shot.right, sx[i]);
            shot.top = std::fmin(shot.top, sy[i]), shot.bottom = std::fmax(shot.bottom, sy[i]);
        }
        if (mode == Bounds) return shot;
        static const V3 key = unit({-0.45f, 0.62f, 0.64f}, {0, 0, 1});
        nn.resize(mesh.normal_count), key_light.resize(mesh.normal_count);
        for (int i = 0; i < mesh.normal_count; ++i) {
            nn[i] = r * V3{mesh.normals[i][0] / 127.0f, mesh.normals[i][1] / 127.0f, mesh.normals[i][2] / 127.0f};
            key_light[i] = 0.18f * (0.5f + 0.5f * std::fmax(0.0f, vec::dot(nn[i], key)));
        }
        // The labels' places; and which side of the body each control is on (0 the far side, 2 the
        // eye's: by whether the place it sits on looks at the eye).
        std::uint8_t layer[padmesh::kPartMax];
        for (int c = 0; c < mesh.part_count; ++c) {
            const padmesh::Part& pt = mesh.parts[c];
            const V3 at = seen(posed(mesh, pose, c, v3(pt.anchor)));
            on_page(at, shot.x[c], shot.y[c]);
            layer[c] = c == padmesh::kBody ? 1 : vec::dot(r * v3(pt.axis), unit(vec::sub(eye, at), {0, 0, 1})) > -0.12f ? 2 : 0;
            if (pt.kind != padmesh::kPartTrigger) continue;
            // A trigger is behind the body from most sides: its label points at its top as seen (the
            // part of it highest on the page, taken softly, so it does not jump from corner to corner).
            float top = 1e9f, sum = 0, ax = 0, ay = 0;
            for (int i = 0; i < mesh.vert_count; ++i)
                if (vert_part[i] == c) top = std::fmin(top, sy[i]);
            for (int i = 0; i < mesh.vert_count; ++i) {
                if (vert_part[i] != c) continue;
                const float wgt = std::exp(-(sy[i] - top) / (2.5f * kk));
                sum += wgt, ax += wgt * sx[i], ay += wgt * sy[i];
            }
            if (sum > 0) shot.x[c] = ax / sum, shot.y[c] = ay / sum + 1.2f * kk;
        }
        // Its switching on, as the figures': a scan line up it (0.1 to 0.65 s), a settling flicker
        // (to 0.95 s); then a slow shimmer, now and then a quick dip.
        const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
        const bool rising = age < 0.65f;
        const float cut = shot.bottom + 2 - (shot.bottom - shot.top + 4) * smooth((age - 0.1f) / 0.55f);
        const double tt = art_clock();
        float flick = 0.9f + 0.1f * static_cast<float>(std::sin(tt * 5.3) * std::sin(tt * 1.7)) - (std::fmod(tt, 3.7) < 0.06 ? 0.22f : 0.0f);
        if (age > 0.6f && age < 0.95f && std::fmod(age * 23.0f, 1.0f) < 0.35f) flick *= 0.6f;
        if (age <= 0.1f) return shot;
        BoxPen pen = box;
        if (rising) pen.y0 = std::fmax(pen.y0, cut);
        if (pen.y0 >= pen.y1) return shot;

        // The faces that look at the eye, each corner's shade (its rim lit, a little light from above).
        // (An item's order as one number, so the sort compares numbers: its layer, then its depth in
        // thousandths of a millimeter from far behind, then its kind.)
        struct Item {
            std::uint32_t order, ref;
            std::uint8_t kind;  // 0 a face, 1 a line's piece, 2 the outline's
        };
        const auto item = [](float depth, std::uint32_t ref, std::uint8_t layer, std::uint8_t kind) {
            const std::uint32_t far = static_cast<std::uint32_t>(std::clamp((depth + 400.0f) * 1000.0f, 0.0f, 1048575.0f));
            return Item{static_cast<std::uint32_t>(layer) << 28 | far << 2 | kind, ref, kind};
        };
        static std::vector<Item> items;
        static std::vector<std::uint8_t> facing;
        items.clear();
        facing.assign(mesh.face_count, 0);
        for (int i = 0; i < mesh.face_count; ++i) {
            const padmesh::Face& f = mesh.faces[i];
            const V3 a = vv[f.v[0]], b = vv[f.v[1]], c = vv[f.v[2]], d = vv[f.v[3]];
            const V3 n = vec::cross(vec::sub(c, a), vec::sub(d, b));  // (its diagonals: a triangle's two sides)
            const V3 mid = vec::mul(vec::add(vec::add(a, b), vec::add(c, d)), 0.25f);
            if (vec::dot(n, vec::sub(eye, mid)) <= 0) continue;
            facing[i] = 1;
            if (fade && face_shown(f) < 0.01f) continue;
            items.push_back(item(mid.z, static_cast<std::uint32_t>(i), layer[f.part], 0));
        }
        // The lines drawn on it: each piece of those seen from the eye's side.
        int points = 0;
        for (int i = 0; i < mesh.line_count; ++i) points = std::max(points, mesh.lines[i].first + mesh.lines[i].count);
        lp.resize(points), lx.resize(points), ly.resize(points);
        constexpr float kBias = 0.9f;  // a line lies on its faces: drawn after them
        const bool small = mode == Small;
        const auto fine = [](int kind) { return kind == padmesh::kLineSeam || kind == padmesh::kLineDetail || kind == padmesh::kLineFoot; };
        for (int i = 0; i < mesh.line_count; ++i) {
            const padmesh::Line& ln = mesh.lines[i];
            if (small && fine(ln.kind)) continue;
            V3 sum{0, 0, 0};
            for (int j = ln.first; j < ln.first + ln.count; ++j) {
                V3 q = {mesh.line_pts[j][0] * mesh.unit, mesh.line_pts[j][1] * mesh.unit, mesh.line_pts[j][2] * mesh.unit};
                if (!(ln.flags & 2) && ln.part != padmesh::kBody) q = posed(mesh, pose, ln.part, q);
                lp[j] = seen(q);
                on_page(lp[j], lx[j], ly[j]);
                sum = vec::add(sum, lp[j]);
            }
            if (ln.flags & 1) {
                const V3 n = r * V3{ln.n[0] / 127.0f, ln.n[1] / 127.0f, ln.n[2] / 127.0f};
                if (vec::dot(n, unit(vec::sub(eye, vec::mul(sum, 1.0f / ln.count)), {0, 0, 1})) <= 0.02f) continue;
            }
            for (int j = ln.first; j + 1 < ln.first + ln.count; ++j) {
                if (fade && shown_at(ln.part, (mesh.line_pts[j][0] + mesh.line_pts[j + 1][0]) * 0.5f * mesh.unit) < 0.01f) continue;
                items.push_back(item((lp[j].z + lp[j + 1].z) / 2 + kBias, static_cast<std::uint32_t>(i) << 16 | static_cast<std::uint32_t>(j), layer[ln.part], 1));
            }
        }
        // The outline: the edges between a face that looks at the eye and one that looks away.
        for (int i = 0; i < mesh.edge_count; ++i) {
            const padmesh::Edge& e = mesh.edges[i];
            if (facing[e.f0] == facing[e.f1]) continue;
            if (fade && shown_at(mesh.faces[e.f0].part, (mesh.verts[e.a][0] + mesh.verts[e.b][0]) * 0.5f * mesh.unit) < 0.01f) continue;
            items.push_back(item((vv[e.a].z + vv[e.b].z) / 2 + kBias, static_cast<std::uint32_t>(i), layer[mesh.faces[e.f0].part], 2));
        }
        std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.order < b.order; });

        constexpr std::uint32_t kEdge = 0xA8F6FF, kCyan = 0x5CF0FF, kLit = 0xFFC060, kLitGlow = 0xFF9A20, kBar = 0xD8FCFF;
        const float bright = std::clamp(flick, 0.0f, 1.0f);
        const float edge_w = box.thick(0.55f, 1.35f);
        const auto lit_of = [&](int part, bool fixed) { return fixed ? 0.0f : pose.lit[part]; };
        // A line's piece: its ends, its part, its kind.
        struct Piece {
            float ax, ay, bx, by;
            int part, kind;
            bool fixed;
            float shown;
        };
        const auto piece = [&](const Item& it) {
            if (it.kind == 2) {
                const padmesh::Edge& e = mesh.edges[it.ref];
                const padmesh::Face& f = mesh.faces[e.f0];
                return Piece{sx[e.a], sy[e.a], sx[e.b], sy[e.b], f.part, -1, f.fixed != 0,
                             fade ? shown_at(f.part, (mesh.verts[e.a][0] + mesh.verts[e.b][0]) * 0.5f * mesh.unit) : 1.0f};
            }
            const padmesh::Line& ln = mesh.lines[it.ref >> 16];
            const int j = static_cast<int>(it.ref & 0xFFFF);
            return Piece{lx[j], ly[j], lx[j + 1], ly[j + 1], ln.part, ln.kind, (ln.flags & 2) != 0,
                         fade ? shown_at(ln.part, (mesh.line_pts[j][0] + mesh.line_pts[j + 1][0]) * 0.5f * mesh.unit) : 1.0f};
        };
        // Its light, added under it all: round the outline, the creases and the light bars.
        const auto glow = [&](float ax, float ay, float bx, float by, float t, std::uint32_t c) {
            pen.line(g_art.holo, ax, ay, bx, by, t, c, kHoloGlowU, kHoloSoftV0, kHoloSoftV1);
        };
        const bool add = openrac::overlay_has_set_blend(p.o) && !p.dry;
        if (add) {
            p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
            for (const Item& it : items) {
                if (it.kind == 0) continue;
                Piece q = piece(it);
                if (q.kind != -1 && (small || (q.kind != padmesh::kLineCrease && q.kind != padmesh::kLineLight))) continue;
                if (it.kind == 1) {  // (a line's light is wide and soft: one for each two of its pieces)
                    const padmesh::Line& ln = mesh.lines[it.ref >> 16];
                    const int j = static_cast<int>(it.ref & 0xFFFF), last = ln.first + ln.count - 1;
                    if ((j - ln.first) % 2 != 0) continue;
                    if (j + 2 <= last) q.bx = lx[j + 2], q.by = ly[j + 2];
                }
                const float lit = lit_of(q.part, q.fixed);
                glow(q.ax, q.ay, q.bx, q.by, 6.5f, rgba(mix(kCyan, kLitGlow, lit), (q.kind == padmesh::kLineLight ? 0.34f : 0.2f + 0.12f * lit) * bright * q.shown));
            }
            if (rising) {  // the scan line, rising
                glow(shot.left - 6 * p.ax, cut + 0.5f, shot.right + 6 * p.ax, cut + 0.5f, 9.0f, rgba(kCyan, 0.5f));
                glow(shot.left - 6 * p.ax, cut + 0.5f, shot.right + 6 * p.ax, cut + 0.5f, 2.2f, rgba(0xE8FFFF, 0.9f));
            }
            p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
        }
        // Its pieces, far to near: what is nearer covers what is behind it.
        // (A corner's rim light, (1 - how squarely it faces the eye) ^ 1.7, read from a table.)
        constexpr int kRimSteps = 256;
        static float rim_of[kRimSteps + 2];
        static bool rim_made = false;
        if (!rim_made) {
            for (int i = 0; i <= kRimSteps + 1; ++i) rim_of[i] = 1.1f * std::pow(std::fmin(1.0f, static_cast<float>(i) / kRimSteps), 1.7f);
            rim_made = true;
        }
        const float v_of = 1.0f / 448.0f;
        for (const Item& it : items) {
            if (it.kind == 0) {
                const padmesh::Face& f = mesh.faces[it.ref];
                const int n = f.v[3] == f.v[2] ? 3 : 4;
                BoxPoint q[4];
                for (int c = 0; c < n; ++c) {
                    const float away = (1.0f - std::clamp(vec::dot(nn[f.n[c]], to_eye[f.v[c]]), 0.0f, 1.0f)) * kRimSteps;
                    const int step = static_cast<int>(away);
                    const float rim = rim_of[step] + (rim_of[step + 1] - rim_of[step]) * (away - static_cast<float>(step));
                    const float u = std::fmin(rim + key_light[f.n[c]], 1.0f);
                    q[c] = {sx[f.v[c]], sy[f.v[c]], kHoloBodyU + u * kHoloShadeU, sy[f.v[c]] * v_of};
                }
                const float lit = lit_of(f.part, f.fixed != 0), shown = face_shown(f);
                const std::uint32_t tone = static_cast<std::uint32_t>(255.0f * (0.7f + 0.3f * bright));
                const std::uint32_t c = tone << 24 | tone << 16 | tone << 8;
                if (lit < 0.995f) pen.shape(g_art.holo, q, n, c | static_cast<std::uint32_t>(0xDB * shown));
                if (lit > 0.005f) {
                    for (int k = 0; k < n; ++k) q[k].u += kHoloLitU;
                    pen.shape(g_art.holo, q, n, c | static_cast<std::uint32_t>(0xEB * lit * shown));
                }
                continue;
            }
            const Piece q = piece(it);
            const float lit = lit_of(q.part, q.fixed);
            std::uint32_t color = kEdge;
            float alpha = 1.0f, wide = edge_w;
            switch (q.kind) {
            case padmesh::kLineSeam: alpha = 0.55f, wide = edge_w * 0.9f; break;
            case padmesh::kLineDetail: alpha = 0.55f, wide = edge_w * 0.75f; break;
            case padmesh::kLineSign: alpha = 0.9f, wide = edge_w * 0.9f; break;
            case padmesh::kLineFoot: alpha = 0.5f, wide = edge_w * 0.85f; break;
            case padmesh::kLineLight: color = kBar, wide = edge_w * 1.5f; break;
            default: break;
            }
            color = mix(color, kLit, lit);
            alpha = alpha + (1.0f - alpha) * lit;
            pen.line(g_art.holo, q.ax, q.ay, q.bx, q.by, wide * 2, rgba(color, alpha * (0.75f + 0.25f * bright) * q.shown), kHoloLineU, kHoloSoftV0, kHoloSoftV1);
        }
        // A lit control's own light, over it.
        if (add) {
            p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
            for (const Item& it : items) {
                if (it.kind == 0) continue;
                const Piece q = piece(it);
                const float lit = lit_of(q.part, q.fixed);
                if (lit < 0.02f || (q.kind != -1 && q.kind != padmesh::kLineCrease)) continue;
                glow(q.ax, q.ay, q.bx, q.by, 5.0f, rgba(kLitGlow, 0.22f * lit * bright * q.shown));
            }
            p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
        }
        return shot;
    }
};

// ---------------------------------------------------------------------------------------------
// Its backdrop: the previews' floor, flat
// ---------------------------------------------------------------------------------------------

// The Camera previews' floor as a flat wall behind the hologram: its dark glass and its grid, seen
// straight on, going slowly by. No room, no projector: the controller is not standing in a place.
// A little of the hologram's light on it behind the point (mx, my), `glow` true units across.
void pad_backdrop(const BoxPen& box, float mx, float my, float glow, float on) {
    const Pen& p = box.p;
    if (p.dry) return;
    const BoxPoint all[4] = {{box.x0, box.y0, 0.5f, 0.5f}, {box.x1, box.y0, 0.5f, 0.5f}, {box.x1, box.y1, 0.5f, 0.5f}, {box.x0, box.y1, 0.5f, 0.5f}};
    box.fill(all, 4, 0x061428F0u);
    // The grid: a line every kCell units each way (the grid's place taken within one cell, so it
    // stays exact however long the game has been open), each soft, fading out toward its ends and
    // dimmer the further it is from the point.
    constexpr float kCell = 44.0f, kPaceX = 3.6f, kPaceY = 2.2f;  // units; units a second
    const double t = art_clock();
    const float ox = static_cast<float>(std::fmod(kPaceX * t, static_cast<double>(kCell)));
    const float oy = static_cast<float>(std::fmod(kPaceY * t, static_cast<double>(kCell)));
    const float thick = box.thick(0.7f, 1.2f) * 4;  // (the streak's soft sides: a third of it shows)
    const float cx = (box.x0 + box.x1) / 2, cy = (box.y0 + box.y1) / 2;
    const float half_w = (box.x1 - box.x0) / p.ax / 2, half_h = (box.y1 - box.y0) / 2;
    const auto grid = [](float away) { return PadDraw::rgba(0x8DDEFF, 0.4f * (1.0f - 0.6f * std::clamp(away, 0.0f, 1.0f))); };
    for (int i = -static_cast<int>(half_w / kCell) - 1; i <= static_cast<int>(half_w / kCell) + 2; ++i) {
        const float x = cx + (i * kCell - ox) * p.ax;
        if (x <= box.x0 || x >= box.x1) continue;
        const BoxPoint q[4] = {{x - thick / 2 * p.ax, box.y0, 0, 0}, {x + thick / 2 * p.ax, box.y0, 0, 1}, {x + thick / 2 * p.ax, box.y1, 1, 1}, {x - thick / 2 * p.ax, box.y1, 1, 0}};
        box.shape(g_art.streak, q, 4, grid(std::fabs(x - mx) / p.ax / half_w));
    }
    for (int i = -static_cast<int>(half_h / kCell) - 1; i <= static_cast<int>(half_h / kCell) + 2; ++i) {
        const float y = cy + i * kCell - oy;
        if (y <= box.y0 || y >= box.y1) continue;
        const BoxPoint q[4] = {{box.x0, y - thick / 2, 0, 0}, {box.x1, y - thick / 2, 1, 0}, {box.x1, y + thick / 2, 1, 1}, {box.x0, y + thick / 2, 0, 1}};
        box.shape(g_art.streak, q, 4, grid(std::fabs(y - my) / half_h));
    }
    if (!openrac::overlay_has_set_blend(p.o) || on <= 0) return;
    p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
    const float gw = glow * p.ax, gh = glow * 0.62f;
    const BoxPoint q[4] = {{mx - gw, my - gh, 0, 0}, {mx + gw, my - gh, 1, 0}, {mx + gw, my + gh, 1, 1}, {mx - gw, my + gh, 0, 1}};
    box.shape(g_art.disc, q, 4, PadDraw::rgba(0x2C9CC8, 0.16f * on));
    p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
}

// ---------------------------------------------------------------------------------------------
// The Buttons tab's picture
// ---------------------------------------------------------------------------------------------

// The models the menu has: the controllers', and the keyboard's (with its mouse).
enum class PadModel { DualSense, DualShock4, DualShock3, XboxSeries, Xbox360, SwitchPro, SteamController, SteamDeck, Keys };

// The controllers the mod's SDL has found, as models (the one in use first). Only while it reads a
// gyro (OpenRAC's or Dead Aim's gyro on, now or earlier in the run): the menu starts no SDL of its own.
std::vector<PadModel> pads_found() {
    std::vector<PadModel> out;
#if DEAD_AIM_GYRO_READER && !defined(DEAD_AIM_TEST_NO_READER)
    for (const gyro::PadKind k : g_gyro.pads_found()) {
        switch (k) {
        case gyro::PadKind::DualSense: out.push_back(PadModel::DualSense); break;
        case gyro::PadKind::DualShock4: out.push_back(PadModel::DualShock4); break;
        case gyro::PadKind::DualShock3: out.push_back(PadModel::DualShock3); break;
        case gyro::PadKind::XboxSeries: out.push_back(PadModel::XboxSeries); break;
        case gyro::PadKind::Xbox360: out.push_back(PadModel::Xbox360); break;
        case gyro::PadKind::SwitchPro: out.push_back(PadModel::SwitchPro); break;
        case gyro::PadKind::SteamController: out.push_back(PadModel::SteamController); break;
        case gyro::PadKind::SteamDeck: out.push_back(PadModel::SteamDeck); break;
        case gyro::PadKind::Other: break;
        }
    }
#endif
    return out;
}

// The model shown. The port names the buttons by the controller's family: the keyboard's keys;
// PlayStation's shapes (the DualSense, the DualShock 4 or 3); Nintendo's letters (the Switch Pro
// Controller); else an Xbox-style pad's (Xbox Series or 360, the Steam Deck, the Steam Controller).
// Within a family, the first of its controllers SDL has found; none found, the family's first model
// (an Xbox Series pad for any other lettered pad, Steam Input's own pad among them).
PadModel pad_model_now() {
    // (Asked often a frame: worked out once a frame, near enough.)
    static double at = -1;
    static PadModel model = PadModel::DualSense;
    const double clock = art_clock();
    if (clock >= at && clock - at < 0.004) return model;
    at = clock;
    std::string label;
    const int kind = device_label(OPENRAC_PAD_CROSS, label);
    const std::string test = test_pad();
    if (kind == OPENRAC_BUTTONS_KEYS) return model = PadModel::Keys;
    if (kind == OPENRAC_BUTTONS_LETTERS && nintendo_pad()) return model = PadModel::SwitchPro;
    const bool letters = kind == OPENRAC_BUTTONS_LETTERS;
    if (test == "ps4" || test == "ps3") return model = test == "ps4" ? PadModel::DualShock4 : PadModel::DualShock3;
    if (test == "xbox360" || test == "steam" || test == "deck")
        return model = test == "xbox360" ? PadModel::Xbox360 : test == "steam" ? PadModel::SteamController : PadModel::SteamDeck;
    for (const PadModel m : pads_found()) {
        const bool lettered = m == PadModel::XboxSeries || m == PadModel::Xbox360 || m == PadModel::SteamController || m == PadModel::SteamDeck;
        const bool shapes = m == PadModel::DualSense || m == PadModel::DualShock4 || m == PadModel::DualShock3;
        if ((letters && lettered) || (!letters && shapes)) return model = m;
    }
    return model = letters ? PadModel::XboxSeries : PadModel::DualSense;
}

const padmesh::Mesh& mesh_of(PadModel m) {
    switch (m) {
    case PadModel::DualShock4: return padmesh::dualshock4::kMesh;
    case PadModel::DualShock3: return padmesh::dualshock3::kMesh;
    case PadModel::XboxSeries: return padmesh::xbox::kMesh;
    case PadModel::Xbox360: return padmesh::xbox360::kMesh;
    case PadModel::SwitchPro: return padmesh::switchpro::kMesh;
    case PadModel::SteamController: return padmesh::steamcontroller::kMesh;
    case PadModel::SteamDeck: return padmesh::steamdeck::kMesh;
    case PadModel::Keys: return padmesh::keyboard::kMesh;
    case PadModel::DualSense: break;
    }
    return padmesh::dualsense::kMesh;
}
const padmesh::Mesh& pad_mesh() { return mesh_of(pad_model_now()); }
bool keys_shown() { return pad_model_now() == PadModel::Keys; }

// How much smaller a model is drawn to take a controller's room (the Steam Deck, near twice as wide
// as a controller): 1 for a controller's size.
float mesh_fit(const padmesh::Mesh& mesh) {
    static const padmesh::Mesh* at = nullptr;
    static float fit = 1;
    if (at != &mesh) {
        at = &mesh;
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < mesh.vert_count; ++i) lo = std::fmin(lo, mesh.verts[i][0] * mesh.unit), hi = std::fmax(hi, mesh.verts[i][0] * mesh.unit);
        fit = std::fmin(1.0f, 170.0f / std::fmax(hi - lo, 1.0f));
    }
    return fit;
}

// What a row asks of the hologram: how it is seen, which controls are lit, and how those are worked.
struct PadAsk {
    PadView view;
    float lit[padmesh::kControlCount] = {};
};

// The whole controller from a little above, its face to the eye.
PadView pad_overview() { return {-14 * kDeg, -24 * kDeg, 0, 1.0f, {0, -9, -12}}; }
// Turned so control `c` is seen: `pull` of the way from the middle to it at the view's middle. (Not
// across for a control on the left: the model keeps clear of the labels down its right, and moves
// a little left as it grows.)
PadView pad_toward(const padmesh::Mesh& mesh, int c, float yaw, float pitch, float zoom, float pull) {
    const V3 middle = pad_overview().target, at = PadDraw::v3(mesh.parts[c].anchor);
    V3 target = vec::add(middle, vec::mul(vec::sub(at, middle), pull));
    if (at.x < 0) target.x = middle.x + (zoom - 1) * 55.0f;
    return {yaw * kDeg, pitch * kDeg, 0, zoom, target};
}

// A Buttons row's shoulder (by its setting: 0 to 3, L1 L2 R1 R2), or -1.
int shoulder_of(const std::string& key) {
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        if (key == strafe::kShoulderInfo[i].key) return i;
    }
    return -1;
}

PadAsk buttons_ask(const std::string& key) {
    const padmesh::Mesh& mesh = pad_mesh();
    PadAsk ask;
    ask.view = pad_overview();
    if (const int shoulder = shoulder_of(key); shoulder >= 0) {
        const int c = kPadShoulders[shoulder];
        const bool left = shoulder < 2, trigger = shoulder % 2 == 1;
        ask.lit[c] = 1;
        ask.view = pad_toward(mesh, c, left ? 24.0f : -24.0f, trigger ? 64.0f : 40.0f, 1.12f, trigger ? 0.5f : 0.3f);
    } else if (key == "l3") {  // the left stick pressed in
        ask.lit[padmesh::kLStick] = 1;
        ask.view = pad_toward(mesh, padmesh::kLStick, 16.0f, -36.0f, 1.2f, 0.35f);
    } else if (key == "auto_gadgets" && dpad_on()) {  // the d-pad's gadgets
        for (const int c : {padmesh::kDUp, padmesh::kDRight, padmesh::kDDown, padmesh::kDLeft}) ask.lit[c] = 1;
        ask.view = {20 * kDeg, -14 * kDeg, 0, 1.0f, pad_overview().target};  // (turned to it, not drawn to it: room for its leaders)
    } else if (key == "auto_gadgets") {  // Fire at a gadget's target
        ask.lit[padmesh::kCircle] = 1;
        for (int i = 0; i < strafe::kShoulderCount; ++i)
            if (s.config.actions[i] == strafe::Action::Fire) ask.lit[kPadShoulders[i]] = 1;
        ask.view = {-20 * kDeg, -10 * kDeg, 0, 1.0f, pad_overview().target};
    }
    return ask;
}

// ---------------------------------------------------------------------------------------------
// What the button does: Ratchet, small, in a corner of the picture
// ---------------------------------------------------------------------------------------------

// What plays there: the action a button is set to, or a row's own.
enum class Act { None, Jump, Fire, Crouch, Aim, ToggleAim, HoldStrafe, ToggleStrafe, Wrench, Throw, QuickSelect, LockStrafe, CrouchRow, StrafeJump, Gadgets };

Act act_of(strafe::Action a) {
    switch (a) {
    case strafe::Action::HoldStrafe: return Act::HoldStrafe;
    case strafe::Action::ToggleStrafe: return Act::ToggleStrafe;
    case strafe::Action::Jump: return Act::Jump;
    case strafe::Action::Fire: return Act::Fire;
    case strafe::Action::Crouch: return Act::Crouch;
    case strafe::Action::Aim: return Act::Aim;
    case strafe::Action::ToggleAim: return Act::ToggleAim;
    case strafe::Action::Wrench: return Act::Wrench;
    case strafe::Action::Throw: return Act::Throw;
    case strafe::Action::QuickSelect: return Act::QuickSelect;
    default: return Act::None;
    }
}

// What the scene tells the hologram: the button down now (it presses with him), the left stick's push,
// and (Wrench/Crouch's Joe Wrench) Jump down now.
struct ActNow {
    bool held = false, jump = false;
    float stick_x = 0, stick_y = 0;
    int only = -1;  // the one control the press is on, lit or not (-1: every lit one)
};

// The action played from `t` seconds on, round and round, in the box (drawn unless `p` is dry): he
// does it as the button goes down. `whole`: the box a tab's whole picture, not a corner, the camera
// back about as far as the other previews'.
ActNow act_scene(const Pen& p, float x, float y, float w, float h, Act act, double t, bool whole = false) {
    ActNow now;
    const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
    const auto within = [](float u, float a, float b) { return u >= a && u < b; };
    constexpr float kTap = 0.14f;  // a press and let go
    // The way he faces; the camera a little round to his right. (Where the floor goes by under the
    // game's own Ratchet, he faces along its grid: it comes round again as it was.)
    const bool model = g_fig.ready();
    const float yaw = model && (act == Act::CrouchRow || act == Act::Gadgets) ? 0.0f : 0.6f;
    float cam_yaw = yaw + 0.3f, pitch = -0.15f, boom = 3.3f;  // (closer than the game's: the scene is small)
    const V3 fw = {std::cos(yaw), std::sin(yaw), 0}, side = {std::sin(yaw), -std::cos(yaw), 0};  // ahead; to his right
    V3 at{0, 0, 0};
    V3 focus{0, 0, 0};  // what the camera goes with (his place, where the scene follows him)
    float facing = yaw, stride = 0, step_dir = 0;
    bool aiming = false, him = true, crosshair = false;
    Moves mv;
    // What else is in the scene.
    float flash = 0;                    // a shot's, 0 to 1
    bool trooper = false, hit = false;  // a trooper down range, lit as he is hit
    bool wrench = false;                // the wrench in the air
    V3 wrench_at{0, 0, 0};
    float wrench_turn = 0;
    int wheel = -1;                     // Quick Select open: its slot chosen
    bool target = false, tether = false, target_lit = false;  // a Swingshot target over him, and his line to it
    float tether_out = 1;  // how far its line has flown, 0 to 1
    // (The game's own swing: the targets a row, kSwingOn apart, and he comes down a target on.)
    constexpr float kSwingOn = 4.0f;
    const V3 target_at = vec::add(vec::mul(fw, model ? 5.4f : 3.2f), {0, 0, 3.3f});
    Behind view{};
    bool glide = false;
    const auto throw_wrench = [&](float u, float from) {  // out 7 units and back, in 1.1 s
        const float v = (u - from) / 1.1f;
        if (v < 0 || v >= 1) return;
        wrench = true, mv.thrown = true;
        if (s.crouch == CrouchMode::Standard) mv.toss = v;  // (the game's own throw; the mod's has no pose of its own)
        wrench_at = vec::add(vec::add(at, vec::mul(fw, 0.5f + 6.5f * std::sin(kPi * v))), {0, 0, 0.8f + mv.rise});
        wrench_turn = u * 26.0f;
    };
    // (The game's own throw takes him a step forward and its catch a step back: room for both.)
    const bool own_throw = (act == Act::Throw || act == Act::CrouchRow) && s.crouch == CrouchMode::Standard && model;
    if (own_throw) at = vec::mul(fw, 0.45f);
    switch (act) {
    case Act::Jump: {
        const float u = static_cast<float>(std::fmod(t, 2.0f)), v = (u - 0.36f) / 0.75f;
        now.held = within(u, 0.3f, 0.3f + kTap);
        if (v > 0 && v < 1) mv.rise = 1.25f * 4 * v * (1 - v), mv.tuck = std::sin(kPi * v) * 0.8f, mv.air = v;
        if (model) focus.z = 0.55f * mv.rise;  // (his arms go up as he jumps: the camera up with him, to keep them in)
        break;
    }
    case Act::Fire: {
        const float u = static_cast<float>(std::fmod(t, 2.4f));
        now.held = within(u, 0.3f, 1.5f);
        aiming = trooper = true;
        if (now.held) flash = 1.0f - std::fmod(u - 0.3f, 0.2f) / 0.09f, hit = flash > 0;
        break;
    }
    case Act::Crouch: {
        const float u = static_cast<float>(std::fmod(t, 2.6f));
        now.held = within(u, 0.3f, 1.7f);
        mv.crouch = smooth((u - 0.3f) / 0.2f) - smooth((u - 1.7f) / 0.2f);
        break;
    }
    case Act::Aim:
    case Act::ToggleAim: {
        const float u = static_cast<float>(std::fmod(t, 3.2f));
        now.held = act == Act::Aim ? within(u, 0.4f, 2.0f) : within(u, 0.4f, 0.4f + kTap) || within(u, 2.0f, 2.0f + kTap);
        const bool in = within(u, 0.4f, 2.0f);
        const float k = in ? std::clamp((u - 0.4f) * 60.0f / kAimEaseTicks, 0.0f, 1.0f) : u >= 2.0f ? 1.0f - std::clamp((u - 2.0f) / kAimOut, 0.0f, 1.0f) : 0.0f;
        cam_yaw = yaw, pitch = -0.1f;
        view = aim_glide({0, 0, 0}, cam_yaw, pitch, k, !in, him);
        glide = aiming = trooper = true;
        crosshair = in && !him;
        break;
    }
    case Act::HoldStrafe:
    case Act::ToggleStrafe:
    case Act::LockStrafe: {
        // Side to side: strafing, he faces ahead and sidesteps, his weapon up; else he turns into his run.
        const float u = static_cast<float>(std::fmod(t, 3.0f)), swing = 2 * kPi * u / 1.5f;
        const bool swapped = act != Act::LockStrafe && within(u, 0.75f, 2.25f);
        if (act == Act::HoldStrafe) now.held = swapped;
        if (act == Act::ToggleStrafe) now.held = within(u, 0.75f, 0.75f + kTap) || within(u, 2.25f, 2.25f + kTap);
        const bool strafing = (s.lock != Lock::Off) != swapped;
        // To his right and back; > 0 going right. The game's own Ratchet at his run, as the stick held
        // over moves him: there and back at one speed (its turns rounded), the camera going with him, a
        // little behind.
        constexpr float kTurns = 0.97f;
        const float wave = model ? std::asin(kTurns * std::sin(swing)) / std::asin(kTurns) : std::sin(swing);
        const float reach = model ? kHeroRun * 1.5f / (2 * kPi) * std::asin(kTurns) / kTurns : 1.4f;
        const float out = reach * wave, going = std::cos(swing);
        at = vec::mul(side, out);
        if (model) focus = vec::mul(side, out - 0.55f * going);
        // (How far he has walked, there and back: his stride goes on as he turns.)
        const float halves = std::floor(swing / kPi + 0.5f);
        stride = reach * (2 * halves + wave * (std::fmod(halves, 2.0f) == 0 ? 1.0f : -1.0f)) * 5.5f + 0.001f;
        if (strafing) step_dir = going > 0 ? -kPi / 2 : kPi / 2, aiming = true;
        else facing = yaw + (going > 0 ? -kPi / 2 : kPi / 2);
        now.stick_x = going > 0 ? 1.0f : -1.0f;
        cam_yaw = yaw;
        break;
    }
    case Act::Wrench: {
        const float u = static_cast<float>(std::fmod(t, 1.8f)), v = (u - 0.34f) / 0.667f;  // the game's own swing: 40 ticks
        now.held = within(u, 0.3f, 0.3f + kTap);
        if (v > 0 && v < 1) mv.swing = v;
        break;
    }
    case Act::Throw: {
        const float u = static_cast<float>(std::fmod(t, 2.2f));
        now.held = within(u, 0.3f, 0.3f + kTap);
        throw_wrench(u, 0.36f);
        trooper = true, hit = wrench && within(u, 0.36f + 0.45f, 0.36f + 0.65f);
        break;
    }
    case Act::QuickSelect: {
        const float u = static_cast<float>(std::fmod(t, 2.6f));
        now.held = within(u, 0.4f, 1.9f);
        if (now.held) wheel = static_cast<int>((u - 0.4f) / 0.36f) % 8;
        break;
    }
    case Act::CrouchRow: {
        // He runs on, crouches and throws his wrench: Going Commando's own stops him for it; Deadlocked's
        // does not; Joe Wrench's throws in the air too.
        const float u = static_cast<float>(std::fmod(t, 3.0f));
        const bool stops = s.crouch == CrouchMode::Standard, air = s.crouch == CrouchMode::JoeWrench;
        now.held = within(u, 1.0f, 1.0f + kTap * 1.6f);
        const float stopped = stops ? smooth((u - 0.85f) / 0.15f) - smooth((u - 2.1f) / 0.2f) : 0.0f;
        // (The game's own Ratchet at his run, the floor going by under him: as far in the scene's time
        // as brings its grid round again.)
        const float ran = stops ? std::fmin(u, 0.9f) + std::fmax(0.0f, u - 2.2f) : u;
        const float gone = ran * (stops ? 10.0f / 1.7f : 6.0f);
        stride = (model ? gone * 5.5f : ran * 9.0f) + 0.001f;
        if (stopped > 0.5f) stride = 0;
        if (model) at = vec::add(at, vec::mul(fw, std::fmod(gone, 2.0f))), focus = vec::sub(at, vec::mul(fw, own_throw ? 0.45f : 0.0f));
        now.stick_y = stopped > 0.5f ? 0.0f : 1.0f;
        if (air) {
            now.jump = within(u, 0.79f, 0.79f + kTap);
            const float v = (u - 0.85f) / 0.75f;
            if (v > 0 && v < 1) mv.rise = 1.1f * 4 * v * (1 - v), mv.tuck = std::sin(kPi * v) * 0.7f, mv.air = v;
            if (model) focus.z = 0.55f * mv.rise;
        } else {
            // (Thrown on the run, the game's own Ratchet runs on as he was: seen in play.)
            mv.crouch = (smooth((u - 0.95f) / 0.15f) - smooth((u - 1.5f) / 0.2f)) * (stops ? 1.0f : model ? 0.0f : 0.55f);
        }
        throw_wrench(u, 1.08f);
        break;
    }
    case Act::StrafeJump: {
        // Strafing to his right and back to his left, his weapon up, Jump pressed and pressed again: as
        // the game shipped, a side flip (the second press does nothing); Deadlocked's, the jump and its
        // double jump. (As the game moves him, seen in play: off the floor 5 ticks after the press; the
        // flip 2.74 up at 31 ticks, down at 57; the jump 0.95 up by the second press at 16, the double
        // jump 2.50 up at 36.5, down at 62.5; strafing 5.1 a second, in the air as on the floor.)
        constexpr float kHalf = 2.0f, kEase = 0.2f, kSpeed = 5.1f, kPress = 0.5f, kAgain = 16 / 60.0f;
        const float u = static_cast<float>(std::fmod(t, 2 * kHalf)), v = std::fmod(u, kHalf);
        const bool back = u >= kHalf;  // (to his left)
        // How far he has gone this way: up to speed, on at it, slowed to go back.
        const auto gone = [&](float q) {
            return kSpeed * (q < kEase ? q * q / (2 * kEase) : q < kHalf - kEase ? q - kEase / 2 : kHalf - kEase - (kHalf - q) * (kHalf - q) / (2 * kEase));
        };
        const float way = gone(kHalf), d = gone(v), out = back ? way - d : d;
        const float pace = std::fmin(1.0f, std::fmin(v, kHalf - v) / kEase) * (back ? -1.0f : 1.0f);  // > 0 to his right
        now.stick_x = back ? -1.0f : 1.0f;
        now.jump = within(v, kPress, kPress + kTap) || within(v, kPress + kAgain, kPress + kAgain + kTap);
        const float k = (v - kPress) * 60;  // ticks since the press
        if (s.strafe_jump == StrafeJumpMode::Standard) {
            if (k > 5 && k < 57) {
                const float q = (k - 31) / 26;
                mv.rise = 2.74f * (1 - q * q), mv.air = (k - 5) / 52, mv.air_seq = back ? kSeqFlipLeft : kSeqFlipRight;
                mv.tuck = std::sin(kPi * mv.air) * 0.9f;
            }
        } else if (k > 5 && k < 16) {
            const float q = k - 5;
            mv.rise = 0.123f * q - 0.0033f * q * q, mv.air = q / 50, mv.tuck = q / 11 * 0.6f;
        } else if (k >= 16 && k < 62.5f) {
            const float q = (k - 36.5f) / 20.5f;
            mv.rise = 2.50f - 1.55f * q * q, mv.air = (k - 16) / 46.5f, mv.air_seq = kSeqDouble;
            mv.tuck = (1 - mv.air) * 0.6f + std::sin(kPi * mv.air) * 0.3f;
        }
        at = vec::mul(side, out);
        // (The camera going with him a little behind, and up with him part of the way.)
        focus = vec::add(vec::mul(side, out - 0.55f * pace), {0, 0, 0.65f * mv.rise});
        // (In the air his gait stops: his hips come round to his front for the flip.)
        stride = mv.air >= 0 ? 0.0f : ((back ? way : 0.0f) + d) * 5.5f + 0.001f;
        step_dir = back ? kPi / 2 : -kPi / 2, aiming = true;
        break;
    }
    case Act::Gadgets: {
        // Fire under a Swingshot target: with the Swingshot equipping itself he swings from it, the
        // gadget out and away again by itself; without, his weapon only fires. D-Pad: Down puts the
        // Swingshot in his hand, Fire swings him, Down again gives his weapon back.
        const bool dpad = dpad_on();
        const bool swings = dpad || (auto_takes(g_auto.tier, Gadget::Swingshot) && !others().auto_gadgets);
        const float kFire = dpad ? 0.95f : 0.5f;
        constexpr float kDown = 0.35f, kDownAgain = 3.0f;  // D-Pad: Down, and Down again
        const float u = static_cast<float>(std::fmod(t, dpad ? 3.8f : 3.0f)), v = (u - kFire - 0.1f) / 1.5f;
        if (dpad) {  // (Down on the d-pad; Fire the game's own, Circle)
            const bool down = within(u, kDown, kDown + kTap) || within(u, kDownAgain, kDownAgain + kTap);
            now.held = down || within(u, kFire, kFire + kTap);
            now.only = down ? padmesh::kDDown : padmesh::kCircle;
        } else {
            now.held = within(u, kFire, kFire + kTap);
        }
        // (D-Pad: the Swingshot comes to his hand a moment after Down, his weapon after Down again.)
        const bool swingshot_out = dpad && u >= kDown + 0.25f && u < kDownAgain + 0.25f;
        target = true;
        if (swings && model) {
            // As the game swings him (seen in play): its line out to the target, he hangs from it and
            // lies along it as it draws him up, lets go as his hand comes to it, and drops. He comes
            // down a target on: the scene as it began.
            constexpr float kZipAfter = 10 / 60.0f, kZipFor = 0.42f, kDropFor = 0.3f, kLandFor = 24 / 60.0f;
            const float kZip = kFire + kZipAfter;
            const float far = vec::dot(target_at, fw), reach = std::hypot(far, target_at.z);
            const float along_f = far / reach, along_z = target_at.z / reach;
            const float go_f = far - 2.0f * along_f, go_z = target_at.z - 2.0f * along_z;  // his feet as he lets go
            float f = 0, z = 0;
            aiming = true;  // (his weapon in his hand before, and after)
            if (within(u, kFire, kZip)) {
                mv.hang = 1, mv.hang_ticks = (u - kFire) * 60;
                tether = true, tether_out = (u - kFire) / (kZip - kFire);
            } else if (within(u, kZip, kZip + kZipFor)) {
                const float k = (u - kZip) / kZipFor;
                f = go_f * k, z = go_z * k;
                mv.hang = 2, mv.hang_ticks = (u - kZip) * 60;
                mv.lean = (kPi / 2 - std::asin(along_z)) * std::fmin(1.0f, mv.hang_ticks / 4);
                tether = target_lit = true;
            } else if (within(u, kZip + kZipFor, kZip + kZipFor + kDropFor)) {
                const float k = (u - kZip - kZipFor) / kDropFor;
                f = go_f + (kSwingOn - go_f) * smooth(k), z = go_z * (1 - k * k);
                mv.hang = 3, mv.hang_ticks = (u - kZip - kZipFor) * 60;
                mv.lean = (kPi / 2 - std::asin(along_z)) * (1 - smooth(k / 0.7f));
            } else if (u >= kZip + kZipFor + kDropFor) {
                f = kSwingOn;
                const float ticks = (u - kZip - kZipFor - kDropFor) * 60;
                if (ticks < kLandFor * 60) mv.hang = 4, mv.hang_ticks = ticks;
            }
            at = vec::mul(fw, f), mv.rise = z;
            if (swingshot_out) aiming = false, mv.swingshot = true;
            // (Seen from his side, the camera going with him: the target ahead of him in the picture.)
            focus = vec::add(vec::mul(fw, 1.3f + kSwingOn * smooth((u - kZip) / (kZipFor + kDropFor))), {0, 0, 0.45f * z});
            cam_yaw = yaw + 0.95f, pitch = 0.06f, boom = 5.0f;
        } else if (swings) {
            if (v > 0 && v < 1) {
                tether = target_lit = true;
                const float swing = std::sin(kPi * v);
                at = vec::mul(fw, 2.4f * swing);
                mv.rise = 1.3f * swing, mv.tuck = swing * 0.6f, mv.thrown = true, mv.air = 0.3f;  // (his arms up, as he hangs)
            }
        } else {
            aiming = true;
            if (within(u, 0.5f, 0.6f)) flash = 1.0f - (u - 0.5f) / 0.1f;
        }
        if (boom == 3.3f) cam_yaw = yaw + 0.5f, pitch = 0.02f;
        break;
    }
    default: break;
    }
    if (p.dry) return now;
    if (!glide) view = {boom_eye(vec::add(focus, {0, 0, 1.25f}), cam_yaw, pitch, whole ? boom * 1.6f : boom), cam_yaw, pitch};
    const Scene sc(p, x, y, w, h, view.eye, view.yaw, view.pitch);
    sc.sky_and_floor();
    if (trooper) sc.mannequin(vec::mul(fw, 7.0f), yaw + kPi, 0, false, hit ? 0xFF6850F0u : 0xE04030C0u);
    if (target) {  // the target: a ring in the air, lit as he swings from it (the game's own Ratchet: a row of them)
        for (int i = model && act == Act::Gadgets ? -1 : 0; i <= (model && act == Act::Gadgets ? 3 : 0); ++i) {
            const std::uint32_t c = target_lit && i == 0 ? 0xFFB040F0u : 0x8DDEFFB0u;
            const V3 ring = vec::add(target_at, vec::mul(fw, kSwingOn * static_cast<float>(i)));
            sc.circle_facing(ring, 0.32f, 1.4f, c, 24);
            sc.ball(ring, 0.1f, c);
        }
    }
    // (His hand and his weapon's muzzle: the game's own model's, where he is drawn as it.)
    Scene::Held held;
    if (him) held = sc.ratchet(at, facing, stride, aiming, 0x5CF0FFE8u, step_dir, mv);
    const V3 hand = held.model ? held.hand : vec::add(vec::add(at, vec::mul(fw, 0.3f)), {0, 0, 0.8f + mv.rise});
    if (tether) sc.line(hand, vec::add(hand, vec::mul(vec::sub(target_at, hand), std::clamp(tether_out, 0.0f, 1.0f))), 1.0f, 0xFFD890E0u);
    if (wrench) sc.wrench_thrown(wrench_at, wrench_turn);
    if (flash > 0 && him) {  // a shot: its flash at the muzzle, its streak down range
        const V3 muzzle = held.model ? held.muzzle : vec::add(vec::add(at, vec::add(vec::mul(fw, 0.52f), vec::mul(side, 0.11f))), {0, 0, 0.81f});
        sc.ball(muzzle, 0.15f, PadDraw::rgba(0xFFD070, 0.85f * flash));
        sc.line(muzzle, vec::add(muzzle, vec::mul(fw, 6.4f)), 0.9f, PadDraw::rgba(0xFFE0A0, 0.6f * flash));
    }
    const float cx = x + w / 2, cy = y + h / 2;
    if (crosshair) reticle_preview(p, cx, cy, 0.7f, !him);
    if (wheel >= 0) {  // Quick Select: its ring of eight, one chosen
        const float r = h * 0.3f;
        for (int i = 0; i < 8; ++i) {
            const float a = -kPi / 2 + 2 * kPi * i / 8, sx = cx + std::cos(a) * r * p.ax, sy = cy + std::sin(a) * r;
            p.sprite(g_art.dot, sx, sy, h * 0.17f, h * 0.17f, 0, i == wheel ? 0x1E5C7CF0u : 0x001724D8u);
            p.sprite(g_art.ring, sx, sy, h * 0.17f, h * 0.17f, 0, i == wheel ? kArtOrange : kArtEdge);
        }
    }
    return now;
}

// ---------------------------------------------------------------------------------------------
// The picture
// ---------------------------------------------------------------------------------------------

// The hologram as it is now: its view eased toward the row's, its lights and its worked controls.
struct PadNow {
    PadView view, rate;
    PadPose pose;
    double last = 0, lit_at = 0, opened = -1;
    const padmesh::Mesh* mesh = nullptr;  // the model shown (another controller picked up: its own switches on)
    int row = -1, value = -1;  // what plays in the corner, and since when
    double act_at = 0;
} g_pad_now;

// One value eased to another, smoothly off and on (a spring that never passes it).
void pad_ease(float& at, float& rate, float to, float dt, float quick = 7.0f) {
    rate += (quick * quick * (to - at) - 2 * quick * rate) * dt;
    at += rate * dt;
}

// A leader from a label's end to its control, a dot on it: straight, or (`knee`) level from the label
// to near the control, then to it.
void pad_leader(const BoxPen& box, float x0, float y0, float px, float py, bool lit, bool knee) {
    const Pen& p = box.p;
    const std::uint32_t c = lit ? 0xFFB040F0u : 0xC8E8FFC8u;
    const float t = box.thick(0.5f, 1.2f) * 2;
    if (knee) {
        const float out = std::fmin(std::fabs(py - y0) * 0.6f, 12.0f) * p.ax;
        float kx = px + (x0 > px ? out : -out);
        kx = x0 > px ? std::fmin(kx, x0) : std::fmax(kx, x0);
        box.line(g_art.line, x0, y0, kx, y0, t, c);
        box.line(g_art.line, kx, y0, px, py, t, c);
    } else {
        box.line(g_art.line, x0, y0, px, py, t, c);
    }
    if (px > box.x0 && px < box.x1 && py > box.y0 && py < box.y1) p.sprite(g_art.dot, px, py, 3.4f, 3.4f, 0, c);
}

// The keyboard and mouse's own (menu_keys.ipp).
void visual_keys(const Pen& p, float x, float y, float w, float h, const std::vector<Row>& rows, int cursor);
void mini_keys(const Pen& p, float x, float y, float w, float h, const PadInput& in);

void visual_buttons(const Pen& p, float x, float y, float w, float h, const std::vector<Row>& rows, int cursor) {
    if (keys_shown()) return visual_keys(p, x, y, w, h, rows, cursor);
    const padmesh::Mesh& mesh = pad_mesh();
    const std::string key = rows.empty() ? std::string() : rows[std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1)].key;
    const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
    // The scene fills the panel, inside its frame (drawn again over its edge, below).
    const float bx = x + 4 * p.ax, by = y + 9, bw = w - 8 * p.ax, bh = h - 18;
    const BoxPen box{p, bx, by, bx + bw, by + bh};
    // The plan, in the box's middle (a very wide box has backdrop to each side of it), the same at
    // every shape: the controller with its labels down each side, each led to its control; the corner
    // scene at the bottom right. In a narrower box the controller is smaller and further left, so the
    // right-hand labels (kLabels: their column and their leaders' room) still stand clear of it.
    const float wt = std::fmin(bw / p.ax, 560.0f);  // the plan's true width
    const float px0 = bx + bw / 2 - wt / 2 * p.ax, px1 = px0 + wt * p.ax;
    constexpr float kLabels = 101.0f;
    const float inset_w = std::clamp(wt * 0.33f, 104.0f, 150.0f), inset_h = inset_w * 0.8f;
    const float ix = px1 - (inset_w + 5) * p.ax, iy = by + bh - inset_h - 5;
    const float k = std::fmin(std::fmin(wt * 0.6f, wt - kLabels - 4) / 160.0f, bh * 0.56f / 112.0f);
    const float plan_mx = px0 + std::fmin(wt * 0.43f, wt - kLabels - 80 * k) * p.ax;  // the model's middle as planned
    const float rest_y = by + bh * 0.5f;

    // What plays in the corner: the row's action (a button's: what it is set to), from when the row
    // or its value was chosen.
    PadNow& now = g_pad_now;
    const double clock = art_clock();
    PadAsk ask = buttons_ask(key);
    // A narrower box has less room beside the controller (`beside`: true units clear at its left as
    // it rests): it still turns to the control asked for, but comes less far toward it.
    const float beside = (plan_mx - px0) / p.ax - 80 * k;
    {
        const float room = std::clamp(beside / (34.0f * k), 0.0f, 1.0f);
        const V3 middle = pad_overview().target;
        ask.view.zoom = 1 + (ask.view.zoom - 1) * room;
        ask.view.target = vec::add(middle, vec::mul(vec::sub(ask.view.target, middle), room));
    }
    const int shoulder = shoulder_of(key);
    const bool gadgets = key == "auto_gadgets";
    const strafe::Action action = shoulder >= 0 ? s.config.actions[shoulder] : key == "l3" ? s.config.l3 : strafe::Action::None;
    const Act act = gadgets ? Act::Gadgets : act_of(action);
    const int value = gadgets ? static_cast<int>(g_auto.tier) : static_cast<int>(action);
    if (now.opened != g_page_opened || clock - now.last > 0.5 || now.mesh != &mesh) {
        now = PadNow{};
        now.opened = g_page_opened, now.lit_at = clock, now.mesh = &mesh;
        now.view = ask.view;
        now.view.pitch -= 0.5f, now.view.zoom *= 0.9f;  // it comes up turning to its place
    }
    if (now.row != cursor || now.value != value) now.row = cursor, now.value = value, now.act_at = clock;
    Pen dry = p;
    dry.dry = true;
    const double act_t = clock - now.act_at;
    const ActNow doing = act_scene(dry, 0, 0, 1, 1, act, act_t);
    // Eased on by the time since it was last drawn (none of a long gap).
    const float passed = static_cast<float>(std::clamp(clock - now.last, 0.0, 0.1));
    now.last = clock;
    const int steps = std::max(1, static_cast<int>(std::ceil(passed * 240)));
    for (int i = 0; i < steps; ++i) {
        const float dt = passed / steps;
        pad_ease(now.view.yaw, now.rate.yaw, ask.view.yaw, dt);
        pad_ease(now.view.pitch, now.rate.pitch, ask.view.pitch, dt);
        pad_ease(now.view.roll, now.rate.roll, ask.view.roll, dt);
        pad_ease(now.view.zoom, now.rate.zoom, ask.view.zoom, dt);
        pad_ease(now.view.target.x, now.rate.target.x, ask.view.target.x, dt);
        pad_ease(now.view.target.y, now.rate.target.y, ask.view.target.y, dt);
        pad_ease(now.view.target.z, now.rate.target.z, ask.view.target.z, dt);
        const float quick = 1 - std::exp(-dt * 14), snap = 1 - std::exp(-dt * 30);
        for (int c = 0; c < padmesh::kControlCount; ++c) {
            // The lit controls worked as he does it: pressed with the button, the stick pushed his way.
            const bool stick = mesh.parts[c].kind == padmesh::kPartStick, lit = ask.lit[c] > 0.5f;
            now.pose.lit[c] += (ask.lit[c] - now.pose.lit[c]) * quick;
            const bool pressed = doing.held && (doing.only >= 0 ? c == doing.only : lit);
            now.pose.press[c] += ((pressed ? 1.0f : 0.0f) - now.pose.press[c]) * snap;
            now.pose.tilt_x[c] += ((lit && stick ? doing.stick_x : 0.0f) - now.pose.tilt_x[c]) * quick;
            now.pose.tilt_y[c] += ((lit && stick ? doing.stick_y : 0.0f) - now.pose.tilt_y[c]) * quick;
        }
    }
    // It floats: a slow sway and a little rise and fall.
    PadView view = now.view;
    view.yaw += 3.5f * kDeg * static_cast<float>(std::sin(clock * 0.61));
    view.pitch += 2.0f * kDeg * static_cast<float>(std::sin(clock * 0.47 + 1.0));
    const float age = static_cast<float>(clock - now.lit_at);
    const float my = rest_y + 1.5f * static_cast<float>(std::sin(clock * 0.9));
    const float fit = mesh_fit(mesh);  // (the model drawn smaller to take a controller's room; the plan as it is)
    // Kept inside the panel: a long model turned to a control at its far end (the Steam Deck's right
    // trigger) would run out past the panel's left edge, so it is moved right by as much as it
    // would be over (by the view as it settles, not as it sways: no shake), never into the labels
    // down its right.
    float mx = plan_mx;
    {
        const PadShot reach = PadDraw::draw(box, mesh, now.view, PadPose{}, plan_mx, rest_y, k * fit, age, PadDraw::Bounds);
        const float edge = 8 * p.ax;
        const float over = (box.x0 + edge) - reach.left, room = (px1 - (kLabels + 6) * p.ax) - reach.right;
        if (over > 0) mx += std::fmin(over, std::fmax(0.0f, room));
    }
    pad_backdrop(box, mx, rest_y, 150 * k, smooth(age / 0.4f));
    const PadShot shot = PadDraw::draw(box, mesh, view, now.pose, mx, my, k * fit, age);

    // The labels: a chip a control, led to it wherever the model has turned.
    const float show = smooth((age - 0.55f) / 0.3f);
    if (show > 0.02f) {
        const PadShot rest = PadDraw::draw(box, mesh, now.view, PadPose{}, mx, rest_y, k * fit, age, PadDraw::Measure);
        const auto on = [&](int c) { return now.pose.lit[c] > 0.5f; };
        const float left_x = px0 + 8 * p.ax, right_x = px1 - 8 * p.ax, row = 16.0f;
        // The shoulders', at the top corners: the trigger's over the bumper's.
        const std::uint32_t bit_of[4] = {OPENRAC_PAD_L1, OPENRAC_PAD_L2, OPENRAC_PAD_R1, OPENRAC_PAD_R2};
        for (int i = 0; i < 4; ++i) {
            const bool left = i < 2, trigger = i % 2 == 1;
            const int c = kPadShoulders[i];
            const std::string text = (others_shoulders() & (1u << i)) != 0 ? tr("Other Mod") : tr(title_case(strafe::action_name(s.config.actions[i])));
            const float cy = by + (trigger ? 15.0f : 32.0f);
            const auto ends = art_chip(p, !left, left ? left_x : right_x, cy, bit_of[i], text, on(c));
            pad_leader(box, left ? ends.second : ends.first, cy, shot.x[c], shot.y[c], on(c), false);
        }
        const struct { int c; const char* text; } face[] = {
            {padmesh::kTriangle, "Quick Select"}, {padmesh::kCircle, "Fire"}, {padmesh::kCross, "Jump"}, {padmesh::kSquare, "Wrench"}, {padmesh::kRStick, "Look Around"}};
        const bool l3 = s.config.l3 != strafe::Action::None || key == "l3";
        const std::string l3_text = tr(title_case(strafe::action_name(s.config.l3)));
        // The face buttons' and the right stick's down the right, each level with its control as the
        // view has settled (they follow the model as it turns, not as it sways), pushed down by the
        // one above it, then all up to clear the corner scene. The left stick's at the left, beside
        // the controller where there is room for it, else under it.
        const float top_y = by + 54, low_y = iy - 12;
        float cy[5];
        for (int i = 0; i < 5; ++i) cy[i] = std::fmax(rest.y[face[i].c], i == 0 ? top_y : cy[i - 1] + row);
        const float over = std::fmax(0.0f, cy[4] - low_y);
        for (int i = 0; i < 5; ++i) cy[i] = std::fmax(top_y + i * row, cy[i] - over);
        for (int i = 0; i < 5; ++i) {
            const int c = face[i].c;
            const auto ends = art_chip(p, true, right_x, cy[i], 0, tr(face[i].text), on(c));
            pad_leader(box, ends.first, cy[i], shot.x[c], shot.y[c], on(c), true);
        }
        const int c = padmesh::kLStick;
        // D-Pad: the d-pad's gadgets under it, a chip a direction (on every row: the d-pad is theirs).
        const bool dpad = dpad_on();
        const float under = std::clamp((56 - beside) / 24, 0.0f, 1.0f);
        const float below = (l3 ? row : 0.0f) + (dpad ? 4 * row : 0.0f);
        const float ly = std::clamp(rest.y[c] + 30 + (rest_y + 60 * k + 12 - (rest.y[c] + 30)) * under, top_y, by + bh - 16 - below);
        const auto ends = art_chip(p, false, left_x, ly, 0, tr("Walk, Run"), on(c));
        pad_leader(box, ends.second, ly, shot.x[c], shot.y[c], on(c), true);
        const float walk_end = l3 ? art_chip(p, false, left_x, ly + row, OPENRAC_PAD_L3, l3_text, on(c)).second : 0.0f;
        if (dpad) {
            // Their leaders as one: each level from its chip to a line down the chips' right (clear of
            // the chips above them too), up or down it to the d-pad's height, then each to its arm.
            const struct { int c; std::uint32_t bit; std::string text; } ways[4] = {
                {padmesh::kDUp, OPENRAC_PAD_UP, tr("Dynamo")}, {padmesh::kDRight, OPENRAC_PAD_RIGHT, tr("Tractor Beam")},
                {padmesh::kDDown, OPENRAC_PAD_DOWN, tr("Swingshot")}, {padmesh::kDLeft, OPENRAC_PAD_LEFT, tr("Thermanator")}};
            float wy = ly + (l3 ? 2 : 1) * row, trunk = std::fmax(ends.second, l3 ? walk_end : 0.0f), wys[4], ends_x[4];
            float mid_x = 0, mid_y = 0;
            for (int i = 0; i < 4; ++i) {
                const auto e = art_chip(p, false, left_x, wy, ways[i].bit, ways[i].text, on(ways[i].c));
                wys[i] = wy, ends_x[i] = e.second, trunk = std::fmax(trunk, e.second);
                mid_x += shot.x[ways[i].c] / 4, mid_y += shot.y[ways[i].c] / 4;
                wy += row;
            }
            trunk += 6 * p.ax;
            const bool lit = on(padmesh::kDUp);
            const std::uint32_t c = lit ? 0xFFB040F0u : 0xC8E8FFC8u;
            const float t = box.thick(0.5f, 1.2f) * 2;
            // (where they part: the d-pad's height, beside it; not past it, nor into the chips)
            const float fork_y = std::clamp(mid_y, std::fmin(mid_y, wys[0]), wys[3]);
            const float fork_x = mid_x > trunk ? std::fmin(trunk + (mid_x - trunk) * 0.5f, mid_x - 14 * p.ax) : trunk;
            for (int i = 0; i < 4; ++i) box.line(g_art.line, ends_x[i], wys[i], trunk, wys[i], t, c);
            box.line(g_art.line, trunk, std::fmax(wys[3], fork_y), trunk, std::fmin(wys[0], fork_y), t, c);
            if (fork_x != trunk) box.line(g_art.line, trunk, fork_y, fork_x, fork_y, t, c);
            for (const auto& way : ways) {
                const float px = shot.x[way.c], py = shot.y[way.c];
                box.line(g_art.line, fork_x, fork_y, px, py, t, c);
                if (px > box.x0 && px < box.x1 && py > box.y0 && py < box.y1) p.sprite(g_art.dot, px, py, 3.4f, 3.4f, 0, c);
            }
        }
    }
    // The corner scene, in a frame of its own.
    {
        g_hologram_age = std::fmin(age - 0.3f, static_cast<float>(clock - now.act_at) + 1.0f);
        const float w_ = inset_w * p.ax;
        p.shape(229, ix, iy, w_, inset_h, 0x020A14FFu, 0.3f, false, 44);
        if (age > 0.3f) act_scene(p, ix + 2.2f * p.ax, iy + 4.5f, w_ - 4.4f * p.ax, inset_h - 9, act, act_t);
        p.shape(228, ix, iy, w_, inset_h, kArtEdge, 0.3f, false, 44);
    }
    p.shape(228, x, y, w, h, kArtEdge, 0.3f, false, 90);
}

// ---------------------------------------------------------------------------------------------
// The Camera and Gameplay tabs' picture: a row's preview, the controller small in its corner
// ---------------------------------------------------------------------------------------------

// The controller small in the preview's bottom right corner, floating: the player's own, its sticks
// pushed and its buttons pressed as the preview plays them, each lit while it is worked. It switches
// on with the preview's holograms.
struct MiniPad {
    PadPose pose;
    double last = -1;
} g_mini_pad;

void mini_pad(const Pen& p, float x, float y, float w, float h, const PadInput& in) {
    if (keys_shown()) return mini_keys(p, x, y, w, h, in);
    const padmesh::Mesh& mesh = pad_mesh();
    MiniPad& m = g_mini_pad;
    const double clock = art_clock();
    if (clock - m.last > 0.5) m.pose = PadPose{};  // (shown again: from rest)
    const float dt = static_cast<float>(std::clamp(clock - m.last, 0.0, 0.1));
    m.last = clock;
    const float quick = 1 - std::exp(-dt * 14), snap = 1 - std::exp(-dt * 30);
    for (int c = 0; c < padmesh::kControlCount; ++c) {
        const float tx = c == padmesh::kLStick ? in.left_x : c == padmesh::kRStick ? in.right_x : 0.0f;
        const float ty = c == padmesh::kLStick ? in.left_y : c == padmesh::kRStick ? in.right_y : 0.0f;
        const bool worked = in.down[c] || std::hypot(tx, ty) > 0.15f;
        m.pose.lit[c] += ((worked ? 1.0f : 0.0f) - m.pose.lit[c]) * quick;
        m.pose.press[c] += ((in.down[c] ? 1.0f : 0.0f) - m.pose.press[c]) * snap;
        m.pose.tilt_x[c] += (tx - m.pose.tilt_x[c]) * snap;
        m.pose.tilt_y[c] += (ty - m.pose.tilt_y[c]) * snap;
    }
    // As wide as a third of the box takes (true units), seen a little from above and from its right,
    // its face and its shoulders both; a soft shade under it, so it reads over the scene.
    const float wide = std::clamp(std::fmin(w / p.ax, h * 1.2f) * 0.3f, 74.0f, 104.0f), k = wide / 170.0f;
    const float mx = x + w - (wide / 2 + 6) * p.ax, my = y + h - (wide * 0.36f + 6) + 1.0f * static_cast<float>(std::sin(clock * 0.9));
    const BoxPen box{p, x, y, x + w, y + h};
    const float on = std::clamp((g_hologram_age - 0.1f) / 0.4f, 0.0f, 1.0f);
    if (on > 0 && !p.dry) {
        const float sw = wide * 0.62f * p.ax, sh = wide * 0.45f;
        const BoxPoint q[4] = {{mx - sw, my - sh, 0, 0}, {mx + sw, my - sh, 1, 0}, {mx + sw, my + sh, 1, 1}, {mx - sw, my + sh, 0, 1}};
        box.shape(g_art.disc, q, 4, PadDraw::rgba(0x000408, 0.55f * on));
    }
    PadView view{-16 * kDeg, 32 * kDeg, 0, 1.0f, pad_overview().target};
    view.yaw += 3.0f * kDeg * static_cast<float>(std::sin(clock * 0.61));
    view.pitch += 2.0f * kDeg * static_cast<float>(std::sin(clock * 0.47 + 1.0));
    PadDraw::draw(box, mesh, view, m.pose, mx, my, k * mesh_fit(mesh), g_hologram_age, PadDraw::Small);
}

// Lock Strafe and Wrench/Crouch: Ratchet doing it as it is set (the Buttons tab's corner scenes, whole).
PadInput scene_lock_strafe(const Pen& p, float x, float y, float w, float h) {
    const ActNow now = act_scene(p, x, y, w, h, Act::LockStrafe, g_play.t, true);
    PadInput in;
    in.left_x = now.stick_x, in.left_y = now.stick_y;
    return in;
}
PadInput scene_crouch(const Pen& p, float x, float y, float w, float h) {
    const ActNow now = act_scene(p, x, y, w, h, Act::CrouchRow, g_play.t, true);
    PadInput in;
    in.left_x = now.stick_x, in.left_y = now.stick_y;
    // The throw: Crouch and the wrench's own button, or the one button that does both.
    const int crouch = control_for(strafe::Action::Crouch);
    in.hold(crouch >= 0 ? crouch : control_for(strafe::Action::Throw), now.held);
    in.hold(crouch >= 0 ? padmesh::kSquare : -1, now.held);
    in.hold(control_for(strafe::Action::Jump, padmesh::kCross), now.jump);
    return in;
}
// Strafe Jump: strafing, Jump pressed twice; a side flip, or the jump and the double jump, as it is set.
PadInput scene_strafe_jump(const Pen& p, float x, float y, float w, float h) {
    const ActNow now = act_scene(p, x, y, w, h, Act::StrafeJump, g_play.t, true);
    PadInput in;
    in.left_x = now.stick_x;
    in.hold(control_for(strafe::Action::Jump, padmesh::kCross), now.jump);
    // (He strafes throughout: with Lock Strafe off, by his strafe held.)
    if (s.lock == Lock::Off) in.hold(control_for(strafe::Action::HoldStrafe), true);
    return in;
}

// A row's preview: how it moves on (`h` ticks of 60 a second), how it is drawn (giving back what it
// played with), where its view starts.
struct Preview {
    const char* row;
    void (*play)(float h);
    PadInput (*draw)(const Pen&, float, float, float, float);
    float yaw, pitch;
};
constexpr Preview kPreviews[] = {
    {"camera_style", play_style, scene_camera_style, kPi / 2, -0.14f},
    {"camera_distance", play_position, scene_position, 0.6f, 0},
    {"crosshair_size", [](float) {}, [](const Pen& p, float x, float y, float w, float h) { return scene_crosshair(p, x, y, w, h, g_play.t); }, 0.6f, 0},
    {"camera_speed", [](float h) { play_points(kSpeedPoints, 2, kSpeedPush, h); }, scene_points, 0.6f, -0.14f},
    {"vertical_sensitivity", [](float h) { play_points(kVerticalPoints, 4, kPointsPush, h); }, scene_points, 0.6f, -0.42f},
    {"camera_invert", [](float h) { play_points(kInvertPoints, 4, kPointsPush, h); }, scene_points, 0.6f, -0.2f},
    {"lock_mode", [](float) {}, scene_lock_strafe, 0, 0},
    {"crouch", [](float) {}, scene_crouch, 0, 0},
    {"strafe_jump", [](float) {}, scene_strafe_jump, 0, 0},
    {"aim_control", play_aim, scene_aim_control, 0, 0},
    {"aim_assist", play_assist, scene_aim_assist, 0.95f, kAssistPitchAt},
    {"auto_target", play_target, scene_auto_target, kTargetSide, kAssistPitchAt}};

// The Camera and Gameplay tabs' picture: the option under the cursor, with the settings as they are
// now, played in the little scene, the controller in its corner. Another option starts its own; a
// value changed is seen in the one playing.
void visual_preview(const Pen& p, float x, float y, float w, float h, const std::vector<Row>& rows, int cursor) {
    if (rows.empty()) return;
    const Row& row = rows[std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1)];
    // Picked by the row's setting (its key), not its label: a label can be renamed.
    const Preview* preview = &kPreviews[0];
    for (const Preview& q : kPreviews) {
        if (row.key == q.row) preview = &q;
    }
    static double lit_at = 0, opened = -1;
    const double now = art_clock();
    const float closer = !modern_style() || s.distance_style == 1 ? 1.0f : 0.0f;
    // (Hybrid: the camera its preview has up now; a row with no story of it, the Modern.)
    const float standard = s.style == Style::Standard ? 1.0f : s.style == Style::Hybrid && row.key == g_play.row ? g_play.game_cam : 0.0f;
    if (row.key != g_play.row || opened != g_page_opened) {
        g_play = Play{};
        g_play.row = row.key;
        g_play.last = lit_at = now, opened = g_page_opened;
        g_play.view.yaw = preview->yaw, g_play.view.pitch = preview->pitch;
        g_play.closer = closer, g_play.standard = standard;
        g_play.game_yaw = preview->yaw;
    }
    g_hologram_age = static_cast<float>(now - lit_at);
    // On by the time since it was last drawn (none of a long gap), in steps of a quarter tick at most.
    const float passed = static_cast<float>(std::clamp(now - g_play.last, 0.0, 0.1)) * 60;
    g_play.last = now;
    const int steps = static_cast<int>(std::ceil(passed * 4));
    for (int i = 0; i < steps; ++i) {
        const float step = passed / steps;
        g_play.t += step / 60;
        const bool aimed = g_play.aiming;
        // The camera goes over to a new Position or Style in about half a second.
        g_play.closer += (closer - g_play.closer) * (1 - std::exp(-step / 8));
        g_play.standard += std::clamp(standard - g_play.standard, -step / 30, step / 30);
        preview->play(step);
        g_play.aim_since = g_play.aiming != aimed ? 0.0f : g_play.aim_since + step / 60;
    }
    // The scene fills the panel, inside its frame's inner lines (the frame drawn again over its edge).
    const float bx = x + 4 * p.ax, by = y + 9, bw = w - 8 * p.ax, bh = h - 18;
    mini_pad(p, bx, by, bw, bh, preview->draw(p, bx, by, bw, bh));
    p.shape(228, x, y, w, h, kArtEdge, 0.3f, false, 90);
}
