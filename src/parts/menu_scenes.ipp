// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the Camera tab's
// live previews: a training room under the level's sky.

// ---- The Camera tab's little scene ----
// A training ground drawn live in the preview box: the level's own sky (its 360-degree picture), a
// floor of the menu's blue grid in perspective, and the mod's own marks: a pawn (a capsule on a
// ring, a chevron for where it faces) and a red dummy. Its camera moves as the mod's own does, from
// the same numbers (Deadlocked's stick: its speeds, ramps and tilt shares; the aim assist's cut).

// Seconds since the preview's holograms were switched on: the page opened, or another row's preview
// (visual_camera); a value changed plays on with them lit.
float g_hologram_age = 99.0f;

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
    // A picture laid flat on the floor, its middle at (cx, cy), `r` from it to each side.
    void flat(int image, float cx, float cy, float r, std::uint32_t c) const {
        const V3 q[4] = {{cx - r, cy + r, 0}, {cx + r, cy + r, 0}, {cx - r, cy - r, 0}, {cx + r, cy - r, 0}};
        float xy[8];
        for (int k = 0; k < 4; ++k) {
            if (depth(q[k]) < 0.5f || !to_box(q[k], xy[2 * k], xy[2 * k + 1])) return;
            if (xy[2 * k] < x || xy[2 * k] > x + w || xy[2 * k + 1] < y || xy[2 * k + 1] > y + h) return;
        }
        static const float uv[8] = {0, 0, 1, 0, 0, 1, 1, 1};
        if (!p.dry && image != 0) p.o->image_quad(p.o->context, image, xy, uv, c);
    }
    // A standing mark (the capsule) from its foot `at`, `tall` high: its picture facing the camera.
    void stand(V3 at, float tall, float wide, std::uint32_t c) const {
        float fx, fy, hx, hy;
        if (!to_box(at, fx, fy) || !to_box(vec::add(at, {0, 0, tall}), hx, hy)) return;
        const float hgt = fy - hy, wd = hgt * wide / tall * p.ax;
        if (fx - wd / 2 < x || fx + wd / 2 > x + w || hy < y || fy > y + h) return;
        p.picture(g_art.capsule, fx - wd / 2, hy, wd, hgt, c);
    }
    void sky_and_floor() const {
        // The sky: the level's picture (u by the direction, v by the height; its horizon in the
        // middle), else a plain one.
        const float hfov = 2 * std::atan((w / p.ax / 2) / f), vfov = 50.4f * kDeg;
        const float horizon = y + h / 2 + f * std::tan(pitch);
        if (g_art.sky != 0) {
            const float u_left = -(yaw + hfov / 2) / (2 * kPi), u_right = -(yaw - hfov / 2) / (2 * kPi);
            const float v_top = 0.5f - (pitch + vfov / 2) / kPi, v_bottom = 0.5f - (pitch - vfov / 2) / kPi;
            float u0 = u_left - std::floor(u_left), u1 = u0 + (u_right - u_left);
            if (u1 <= 1) {
                p.picture_uv(g_art.sky, x, y, w, h, u0, v_top, u1, v_bottom, 0xFFFFFFFFu);
            } else {
                const float split = w * (1 - u0) / (u1 - u0);
                p.picture_uv(g_art.sky, x, y, split, h, u0, v_top, 1, v_bottom, 0xFFFFFFFFu);
                p.picture_uv(g_art.sky, x + split, y, w - split, h, 0, v_top, u1 - 1, v_bottom, 0xFFFFFFFFu);
            }
        } else {
            p.rect(x, y, w, h, 0x3E78B0FFu);
            p.rect(x, y, w, std::clamp(horizon - y, 0.0f, h) * 0.5f, 0x2A5C98FFu);
        }
        // The floor: dark glass near, fading into the sky's own horizon colour far off, so it meets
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
    // Parts drawn in the look of the game's holograms: cyan, cut into scan lines, flickering a little,
    // over a projector's pad (`pad` round) and its beam. `age`: seconds since it was switched on (the
    // hologram-on: its pad lights, a scan line rises from its feet drawing it in, a flicker as it
    // settles); `top` its height. Drawn far parts first.
    void hologram(V3 at, std::vector<Part> parts, std::uint32_t c, float age, float top, float pad) const {
        if (age <= 0.0f) return;
        std::sort(parts.begin(), parts.end(), [&](const Part& m, const Part& n) {
            return depth(vec::mul(vec::add(m.a, m.b), 0.5f)) > depth(vec::mul(vec::add(n.a, n.b), 0.5f));
        });
        const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
        // Its switching on: the pad (to 0.15 s), the scan line up it (0.1 to 0.65 s), a settling flicker (to 0.95 s).
        const float lit = smooth(age / 0.15f), rise = top * 1.04f * smooth((age - 0.1f) / 0.55f);
        const bool rising = age < 0.65f;
        // Its flicker: a slow shimmer, now and then a quick dip; switching on, quick ones.
        const float tt = art_clock() + at.x * 0.37f + at.y * 0.21f;
        float flick = 0.86f + 0.1f * std::sin(tt * 5.3f) * std::sin(tt * 1.7f) - (std::fmod(tt, 3.7f) < 0.06f ? 0.25f : 0.0f);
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
        // The projector: a dark pad with a lit ring, under the figure (round in perspective).
        disc3d(at.x, at.y, pad, 0x081018D0u);
        ring3d(at.x, at.y, pad * 0.86f, 0.05f, alpha_lit(0xC0));
        const bool add = openrac::overlay_has_set_blend(p.o) && !p.dry;
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
        for (int k = 0; k < 3; ++k) disc3d(at.x, at.y, pad * (0.79f - 0.21f * k), alpha_lit(rising ? 0x30 : 0x1C));
        for (int k = 0; k < 3; ++k)  // its beam, soft at its sides
            limb(vec::add(at, {0, 0, 0.05f}), vec::add(at, {0, 0, (top + 0.1f) * (1.0f - 0.14f * k)}), pad * (1.0f - 0.29f * k), alpha_lit(rising ? 0x0E : 0x08));
        // A hologram: its glow added to the picture, then its body in scan lines.
        Part q;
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
        if (rising) {  // the scan line: a bright ring round it, rising
            ring3d(at.x, at.y, pad * 0.62f, 0.035f, alpha_lit(0x90), 32, cut);
            ring3d(at.x, at.y, pad * 0.62f, 0.12f, alpha_lit(0x28), 32, cut);
        }
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
        // Its body: one solid shape (its parts the same colour, so where they overlap is not
        // brighter), as bright as it flickers; a faint figure (far off) see-through instead.
        const float strength = (c & 0xFFu) / 232.0f, k = std::clamp(flick, 0.0f, 1.0f);
        const auto body_colour = [&](std::uint32_t rgb, float lift) {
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
            const std::uint32_t body = body_colour(c, fresh ? 0.35f : 0.0f);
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
    // where he faces: a half turn backwards, a quarter to the side); `aiming` raises a weapon in his
    // right hand.
    void ratchet(V3 at, float facing, float stride, bool aiming, std::uint32_t c = 0x5CF0FFE8u, float step_dir = 0) const {
        const V3 fw = {std::cos(facing), std::sin(facing), 0}, sd = {-std::sin(facing), std::cos(facing), 0};
        const float sf = std::cos(step_dir), ss = std::sin(step_dir);  // a step's way, in his frame
        const auto pt = [&](float f_, float s_, float z_) { return vec::add(at, vec::add(vec::mul(fw, f_), vec::add(vec::mul(sd, s_), V3{0, 0, z_}))); };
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
        if (aiming) {  // his weapon in his right hand, forward at his chest; the left at his side
            el_r = pt(0.13f, -0.16f, 0.71f + bob), ha_r = pt(0.26f, -0.12f, 0.75f + bob);
            el_l = pt(0.03f, 0.19f, 0.61f + bob), ha_l = pt(0.1f, 0.17f, 0.5f + bob);
        } else {
            el_l = pt(-swing * 0.4f, 0.19f, 0.6f + bob), el_r = pt(swing * 0.4f, -0.19f, 0.6f + bob);
            ha_l = pt(-swing * 0.75f + 0.03f, 0.19f, 0.44f + bob), ha_r = pt(swing * 0.75f + 0.03f, -0.19f, 0.44f + bob);
        }
        // Head: large and round, a muzzle forward of it; ears long, swept up, back and out.
        const V3 head = pt(0.03f, 0, 1.06f + bob), muzzle = pt(0.13f, 0, 0.97f + bob);
        const float sway = 0.04f * std::sin(stride + 1.3f) + 0.02f * std::sin(art_clock() * 1.9f);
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
        if (aiming) {  // the weapon: a stout barrel from his hand
            parts.push_back({pt(0.2f, -0.11f, 0.79f + bob), pt(0.5f, -0.11f, 0.81f + bob), 0.1f, false});
            parts.push_back({pt(0.24f, -0.11f, 0.86f + bob), pt(0.4f, -0.11f, 0.87f + bob), 0.05f, false});
        }
        hologram(at, parts, c, hologram_age(at), 1.38f, 0.5f);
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
    // The pawn: a ring at its feet, a chevron ahead of it (it faces `facing`), a capsule.
    void pawn(V3 at, float facing, std::uint32_t c = 0x8DDEFFFFu) const {
        flat(g_art.disc, at.x, at.y, 0.9f, (c & 0xFFFFFF00u) | 0x50);
        flat(g_art.ring, at.x, at.y, 0.8f, c);
        const V3 tip = {at.x + std::cos(facing) * 1.5f, at.y + std::sin(facing) * 1.5f, 0};
        const V3 l = {at.x + std::cos(facing + 2.5f) * 0.6f, at.y + std::sin(facing + 2.5f) * 0.6f, 0};
        const V3 r = {at.x + std::cos(facing - 2.5f) * 0.6f, at.y + std::sin(facing - 2.5f) * 0.6f, 0};
        line(l, tip, 0.9f, c);
        line(r, tip, 0.9f, c);
        stand(at, 1.7f, 0.8f, (c & 0xFFFFFF00u) | 0xE0);
    }
};

// ---- What plays in it ----
// Each preview is a round of look points: directions the view is turned to with the stick, one after
// the other, the same whatever the settings are. The settings in use now decide how it gets there (the
// Turn Speed, the Vertical Sensitivity's share, the aim assist's cut) and where the camera is (the
// Position, the Style). It goes on to the next point once it has arrived, so a round always ends
// exactly where it began, however long it took, and a setting changed is seen at once, with nothing
// started over. Only another row's preview starts one (visual_camera).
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
        if (s.modern) {  // Deadlocked's stick, as modern_stick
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
    float last = 0;   // art_clock() when it was last moved on
    float t = 0;      // seconds in all (the crosshair's round is by the clock)
    int leg = 0;      // the look point it is at or on its way to, or the part of its round
    float in = 0;     // seconds into the leg
    Sight view;
    float closer = 0;    // the camera's place: 0 pulled back (Deadlocked's), 1 Going Commando's own
    float standard = 0;  // the camera's style: 0 Modern, 1 Standard
    float assist = 0;    // the aim assist's weight, eased as the mod's
    V3 trail{0, 0, 0};   // the Standard camera's place, following behind him
    V3 at{0, 0, 0};      // where he has walked to, how far in all, and where he stops
    float walked = 0, stop_at = 0;
    float aim = 0;         // into first person: 0 behind him, 1 in his eyes
    bool aiming = false;   // Aim held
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

// The stick, drawn small in a corner of the scene as a DualShock 2's analog stick seen from above:
// the shell's round well, and in it the rubber cap (a raised, ridged rim round a dished top), moved
// as far as it is pushed; its rim lit while it is pushed.
void stick_inset(const Pen& p, float x, float y, float sx, float sy) {
    const float push = std::fmin(1.0f, std::hypot(sx, sy));
    p.sprite(g_art.disc, x, y, 56, 56, 0, 0x00000070u);  // a soft shadow under it all
    p.sprite(g_art.dot, x, y, 46, 46, 0, 0x2A2E35F4u);   // the shell round it
    p.sprite(g_art.ring, x, y, 46, 46, 0, 0x555B66F0u);  // its edge, catching the light
    p.sprite(g_art.dot, x, y, 37, 37, 0, 0x090A0DFFu);   // the well
    p.sprite(g_art.ring, x, y, 37, 37, 0, 0x1A1D22FFu);
    // The cap where it is pushed: its shadow in the well, the cap, its rim and grip, its top.
    const float cx = x + sx * 7 * p.ax, cy = y + sy * 7;
    p.sprite(g_art.disc, cx + 1.5f * p.ax, cy + 2.5f, 33, 33, 0, 0x000000B8u);
    p.sprite(g_art.dot, cx, cy, 28, 28, 0, 0x1F2227FFu);
    p.sprite(g_art.ring, cx, cy, 28, 28, 0, push > 0.1f ? kArtOrange : 0x4E535CFFu);
    for (int i = 0; i < 20; ++i) {
        const float a = 2 * kPi * i / 20;
        p.sprite(g_art.dot, cx + std::cos(a) * 11.3f * p.ax, cy + std::sin(a) * 11.3f, 2.4f, 2.4f, 0, 0x5C626CFFu);
    }
    p.sprite(g_art.dot, cx, cy, 18.5f, 18.5f, 0, 0x131519FFu);
    p.sprite(g_art.ring, cx, cy, 18.5f, 18.5f, 0, 0x2A2E35FFu);
    p.sprite(g_art.disc, cx - 3 * p.ax, cy - 3.5f, 10, 10, 0, 0xFFFFFF18u);  // a soft light on its dish
}

// The right stick as the player pushes it to turn the view (> 0 right) and tilt it (> 0 up), by
// their Invert Settings (the game's own camera rows; as the game shipped, up on the stick looks down
// and left looks right): for the stick insets, as screen offsets (y down).
void stick_for_view(float turn, float tilt, float& sx, float& sy) {
    const int invert = camera_invert_now();
    sx = (invert & 2) ? turn : -turn;
    sy = -((invert & 1) ? tilt : -tilt);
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

// The room seen from behind him, its far holograms, him, the crosshair (Modern's: the Standard camera's
// are the game's own) and the right stick.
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
void scene_stick(const Pen& p, float x, float y, float w, float h) {
    float px, py;
    stick_for_view(g_play.view.turn, g_play.view.tilt, px, py);
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, px, py);
}
void scene_points(const Pen& p, float x, float y, float w, float h) {
    scene_around(p, x, y, w, h, behind({0, 0, 0}, g_play.view.yaw, g_play.view.pitch));
    if (s.modern) reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    scene_stick(p, x, y, w, h);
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
void scene_position(const Pen& p, float x, float y, float w, float h) {
    // The boom level, as each game's is: Going Commando's own looks down from it.
    scene_around(p, x, y, w, h, behind({0, 0, 0}, g_play.view.yaw, -behind_down()));
    if (s.modern) reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    scene_stick(p, x, y, w, h);
}

// Aim Assist: over the shoulder, the view swept from one side of a dummy to the other and back: in its
// cone the assist cuts the stick's speed (half at its middle); Off leaves it.
constexpr V3 kDummy{14, 0, 0};
constexpr float kAssistPitchAt = -0.1f;
constexpr LookPoint kAssistPoints[] = {{-0.6f, kAssistPitchAt, 0.35f}, {0.6f, kAssistPitchAt, 0.35f}};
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
void scene_aim_assist(const Pen& p, float x, float y, float w, float h) {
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
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    scene_stick(p, x, y, w, h);
}

// Style: play as with Lock Strafe: he faces where the camera looks, strafes right, the right stick
// turns the view right, he walks on ahead, the view turns back, he strafes left and backs up (a
// square, back where he began). Modern: the camera is fixed to where it is pointed and only turns
// with the stick. Standard (Going Commando's own): closer, looking down, it trails behind and swings
// round to keep him in view. Changed, the camera goes over from the one to the other as he plays on.
struct StyleLeg {
    float x, y;       // where he walks from
    float dx, dy;     // and how far, in kStyleWalk seconds; or standing,
    float yaw;        // the view turned to this
};
constexpr float kStyleWalk = 1.8f, kStyleSide = 4.0f;
constexpr StyleLeg kStyleLegs[] = {{0, 0, kStyleSide, 0, kPi / 2},          {kStyleSide, 0, 0, 0, kPi / 4},
                                   {kStyleSide, 0, 0, kStyleSide, kPi / 4}, {kStyleSide, kStyleSide, 0, 0, kPi / 2},
                                   {kStyleSide, kStyleSide, -kStyleSide, 0, kPi / 2}, {0, kStyleSide, 0, -kStyleSide, kPi / 2}};
bool style_walks(const StyleLeg& leg) { return leg.dx != 0 || leg.dy != 0; }
V3 style_behind() {  // the Standard camera's place behind him
    return vec::sub(vec::add(g_play.at, {0, 0, kHangHeight}), vec::mul({std::cos(g_play.view.yaw), std::sin(g_play.view.yaw), 0}, kStandardBoom));
}
void play_style(float h) {
    const StyleLeg& leg = kStyleLegs[g_play.leg];
    g_play.in += h / 60;
    g_play.view.turn = g_play.view.tilt = 0;
    if (style_walks(leg)) {
        const float u = std::fmin(g_play.in / kStyleWalk, 1.0f), e = u * u * (3 - 2 * u);
        g_play.at = {leg.x + leg.dx * e, leg.y + leg.dy * e, 0};
        g_play.walked = kStyleSide * e;
        if (u >= 1) next_leg(static_cast<int>(std::size(kStyleLegs)));
    } else {
        g_play.walked = 0;
        if (g_play.view.toward(leg.yaw, g_play.view.pitch, kPointsPush, h)) next_leg(static_cast<int>(std::size(kStyleLegs)));
    }
    g_play.trail = vec::add(g_play.trail, vec::mul(vec::sub(style_behind(), g_play.trail), 1 - std::exp(-h / 60 / 0.45f)));
}
void scene_camera_style(const Pen& p, float x, float y, float w, float h) {
    const Behind b = behind(g_play.at, g_play.view.yaw, g_play.view.pitch);
    const V3 look = vec::sub(vec::add(g_play.at, {0, 0, 1.6f}), g_play.trail);
    const float k = g_play.standard * g_play.standard * (3 - 2 * g_play.standard);
    const auto mix = [k](float a, float c) { return a + (c - a) * k; };
    const V3 eye = vec::add(vec::mul(b.eye, 1 - k), vec::mul(vec::add(g_play.trail, {0, 0, 0.6f}), k));
    const Scene sc(p, x, y, w, h, eye, mix(b.yaw, std::atan2(look.y, look.x)), mix(b.pitch, -0.11f - 6.3f * kDeg));
    sc.sky_and_floor();
    sc.ratchet({9, 9, 0}, 2.0f, 0, false, 0x5CF0FF60u);
    sc.ratchet({-7, 6, 0}, -0.6f, 0, false, 0x5CF0FF60u);
    const StyleLeg& leg = kStyleLegs[g_play.leg];
    const bool walks = style_walks(leg);
    sc.ratchet(g_play.at, g_play.view.yaw, walks ? g_play.walked * 5.5f : 0, true, 0x5CF0FFE8u, walks ? std::atan2(leg.dy, leg.dx) - g_play.view.yaw : 0);
    if (s.modern) reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    scene_stick(p, x, y, w, h);
}

// The weapons the Crosshair preview shows in turn, each with its own reticle as the game draws it
// (docs/notes/rac2-weapon-reticles.md): its effect texture and scale, its fire rate (red for 1/rate
// after a shot), whether the mod sizes it in first person (else the game's own there), and what more
// it shows: the Pulse Rifle's red overlay while it rests on a target (10 ticks of every 21), a lock's
// marker on its target (third person: the centre reticle gone while it holds one), the Hoverbomb's
// red while its bomb is out.
struct PreviewGun {
    int type;
    float scale, rate;
    bool sized_first;
    enum Extra { None, Blink, Lock, Bomb } extra;
};
constexpr float kAimOut = 0.9f;  // seconds back out of first person, as the boom's own ease takes
constexpr PreviewGun kPreviewGuns[] = {
    {38, 1.0f, 7.0f, true, PreviewGun::None},   // the Lancer
    {33, 1.3f, 2.0f, true, PreviewGun::None},   // the Blitz Gun
    {39, 2.0f, 1.0f, true, PreviewGun::Blink},  // the Pulse Rifle
    {31, 1.0f, 3.0f, true, PreviewGun::Bomb},   // the Hoverbomb Gun
    {39, 1.25f, 1.7f, false, PreviewGun::Lock}};  // the Minirocket Tube

Behind aim_glide(V3 feet, float yaw, float pitch, float k, bool out, bool& him);
std::uint32_t aim_button();

void scene_crosshair(const Pen& p, float x, float y, float w, float h, float t) {
    // Ratchet aiming at a trooper, each weapon in turn: shots in third person, Aim held (the camera
    // gliding in into first person, as the mod's does), shots in first person, let go. Third person
    // shows the mod's reticle at the Crosshair's size (none when it is off); first person the same
    // sized, or the game's own (100 percent, Off in Third Person, a weapon the mod leaves), or none (Off).
    const float each = 4.4f, aim_on = 1.5f, aim_off = 3.3f;
    const int count = static_cast<int>(std::size(kPreviewGuns));
    const PreviewGun& gun = kPreviewGuns[static_cast<int>(t / each) % count];
    const float u = std::fmod(t, each);
    std::vector<float> shots;
    for (const float from : {0.5f, 2.2f}) {
        if (gun.rate > 5) {
            for (float at = from; at < from + 0.6f; at += 1 / gun.rate) shots.push_back(at);
        } else {
            shots.push_back(from);
            if (gun.extra == PreviewGun::None) shots.push_back(from + 0.55f);
        }
    }
    float since = 99;
    for (const float at : shots) {
        if (u >= at) since = u - at;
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
        if (since < 0.05f) {  // a shot's flash at the muzzle, past his shoulder
            const V3 muzzle = {std::cos(yaw) * 0.52f + std::sin(yaw) * 0.11f, std::sin(yaw) * 0.52f - std::cos(yaw) * 0.11f, 0.81f};
            sc.ball(muzzle, 0.14f, 0xFFD070D0u);
        }
        sc.ratchet({0, 0, 0}, yaw, 0, true);
    }
    const float cx = x + w / 2, cy = y + h / 2, size = s.crosshair_size;
    // A lock: the game's marker on the trooper, at its own size (by the camera's distance to it).
    const bool locked = gun.extra == PreviewGun::Lock && u > 0.6f;
    float lx, ly;
    const V3 chest = vec::add(target, {0, 0, 1.0f});
    if (locked && sc.to_box(chest, lx, ly))
        reticle_picture(p, lx, ly, 38, std::fabs(0.9f - length(vec::sub(chest, eye)) * 0.006666667f * 0.65f), kPreviewGreen);
    // The centre reticle's scale: <= 0 none.
    float scale = 0, overlay = 0;
    if (!fp) {
        if (crosshair_shown() && !locked) scale = reticle_base(gun.type, gun.scale) * size, overlay = 1.5f * size;
    } else if (crosshair_shown() && std::fabs(size - 1.0f) > 1e-3f && gun.sized_first) {
        scale = reticle_base(gun.type, gun.scale) * size, overlay = 1.5f * size;
    } else if (crosshair_shown() || s.crosshair_first_person) {
        scale = gun.scale, overlay = 1.5f;
    }
    if (scale > 0) {
        if (gun.extra == PreviewGun::Blink && !red && static_cast<int>(u * 60) % 21 >= 11) reticle_picture(p, cx, cy, 32, overlay, kPreviewRed);
        if (!reticle_picture(p, cx, cy, gun.type, scale, red ? kPreviewRed : kPreviewGreen)) reticle_preview(p, cx, cy, 1.0f);
    }
    art_chip(p, false, x + 10 * p.ax, y + 16, aim_button(), tr("Aim"), aiming);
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

// The first shoulder (or L3) the player holds to aim, for the Aim chip; 0 for none.
std::uint32_t aim_button() {
    static constexpr std::uint32_t kBits[] = {OPENRAC_PAD_L1, OPENRAC_PAD_L2, OPENRAC_PAD_R1, OPENRAC_PAD_R2};
    for (int i = 0; i < static_cast<int>(s.config.actions.size()) && i < 4; ++i) {
        if (s.config.actions[i] == strafe::Action::Aim || s.config.actions[i] == strafe::Action::ToggleAim) return kBits[i];
    }
    return s.config.l3 == strafe::Action::Aim || s.config.l3 == strafe::Action::ToggleAim ? OPENRAC_PAD_L3 : 0;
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
    if (leg == kAimWalk || leg == kAimRelease || (leg != kAimStand && s.aim_move)) {  // he walks
        float dx = std::cos(v.yaw) * kAimPace * dt;
        g_play.at.y += std::sin(v.yaw) * kAimPace * dt;
        if (leg == kAimRelease) {
            // Back onto his line as he goes, and on to the next row once he is.
            const float side = 1.2f * dt;
            g_play.at.y -= std::clamp(g_play.at.y, -side, side);
            if (g_play.stop_at <= 0 && g_play.in >= 1.2f && std::fabs(g_play.at.y) < 1e-4f) g_play.stop_at = std::ceil(g_play.at.x / kAimRow) * kAimRow;
            if (g_play.stop_at > 0 && g_play.at.x + dx >= g_play.stop_at) dx = g_play.stop_at - g_play.at.x, next_leg(kAimLegs);
        }
        g_play.at.x += dx;
        g_play.walked += kAimPace * dt;
    } else {  // standing: his feet brought together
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
void scene_aim_control(const Pen& p, float x, float y, float w, float h) {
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
    const bool held = g_play.leg > kAimWalk && g_play.leg < kAimRelease;
    if (him) sc.ratchet(g_play.at, yaw, g_play.walked * 5.5f, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    art_chip(p, false, x + 10 * p.ax, y + 16, aim_button(), tr("Aim"), held);
    // Both sticks: the left (walking) at the left, the right (looking) at the right.
    stick_inset(p, x + 30 * p.ax, y + h - 30, 0, g_play.leg != kAimStand ? -0.9f : 0.0f);
    scene_stick(p, x, y, w, h);
}

// A row's preview: how it moves on (`h` ticks of 60 a second), how it is drawn, where its view starts.
struct Preview {
    const char* row;
    void (*play)(float h);
    void (*draw)(const Pen&, float, float, float, float);
    float yaw, pitch;
};
constexpr Preview kPreviews[] = {
    {"camera_speed", [](float h) { play_points(kSpeedPoints, 2, kSpeedPush, h); }, scene_points, 0.6f, -0.14f},
    {"camera_style", play_style, scene_camera_style, kPi / 2, -0.14f},
    {"camera_distance", play_position, scene_position, 0.6f, 0},
    {"aim_control", play_aim, scene_aim_control, 0, 0},
    {"crosshair_size", [](float) {}, [](const Pen& p, float x, float y, float w, float h) { scene_crosshair(p, x, y, w, h, g_play.t); }, 0.6f, 0},
    {"vertical_sensitivity", [](float h) { play_points(kVerticalPoints, 4, kPointsPush, h); }, scene_points, 0.6f, -0.42f},
    {"camera_invert", [](float h) { play_points(kInvertPoints, 4, kPointsPush, h); }, scene_points, 0.6f, -0.2f},
    {"aim_assist", play_assist, scene_aim_assist, 0.6f, kAssistPitchAt}};

// The Camera tab's picture: the option under the cursor, with the settings as they are now, played in
// the little scene above. Another option starts its own; a value changed is seen in the one playing.
void visual_camera(const Pen& p, float x, float y, float w, float h, int cursor) {
    const std::vector<Row> rows = camera_rows();
    if (rows.empty()) return;
    const Row& row = rows[std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1)];
    // Picked by the row's setting (its key), not its label: a label can be renamed.
    const Preview* preview = &kPreviews[0];
    for (const Preview& q : kPreviews) {
        if (row.key == q.row) preview = &q;
    }
    static float lit_at = 0, opened = -1;
    const float now = art_clock(), closer = !s.modern || s.distance_style == 1 ? 1.0f : 0.0f, standard = s.modern ? 0.0f : 1.0f;
    if (row.key != g_play.row || opened != g_page_opened) {
        g_play = Play{};
        g_play.row = row.key;
        g_play.last = lit_at = now, opened = g_page_opened;
        g_play.view.yaw = preview->yaw, g_play.view.pitch = preview->pitch;
        g_play.closer = closer, g_play.standard = standard;
        g_play.trail = style_behind();
    }
    g_hologram_age = now - lit_at;
    // On by the time since it was last drawn (none of a long gap), in steps of a quarter tick at most.
    const float passed = std::clamp(now - g_play.last, 0.0f, 0.1f) * 60;
    g_play.last = now;
    const int steps = static_cast<int>(std::ceil(passed * 4));
    for (int i = 0; i < steps; ++i) {
        const float step = passed / steps;
        g_play.t += step / 60;
        // The camera goes over to a new Position or Style in about half a second.
        g_play.closer += (closer - g_play.closer) * (1 - std::exp(-step / 8));
        g_play.standard += std::clamp(standard - g_play.standard, -step / 30, step / 30);
        preview->play(step);
    }
    // The scene fills the panel, inside its frame, which is drawn again over its edge.
    preview->draw(p, x + 4 * p.ax, y + 9, w - 8 * p.ax, h - 18);  // inside the frame's inner lines
    p.shape(228, x, y, w, h, kArtEdge, 0.3f, false, 90);
}
