// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the Camera and
// Gameplay tabs' live previews: a training room under the level's sky.

// ---- The previews' little scene ----
// A training ground drawn live in the preview box: the level's own sky (its 360-degree picture), a
// floor of the menu's blue grid in perspective, and on it Ratchet and the enemies as the game's
// holograms. Its camera moves as the mod's own does, from the same numbers (Deadlocked's stick: its
// speeds, ramps and tilt shares; the aim assist's cut).

// Seconds since the preview's holograms were switched on: the page opened, or another row's preview
// (visual_preview); a value changed plays on with them lit.
float g_hologram_age = 99.0f;

#ifdef DEAD_AIM_PERF
// Measuring only (menu_page.ipp writes them out): the models readied a frame, how long that took, and
// how much of it went to leaving out their outlines' hidden edges.
namespace perf {
double mesh_s = 0, outline_s = 0;
long meshes = 0;
}  // namespace perf
#endif

struct Scene {
    const Pen& p;
    float x, y, w, h;            // the box (the menu's units)
    V3 eye;                      // the camera
    float yaw, pitch, f;         // where it looks (radians; yaw from +x toward +y) and its focal length (true units)
    V3 fwd, right, up;
    Scene(const Pen& pen, float bx, float by, float bw, float bh, V3 at, float yaw_, float pitch_)
        : p(pen), x(bx), y(by), w(bw), h(bh), eye(at), yaw(yaw_), pitch(pitch_) {
        // The game's lens (50.4 degrees up and down), widened in a narrow box (a 3:2 or 4:3 picture's)
        // to keep at least the 60 degrees across a 16:9 picture's box shows.
        f = std::fmin((h / 2) / std::tan(50.4f * kDeg / 2), (w / p.ax / 2) / std::tan(30.0f * kDeg));
        fwd = {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
        right = {std::sin(yaw), -std::cos(yaw), 0};
        up = {right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x};
    }
    float depth(V3 q) const { return vec::dot(vec::sub(q, eye), fwd); }
    // A point on the box (the menu's units); false behind the camera.
    bool to_box(V3 q, float& sx, float& sy) const {
        const V3 d = vec::sub(q, eye);
        const float z = vec::dot(d, fwd);
        if (z < 0.05f) return false;
        sx = x + w / 2 + f * vec::dot(d, right) / z * p.ax;
        sy = y + h / 2 - f * vec::dot(d, up) / z;
        return true;
    }
    // A line in the world, cut at the camera's near plane and at the box, `t` true units thick.
    void line(V3 a, V3 b, float t, std::uint32_t c) const {
        const float za = depth(a), zb = depth(b), near_z = 0.1f;
        if (za < near_z && zb < near_z) return;
        if (za < near_z) a = vec::add(a, vec::mul(vec::sub(b, a), (near_z - za) / (zb - za)));
        if (zb < near_z) b = vec::add(b, vec::mul(vec::sub(a, b), (near_z - zb) / (za - zb)));
        float x0, y0, x1, y1;
        if (!to_box(a, x0, y0) || !to_box(b, x1, y1)) return;
        // Liang-Barsky against the box.
        float t0 = 0, t1 = 1;
        const float dx = x1 - x0, dy = y1 - y0;
        const float pq[4][2] = {{-dx, x0 - x}, {dx, x + w - x0}, {-dy, y0 - y}, {dy, y + h - y0}};
        for (const auto& e : pq) {
            if (e[0] == 0) {
                if (e[1] < 0) return;
                continue;
            }
            const float r = e[1] / e[0];
            if (e[0] < 0) t0 = std::fmax(t0, r);
            else t1 = std::fmin(t1, r);
            if (t0 > t1) return;
        }
        const float ax0 = x0 + dx * t0, ay0 = y0 + dy * t0, ax1 = x0 + dx * t1, ay1 = y0 + dy * t1;
        const float tx = (ax1 - ax0) / p.ax, ty = ay1 - ay0, len = std::hypot(tx, ty);
        if (len < 1e-3f) return;
        const float nx = -ty / len * t / 2 * p.ax, ny = tx / len * t / 2;
        const float xy[8] = {ax0 + nx, ay0 + ny, ax1 + nx, ay1 + ny, ax0 - nx, ay0 - ny, ax1 - nx, ay1 - ny};
        static const float uv[8] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
        if (!p.dry) p.o->image_quad(p.o->context, g_art.white, xy, uv, c);
    }
    void sky_and_floor() const {
        // The sky: the level's picture (u by the direction, v by the height; its horizon in the
        // middle), else a plain one.
        const float hfov = 2 * std::atan((w / p.ax / 2) / f), vfov = 2 * std::atan((h / 2) / f);
        const float horizon = y + h / 2 + f * std::tan(pitch);
        if (g_art.sky != 0) {
            const float u_left = -(yaw + hfov / 2) / (2 * kPi), u_right = -(yaw - hfov / 2) / (2 * kPi);
            const float v_top = 0.5f - (pitch + vfov / 2) / kPi, v_bottom = 0.5f - (pitch - vfov / 2) / kPi;
            float u0 = u_left - std::floor(u_left), u1 = u0 + (u_right - u_left);
            if (u1 <= 1) {
                p.picture_part(g_art.sky, x, y, w, h, u0, v_top, u1, v_bottom, 0xFFFFFFFFu);
            } else {
                const float split = w * (1 - u0) / (u1 - u0);
                p.picture_part(g_art.sky, x, y, split, h, u0, v_top, 1, v_bottom, 0xFFFFFFFFu);
                p.picture_part(g_art.sky, x + split, y, w - split, h, 0, v_top, u1 - 1, v_bottom, 0xFFFFFFFFu);
            }
        } else {
            p.rect(x, y, w, h, 0x3E78B0FFu);
            p.rect(x, y, w, std::clamp(horizon - y, 0.0f, h) * 0.5f, 0x2A5C98FFu);
        }
        // The floor: dark glass near, fading into the sky's own horizon color far off, so it meets
        // every level's sky.
        const float top = std::clamp(horizon, y, y + h);
        if (top < y + h) {
            const std::uint32_t far_c = g_art.sky != 0 ? g_art.horizon : 0x2A3E58FFu, near_c = 0x061428FFu;
            const int bands = 24;
            for (int i = 0; i < bands; ++i) {
                // Bands closer together near the horizon, where the distance changes fastest.
                const float a0 = std::pow(static_cast<float>(i) / bands, 2.2f), a1 = std::pow(static_cast<float>(i + 1) / bands, 2.2f);
                const float y0 = top + (y + h - top) * a0, y1 = top + (y + h - top) * a1;
                const float k = std::clamp(1.0f - std::sqrt((a0 + a1) / 2) * 1.6f, 0.0f, 1.0f);
                std::uint32_t c = 0;
                for (int sh = 8; sh <= 24; sh += 8) {
                    const float far_v = static_cast<float>((far_c >> sh) & 0xFF) * 0.7f, near_v = static_cast<float>((near_c >> sh) & 0xFF);
                    c |= static_cast<std::uint32_t>(near_v + (far_v - near_v) * k) << sh;
                }
                p.rect(x, y0, w, y1 - y0 + 0.2f, c | 0xF0u);
            }
        }
        // Its grid: a line every 2 units, fading with distance.
        const float step = 2, reach = 34;
        const float gx = std::round(eye.x / step) * step, gy = std::round(eye.y / step) * step;
        for (int i = -17; i <= 17; ++i) {
            for (int axis = 0; axis < 2; ++axis) {
                for (float s0 = -reach; s0 < reach; s0 += 4) {
                    V3 a, b;
                    if (axis == 0) a = {gx + i * step, gy + s0, 0}, b = {gx + i * step, gy + s0 + 4, 0};
                    else a = {gx + s0, gy + i * step, 0}, b = {gx + s0 + 4, gy + i * step, 0};
                    const V3 mid = vec::mul(vec::add(a, b), 0.5f);
                    const float d = std::hypot(mid.x - eye.x, mid.y - eye.y);
                    const float fade = std::clamp(1.0f - d / reach, 0.0f, 1.0f);
                    if (fade <= 0.02f) continue;
                    const std::uint32_t alpha = static_cast<std::uint32_t>(0x90 * fade);
                    line(a, b, 0.7f, 0x8DDEFF00u | alpha);
                }
            }
        }
    }
    // A limb from a to b, `thick` world units across (as far as it is from the camera).
    void limb(V3 a, V3 b, float thick, std::uint32_t c) const {
        const float z = std::fmax(0.3f, (depth(a) + depth(b)) / 2);
        line(a, b, std::fmax(0.6f, f * thick / z), c);
    }
    // A disc on the floor, round in perspective: a fan of the circle's points.
    void disc3d(float cx, float cy, float r, std::uint32_t c, int seg = 32) const {
        float sx, sy;
        if (p.dry || !to_box({cx, cy, 0}, sx, sy)) return;
        std::vector<float> px(seg + 1), py(seg + 1);
        for (int i = 0; i <= seg; ++i) {
            const float a = 2 * kPi * i / seg;
            if (!to_box({cx + r * std::cos(a), cy + r * std::sin(a), 0}, px[i], py[i])) return;
            if (px[i] < x || px[i] > x + w || py[i] < y || py[i] > y + h) return;
        }
        static const float uv[8] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
        for (int i = 0; i < seg; ++i) {
            const float xy[8] = {sx, sy, px[i], py[i], px[i + 1], py[i + 1], px[i + 1], py[i + 1]};
            p.o->image_quad(p.o->context, g_art.white, xy, uv, c);
        }
    }
    // A circle round `c` facing the camera, `r` out: drawn as lines, so cut at the box's edges.
    void circle_facing(V3 c, float r, float thick, std::uint32_t col, int seg = 72) const {
        for (int i = 0; i < seg; ++i) {
            const float a0 = 2 * kPi * i / seg, a1 = 2 * kPi * (i + 1) / seg;
            line(vec::add(c, vec::add(vec::mul(right, std::cos(a0) * r), vec::mul(up, std::sin(a0) * r))),
                 vec::add(c, vec::add(vec::mul(right, std::cos(a1) * r), vec::mul(up, std::sin(a1) * r))), thick, col);
        }
    }
    // A level ring, `width` world units wide, round in perspective: on the floor, or `z` up.
    void ring3d(float cx, float cy, float r, float width, std::uint32_t c, int seg = 40, float z = 0.01f) const {
        for (int i = 0; i < seg; ++i) {
            const float a0 = 2 * kPi * i / seg, a1 = 2 * kPi * (i + 1) / seg;
            limb({cx + r * std::cos(a0), cy + r * std::sin(a0), z}, {cx + r * std::cos(a1), cy + r * std::sin(a1), z}, width, c);
        }
    }
    // A rounded end: a hard disc `r` world units across its half, facing the camera.
    void cap(V3 at, float r, std::uint32_t c) const {
        float sx, sy;
        if (!to_box(at, sx, sy)) return;
        const float rr = std::fmax(0.3f, f * r / std::fmax(0.3f, depth(at)));
        if (sx - rr * p.ax < x || sx + rr * p.ax > x + w || sy - rr < y || sy + rr > y + h) return;
        p.sprite(g_art.dot, sx, sy, 2 * rr, 2 * rr, 0, c);
    }
    // A limb in the game's hologram look: cut across into scan lines (every 1.5 units of the box
    // down, a dimmer one), as its holograms draw.
    void limb_scanned(V3 a, V3 b, float thick, std::uint32_t c) const {
        float x0, y0, x1, y1;
        if (!to_box(a, x0, y0) || !to_box(b, x1, y1)) return limb(a, b, thick, c);
        const int n = std::clamp(static_cast<int>(std::fabs(y1 - y0) / 1.5f), 1, 64);
        const std::uint32_t dim = (c & 0xFFFFFF00u) | ((c & 0xFFu) * 3 / 4);
        for (int i = 0; i < n; ++i) {
            const V3 p0 = vec::add(a, vec::mul(vec::sub(b, a), static_cast<float>(i) / n));
            const V3 p1 = vec::add(a, vec::mul(vec::sub(b, a), static_cast<float>(i + 1) / n));
            limb(p0, p1, thick, i % 2 ? dim : c);
        }
    }
    void ball(V3 at, float r, std::uint32_t c) const {
        float sx, sy;
        if (!to_box(at, sx, sy)) return;
        const float rr = f * r / std::fmax(0.3f, depth(at));
        const float er = 1.3f * rr;  // the sprite's own edge
        if (sx - er * p.ax < x || sx + er * p.ax > x + w || sy - er < y || sy + er > y + h) return;
        p.sprite(g_art.disc, sx, sy, 2.6f * rr, 2.6f * rr, 0, c);
    }
    // A figure's part: a capsule from a to b, `thick` across, or a ball (a to itself) `thick` round.
    struct Part { V3 a, b; float thick; bool ball; };

    // A model readied for this view: each vertex on the page and its shade (its rim lit, a little
    // light from above, as the controller's), the triangles that look at the eye and the outline's
    // edges (between one that does and one that does not), far to near.
    void mesh_ready(MeshShot& m) const {
#ifdef DEAD_AIM_PERF
        const auto perf_t0 = std::chrono::steady_clock::now();
#endif
        const std::size_t count = m.v.size();
        m.sx.resize(count), m.sy.resize(count), m.depth.resize(count), m.shade.resize(count);
        m.n.assign(count, V3{0, 0, 0});
        for (std::size_t i = 0; i < count; ++i) {
            m.depth[i] = depth(m.v[i]);
            if (m.depth[i] < 0.08f || !to_box(m.v[i], m.sx[i], m.sy[i])) m.depth[i] = -1;  // behind the camera: its triangles are left out
        }
        m.facing.assign(m.tris.size(), 0);
        m.items.clear();
        for (std::size_t i = 0; i < m.tris.size(); ++i) {
            const auto& t = m.tris[i];
            const V3 a = m.v[t[0]], b = m.v[t[1]], c = m.v[t[2]];
            const V3 normal = vec::cross(vec::sub(b, a), vec::sub(c, a));
            for (const std::uint32_t k : t) m.n[k] = vec::add(m.n[k], normal);
            if (m.depth[t[0]] < 0 || m.depth[t[1]] < 0 || m.depth[t[2]] < 0) continue;
            if (vec::dot(normal, vec::sub(eye, a)) <= 0) continue;
            m.facing[i] = 1;
            m.items.push_back({(m.depth[t[0]] + m.depth[t[1]] + m.depth[t[2]]) / 3, static_cast<std::uint32_t>(i), 0});
        }
        static const V3 key_view = unit({-0.45f, 0.62f, 0.64f}, {0, 0, 1});
        const V3 key = vec::add(vec::add(vec::mul(right, key_view.x), vec::mul(up, key_view.y)), vec::mul(fwd, -key_view.z));
        for (std::size_t i = 0; i < count; ++i) {
            const V3 normal = unit(m.n[i], {0, 0, 1});
            const float away = 1.0f - std::clamp(vec::dot(normal, unit(vec::sub(eye, m.v[i]), {0, 0, 1})), 0.0f, 1.0f);
            m.shade[i] = std::fmin(1.0f, 1.1f * std::pow(away, 1.7f) + 0.18f * (0.5f + 0.5f * std::fmax(0.0f, vec::dot(normal, key))));
        }
#ifdef DEAD_AIM_PERF
        const auto perf_t1 = std::chrono::steady_clock::now();
#endif
        // The outline's edges that are behind a nearer triangle are left out: the body is a little
        // clear, and they showed through it (his face's outline through the back of his head). The
        // triangles that look at the eye are kept by where they are on the page (a grid over as much
        // of the model's box as is in the picture: a model the camera is in the midst of reaches far
        // past it), and an edge is looked up at three places along it.
        constexpr int kGrid = 48;
        constexpr float kHidden = 0.03f;  // behind by more than this: hidden
        float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
        for (std::size_t i = 0; i < count; ++i) {
            if (m.depth[i] < 0) continue;
            bx0 = std::fmin(bx0, m.sx[i]), bx1 = std::fmax(bx1, m.sx[i]), by0 = std::fmin(by0, m.sy[i]), by1 = std::fmax(by1, m.sy[i]);
        }
        bx0 = std::fmax(bx0, x), bx1 = std::fmin(bx1, x + w), by0 = std::fmax(by0, y), by1 = std::fmin(by1, y + h);
        const float kx = kGrid / std::fmax(1e-3f, bx1 - bx0), ky = kGrid / std::fmax(1e-3f, by1 - by0);
        const auto cell_x = [&](float v) { return std::clamp(static_cast<int>((v - bx0) * kx), 0, kGrid - 1); };
        const auto cell_y = [&](float v) { return std::clamp(static_cast<int>((v - by0) * ky), 0, kGrid - 1); };
        // A cell's triangles: listed[first[cell]] up to listed[first[cell + 1]] (counted, then put in).
        static std::vector<std::uint32_t> first, put, listed;
        static std::vector<std::array<std::uint8_t, 4>> reach;  // a triangle's cells: across from, to; down from, to (none: from past to)
        first.assign(kGrid * kGrid + 1, 0);
        reach.resize(m.tris.size());
        for (std::size_t i = 0; i < m.tris.size(); ++i) {
            reach[i] = {1, 0, 1, 0};
            if (!m.facing[i]) continue;
            const auto& t = m.tris[i];
            const float tx0 = std::fmin(m.sx[t[0]], std::fmin(m.sx[t[1]], m.sx[t[2]])), tx1 = std::fmax(m.sx[t[0]], std::fmax(m.sx[t[1]], m.sx[t[2]]));
            const float ty0 = std::fmin(m.sy[t[0]], std::fmin(m.sy[t[1]], m.sy[t[2]])), ty1 = std::fmax(m.sy[t[0]], std::fmax(m.sy[t[1]], m.sy[t[2]]));
            if (tx1 < bx0 || tx0 > bx1 || ty1 < by0 || ty0 > by1) continue;  // (out of the picture)
            const auto r = reach[i] = {static_cast<std::uint8_t>(cell_x(tx0)), static_cast<std::uint8_t>(cell_x(tx1)), static_cast<std::uint8_t>(cell_y(ty0)),
                                       static_cast<std::uint8_t>(cell_y(ty1))};
            for (int cy = r[2]; cy <= r[3]; ++cy) {
                for (int cx = r[0]; cx <= r[1]; ++cx) ++first[static_cast<std::size_t>(cy * kGrid + cx + 1)];
            }
        }
        for (std::size_t c = 0; c + 1 < first.size(); ++c) first[c + 1] += first[c];
        put.assign(first.begin(), first.end() - 1);
        listed.resize(first.back());
        for (std::size_t i = 0; i < m.tris.size(); ++i) {
            const auto r = reach[i];
            for (int cy = r[2]; cy <= r[3]; ++cy) {
                for (int cx = r[0]; cx <= r[1]; ++cx) listed[put[static_cast<std::size_t>(cy * kGrid + cx)]++] = static_cast<std::uint32_t>(i);
            }
        }
        // (Depth goes as 1 / depth across the page.)
        static std::vector<float> inverse;
        inverse.resize(count);
        for (std::size_t i = 0; i < count; ++i) inverse[i] = m.depth[i] > 0 ? 1.0f / m.depth[i] : 0.0f;
        // Whether a triangle (not `f0`, `f1`) is over the place (px, py) on the page, between `from` and
        // `to` deep from the eye. (Most of a cell's triangles are not over the place: asked in one
        // go, and nothing is divided until one is.)
        const auto one_over = [&](float px, float py, float from, float to, std::int32_t f0, std::int32_t f1) {
            if (px < bx0 || px > bx1 || py < by0 || py > by1) return false;
            const std::size_t cell = static_cast<std::size_t>(cell_y(py) * kGrid + cell_x(px));
            for (std::uint32_t k = first[cell]; k < first[cell + 1]; ++k) {
                const std::uint32_t ti = listed[k];
                const auto& t = m.tris[ti];
                const float dx = px - m.sx[t[0]], dy = py - m.sy[t[0]];
                const float ux = m.sx[t[1]] - m.sx[t[0]], uy = m.sy[t[1]] - m.sy[t[0]], vx = m.sx[t[2]] - m.sx[t[0]], vy = m.sy[t[2]] - m.sy[t[0]];
                float area = ux * vy - uy * vx, w1 = dx * vy - dy * vx, w2 = ux * dy - uy * dx;
                if (area < 0) area = -area, w1 = -w1, w2 = -w2;
                if (!(static_cast<int>(w1 >= 0) & static_cast<int>(w2 >= 0) & static_cast<int>(w1 + w2 <= area) & static_cast<int>(area >= 1e-9f) &
                      static_cast<int>(static_cast<std::int32_t>(ti) != f0) & static_cast<int>(static_cast<std::int32_t>(ti) != f1)))
                    continue;
                const float deep = area / ((area - w1 - w2) * inverse[t[0]] + w1 * inverse[t[1]] + w2 * inverse[t[2]]);
                if (deep > from && deep < to) return true;
            }
            return false;
        };
        const auto behind_one = [&](float px, float py, float deep, std::int32_t f0, std::int32_t f1) { return one_over(px, py, 0.0f, deep - kHidden, f0, f1); };
        constexpr float kBias = 0.012f;  // an edge lies on its triangles: drawn after them
        for (std::size_t i = 0; i < m.edges.size(); ++i) {
            const MeshShot::Edge& e = m.edges[i];
            if (m.depth[e.a] < 0 || m.depth[e.b] < 0) continue;
            const bool f0 = m.facing[e.f0] != 0, f1 = e.f1 >= 0 && m.facing[e.f1] != 0;
            if (f0 == f1) continue;
            bool hidden = true;
            for (const float k : {0.25f, 0.5f, 0.75f}) {
                const float deep = 1.0f / ((1 - k) / m.depth[e.a] + k / m.depth[e.b]);
                if (!behind_one(m.sx[e.a] + (m.sx[e.b] - m.sx[e.a]) * k, m.sy[e.a] + (m.sy[e.b] - m.sy[e.a]) * k, deep, e.f0, e.f1)) {
                    hidden = false;
                    break;
                }
            }
            if (hidden) continue;
            if (e.f1 < 0) {
                // An edge with one triangle: the skin ends there (a cuff), or the thinned model has a crack
                // there. An outline only where it does end: not where another triangle goes on from it
                // at its depth (looked up a little way past it, off its own triangle).
                const auto& t = m.tris[static_cast<std::size_t>(e.f0)];
                const std::uint32_t c = t[0] != e.a && t[0] != e.b ? t[0] : t[1] != e.a && t[1] != e.b ? t[1] : t[2];
                const float mx = (m.sx[e.a] + m.sx[e.b]) / 2, my = (m.sy[e.a] + m.sy[e.b]) / 2;
                float nx = -(m.sy[e.b] - m.sy[e.a]), ny = m.sx[e.b] - m.sx[e.a];
                if ((m.sx[c] - mx) * nx + (m.sy[c] - my) * ny > 0) nx = -nx, ny = -ny;
                const float deep = (m.depth[e.a] + m.depth[e.b]) / 2;
                constexpr float kCrack = 0.08f;  // as deep as this edge, to within this: the skin going on
                if (one_over(mx + nx * 0.2f, my + ny * 0.2f, deep - kCrack, deep + kCrack, e.f0, -1)) continue;
            }
            m.items.push_back({(m.depth[e.a] + m.depth[e.b]) / 2 - kBias, static_cast<std::uint32_t>(i), 1});
        }
#ifdef DEAD_AIM_PERF
        const auto perf_t2 = std::chrono::steady_clock::now();
#endif
        std::sort(m.items.begin(), m.items.end(), [](const MeshShot::Item& a, const MeshShot::Item& b) { return a.depth > b.depth; });
#ifdef DEAD_AIM_PERF
        ++perf::meshes;
        perf::mesh_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - perf_t0).count();
        perf::outline_s += std::chrono::duration<double>(perf_t2 - perf_t1).count();
#endif
    }
    static std::uint32_t tint(std::uint32_t rgb, float alpha) { return (rgb << 8) | static_cast<std::uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f); }
    // Its light, added under it: round its outline. `strength`: how solid the figure is (a far one faint).
    void mesh_glow(const MeshShot& m, const BoxPen& pen, float strength, float bright, float wide) const {
        for (const MeshShot::Item& it : m.items) {
            if (it.kind != 1) continue;
            const MeshShot::Edge& e = m.edges[it.ref];
            pen.line(g_art.holo, m.sx[e.a], m.sy[e.a], m.sx[e.b], m.sy[e.b], wide, tint(0x5CF0FF, 0.2f * bright * strength), kHoloGlowU, kHoloSoftV0, kHoloSoftV1);
        }
    }
    // Its pieces, far to near: what is nearer covers what is behind it.
    void mesh_body(const MeshShot& m, const BoxPen& pen, float strength, float bright) const {
        const float edge_w = pen.thick(0.42f, 1.2f), v_of = 1.0f / 448.0f;
        const std::uint32_t tone = static_cast<std::uint32_t>(255.0f * (0.7f + 0.3f * bright));
        const std::uint32_t body = tone << 24 | tone << 16 | tone << 8 | static_cast<std::uint32_t>(std::clamp(219.0f * strength, 0.0f, 255.0f));
        const std::uint32_t line = tint(0xA8F6FF, (0.75f + 0.25f * bright) * strength);
        for (const MeshShot::Item& it : m.items) {
            if (it.kind == 0) {
                const auto& t = m.tris[it.ref];
                BoxPoint q[3];
                for (int c = 0; c < 3; ++c) q[c] = {m.sx[t[c]], m.sy[t[c]], kHoloBodyU + m.shade[t[c]] * kHoloShadeU, m.sy[t[c]] * v_of};
                pen.shape(g_art.holo, q, 3, body);
            } else {
                const MeshShot::Edge& e = m.edges[it.ref];
                pen.line(g_art.holo, m.sx[e.a], m.sy[e.a], m.sx[e.b], m.sy[e.b], edge_w * 2, line, kHoloLineU, kHoloSoftV0, kHoloSoftV1);
            }
        }
    }

    // Parts drawn in the look of the game's holograms: cyan, cut into scan lines, flickering a little,
    // over a projector's pad (`pad` round) and its beam. `age`: seconds since it was switched on (the
    // hologram-on: its pad lights, a scan line rises from its feet drawing it in, a flicker as it
    // settles); `top` its height. Drawn far parts first. `mesh`: the game's own model (readied for
    // this view) in place of the parts, in the controller's look.
    void hologram(V3 at, std::vector<Part> parts, std::uint32_t c, float age, float top, float pad, const MeshShot* mesh = nullptr) const {
        if (age <= 0.0f) return;
        std::sort(parts.begin(), parts.end(), [&](const Part& m, const Part& n) {
            return depth(vec::mul(vec::add(m.a, m.b), 0.5f)) > depth(vec::mul(vec::add(n.a, n.b), 0.5f));
        });
        const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
        // Its switching on: the pad (to 0.15 s), the scan line up it (0.1 to 0.65 s), a settling flicker (to 0.95 s).
        const float lit = smooth(age / 0.15f), rise = top * 1.04f * smooth((age - 0.1f) / 0.55f);
        const bool rising = age < 0.65f;
        // Its flicker: a slow shimmer, now and then a quick dip; switching on, quick ones.
        const double tt = art_clock() + at.x * 0.37 + at.y * 0.21;
        float flick = 0.86f + 0.1f * static_cast<float>(std::sin(tt * 5.3) * std::sin(tt * 1.7)) - (std::fmod(tt, 3.7) < 0.06 ? 0.25f : 0.0f);
        if (age > 0.6f && age < 0.95f && std::fmod(age * 23.0f, 1.0f) < 0.35f) flick *= 0.55f;
        const auto alpha = [&](std::uint32_t a) { return (c & 0xFFFFFF00u) | static_cast<std::uint32_t>(std::clamp(a * flick * (c & 0xFFu) / 232.0f, 0.0f, 255.0f)); };
        const auto alpha_lit = [&](std::uint32_t a) { return (c & 0xFFFFFF00u) | static_cast<std::uint32_t>(std::clamp(a * lit * (c & 0xFFu) / 232.0f, 0.0f, 255.0f)); };
        // Cut at the scan line while it rises: what is under it is drawn.
        const float cut = at.z + rise;
        const auto under = [&](Part q, Part& out) {
            out = q;
            if (!rising) return true;
            if (q.ball) return q.a.z - q.thick * 0.5f <= cut;
            if (q.a.z > cut && q.b.z > cut) return false;
            if (q.a.z > cut) std::swap(out.a, out.b);
            if (out.b.z > cut) out.b = vec::add(out.a, vec::mul(vec::sub(out.b, out.a), (cut - out.a.z) / (out.b.z - out.a.z)));
            return true;
        };
        // (The model: cut on the page, at the line's height where he stands.)
        BoxPen pen{p, x, y, x + w, y + h};
        const float strength = (c & 0xFFu) / 232.0f, bright = std::clamp(flick + 0.04f, 0.0f, 1.0f);
        float glow_wide = 3.0f;
        if (mesh != nullptr) {
            float cx = 0, cy = 0, tx = 0, ty = 0;
            if (rising && to_box({at.x, at.y, cut}, cx, cy)) pen.y0 = std::fmax(pen.y0, cy);
            if (to_box(at, cx, cy) && to_box({at.x, at.y, at.z + 1.3f}, tx, ty)) glow_wide = std::clamp(std::fabs(cy - ty) * 0.045f, 1.4f, 6.5f);
        }
        // The projector: a dark pad with a lit ring, under the figure (round in perspective). (None
        // under a thing in the air: `pad` 0.)
        if (pad > 0) {
            disc3d(at.x, at.y, pad, 0x081018D0u);
            ring3d(at.x, at.y, pad * 0.86f, 0.05f, alpha_lit(0xC0));
        }
        const bool add = openrac::overlay_has_set_blend(p.o) && !p.dry;
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
        for (int k = 0; k < 3 && pad > 0; ++k) disc3d(at.x, at.y, pad * (0.79f - 0.21f * k), alpha_lit(rising ? 0x30 : 0x1C));
        // (Its beam, soft at its sides: gone as the camera comes up to it, where it would show as a box.)
        const float beam = std::clamp((length(vec::sub(vec::add(at, {0, 0, top * 0.6f}), eye)) - 1.5f) / 1.5f, 0.0f, 1.0f);
        for (int k = 0; k < 3 && pad > 0; ++k)
            limb(vec::add(at, {0, 0, 0.05f}), vec::add(at, {0, 0, (top + 0.1f) * (1.0f - 0.14f * k)}), pad * (1.0f - 0.29f * k),
                 alpha_lit(static_cast<std::uint32_t>((rising ? 14.0f : 8.0f) * beam + 0.5f)));
        // A hologram: its glow added to the picture, then its body in scan lines.
        Part q;
        if (mesh != nullptr) {
            if (add && pen.y0 < pen.y1) mesh_glow(*mesh, pen, strength, bright, glow_wide);
        } else {
            for (const Part& part : parts) {  // its glow, rounded at every joint
                if (!under(part, q)) continue;
                if (q.ball) {
                    ball(q.a, q.thick * 1.5f, alpha(0x30));
                } else {
                    limb(q.a, q.b, q.thick * 1.7f, alpha(0x1C));
                    ball(q.a, q.thick * 0.7f, alpha(0x1C));
                    ball(q.b, q.thick * 0.7f, alpha(0x1C));
                }
            }
        }
        if (rising && pad > 0) {  // the scan line: a bright ring round it, rising
            ring3d(at.x, at.y, pad * 0.62f, 0.035f, alpha_lit(0x90), 32, cut);
            ring3d(at.x, at.y, pad * 0.62f, 0.12f, alpha_lit(0x28), 32, cut);
        }
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
        if (mesh != nullptr) {
            if (!p.dry && pen.y0 < pen.y1) mesh_body(*mesh, pen, std::fmin(1.0f, strength), bright);
            return;
        }
        // Its body: one solid shape (its parts the same color, so where they overlap is not
        // brighter), as bright as it flickers; a faint figure (far off) see-through instead.
        const float k = std::clamp(flick, 0.0f, 1.0f);
        const auto body_color = [&](std::uint32_t rgb, float lift) {
            std::uint32_t out = 0;
            for (int sh = 8; sh <= 24; sh += 8) {
                const float v = static_cast<float>((rgb >> sh) & 0xFF) * (0.62f + 0.3f * k) + lift * 255.0f;
                out |= static_cast<std::uint32_t>(std::clamp(v, 0.0f, 255.0f)) << sh;
            }
            return out | static_cast<std::uint32_t>(std::clamp(strength >= 0.9f ? 255.0f : 255.0f * strength * 1.15f, 0.0f, 255.0f));
        };
        for (const Part& part : parts) {
            if (!under(part, q)) continue;
            // Near the rising line, brighter: being drawn in.
            const bool fresh = rising && (q.ball ? q.a.z : std::fmax(q.a.z, q.b.z)) > cut - 0.12f;
            const std::uint32_t body = body_color(c, fresh ? 0.35f : 0.0f);
            if (q.ball) {
                cap(q.a, q.thick, body);
            } else {
                cap(q.a, q.thick / 2, body);
                cap(q.b, q.thick / 2, body);
                limb_scanned(q.a, q.b, q.thick, body);
            }
        }
    }
    // Seconds since a figure at `at` was switched on: the scene's (g_hologram_age), the main figure
    // first, those further off a little after.
    static float hologram_age(V3 at) { return g_hologram_age - std::clamp(std::hypot(at.x, at.y) * 0.025f, 0.0f, 0.35f); }

    // Ratchet as a hologram, his size and build as the game's (measured in play, under the Modern
    // camera: 1.3 units to his ears' tips, his head and ears near a third of it), facing `facing`;
    // `stride` (radians) swings his legs and arms as he walks, `step_dir` the way he steps (from
    // where he faces: a half turn backward, a quarter to the side); `aiming` raises a weapon in his
    // right hand.
    // What a scene is told of him drawn: where his hand is, and the end of what he holds (a weapon's
    // muzzle; his hand, holding nothing). `model`: drawn as the game's own.
    struct Held {
        bool model = false;
        V3 hand{0, 0, 0}, muzzle{0, 0, 0};
    };
    static V3 v3_of(hm::Vec3 q) { return {q.x, q.y, q.z}; }
    // The game's own Ratchet (menu_figure.ipp), posed as the game would hold him and drawn as a
    // hologram: as much of his model as his size on the page shows. `stride`: how far he has walked
    // (5.5 a unit), 0 standing.
    Held ratchet_model(V3 at, float facing, float stride, bool aiming, std::uint32_t c, float step_dir, const Moves& mv) const {
        static FigurePose pose;
        static std::vector<hm::Vec3> world, thing;
        static MeshShot shot;
        FigureAsk ask;
        ask.at = at, ask.facing = facing, ask.walked = stride / 5.5f, ask.moving = stride != 0, ask.step_dir = step_dir, ask.aiming = aiming;
        ask.lead = (c & 0xFFu) >= 0xE0u, ask.mv = mv;
        figure_pose(ask, pose);
        Held held;
        held.model = true;
        const hm::Mat34 hand = hm::without_scale(pose.root * pose.joints[kHandJoint]);
        held.hand = held.muzzle = v3_of(hm::place_of(hand));
        if (p.dry) return held;
        // (As the camera comes into him, going to first person: he fades from before it.)
        const V3 head = {at.x, at.y, at.z + mv.rise + 1.0f};
        const float near_k = std::clamp((std::sqrt(vec::dot(vec::sub(head, eye), vec::sub(head, eye))) - 0.75f) / 0.6f, 0.0f, 1.0f);
        if (near_k <= 0.02f) return held;
        c = (c & 0xFFFFFF00u) | static_cast<std::uint32_t>(static_cast<float>(c & 0xFFu) * near_k * near_k * (3 - 2 * near_k));
        int level = 1;
        float fx = 0, fy = 0, tx = 0, ty = 0;
        if (to_box(at, fx, fy) && to_box({at.x, at.y, at.z + 1.3f}, tx, ty)) {
            const float px = std::fabs(fy - ty) * (p.px_y > 0 ? p.px_y : 2.4f);
            level = px >= 160 ? 0 : px >= 70 ? 1 : 2;
        }
        const hm::Lod& lod = g_fig.lods[level];
        hm::skin(lod, pose.joints, g_fig.inverse_bind, pose.root, world);
        shot.clear();
        shot.add(lod, world);
        if (pose.held != nullptr) {
            const hm::Mat34 frame = hm::scaled(hand, pose.held->scale);
            thing.resize(pose.held->lod.pos.size());
            for (std::size_t i = 0; i < thing.size(); ++i) thing[i] = frame * pose.held->lod.pos[i];
            shot.add(pose.held->lod, thing);
            held.muzzle = v3_of(frame * pose.held->tip);
        }
        mesh_ready(shot);
        hologram(at, {}, c, hologram_age(at), 1.38f, 0.5f, &shot);
        return held;
    }
    Held ratchet(V3 at, float facing, float stride, bool aiming, std::uint32_t c = 0x5CF0FFE8u, float step_dir = 0, const Moves& mv = Moves()) const {
        if (g_fig.ready()) return ratchet_model(at, facing, stride, aiming, c, step_dir, mv);
        const V3 fw = {std::cos(facing), std::sin(facing), 0}, sd = {-std::sin(facing), std::cos(facing), 0};
        const float sf = std::cos(step_dir), ss = std::sin(step_dir);  // a step's way, in his frame
        // (Crouched: all above his knees lower and a little forward; in the air: all of him up, his
        // feet up further.)
        const auto pt = [&](float f_, float s_, float z_) {
            const float over = std::fmax(0.0f, z_ - 0.2f);
            const float z = z_ - over * 0.42f * mv.crouch + mv.rise + (z_ < 0.3f ? (0.3f - z_) * 0.9f * mv.tuck : 0.0f);
            return vec::add(at, vec::add(vec::mul(fw, f_ + over * 0.16f * mv.crouch), vec::add(vec::mul(sd, s_), V3{0, 0, z})));
        };
        const auto step = [&](float k, float side, float z_) { return pt(k * sf, side + k * ss, z_); };
        const float swing = 0.14f * std::sin(stride), lift = 0.05f * std::fabs(std::cos(stride));
        const float bob = 0.02f * std::fabs(std::sin(stride));
        // Legs: short, his shoes long; the shoes point where he faces.
        const V3 hip_l = pt(0, 0.07f, 0.40f + bob), hip_r = pt(0, -0.07f, 0.40f + bob);
        const V3 knee_l = vec::add(step(swing * 0.5f, 0.08f, 0.22f + (swing > 0 ? lift : 0)), vec::mul(fw, 0.03f));
        const V3 knee_r = vec::add(step(-swing * 0.5f, -0.08f, 0.22f + (swing < 0 ? lift : 0)), vec::mul(fw, 0.03f));
        const V3 ank_l = step(swing, 0.085f, 0.07f + (swing > 0 ? lift : 0)), ank_r = step(-swing, -0.085f, 0.07f + (swing < 0 ? lift : 0));
        const auto shoe = [&](V3 ankle) {
            return std::pair<V3, V3>{vec::add(ankle, vec::add(vec::mul(fw, -0.05f), V3{0, 0, -0.02f})), vec::add(ankle, vec::add(vec::mul(fw, 0.2f), V3{0, 0, -0.03f}))};
        };
        const auto [heel_l, toe_l] = shoe(ank_l);
        const auto [heel_r, toe_r] = shoe(ank_r);
        // Body: slim, a little wider at the chest; the neck short.
        const V3 pelvis = pt(0, 0, 0.42f + bob), waist = pt(0.005f, 0, 0.56f + bob), chest = pt(0.015f, 0, 0.71f + bob), neck = pt(0.025f, 0, 0.84f + bob);
        const V3 sh_l = pt(0, 0.15f, 0.8f + bob), sh_r = pt(0, -0.15f, 0.8f + bob);
        V3 el_l, el_r, ha_l, ha_r;
        V3 wrench_a{0, 0, 0}, wrench_b{0, 0, 0};
        if (mv.swing >= 0) {
            // The wrench swung level across his front, from his right round to his left.
            const float a = (-1.25f + 2.6f * mv.swing), ca = std::cos(a), sa = std::sin(a);
            el_r = pt(0.14f * ca + 0.02f, -0.15f + 0.14f * sa, 0.72f + bob), ha_r = pt(0.3f * ca, -0.1f + 0.3f * sa, 0.74f + bob);
            wrench_a = ha_r, wrench_b = pt(0.74f * ca, -0.1f + 0.74f * sa, 0.78f + bob);
            el_l = pt(0.03f, 0.19f, 0.61f + bob), ha_l = pt(0.1f, 0.17f, 0.5f + bob);
        } else if (mv.thrown) {  // his arm out after the throw
            el_r = pt(0.16f, -0.15f, 0.76f + bob), ha_r = pt(0.33f, -0.1f, 0.8f + bob);
            el_l = pt(-0.03f, 0.2f, 0.6f + bob), ha_l = pt(-0.06f, 0.2f, 0.45f + bob);
        } else if (aiming) {  // his weapon in his right hand, forward at his chest; the left at his side
            el_r = pt(0.13f, -0.16f, 0.71f + bob), ha_r = pt(0.26f, -0.12f, 0.75f + bob);
            el_l = pt(0.03f, 0.19f, 0.61f + bob), ha_l = pt(0.1f, 0.17f, 0.5f + bob);
        } else {
            el_l = pt(-swing * 0.4f, 0.19f, 0.6f + bob), el_r = pt(swing * 0.4f, -0.19f, 0.6f + bob);
            ha_l = pt(-swing * 0.75f + 0.03f, 0.19f, 0.44f + bob), ha_r = pt(swing * 0.75f + 0.03f, -0.19f, 0.44f + bob);
        }
        // Head: large and round, a muzzle forward of it; ears long, swept up, back and out.
        const V3 head = pt(0.03f, 0, 1.06f + bob), muzzle = pt(0.13f, 0, 0.97f + bob);
        const float sway = 0.04f * std::sin(stride + 1.3f) + 0.02f * static_cast<float>(std::sin(art_clock() * 1.9));
        std::vector<Part> parts = {
            {heel_l, toe_l, 0.11f, false}, {heel_r, toe_r, 0.11f, false},
            {ank_l, knee_l, 0.065f, false}, {knee_l, hip_l, 0.075f, false}, {ank_r, knee_r, 0.065f, false}, {knee_r, hip_r, 0.075f, false},
            {hip_l, hip_r, 0.11f, false}, {pelvis, waist, 0.16f, false}, {waist, chest, 0.21f, false}, {chest, neck, 0.11f, false},
            {sh_l, sh_r, 0.1f, false},
            {sh_l, el_l, 0.065f, false}, {el_l, ha_l, 0.06f, false}, {sh_r, el_r, 0.065f, false}, {el_r, ha_r, 0.06f, false},
            {ha_l, ha_l, 0.065f, true}, {ha_r, ha_r, 0.065f, true},
            {head, head, 0.165f, true}, {muzzle, muzzle, 0.085f, true},
            // His tail: from the small of his back, curving down behind him to its tuft.
            {pt(-0.06f, 0, 0.45f + bob), pt(-0.15f, sway * 0.3f, 0.38f + bob), 0.055f, false},
            {pt(-0.15f, sway * 0.3f, 0.38f + bob), pt(-0.22f, sway * 0.7f, 0.27f), 0.05f, false},
            {pt(-0.22f, sway * 0.7f, 0.27f), pt(-0.25f, sway, 0.16f), 0.045f, false},
            {pt(-0.245f, sway * 1.1f, 0.11f), pt(-0.245f, sway * 1.1f, 0.11f), 0.065f, true}};
        for (int side = -1; side <= 1; side += 2) {  // the ears, tapering
            const V3 base = pt(-0.02f, side * 0.1f, 1.14f + bob), mid = pt(-0.11f, side * 0.2f, 1.25f + bob), tip = pt(-0.22f, side * 0.3f, 1.36f + bob);
            parts.push_back({base, mid, 0.14f, false});
            parts.push_back({mid, vec::add(mid, vec::mul(vec::sub(tip, mid), 0.55f)), 0.09f, false});
            parts.push_back({vec::add(mid, vec::mul(vec::sub(tip, mid), 0.55f)), tip, 0.04f, false});
        }
        if (mv.swing >= 0) {  // the wrench: its shaft and its head
            parts.push_back({wrench_a, wrench_b, 0.05f, false});
            parts.push_back({wrench_b, wrench_b, 0.13f, true});
        } else if (aiming && !mv.thrown) {  // the weapon: a stout barrel from his hand
            parts.push_back({pt(0.2f, -0.11f, 0.79f + bob), pt(0.5f, -0.11f, 0.81f + bob), 0.1f, false});
            parts.push_back({pt(0.24f, -0.11f, 0.86f + bob), pt(0.4f, -0.11f, 0.87f + bob), 0.05f, false});
        }
        hologram(at, parts, c, hologram_age(at), 1.38f, 0.5f);
        return Held();
    }
    // His wrench in the air, turning as it flies: a hologram with no projector of its own.
    void wrench_thrown(V3 at, float turn, std::uint32_t c = 0x5CF0FFE8u) const {
        if (g_fig.ready() && g_fig.wrench.ok) {  // the game's own, flat and turning about its middle
            static std::vector<hm::Vec3> world;
            static MeshShot shot;
            const HeldThing& w = g_fig.wrench;
            hm::Mat34 frame = hm::stand_at({at.x, at.y, at.z}, turn, w.scale);
            const hm::Vec3 mid = frame * w.mid;
            frame.m[3] -= mid.x - at.x, frame.m[7] -= mid.y - at.y, frame.m[11] -= mid.z - at.z;
            world.resize(w.lod.pos.size());
            for (std::size_t i = 0; i < world.size(); ++i) world[i] = frame * w.lod.pos[i];
            shot.clear();
            shot.add(w.lod, world);
            mesh_ready(shot);
            hologram(at, {}, c, 99.0f, 0, 0, &shot);
            return;
        }
        const V3 arm = {std::cos(turn) * 0.24f, std::sin(turn) * 0.24f, 0};
        const V3 tip = vec::add(at, arm);
        hologram(at, {{vec::sub(at, arm), tip, 0.05f, false}, {tip, tip, 0.13f, true}}, c, 99.0f, 0, 0);
    }

    // An enemy down range: a trooper as tall as most of the game's (1.7 units), in the same look.
    void mannequin(V3 at, float facing, float stride, bool aiming, std::uint32_t c = 0x5CF0FFE8u, float step_dir = 0) const {
        const V3 fw = {std::cos(facing), std::sin(facing), 0}, sd = {-std::sin(facing), std::cos(facing), 0};
        const float sf = std::cos(step_dir), ss = std::sin(step_dir);
        const auto pt = [&](float f_, float s_, float z_) { return vec::add(at, vec::add(vec::mul(fw, f_), vec::add(vec::mul(sd, s_), V3{0, 0, z_}))); };
        const auto step = [&](float k, float side, float z_) { return pt(k * sf + 0.0f, side + k * ss, z_); };
        const float swing = 0.28f * std::sin(stride), lift = 0.08f * std::fabs(std::cos(stride));
        const float bob = 0.03f * std::fabs(std::sin(stride));
        const V3 hip = pt(0, 0, 0.82f + bob), chest = pt(0.02f, 0, 1.22f + bob), neck = pt(0.03f, 0, 1.38f + bob), head = pt(0.04f, 0, 1.53f + bob);
        const V3 hip_l = pt(0, 0.12f, 0.82f + bob), hip_r = pt(0, -0.12f, 0.82f + bob);
        const V3 knee_l = vec::add(step(swing * 0.6f, 0.12f, 0.45f + lift), vec::mul(fw, 0.06f));
        const V3 knee_r = vec::add(step(-swing * 0.6f, -0.12f, 0.45f + lift), vec::mul(fw, 0.06f));
        const V3 foot_l = step(swing, 0.13f, 0.04f + (swing > 0 ? lift : 0)), foot_r = step(-swing, -0.13f, 0.04f + (swing < 0 ? lift : 0));
        const V3 sh_l = pt(0.02f, 0.21f, 1.30f + bob), sh_r = pt(0.02f, -0.21f, 1.30f + bob);
        V3 el_l, el_r, ha_l, ha_r;
        if (aiming) {
            el_l = pt(0.22f, 0.16f, 1.16f + bob), el_r = pt(0.22f, -0.12f, 1.14f + bob);
            ha_l = pt(0.45f, 0.04f, 1.22f + bob), ha_r = pt(0.40f, -0.04f, 1.18f + bob);
        } else {
            el_l = pt(-swing * 0.5f, 0.25f, 1.02f + bob), el_r = pt(swing * 0.5f, -0.25f, 1.02f + bob);
            ha_l = pt(-swing * 0.8f + 0.05f, 0.24f, 0.80f + bob), ha_r = pt(swing * 0.8f + 0.05f, -0.24f, 0.80f + bob);
        }
        const V3 waist = pt(0, 0, 0.98f + bob);
        std::vector<Part> parts = {
            {hip_l, knee_l, 0.15f, false}, {knee_l, foot_l, 0.12f, false}, {hip_r, knee_r, 0.15f, false}, {knee_r, foot_r, 0.12f, false},
            {hip_l, hip_r, 0.17f, false}, {hip, waist, 0.24f, false}, {waist, chest, 0.3f, false}, {chest, neck, 0.22f, false},
            {sh_l, sh_r, 0.16f, false},
            {sh_l, el_l, 0.11f, false}, {el_l, ha_l, 0.095f, false}, {sh_r, el_r, 0.11f, false}, {el_r, ha_r, 0.095f, false},
            {head, head, 0.17f, true}, {vec::add(head, {0, 0, -0.07f}), vec::add(head, {0, 0, -0.07f}), 0.145f, true}};
        if (aiming) parts.push_back({pt(0.30f, -0.02f, 1.2f + bob), pt(0.8f, -0.02f, 1.24f + bob), 0.08f, false});  // the weapon
        hologram(at, parts, c, hologram_age(at), 1.7f, 0.7f);
    }
};

// ---- What plays in it ----
// Each preview is a round of look points: directions the view is turned to with the stick, one after
// the other, the same whatever the settings are. The settings in use now decide how it gets there (the
// Turn Speed, the Vertical Sensitivity's share, the aim assist's cut) and where the camera is (the
// Position, the Style). It goes on to the next point once it has arrived, so a round always ends
// exactly where it began, however long it took, and a setting changed is seen at once, with nothing
// started over. Only another row's preview starts one (visual_preview).
struct LookPoint {
    float yaw, pitch;  // the view's, > 0 left and up
    float rest;        // seconds at the point before, before setting out for this one
};

constexpr float kStandardBoom = 4.65f;  // Going Commando's own distance; Deadlocked's is kDeadlockedDistance
// Going Commando's own camera: its turn a tick by its rotation speed (Slow, Medium, Fast: 1, 1.3 and 2.2
// degrees), its tilt a tick, its stick's dead zone.
constexpr float kGameTurn[] = {0.0174533f, 0.0226893f, 0.0383972f}, kGameTilt = 0.014f, kGameDead = 0.3f;

// The view as the stick turns it.
struct Sight {
    float yaw = 0, pitch = 0, yaw_rate = 0, pitch_rate = 0;
    float turn = 0, tilt = 0;  // the stick now: > 0 turning right, tilting up

    // `h` ticks on toward a point, the stick pushed `push` of the way, the aim assist at `w`; true there.
    bool toward(float to_yaw, float to_pitch, float push, float h, float w = 0) {
        float top, top_pitch, shape;
        if (modern_style()) {  // Deadlocked's stick, as modern_stick
            const float share = s.vertical == 2 ? s.vertical_custom : kVerticalShare[s.vertical == 1 ? 1 : 0];
            shape = deadlocked_shape(push);
            top = kDlYaw * turn_scale(s.camera_speed) * (1 - kAssistYaw * w);
            top_pitch = kDlYaw * turn_scale(s.camera_speed) * share * (1 - kAssistPitch * w);
        } else {
            shape = std::clamp((push - kGameDead) / (1 - kGameDead), 0.0f, 1.0f);
            top = kGameTurn[std::clamp(s.mod->memory().read<std::int32_t>(boot_global(*s.mod, kCameraRotationSpeed)), 0, 2)];
            top_pitch = kGameTilt;
        }
        // One way: at its speed until it is there, then let go (a stick let go stops the turn at once).
        const auto axis = [&](float& at, float to, float& rate, float most, float ramp) {
            const float d = to - at;
            if (std::fabs(d) < 1e-5f) {
                at = to, rate = 0;
                return 0.0f;
            }
            stick_rate(rate, std::copysign(most * shape, d), ramp * most * shape * h);
            at += rate * h;
            if ((to - at) * d <= 0) at = to, rate = 0;
            return std::copysign(push, d);
        };
        turn = -axis(yaw, to_yaw, yaw_rate, top, kDlYawAccel / kDlYaw);
        tilt = axis(pitch, to_pitch, pitch_rate, top_pitch, kDlPitchAccel / kDlPitch);
        return yaw == to_yaw && pitch == to_pitch;
    }
};

// The preview playing.
struct Play {
    std::string row;  // the row's, by its setting
    double last = 0;  // art_clock() when it was last moved on
    double t = 0;     // seconds in all (the crosshair's round is by the clock; a float stopped it after hours)
    int leg = 0;      // the look point it is at or on its way to, or the part of its round
    float in = 0;     // seconds into the leg
    Sight view;
    float closer = 0;    // the camera's place: 0 pulled back (Deadlocked's), 1 Going Commando's own
    float standard = 0;  // the camera's style: 0 Modern, 1 Standard (eased)
    float game_cam = 0;  // Hybrid: the game's camera wanted now (1), or the Modern (0)
    float assist = 0;    // the aim assist's weight, eased as the mod's
    float lock = 0;      // Auto Target: the weapon's lock on the trooper, eased (0 none, 1 on)
    float game_yaw = 0;  // the game's camera's swing, following behind him
    V3 at{0, 0, 0};      // where he has walked to, how far in all, and where he stops
    float walked = 0, stop_at = 0;
    float aim = 0;         // into first person: 0 behind him, 1 in his eyes
    bool aiming = false;   // Aim held
    float aim_since = 99;  // seconds since it was pressed or let go
    bool gliding = true;   // this time in or out, the mod's own way (Aim Movement On), or the game's
} g_play;

void next_leg(int count) {
    g_play.leg = (g_play.leg + 1) % count;
    g_play.in = 0;
}

// `h` ticks on round the points.
void play_points(const LookPoint* points, int count, float push, float h, float w = 0) {
    const LookPoint& to = points[g_play.leg % count];
    g_play.in += h / 60;
    g_play.view.turn = g_play.view.tilt = 0;
    if (g_play.in >= to.rest && g_play.view.toward(to.yaw, to.pitch, push, h, w)) next_leg(count);
}

// What a preview plays with, for the small controller in its corner (menu_pad.ipp): each stick as
// pushed (right and up, -1 to 1), the mouse as it slides in the right one's place (right and away from the
// player), and the controls held down (padmesh's).
struct PadInput {
    float left_x = 0, left_y = 0, right_x = 0, right_y = 0, mouse_x = 0, mouse_y = 0;
    bool down[padmesh::kControlCount] = {};
    void hold(int control, bool held) {
        if (control >= 0 && held) down[control] = true;
    }
};
constexpr float kPressFor = 0.14f;  // a press and let go

constexpr int kPadShoulders[strafe::kShoulderCount] = {padmesh::kL1, padmesh::kL2, padmesh::kR1, padmesh::kR2};

// The control the player has set to do `a`: the first shoulder that does (one left to another mod
// aside), else L3 (the left stick pressed in), else `face` (the game's own button for it; -1 none).
int control_for(strafe::Action a, int face = -1) {
    const std::uint8_t passed = others_shoulders();
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        if ((passed & (1u << i)) == 0 && s.config.actions[i] == a) return kPadShoulders[i];
    }
    return s.config.l3 == a ? padmesh::kLStick : face;
}

// Aim's: held while he aims, or (Toggle Aim) pressed as he goes in and again as he comes out, `since` the
// last of these.
void hold_aim(PadInput& in, bool aiming, float since) {
    const int held = control_for(strafe::Action::Aim);
    if (held >= 0) in.hold(held, aiming);
    else in.hold(control_for(strafe::Action::ToggleAim), since < kPressFor);
}

// The right stick as the player pushes it to turn the view as it turns now, by their Invert Settings
// (the game's own camera rows; as the game shipped, up on the stick looks down and left looks right). The
// mouse goes the view's way, whatever those are: only OpenRAC's own Invert Y turns it round (builtin_look).
PadInput look_input() {
    PadInput in;
    const int invert = camera_invert_now();
    in.right_x = (invert & 2) ? g_play.view.turn : -g_play.view.turn;
    in.right_y = (invert & 1) ? g_play.view.tilt : -g_play.view.tilt;
    in.mouse_x = g_play.view.turn;
    in.mouse_y = g_kbm.invert_y ? -g_play.view.tilt : g_play.view.tilt;
    return in;
}

// The camera on its boom: `boom` back from `head` along the view, pulled in so it keeps above the
// floor (as the Modern camera's sweep does); `shoulder` to the right of the head (aiming).
V3 boom_eye(V3 head, float yaw, float pitch, float boom, float shoulder = 0) {
    head = vec::add(head, {std::sin(yaw) * shoulder, -std::cos(yaw) * shoulder, 0});
    const V3 view = {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
    if (view.z > 0.01f) boom = std::fmin(boom, (head.z - 0.5f) / view.z);
    return vec::sub(head, vec::mul(view, boom));
}

// The camera behind him, `boom` and the look down by the Position (eased as it changes): his place, the
// view's yaw, and its pitch as it is seen (the look points'), the boom's own a little above it where
// the camera looks down.
struct Behind {
    V3 eye;
    float yaw, pitch;
};
float behind_boom() { return kDeadlockedDistance + (kStandardBoom - kDeadlockedDistance) * g_play.closer; }
float behind_down() { return std::atan(kStandardLookDown) * g_play.closer; }
Behind behind(V3 feet, float yaw, float pitch) {
    return {boom_eye(vec::add(feet, {0, 0, kHangHeight}), yaw, pitch + behind_down(), behind_boom()), yaw, pitch};
}

// The room seen from behind him: its far holograms, and him.
void scene_around(const Pen& p, float x, float y, float w, float h, const Behind& b) {
    const Scene sc(p, x, y, w, h, b.eye, b.yaw, b.pitch);
    sc.sky_and_floor();
    for (int i = 0; i < 8; ++i) {  // round about, 11 out: troopers and holograms by turns
        const float a = 0.6f + kPi / 8 + i * kPi / 4;
        const V3 at = {std::cos(a) * 11, std::sin(a) * 11, 0};
        if (i % 2 == 0) sc.mannequin(at, a + kPi, 0, false, 0xE04030B0u);
        else sc.ratchet(at, a + kPi, 0, false, 0x5CF0FF70u);
    }
    sc.ratchet({0, 0, 0}, b.yaw, 0, true);
}
// The room seen from behind him, the Modern camera's crosshair over it (the Standard camera's are
// the game's own).
PadInput scene_points(const Pen& p, float x, float y, float w, float h) {
    scene_around(p, x, y, w, h, behind({0, 0, 0}, g_play.view.yaw, g_play.view.pitch));
    if (modern_style()) reticle_preview(p, x + w / 2, y + h / 2, 1.0f, false);
    return look_input();
}

// Turn Speed: a quarter turn to the right and back.
constexpr float kSpeedPush = 0.95f, kPointsPush = 0.75f;
constexpr LookPoint kSpeedPoints[] = {{0.6f - kPi / 2, -0.14f, 0.6f}, {0.6f, -0.14f, 0.6f}};
// Vertical Sensitivity: right, up, left and down, round a square.
constexpr LookPoint kVerticalPoints[] = {{-0.1f, -0.42f, 0.4f}, {-0.1f, 0.12f, 0.3f}, {0.6f, 0.12f, 0.3f}, {0.6f, -0.42f, 0.3f}};
// Invert Settings: up and back, left and back: the view goes the same way whatever is set, the stick
// as it has to be pushed for it.
constexpr LookPoint kInvertPoints[] = {{0.6f, 0.12f, 0.5f}, {0.6f, -0.2f, 0.5f}, {1.3f, -0.2f, 0.5f}, {0.6f, -0.2f, 0.5f}};
// Position: all the way round him, a quarter at a time (a whole turn on is where it began).
constexpr LookPoint kPositionPoints[] = {{0.6f - kPi / 2, 0, 0.9f}, {0.6f - kPi, 0, 0.9f}, {0.6f - 3 * kPi / 2, 0, 0.9f}, {0.6f - 2 * kPi, 0, 0.9f}};

void play_position(float h) {
    play_points(kPositionPoints, 4, kPointsPush, h);
    if (g_play.leg == 0 && g_play.view.yaw < -kPi) g_play.view.yaw = 0.6f;
}
PadInput scene_position(const Pen& p, float x, float y, float w, float h) {
    // The boom level, as each game's is: Going Commando's own looks down from it.
    scene_around(p, x, y, w, h, behind({0, 0, 0}, g_play.view.yaw, -behind_down()));
    if (modern_style()) reticle_preview(p, x + w / 2, y + h / 2, 1.0f, false);
    return look_input();
}

// Aim Assist: over the shoulder, the view swept from one side of a dummy to the other and back: in its
// cone the assist cuts the stick's speed (half at its middle); Off leaves it.
constexpr V3 kDummy{5.5f, 0, 0};  // (within the weakest assist's reach of the camera, 12)
constexpr float kAssistPitchAt = -0.1f;
constexpr LookPoint kAssistPoints[] = {{-0.95f, kAssistPitchAt, 0.35f}, {0.95f, kAssistPitchAt, 0.35f}};
float dummy_weight() {
    const float strength = kAssistSteps[std::clamp(s.assist_style, 0, kAssistSteps_count - 1)].strength;
    if (strength <= 0) return 0;
    float cone_deg = 0, range = 0;  // (the step's strength as the assist itself takes it)
    assist_cone(strength, cone_deg, range);
    const Behind b = behind({0, 0, 0}, g_play.view.yaw, g_play.view.pitch);
    const V3 view = {std::cos(b.pitch) * std::cos(b.yaw), std::cos(b.pitch) * std::sin(b.yaw), std::sin(b.pitch)};
    const V3 d = vec::sub(vec::add(kDummy, {0, 0, 0.8f}), b.eye);
    const float dist = length(d), c = vec::dot(d, view) / dist, edge = std::cos(cone_deg * kDeg);
    return dist > range || c <= edge ? 0.0f : (c - edge) / (1 - edge);
}
void play_assist(float h) {
    g_play.assist += (dummy_weight() - g_play.assist) * (1 - std::pow(0.7f, h));
    play_points(kAssistPoints, 2, kPointsPush, h, g_play.assist);
}
PadInput scene_aim_assist(const Pen& p, float x, float y, float w, float h) {
    const Behind b = behind({0, 0, 0}, g_play.view.yaw, g_play.view.pitch);
    const Scene sc(p, x, y, w, h, b.eye, b.yaw, b.pitch);
    const bool on = dummy_weight() > 0;
    sc.sky_and_floor();
    const float strength = kAssistSteps[std::clamp(s.assist_style, 0, kAssistSteps_count - 1)].strength;
    if (strength > 0) {  // its cone where the dummy stands
        float cone_deg = 0, range = 0;
        assist_cone(strength, cone_deg, range);
        const V3 chest = vec::add(kDummy, {0, 0, 0.8f});
        sc.circle_facing(chest, length(vec::sub(chest, sc.eye)) * std::tan(cone_deg * kDeg), 1.2f, on ? 0xFFB040B0u : 0x8DDEFF60u);
    }
    sc.mannequin(kDummy, kPi, 0, false, on ? 0xFF5040F0u : 0xE04030D0u);
    sc.ratchet({0, 0, 0}, b.yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f, false);
    return look_input();
}

constexpr float kAimOut = 0.9f;  // seconds back out of first person, as the boom's own ease takes

// Auto Target: the view swept from one side of a trooper to the other and back, his weapon fired all
// the while: first over the shoulder, then again with Aim held, in first person. Where the weapon locks,
// the game's marker is on the trooper in the crosshair's place and every shot goes to it; where it does
// not, the crosshair stays and the shots go where it is: past the trooper, until it is on it.
// Off: no lock in either view. Standard (as the game shipped): the lock over the shoulder, none in first
// person. On: the lock in both.
// The lock's reach: the Lancer's own for a trooper this far from him (35 degrees off his aim beside him
// down to 6 at 20 units, lancer_update: 17 at 5.5), about him; a shot lands within kTargetHit of the crosshair.
constexpr float kTargetCone = 17.0f, kTargetHit = 5.5f, kTargetSide = 0.5f;
constexpr float kTargetPush = 0.5f, kBoltEvery = 0.16f, kBoltSpeed = 34.0f, kBoltLong = 1.3f;
enum TargetLeg { kTargetOver, kTargetBack, kTargetPress, kTargetFirstOver, kTargetFirstBack, kTargetLetGo, kTargetLegs };
Behind aim_glide(V3 feet, float yaw, float pitch, float k, bool out, bool& him);
V3 target_chest() { return vec::add(kDummy, {0, 0, 0.8f}); }
// The view this moment: behind him, or on the mod's glide into his eyes and back (tilted onto the
// trooper's chest as it goes in); `him` whether he is in the picture; `first` first person.
Behind target_view(bool& him, bool& first) {
    const float k = g_play.aim, e = k * k * (3 - 2 * k);
    const float fp_pitch = -std::atan2(kAimEaseEye - target_chest().z, kDummy.x);
    const Behind b = aim_glide({0, 0, 0}, g_play.view.yaw, kAssistPitchAt + (fp_pitch - kAssistPitchAt) * e, k, !g_play.aiming, him);
    first = g_play.aiming && k >= 1.0f;
    return b;
}
// Whether the weapon has locked the trooper (by his aim, from where he stands: the trooper is straight
// along x from him): by the setting, and the game's own where the mod leaves it.
bool target_locked(bool first) {
    const int level = !modern_style() || !g_target_hook ? kTargetStandard : s.auto_target;
    return level != kTargetOff && (!first || level == kTargetOn) && std::fabs(g_play.view.yaw) < kTargetCone * kDeg;
}
void play_target(float h) {
    const float dt = h / 60;
    g_play.in += dt;
    Sight& v = g_play.view;
    v.turn = v.tilt = 0;
    switch (g_play.leg) {
    case kTargetOver:
    case kTargetFirstOver:
        if (g_play.in >= 0.4f && v.toward(-kTargetSide, v.pitch, kTargetPush, h)) next_leg(kTargetLegs);
        break;
    case kTargetBack:
    case kTargetFirstBack:
        if (g_play.in >= 0.4f && v.toward(kTargetSide, v.pitch, kTargetPush, h)) next_leg(kTargetLegs);
        break;
    case kTargetPress:
        g_play.aiming = true;
        if (g_play.aim >= 1.0f && g_play.in >= 0.5f) next_leg(kTargetLegs);
        break;
    default:
        g_play.aiming = false;
        if (g_play.aim <= 0.0f && g_play.in >= 0.5f) next_leg(kTargetLegs);
        break;
    }
    g_play.aim = std::clamp(g_play.aim + (g_play.aiming ? dt * 60.0f / kAimEaseTicks : -dt / kAimOut), 0.0f, 1.0f);
}
PadInput scene_auto_target(const Pen& p, float x, float y, float w, float h) {
    bool him = true, first = false;
    const Behind b = target_view(him, first);
    const Scene sc(p, x, y, w, h, b.eye, b.yaw, b.pitch);
    sc.sky_and_floor();
    const V3 chest = target_chest();
    const V3 view = {std::cos(b.pitch) * std::cos(b.yaw), std::cos(b.pitch) * std::sin(b.yaw), std::sin(b.pitch)};
    const V3 to_chest = vec::sub(chest, b.eye);
    const float away = length(to_chest);
    const float off = std::acos(std::clamp(vec::dot(to_chest, view) / away, -1.0f, 1.0f)) / kDeg;  // the crosshair off the trooper
    const bool locked = target_locked(first), on_it = locked || off < kTargetHit;
    // Where the shots go: to the trooper locked, else along the crosshair's line (to the trooper on it).
    const V3 to = locked ? chest : vec::add(b.eye, vec::mul(view, on_it ? away : 40.0f));
    const V3 across = {std::sin(b.yaw), -std::cos(b.yaw), 0};  // to his right
    // The muzzle: past his shoulder (the weapon's own end where the game's Ratchet holds one); in first
    // person, the gun's at the lower right of the picture, as the game holds it there.
    V3 muzzle = {std::cos(b.yaw) * 0.52f + across.x * 0.11f, std::sin(b.yaw) * 0.52f + across.y * 0.11f, 0.81f};
    if (!him) muzzle = vec::add(vec::add(b.eye, vec::mul(view, 0.9f)), vec::add(vec::mul(across, 0.32f), {0, 0, -0.26f}));
    // (The trooper before him, so his shots are drawn over it; lit as one lands.)
    const float clock = static_cast<float>(std::fmod(g_play.t, 64 * static_cast<double>(kBoltEvery)));  // (a whole number of shots)
    const float landed = std::fmod(clock + 10.0f - length(vec::sub(to, muzzle)) / kBoltSpeed, kBoltEvery);
    const bool struck = on_it && landed < 0.07f;
    sc.mannequin(kDummy, kPi, 0, false, struck ? 0xFFC070F8u : locked ? 0xFF5040F0u : 0xE04030D0u);
    if (him) {
        const Scene::Held held = sc.ratchet({0, 0, 0}, b.yaw, 0, true);
        if (held.model) muzzle = held.muzzle;
    }
    const V3 way = vec::sub(to, muzzle);
    const float far = length(way);
    if (far > 0.5f) {
        const V3 dir = vec::mul(way, 1.0f / far);
        for (int k = 0; k < 8; ++k) {  // each shot on its way, one every kBoltEvery
            const float gone = (std::fmod(clock, kBoltEvery) + static_cast<float>(k) * kBoltEvery) * kBoltSpeed;
            if (gone > far) break;
            sc.line(vec::add(muzzle, vec::mul(dir, std::fmax(0.0f, gone - kBoltLong))), vec::add(muzzle, vec::mul(dir, gone)), 2.2f, 0x9CFFB0E8u);
        }
        if (std::fmod(clock, kBoltEvery) < 0.04f) sc.ball(muzzle, him ? 0.12f : 0.02f, 0xFFD070D0u);
        if (struck) sc.ball(chest, 0.2f, 0xFFE090D0u);
    }
    // The lock: the game's marker on the trooper, at its own size (by the camera's distance to it), in
    // the crosshair's place (the mod's over the shoulder, the weapon's own in first person).
    float lx, ly;
    if (locked && sc.to_box(chest, lx, ly)) {
        if (!reticle_picture(p, lx, ly, 38, std::fabs(0.9f - away * 0.006666667f * 0.65f), kPreviewGreen))
            p.sprite(g_art.ring, lx, ly, 36, 36, 0, kPreviewGreen);
    } else if (!locked && (modern_style() || first)) {
        reticle_preview(p, x + w / 2, y + h / 2, 1.0f, first);
    }
    PadInput in = look_input();  // (Fire held all the while)
    hold_aim(in, g_play.aiming, g_play.aim_since);
    in.hold(control_for(strafe::Action::Fire, padmesh::kCircle), true);
    return in;
}

// Style: Ratchet as he plays with Lock Strafe, his weapon out and then his wrench, seen by the camera
// as set. His weapon out, he strafes right and back; he swings his wrench (Square: it stays in his
// hand, as the game has it); with it he runs a loop (ahead, round to his right, back, round again);
// Fire brings his weapon back (as the game does, 4 ticks on). Modern: the camera stays pointed where it
// is, only the stick turns it. Standard (Going Commando's own): closer and looking down, it swings round
// after him as he runs. Hybrid: the Modern camera while he strafes, the game's once he lets go (12
// ticks after, as hybrid_pad), the Modern camera again as he strafes once more. The story is the same
// whatever is set: changed, the camera goes over from the one to the other as he plays on.
constexpr float kStyleSide = 2.0f;                                          // his strafe, each way
constexpr float kStyleStrafe = 0.15f, kStyleStrafeFor = 0.8f;               // its start, and each way's time
constexpr float kStyleSwing = 2.0f;                                         // Square: his wrench swung (40 ticks)
constexpr float kStyleRun = 2.8f, kStyleRunFor = 2.85f, kStyleRamp = 0.25f;  // his run: start, time, speeding up and slowing
constexpr float kStyleFire = kStyleRun + kStyleRunFor;                      // Fire: his weapon back
constexpr float kStyleRound = kStyleFire + 0.75f;
constexpr float kStyleStraight = 3.0f, kStyleTurn = 1.5f;  // the loop: its straights, and its turns' radius
constexpr float kStyleLoop = 2 * kStyleStraight + 2 * kPi * kStyleTurn;

// `d` along his loop: where he is, and his heading.
V3 style_loop(float d, float& heading) {
    constexpr float kS = kStyleStraight, kR = kStyleTurn, kArc = kPi * kStyleTurn;
    float a;
    if (d < kS) return heading = kPi / 2, V3{0, d, 0};
    if ((d -= kS) < kArc) return a = kPi - d / kR, heading = a - kPi / 2, V3{kR + kR * std::cos(a), kS + kR * std::sin(a), 0};
    if ((d -= kArc) < kS) return heading = -kPi / 2, V3{2 * kR, kS - d, 0};
    d -= kS;
    a = -std::fmin(d, kArc) / kR, heading = a - kPi / 2;
    return {kR + kR * std::cos(a), kR * std::sin(a), 0};
}

// Him `u` seconds into the round.
struct StyleNow {
    V3 at{0, 0, 0};
    float facing = kPi / 2, step_dir = 0;  // where he faces; the way he steps, from there (> 0 left)
    float walked = 0;                      // units this part of the round
    float swing = -1;                      // his wrench's swing (0 to 1), -1 none
    bool moving = false, gun = false, strafing = false;
    bool strafe_held = false;              // Lock Strafe Off: his strafe control down (or toggled on)
};
StyleNow style_now(float u) {
    const auto smooth = [](float v) { v = std::clamp(v, 0.0f, 1.0f); return v * v * (3 - 2 * v); };
    StyleNow n;
    n.gun = u < kStyleSwing || u >= kStyleFire + 4.0f / 60;
    const bool control = control_for(strafe::Action::HoldStrafe) >= 0 || control_for(strafe::Action::ToggleStrafe) >= 0;
    n.strafe_held = s.lock == Lock::Off && control && u >= kStyleStrafe - 0.1f && u < kStyleSwing - 0.1f;
    n.strafing = s.lock == Lock::Always || (n.gun && (s.lock == Lock::Weapon || n.strafe_held));
    float heading = 0;
    if (u < kStyleSwing) {
        const float there = smooth((u - kStyleStrafe) / kStyleStrafeFor), back = smooth((u - kStyleStrafe - kStyleStrafeFor) / kStyleStrafeFor);
        n.at = {kStyleSide * (there - back), 0, 0};
        n.walked = kStyleSide * (there + back);
        n.moving = u > kStyleStrafe && u < kStyleStrafe + 2 * kStyleStrafeFor;
        heading = u < kStyleStrafe + kStyleStrafeFor ? 0.0f : kPi;
    } else if (u < kStyleRun) {
        const float v = (u - kStyleSwing - 0.04f) / 0.667f;
        if (v > 0 && v < 1) n.swing = v;
    } else if (u < kStyleFire) {  // at his run's speed (kHeroRun), speeding up and slowing at its ends
        const float t = u - kStyleRun, top = kStyleLoop / (kStyleRunFor - kStyleRamp);
        const float d = t < kStyleRamp ? top * t * t / (2 * kStyleRamp)
                        : t < kStyleRunFor - kStyleRamp ? top * (t - kStyleRamp / 2)
                                                        : kStyleLoop - top * (kStyleRunFor - t) * (kStyleRunFor - t) / (2 * kStyleRamp);
        n.at = style_loop(d, heading);
        n.walked = d;
        n.moving = true;
    }
    if (n.moving) {
        if (n.strafing) n.step_dir = heading - n.facing;
        else n.facing = heading;
    }
    return n;
}
void play_style(float h) {
    g_play.view.turn = g_play.view.tilt = 0;
    const float u = static_cast<float>(std::fmod(g_play.t, static_cast<double>(kStyleRound)));
    const StyleNow n = style_now(u);
    // The game's camera: swung round after where he faces, in about half a second.
    g_play.game_yaw = wrap_pi(g_play.game_yaw + std::remainder(n.facing - g_play.game_yaw, 2 * kPi) * (1 - std::exp(-h / 60 / 0.5f)));
    // Hybrid: the game's camera, but while he strafes and a moment after.
    g_play.game_cam = n.strafing || style_now(std::fmax(0.0f, u - kHybridLetGo / 60.0f)).strafing ? 0.0f : 1.0f;
}
PadInput scene_camera_style(const Pen& p, float x, float y, float w, float h) {
    const float u = static_cast<float>(std::fmod(g_play.t, static_cast<double>(kStyleRound)));
    const StyleNow n = style_now(u);
    // The Modern camera on its boom; the game's behind him on its swing, a little above, looking down.
    const Behind b = behind(n.at, g_play.view.yaw, g_play.view.pitch);
    const V3 back = {std::cos(g_play.game_yaw), std::sin(g_play.game_yaw), 0};
    const V3 game_eye = vec::sub(vec::add(n.at, {0, 0, kHangHeight + 0.6f}), vec::mul(back, kStandardBoom));
    const float k = g_play.standard * g_play.standard * (3 - 2 * g_play.standard);
    const float yaw = b.yaw + k * std::remainder(g_play.game_yaw - b.yaw, 2 * kPi);
    const V3 eye = vec::add(vec::mul(b.eye, 1 - k), vec::mul(game_eye, k));
    const Scene sc(p, x, y, w, h, eye, yaw, b.pitch + (-0.11f - 6.3f * kDeg - b.pitch) * k);
    sc.sky_and_floor();
    sc.ratchet({9, 9, 0}, 2.0f, 0, false, 0x5CF0FF60u);
    sc.ratchet({-7, 6, 0}, -0.6f, 0, false, 0x5CF0FF60u);
    Moves mv;
    mv.swing = n.swing;
    sc.ratchet(n.at, n.facing, n.moving ? n.walked * 5.5f + 0.001f : 0, n.gun, 0x5CF0FFE8u, n.step_dir, mv);
    // (The mod's crosshair is a weapon's: none with his wrench out, nor under the game's camera.)
    if (n.gun && k < 0.5f && modern_style()) reticle_preview(p, x + w / 2, y + h / 2, 1.0f, false);
    PadInput in = look_input();
    if (n.moving) {  // the left stick his way, from where the camera looks
        const float way = n.facing + n.step_dir - yaw;
        in.left_x = -std::sin(way), in.left_y = std::cos(way);
    }
    const auto pressed = [u](float at) { return u >= at && u < at + kPressFor; };
    in.hold(control_for(strafe::Action::Wrench, padmesh::kSquare), pressed(kStyleSwing));
    in.hold(control_for(strafe::Action::Fire, padmesh::kCircle), pressed(kStyleFire));
    if (s.lock == Lock::Off) {  // his strafe held, or toggled on and off
        const int held = control_for(strafe::Action::HoldStrafe);
        if (held >= 0) in.hold(held, n.strafe_held);
        else in.hold(control_for(strafe::Action::ToggleStrafe), pressed(kStyleStrafe - 0.1f) || pressed(kStyleSwing - 0.1f));
    }
    return in;
}

// The weapons the Crosshair preview shows in turn, each with its own reticle as the game draws it
// (docs/notes/rac2-weapon-reticles.md): its effect texture and scale, its fire rate (red for 1/rate
// after a shot), whether the mod sizes it in the game's own aim (else the game's there), and what more
// it shows: the Pulse Rifle's red overlay while it rests on a target (10 ticks of every 21), a lock's
// marker on its target (third person: the center reticle gone while it holds one), the Hoverbomb's
// red while its bomb is out.
struct PreviewGun {
    int type;
    float scale, rate;
    bool sized;
    enum Extra { None, Blink, Lock, Bomb } extra;
};
constexpr PreviewGun kPreviewGuns[] = {
    {38, 1.0f, 7.0f, true, PreviewGun::None},   // the Lancer
    {33, 1.3f, 2.0f, true, PreviewGun::None},   // the Blitz Gun
    {39, 2.0f, 1.0f, true, PreviewGun::Blink},  // the Pulse Rifle
    {31, 1.0f, 3.0f, true, PreviewGun::Bomb},   // the Hoverbomb Gun
    {39, 1.25f, 1.7f, false, PreviewGun::Lock}};  // the Minirocket Tube

PadInput scene_crosshair(const Pen& p, float x, float y, float w, float h, double at) {
    // Ratchet aiming at a trooper, each weapon in turn: shots in third person, Aim held (the camera
    // gliding in into first person, as the mod's does), shots in first person, let go. Both show the
    // mod's reticle at the Crosshair's size; off, third person none and first person the game's own (Off in
    // Third Person) or none.
    const float each = 4.4f, aim_on = 1.5f, aim_off = 3.3f;
    const int count = static_cast<int>(std::size(kPreviewGuns));
    const float t = static_cast<float>(std::fmod(at, static_cast<double>(each) * count));
    const PreviewGun& gun = kPreviewGuns[static_cast<int>(t / each) % count];
    const float u = std::fmod(t, each);
    // Its shots, from each of two times: a quick-firing weapon's for 0.6 s (Fire held), another's one
    // (two where nothing more shows): `since` the last one, and whether Fire is down now.
    float since = 99;
    bool firing = false;
    for (const float from : {0.5f, 2.2f}) {
        if (u < from) continue;
        if (gun.rate > 5) {
            since = u < from + 0.6f ? std::fmod(u - from, 1 / gun.rate) : u - (from + std::floor(0.6f * gun.rate - 1e-3f) / gun.rate);
            firing = firing || u < from + 0.6f;
        } else {
            const float last = gun.extra == PreviewGun::None && u >= from + 0.55f ? from + 0.55f : from;
            since = u - last;
            firing = firing || since < 0.14f;
        }
    }
    const bool red = gun.extra == PreviewGun::Bomb ? since < 0.75f : since < 1 / gun.rate;
    // The trooper on the crosshair's line from behind him; first person, the view tilted onto it too.
    const float yaw = 0.6f, tp_pitch = -0.1f + 0.02f * g_play.closer;
    const V3 from = behind({0, 0, 0}, yaw, tp_pitch).eye;
    const float out = (from.z - 1.0f) / std::tan(-tp_pitch);
    const V3 target = {from.x + std::cos(yaw) * out, from.y + std::sin(yaw) * out, 0};
    const float fp_pitch = -std::atan2(kAimEaseEye - 1.0f, std::hypot(target.x, target.y));
    const bool aiming = u >= aim_on && u < aim_off;
    bool him = true;
    const float in_k = aiming ? std::clamp((u - aim_on) * 60.0f / kAimEaseTicks, 0.0f, 1.0f)
                              : u >= aim_off ? 1.0f - std::clamp((u - aim_off) / kAimOut, 0.0f, 1.0f) : 0.0f;
    const V3 eye = aim_glide({0, 0, 0}, yaw, tp_pitch, in_k, !aiming, him).eye;
    const bool fp = aiming && !him;
    // (The view's tilt onto the trooper is eased with the glide in and back with the boom going out.)
    const Scene sc(p, x, y, w, h, eye, yaw, tp_pitch + (fp_pitch - tp_pitch) * in_k * in_k * (3 - 2 * in_k));
    sc.sky_and_floor();
    sc.ratchet({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.ratchet({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin(target, yaw + kPi, 0, false, 0xE04030D0u);
    if (him) {
        // A shot's flash at the muzzle: past his shoulder (the shapes' figure, drawn over it), or at
        // the end of the game's own weapon in his hand.
        const V3 shoulder = {std::cos(yaw) * 0.52f + std::sin(yaw) * 0.11f, std::sin(yaw) * 0.52f - std::cos(yaw) * 0.11f, 0.81f};
        if (since < 0.05f && !g_fig.ready()) sc.ball(shoulder, 0.14f, 0xFFD070D0u);
        const Scene::Held held = sc.ratchet({0, 0, 0}, yaw, 0, true);
        if (since < 0.05f && held.model) sc.ball(held.muzzle, 0.14f, 0xFFD070D0u);
    }
    const float cx = x + w / 2, cy = y + h / 2;
    // A lock (none with Auto Target off): the game's marker on the trooper, at its own size (by the camera's
    // distance to it).
    const bool locked = gun.extra == PreviewGun::Lock && u > 0.6f && (s.auto_target != kTargetOff || !g_target_hook);
    float lx, ly;
    const V3 chest = vec::add(target, {0, 0, 1.0f});
    if (locked && sc.to_box(chest, lx, ly))
        reticle_picture(p, lx, ly, 38, std::fabs(0.9f - length(vec::sub(chest, eye)) * 0.006666667f * 0.65f), kPreviewGreen);
    // The center reticle's scale, 0 none: gone while a lock shows, but in the game's own aim (Aim Movement
    // Off), which keeps one the mod does not size at the game's size all the while.
    const bool games = fp && !s.aim_move && !gun.sized;
    const float scale = games ? (crosshair_shown() || s.crosshair_first_person ? gun.scale : 0.0f) : locked ? 0.0f : preview_reticle(gun.type, gun.scale, fp);
    if (scale > 0) {
        if (gun.extra == PreviewGun::Blink && !red && static_cast<int>(u * 60) % 21 >= 11) reticle_picture(p, cx, cy, 32, preview_reticle(32, 1.5f, fp), kPreviewRed);
        if (!reticle_picture(p, cx, cy, gun.type, scale, red ? kPreviewRed : kPreviewGreen)) reticle_preview(p, cx, cy, 1.0f, fp);
    }
    PadInput in;
    hold_aim(in, aiming, u < aim_on ? 99.0f : u - (aiming ? aim_on : aim_off));
    in.hold(control_for(strafe::Action::Fire, padmesh::kCircle), firing);
    return in;
}

// Dead Aim's own ways into and out of first person (frame.ipp, camera.ipp), for the previews: in,
// the boom along the view into his eyes over kAimEaseTicks (its hang point down to kAimEaseEye),
// then first person; out, the same way back, eased out to its length over kAimOut. `k`: how far in,
// evenly with time (0 behind him, 1 in his eyes); `out`: on the way back.
Behind aim_glide(V3 feet, float yaw, float pitch, float k, bool out, bool& him) {
    const float e = k * k * (3 - 2 * k), boom = behind_boom() + (kBoomMin - behind_boom()) * e;
    him = boom > 1.0f;
    if (!out && k >= 1.0f) return {vec::add(feet, {0, 0, kAimEaseEye}), yaw, pitch};
    const float down = out ? 1 - std::fmin(1.0f, 2 * (1 - e)) : e;
    return {boom_eye(vec::add(feet, {0, 0, kHangHeight + (kAimEaseEye - kHangHeight) * down}), yaw, pitch + behind_down() * (1 - e), boom), yaw, pitch};
}

// Aim Movement: Ratchet walks on in third person (the left stick held forward), Aim is held while the
// right stick looks right, left and back, let go, he walks on and stops. On: the camera glides in into
// his eyes and he walks on in first person, along the view. Off (the game's own): its aim view blends
// in (13 frames) and he stops where he is, only the view turning. Let go, the camera goes back out
// behind him (On: the mod's ease; Off: the game's blend). The world repeats every 8 units on (rows of
// troopers), and he stops on one of those: a loop, however far he walked.
enum AimLeg { kAimWalk, kAimPress, kAimRight, kAimLeft, kAimBack, kAimHold, kAimRelease, kAimStand, kAimLegs };
constexpr float kAimRow = 8.0f, kAimPace = 4.5f;  // the rows apart; his walk, units a second
void play_aim(float h) {
    const float dt = h / 60;
    g_play.in += dt;
    Sight& v = g_play.view;
    v.turn = v.tilt = 0;
    const int leg = g_play.leg;
    // (The game's own Ratchet goes at his run, and stands as the game stands him; the figure of shapes
    // at a walk, its feet brought together as it stops.)
    const float pace = g_fig.ready() ? kHeroRun : kAimPace;
    if (leg == kAimWalk || leg == kAimRelease || (leg != kAimStand && s.aim_move)) {  // he walks
        float dx = std::cos(v.yaw) * pace * dt;
        g_play.at.y += std::sin(v.yaw) * pace * dt;
        if (leg == kAimRelease) {
            // Back onto his line as he goes, and on to the next row once he is.
            const float side = 1.2f * dt;
            g_play.at.y -= std::clamp(g_play.at.y, -side, side);
            if (g_play.stop_at <= 0 && g_play.in >= 1.2f && std::fabs(g_play.at.y) < 1e-4f) g_play.stop_at = std::ceil(g_play.at.x / kAimRow) * kAimRow;
            if (g_play.stop_at > 0 && g_play.at.x + dx >= g_play.stop_at) dx = g_play.stop_at - g_play.at.x, next_leg(kAimLegs);
        }
        g_play.at.x += dx;
        g_play.walked += pace * dt;
    } else if (!g_fig.ready()) {  // standing: his feet brought together
        const float stride = kPi / 5.5f, left = std::round(g_play.walked / stride) * stride - g_play.walked;
        g_play.walked += std::clamp(left, -kAimPace / 2 * dt, kAimPace / 2 * dt);
    }
    switch (leg) {
    case kAimWalk:
        if (g_play.in >= 1.6f) next_leg(kAimLegs), g_play.aiming = true, g_play.gliding = s.aim_move;
        break;
    case kAimPress:
        if (g_play.in >= 0.35f) next_leg(kAimLegs);
        break;
    case kAimRight:
    case kAimLeft:
    case kAimBack:
        if (v.toward(leg == kAimRight ? -0.4f : leg == kAimLeft ? 0.4f : 0.0f, v.pitch, kPointsPush, h)) next_leg(kAimLegs);
        break;
    case kAimHold:
        if (g_play.in >= 0.3f) next_leg(kAimLegs), g_play.aiming = false, g_play.gliding = s.aim_move;
        break;
    case kAimStand:  // on a row: as at the first one
        if (g_play.in >= 0.8f) next_leg(kAimLegs), g_play.at = {0, 0, 0}, g_play.walked = g_play.stop_at = 0;
        break;
    default:
        break;
    }
    const float in_for = g_play.gliding ? kAimEaseTicks / 60.0f : 0.22f, out_for = g_play.gliding ? kAimOut : 0.3f;
    g_play.aim = std::clamp(g_play.aim + (g_play.aiming ? dt / in_for : -dt / out_for), 0.0f, 1.0f);
}
PadInput scene_aim_control(const Pen& p, float x, float y, float w, float h) {
    const float yaw = g_play.view.yaw, tp_pitch = -0.12f, fp_pitch = -0.05f;
    bool him = true;
    Behind b = behind(g_play.at, yaw, tp_pitch);
    if (g_play.gliding) {
        b = aim_glide(g_play.at, yaw, tp_pitch, g_play.aim, !g_play.aiming, him);
    } else if (g_play.aim > 0) {
        const float k = g_play.aim * g_play.aim * (3 - 2 * g_play.aim);
        b.eye = vec::add(vec::mul(b.eye, 1 - k), vec::mul(vec::add(g_play.at, {0, 0, kAimEaseEye}), k));
        b.pitch = tp_pitch + (fp_pitch - tp_pitch) * k;
        him = k < 0.6f;
    }
    const Scene sc(p, x, y, w, h, b.eye, b.yaw, b.pitch);
    sc.sky_and_floor();
    const int first = static_cast<int>(std::floor(b.eye.x / kAimRow));
    for (int i = first; i <= first + 5; ++i) {  // rows as far as the floor's grid reaches, fading with it
        for (int lane = -1; lane <= 1; lane += 2) {
            const V3 at = {kAimRow * i, lane * 4.5f, 0};
            const float fade = std::clamp((34.0f - std::hypot(at.x - b.eye.x, at.y - b.eye.y)) / 14.0f, 0.0f, 1.0f);
            if (fade > 0.02f) sc.mannequin(at, kPi, 0, false, 0xE0403000u | static_cast<std::uint32_t>(0xC0 * fade));
        }
    }
    if (him) sc.ratchet(g_play.at, yaw, g_play.walked * 5.5f, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f, !him);
    // The left stick held forward, the right looking round, Aim held. Off, he stands while he aims, the
    // left stick let go (it would turn the game's aim too); there the right one looks right pushed right,
    // whatever the Invert Settings.
    PadInput in = look_input();
    const bool games = g_play.aiming && !g_play.gliding;
    if (games) in.right_x = g_play.view.turn;
    in.left_y = g_play.leg != kAimStand && !games ? 0.9f : 0.0f;
    hold_aim(in, g_play.aiming, g_play.aim_since);
    return in;
}
