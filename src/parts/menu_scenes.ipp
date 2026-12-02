// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the Camera tab's
// live previews: a training room under the level's sky.

// ---- The Camera tab's little scene ----
// A training ground drawn live in the preview box: the level's own sky (its 360-degree picture), a
// floor of the menu's blue grid in perspective, and the mod's own marks: a pawn (a capsule on a
// ring, a chevron for where it faces) and a red dummy. Its camera moves as the mod's own does, from
// the same numbers (Deadlocked's stick: its speeds, ramps and tilt shares; the aim assist's cut).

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
    // A ring on the floor, `width` world units wide, round in perspective.
    void ring3d(float cx, float cy, float r, float width, std::uint32_t c, int seg = 40) const {
        for (int i = 0; i < seg; ++i) {
            const float a0 = 2 * kPi * i / seg, a1 = 2 * kPi * (i + 1) / seg;
            limb({cx + r * std::cos(a0), cy + r * std::sin(a0), 0.01f}, {cx + r * std::cos(a1), cy + r * std::sin(a1), 0.01f}, width, c);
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
    // The training hologram (the mod's own figure, in the look of the game's holograms: cyan, cut
    // into scan lines, flickering a little, over a projector's pad and its beam), facing `facing`;
    // `stride` (radians) swings its legs and arms as it walks, `step_dir` the way it steps (from
    // where it faces: a half turn backwards, a quarter to the side); `aiming` raises a weapon in both
    // hands. Drawn far parts first.
    void mannequin(V3 at, float facing, float stride, bool aiming, std::uint32_t c = 0x5CF0FFE8u, float step_dir = 0) const {
        const V3 fw = {std::cos(facing), std::sin(facing), 0}, sd = {-std::sin(facing), std::cos(facing), 0};
        const float sf = std::cos(step_dir), ss = std::sin(step_dir);  // a step's way, in the figure's frame
        const auto pt = [&](float f_, float s_, float z_) { return vec::add(at, vec::add(vec::mul(fw, f_), vec::add(vec::mul(sd, s_), V3{0, 0, z_}))); };
        // A foot or a knee `k` of a stride along the step's way.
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
        // Its parts: capsules (a limb and a round end at each joint), a torso wider at the chest, a
        // head; the weapon a slim bar in both hands.
        struct Part { V3 a, b; float thick; bool ball; };
        const V3 waist = pt(0, 0, 0.98f + bob);
        std::vector<Part> parts = {
            {hip_l, knee_l, 0.15f, false}, {knee_l, foot_l, 0.12f, false}, {hip_r, knee_r, 0.15f, false}, {knee_r, foot_r, 0.12f, false},
            {hip_l, hip_r, 0.17f, false}, {hip, waist, 0.24f, false}, {waist, chest, 0.3f, false}, {chest, neck, 0.22f, false},
            {sh_l, sh_r, 0.16f, false},
            {sh_l, el_l, 0.11f, false}, {el_l, ha_l, 0.095f, false}, {sh_r, el_r, 0.11f, false}, {el_r, ha_r, 0.095f, false},
            {head, head, 0.17f, true}};
        if (aiming) parts.push_back({pt(0.30f, -0.02f, 1.2f + bob), pt(0.8f, -0.02f, 1.24f + bob), 0.08f, false});  // the weapon
        std::sort(parts.begin(), parts.end(), [&](const Part& m, const Part& n) {
            return depth(vec::mul(vec::add(m.a, m.b), 0.5f)) > depth(vec::mul(vec::add(n.a, n.b), 0.5f));
        });
        // Its flicker: a slow shimmer, now and then a quick dip.
        const float tt = art_clock() + at.x * 0.37f + at.y * 0.21f;
        const float flick = 0.86f + 0.1f * std::sin(tt * 5.3f) * std::sin(tt * 1.7f) - (std::fmod(tt, 3.7f) < 0.06f ? 0.25f : 0.0f);
        const auto alpha = [&](std::uint32_t a) { return (c & 0xFFFFFF00u) | static_cast<std::uint32_t>(std::clamp(a * flick * (c & 0xFFu) / 232.0f, 0.0f, 255.0f)); };
        // The projector: a dark pad with a lit ring, under the figure (round in perspective).
        disc3d(at.x, at.y, 0.7f, 0x081018D0u);
        ring3d(at.x, at.y, 0.6f, 0.06f, alpha(0xC0));
        const bool add = openrac::overlay_has_set_blend(p.o) && !p.dry;
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ADD);
        for (int k = 0; k < 3; ++k) disc3d(at.x, at.y, 0.55f - 0.15f * k, alpha(0x1C));
        for (int k = 0; k < 3; ++k)  // its beam, soft at its sides
            limb(vec::add(at, {0, 0, 0.05f}), vec::add(at, {0, 0, 1.45f - 0.2f * k}), 0.7f - 0.2f * k, alpha(0x08));
        // A hologram: its glow added to the picture, then its body in scan lines.
        for (const Part& part : parts) {  // its glow, rounded at every joint
            if (part.ball) {
                ball(part.a, part.thick * 1.5f, alpha(0x30));
            } else {
                limb(part.a, part.b, part.thick * 1.7f, alpha(0x1C));
                ball(part.a, part.thick * 0.7f, alpha(0x1C));
                ball(part.b, part.thick * 0.7f, alpha(0x1C));
            }
        }
        if (add) p.o->set_blend(p.o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
        for (const Part& part : parts) {
            if (part.ball) {
                cap(part.a, part.thick, alpha(0xC0));
                cap(vec::add(part.a, {0, 0, -0.07f}), part.thick * 0.85f, alpha(0xC0));  // the jaw: a longer head
            } else {
                cap(part.a, part.thick / 2, alpha(0xB0));
                cap(part.b, part.thick / 2, alpha(0xB0));
                limb_scanned(part.a, part.b, part.thick, alpha(0xB0));
            }
        }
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

// The stick's turning as the mod's own (Deadlocked's shape and ramps, the Camera Speed's scale, the
// Vertical Sensitivity's share, the aim assist's cut `w`), a tick at a time.
struct Turn {
    float yaw = 0, pitch = 0, yaw_rate = 0, pitch_rate = 0;
    void tick(float sx, float sy, float scale, float share, float w = 0) {
        const float top = kDlYaw * scale * (1 - kAssistYaw * w), top_pitch = kDlYaw * scale * share * (1 - kAssistPitch * w);
        const float ux = deadlocked_shape(sx), uy = deadlocked_shape(sy);
        stick_rate(yaw_rate, -top * ux, kDlYawAccel / kDlYaw * top * std::fabs(ux));
        stick_rate(pitch_rate, top_pitch * uy, kDlPitchAccel / kDlPitch * top_pitch * std::fabs(uy));
        yaw += yaw_rate;
        pitch = std::clamp(pitch + pitch_rate, -1.2f, 1.2f);
    }
};

// The stick, drawn small in a corner of the scene: its ring and where it is pushed.
void stick_inset(const Pen& p, float x, float y, float sx, float sy) {
    p.sprite(g_art.disc, x, y, 44, 44, 0, 0x00081490u);
    p.sprite(g_art.ring, x, y, 38, 38, 0, 0x8DDEFFC8u);
    p.sprite(g_art.dot, x, y, 5, 5, 0, 0x8DDEFF60u);  // its middle
    p.sprite(g_art.dot, x + sx * 13 * p.ax, y + sy * 13, 14, 14, 0, kArtOrange);
}

// The camera on its boom: `boom` back from `head` along the view, pulled in so it keeps above the
// floor (as the Modern camera's sweep does); `shoulder` to the right of the head (aiming).
V3 boom_eye(V3 head, float yaw, float pitch, float boom, float shoulder = 0) {
    head = vec::add(head, {std::sin(yaw) * shoulder, -std::cos(yaw) * shoulder, 0});
    const V3 view = {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
    if (view.z > 0.01f) boom = std::fmin(boom, (head.z - 0.5f) / view.z);
    return vec::sub(head, vec::mul(view, boom));
}

float camera_speed_scale(int set) { return turn_scale(set); }

// The previews. Each loops; `t` is seconds. Returns a live value for the readout (or -1).
float scene_camera_speed(const Pen& p, float x, float y, float w, float h, float t, int set) {
    // The stick held over to the right: the camera goes round the mannequin at the setting's speed,
    // one whole turn a loop.
    const float push = 0.95f, rate = kDlYaw * camera_speed_scale(set) * deadlocked_shape(push) * 60;  // radians a second
    const float yaw = 0.6f - std::fmod(t * rate, 2 * kPi), pitch = -0.14f;
    const Scene sc(p, x, y, w, h, boom_eye({0, 0, 2.0f}, yaw, pitch, 6.0f), yaw, pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({0, 0, 0}, yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, push, 0);
    return -1;
}

float scene_vertical(const Pen& p, float x, float y, float w, float h, float t, float share) {
    // The stick pushed the same way right, up, left and down, back where it began: the view turns
    // across as far as the push takes it, and tilts by the share of that.
    const float push = 0.6f, hold = 0.38f, rest = 0.35f, leg = hold + rest, period = 4 * leg, at = std::fmod(t, period);
    const float rate = kDlYaw * 1.03f * deadlocked_shape(push) * 60;  // radians a second, across
    float yaw = 0, pitch = 0, sx = 0, sy = 0;
    for (int phase = 0; phase < 4; ++phase) {
        const float in = std::clamp(at - phase * leg, 0.0f, hold);
        const float sign = phase < 2 ? 1.0f : -1.0f;
        if (phase % 2 == 0) yaw -= sign * rate * in;
        else pitch += sign * rate * share * in;
        if (at >= phase * leg && at < phase * leg + hold) (phase % 2 == 0 ? sx : sy) = sign * push;
    }
    // Centred on a level look a little down, so the tilt up keeps the floor in view.
    const float view_yaw = 0.6f + yaw, view_pitch = -0.2f + pitch - rate * share * hold / 2;
    const Scene sc(p, x, y, w, h, boom_eye({0, 0, 2.0f}, view_yaw, view_pitch, 6.0f), view_yaw, view_pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({0, 0, 0}, view_yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, sx, -sy);
    return -1;
}

float scene_aim_assist(const Pen& p, float x, float y, float w, float h, float t, int set) {
    // Over the shoulder, the stick sweeping the view from one side of a dummy to the other and back:
    // in its cone the assist cuts the stick's top speed (half at its middle); Off leaves it.
    float cone_deg = 0, range = 0;  // (the step's strength as the assist itself takes it: assist_cone)
    assist_cone(kAssistSteps[std::clamp(set, 0, kAssistSteps_count - 1)].strength, cone_deg, range);
    const float cone = cone_deg * kDeg;
    const V3 dummy = {14, 0, 0}, head = {0, 0, 2.0f};
    const float pitch = -0.08f, rate = kDlYaw * 1.03f * deadlocked_shape(0.6f) * 60;
    const float target_yaw = std::atan2(dummy.y - boom_eye(head, 0, pitch, 6.0f).y, dummy.x - boom_eye(head, 0, pitch, 6.0f).x);
    const float reach = 0.6f;  // the sweep's ends, each side of the dummy
    const auto weight = [&](float yaw) {
        const V3 eye = boom_eye(head, yaw, pitch, 6.0f);
        const V3 view = {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
        const V3 d = vec::sub(vec::add(dummy, {0, 0, 0.8f}), eye);
        const float dist = length(d), c = vec::dot(d, view) / dist;
        return set == 0 || dist > range || c <= std::cos(cone) ? 0.0f : (c - std::cos(cone)) / (1 - std::cos(cone));
    };
    // One way across takes as long as the stick, slowed where the assist cuts it, takes; the way
    // back the same: a loop that ends where it began.
    const float dt = 1.0f / 120;
    float one_way = 0;
    for (float yaw = target_yaw + reach; yaw > target_yaw - reach; yaw -= rate * (1 - kAssistYaw * weight(yaw)) * dt) one_way += dt;
    const float pause = 0.35f, cycle = 2 * (one_way + pause), at = std::fmod(t, cycle);
    const float leg = std::fmod(at, one_way + pause);
    const bool back = at >= one_way + pause;
    float yaw = target_yaw + reach, moved = 0, sx = 0;
    for (float k = 0; k < std::fmin(leg, one_way); k += dt) {
        moved += rate * (1 - kAssistYaw * weight(back ? target_yaw - reach + moved : target_yaw + reach - moved)) * dt;
    }
    moved = std::fmin(moved, 2 * reach);
    yaw = back ? target_yaw - reach + moved : target_yaw + reach - moved;
    if (leg < one_way) sx = back ? -0.6f : 0.6f;
    const float w_now = weight(yaw);
    const Scene sc(p, x, y, w, h, boom_eye(head, yaw, pitch, 6.0f), yaw, pitch);
    sc.sky_and_floor();
    float dx, dy;
    if (set != 0 && sc.to_box(vec::add(dummy, {0, 0, 0.8f}), dx, dy)) {
        const float r = sc.f * std::tan(cone);
        if (dx - r * p.ax > x && dx + r * p.ax < x + w && dy - r > y && dy + r < y + h)
            p.sprite(g_art.hoop, dx, dy, 2 * r, 2 * r, 0, w_now > 0 ? 0xFFB040B0u : 0x8DDEFF60u);
    }
    sc.mannequin(dummy, kPi, 0, false, w_now > 0 ? 0xFF5040F0u : 0xE04030D0u);
    sc.mannequin({0, 0, 0}, yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, sx, 0);
    return 1 - kAssistYaw * w_now;
}

float scene_camera_style(const Pen& p, float x, float y, float w, float h, float t, bool modern) {
    // Play as with Lock Strafe: the figure faces where the camera looks, strafes right, the right
    // stick turns the view right, it walks on ahead and to the left, the view turns back, it strafes
    // left and backs up (a square, back where it began). Modern: the camera is fixed to where it is
    // pointed and only turns with the stick. Standard (Going Commando's own): closer, looking down,
    // it trails behind and swings round to keep him in view.
    struct Leg { float to; float dx, dy; float yaw_to; float stick; };
    const float d = 4.0f, up = kPi / 2, turned = kPi / 4;
    static const Leg legs[] = {{1.8f, d, 0, up, 0},       {2.6f, 0, 0, turned, 0.8f},  {4.4f, 0, d, turned, 0},
                               {5.2f, 0, 0, up, -0.8f},   {7.0f, -d, 0, up, 0},        {8.8f, 0, -d, up, 0}};
    const float period = 8.8f;
    const auto smooth = [](float u) { return u * u * (3 - 2 * u); };
    // Where the figure is, where the view's turned, the stick and the way it steps, at time `u`.
    struct Pose { V3 at; float yaw, stick, step_dir, travelled; };
    const auto pose = [&](float u) {
        Pose q{{0, 0, 0}, up, 0, 0, 0};
        float from = 0;
        for (const Leg& leg : legs) {
            const float k = std::clamp((u - from) / (leg.to - from), 0.0f, 1.0f), e = smooth(k);
            const float yaw0 = q.yaw;
            q.at = vec::add(q.at, {leg.dx * e, leg.dy * e, 0});
            q.travelled += std::hypot(leg.dx, leg.dy) * e;
            q.yaw = yaw0 + (leg.yaw_to - yaw0) * e;
            if (u >= from && u < leg.to) {
                q.stick = leg.stick;
                if (leg.dx != 0 || leg.dy != 0) q.step_dir = std::atan2(leg.dy, leg.dx) - q.yaw;
            }
            if (u < leg.to) break;
            from = leg.to;
        }
        return q;
    };
    const float at = std::fmod(t, period);
    const Pose now = pose(at);
    const float pitch_m = -0.14f, pitch_s = -0.11f - 6.3f * kDeg;
    V3 eye;
    float yaw, pitch;
    if (modern) {
        yaw = now.yaw, pitch = pitch_m;
        eye = boom_eye(vec::add(now.at, {0, 0, 2.0f}), yaw, pitch, 6.0f);
    } else {
        // The follow camera: its place eases toward the spot behind him (a second's lag, from a
        // loop's start so it ends where it began), and it looks at him from there.
        V3 cam = vec::sub(vec::add(pose(0).at, {0, 0, 2.0f}), vec::mul({std::cos(up), std::sin(up), 0}, 4.65f));
        const float dt = 1.0f / 60;
        for (float u = at - period; u <= at; u += dt) {
            const Pose q = pose(u < 0 ? u + period : u);
            const V3 want = vec::sub(vec::add(q.at, {0, 0, 2.0f}), vec::mul({std::cos(q.yaw), std::sin(q.yaw), 0}, 4.65f));
            cam = vec::add(cam, vec::mul(vec::sub(want, cam), 1 - std::exp(-dt / 0.45f)));
        }
        const V3 look = vec::sub(vec::add(now.at, {0, 0, 1.6f}), cam);
        yaw = std::atan2(look.y, look.x), pitch = pitch_s;
        eye = vec::add(cam, {0, 0, 0.6f});
    }
    const Scene sc(p, x, y, w, h, eye, yaw, pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 9, 0}, 2.0f, 0, false, 0x5CF0FF60u);
    sc.mannequin({-7, 6, 0}, -0.6f, 0, false, 0x5CF0FF60u);
    const bool moving = std::fabs(now.step_dir) > 0 || now.stick == 0;
    sc.mannequin(now.at, now.yaw, now.travelled * 2.4f, true, 0x5CF0FFE8u, moving ? now.step_dir : 0);
    if (modern) reticle_preview(p, x + w / 2, y + h / 2, 1.0f);  // Standard's are the game's own
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, now.stick, 0);
    return -1;
}

float scene_camera_distance(const Pen& p, float x, float y, float w, float h, float t, bool deadlocked) {
    // The mannequin standing with its weapon up, the camera going slowly round it at the distance:
    // Deadlocked's 6 units from the eye, Going Commando's own 4.7.
    const float pan = 0.26f, period = 2 * kPi / pan, at = std::fmod(t, period);
    // The eye 2 over his feet on a level boom: Deadlocked's 6 back looking level, Going Commando's
    // 4.65 back looking 6.3 degrees down at him.
    const float yaw = 0.6f - at * pan, pitch = deadlocked ? 0.0f : -std::atan(kStandardLookDown), d = deadlocked ? 6.0f : 4.65f;
    const Scene sc(p, x, y, w, h, {-std::cos(yaw) * d, -std::sin(yaw) * d, 2.0f}, yaw, pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({0, 0, 0}, yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    return -1;
}

float scene_crosshair(const Pen& p, float x, float y, float w, float h) {
    // The figure with its weapon up, the camera behind it: the crosshair as large as in play, a
    // target down range.
    const float yaw = 0.6f, pitch = -0.1f;
    const Scene sc(p, x, y, w, h, boom_eye({0, 0, 2.0f}, yaw, pitch, 6.0f), yaw, pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({std::cos(yaw) * 16, std::sin(yaw) * 16, 0}, yaw + kPi, 0, false, 0xE04030D0u);
    sc.mannequin({0, 0, 0}, yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    return -1;
}

float scene_invert(const Pen& p, float x, float y, float w, float h, float t, int invert) {
    // The stick pushed up, let go, then left, let go: the view looks up or down, left or right, as
    // the game's two camera rows have it (Off, as the game comes: up on the stick looks down, left
    // looks right).
    const float push = 0.6f, hold = 0.7f, rest = 0.45f, leg = hold + rest, period = 4 * leg, at = std::fmod(t, period);
    const float rate = kDlYaw * 1.03f * deadlocked_shape(push) * 60, ud = (invert & 1) ? 1.0f : -1.0f, lr = (invert & 2) ? 1.0f : -1.0f;
    float yaw = 0, pitch = 0, sx = 0, sy = 0;
    // Up, back down, left, back right: a loop.
    const float dirs[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    for (int phase = 0; phase < 4; ++phase) {
        const float in = std::clamp(at - phase * leg, 0.0f, hold);
        yaw -= lr * dirs[phase][0] * rate * in;
        pitch += ud * dirs[phase][1] * rate * kVerticalShare[0] * in;
        if (at >= phase * leg && at < phase * leg + hold) sx = dirs[phase][0] * push, sy = dirs[phase][1] * push;
    }
    const float view_yaw = 0.6f + yaw, view_pitch = -0.2f + pitch;
    const Scene sc(p, x, y, w, h, boom_eye({0, 0, 2.0f}, view_yaw, view_pitch, 6.0f), view_yaw, view_pitch);
    sc.sky_and_floor();
    sc.mannequin({9, 5, 0}, 2.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({-6, 8, 0}, -1.0f, 0, false, 0x5CF0FF70u);
    sc.mannequin({0, 0, 0}, view_yaw, 0, true);
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    stick_inset(p, x + w - 30 * p.ax, y + h - 30, sx, -sy);
    return -1;
}

float scene_aim_control(const Pen& p, float x, float y, float w, float h, float t, bool move) {
    // In first person with Aim held: Free Movement keeps walking (forward, and side to side), the
    // game's own stands still. The ground repeats every 8 units and the walk loops on it.
    const float speed = 4.0f, lattice = 8, period = lattice / speed, at = std::fmod(t, period * 3);
    const float walk = move ? at * speed : 0.0f;
    const float side = move ? 1.6f * std::sin(at / (period * 3) * 2 * kPi) : 0.0f;
    const float bob = move ? 0.05f * std::sin(at / period * 2 * kPi * 2) : 0.0f;
    const Scene sc(p, x, y, w, h, {walk, side, 1.5f + bob}, 0.0f, -0.06f);
    sc.sky_and_floor();
    for (int i = 0; i < 8; ++i) {
        for (int lane = -1; lane <= 1; lane += 2) sc.mannequin({8.0f + i * lattice, lane * 4.5f, 0}, kPi, 0, false, 0xE04030C0u);
    }
    reticle_preview(p, x + w / 2, y + h / 2, 1.0f);
    return -1;
}


// The Camera tab's picture: the option under the cursor, as it is set, played in the little scene
// above (the crosshair alone, at its size in play); a new option or value starts it over.
void visual_camera(const Pen& p, float x, float y, float w, float h, int cursor) {
    const std::vector<Row> rows = camera_rows();
    if (rows.empty()) return;
    const Row& row = rows[std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1)];
    const int choices = row.choices ? static_cast<int>(row.choices().size()) : 0;
    const int set = row.current ? std::clamp(row.current(), 0, std::max(0, choices - 1)) : 0;
    static std::string playing;
    static float started = 0;
    const std::string now_playing = row.key + "=" + std::to_string(set);
    if (now_playing != playing) playing = now_playing, started = art_clock();
    const float t = art_clock() - started;
    // The scene fills the panel, inside its frame, which is drawn again over its edge.
    const float bx = x + 4 * p.ax, by = y + 9, bw = w - 8 * p.ax, bh = h - 18;  // inside the frame's inner lines
    // Picked by the row's setting (its key), not its label: a label can be renamed.
    if (row.key == "camera_style") scene_camera_style(p, bx, by, bw, bh, t, set == 0);
    else if (row.key == "camera_distance") scene_camera_distance(p, bx, by, bw, bh, t, set == 0);
    else if (row.key == "camera_speed") scene_camera_speed(p, bx, by, bw, bh, t, set);
    else if (row.key == "vertical_sensitivity") {
        const std::vector<float> steps = vertical_steps();
        scene_vertical(p, bx, by, bw, bh, t, steps[std::clamp(set, 0, static_cast<int>(steps.size()) - 1)]);
    } else if (row.key == "aim_assist") scene_aim_assist(p, bx, by, bw, bh, t, set);
    else if (row.key == "aim_control") scene_aim_control(p, bx, by, bw, bh, t, set == 0);
    else if (row.key == "camera_invert") scene_invert(p, bx, by, bw, bh, t, set);
    else if (row.key == "crosshair_size") scene_crosshair(p, bx, by, bw, bh);
    else scene_camera_speed(p, bx, by, bw, bh, t, s.camera_speed);
    p.shape(228, x, y, w, h, kArtEdge, 0.3f, false, 90);
}
