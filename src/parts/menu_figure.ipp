// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the previews' Ratchet
// as the game's own: his model and what he holds read from the player's own data (the files the
// port's level extraction writes from their disc), his sequences from the running game (hero_model.hpp).
// Where either is not to be had (OpenRAC data without the level's models, a level he is not himself in), the scenes
// draw their own figure of shapes instead.

namespace hm = heromodel;

// ---------------------------------------------------------------------------------------------
// Drawing kept inside a box
// ---------------------------------------------------------------------------------------------

// A corner of a shape: its place on the page, and in its picture.
struct BoxPoint {
    float x, y, u, v;
};

// The overlay cuts nothing at a panel's edge: every shape drawn through this is cut at the box's.
struct BoxPen {
    const Pen& p;
    float x0, y0, x1, y1;

    // A convex shape of up to four corners, in order round it.
    void shape(int image, const BoxPoint* in, int n, std::uint32_t c) const {
        if (p.dry || image == 0 || (c & 0xFFu) == 0 || n < 3) return;
        BoxPoint a[12], b[12];
        bool inside = true;
        for (int i = 0; i < n; ++i) {
            a[i] = in[i];
            inside = inside && in[i].x >= x0 && in[i].x <= x1 && in[i].y >= y0 && in[i].y <= y1;
        }
        if (!inside) {  // cut at each edge in turn (Sutherland-Hodgman)
            for (int edge = 0; edge < 4 && n > 0; ++edge) {
                const auto in_by = [&](const BoxPoint& q) { return edge == 0 ? q.x - x0 : edge == 1 ? x1 - q.x : edge == 2 ? q.y - y0 : y1 - q.y; };
                int m = 0;
                for (int i = 0; i < n; ++i) {
                    const BoxPoint& s0 = a[i];
                    const BoxPoint& s1 = a[(i + 1) % n];
                    const float d0 = in_by(s0), d1 = in_by(s1);
                    if (d0 >= 0) b[m++] = s0;
                    if ((d0 >= 0) != (d1 >= 0)) {
                        const float t = d0 / (d0 - d1);
                        b[m++] = {s0.x + (s1.x - s0.x) * t, s0.y + (s1.y - s0.y) * t, s0.u + (s1.u - s0.u) * t, s0.v + (s1.v - s0.v) * t};
                    }
                }
                n = m;
                for (int i = 0; i < n; ++i) a[i] = b[i];
            }
            if (n < 3) return;
        }
        for (int i = 1; i + 1 < n; i += 2) {  // a fan of four-cornered pieces from its first corner
            const BoxPoint& q1 = a[i];
            const BoxPoint& q2 = a[i + 1];
            const BoxPoint& q3 = a[std::min(i + 2, n - 1)];
            const float xy[8] = {a[0].x, a[0].y, q1.x, q1.y, q3.x, q3.y, q2.x, q2.y};
            const float uv[8] = {a[0].u, a[0].v, q1.u, q1.v, q3.u, q3.v, q2.u, q2.v};
            p.o->image_quad(p.o->context, image, xy, uv, c);
        }
    }
    // A line `t` true units thick; the picture's v (v0 to v1, at `u`) runs across it (a line soft at
    // its sides, a glow).
    void line(int image, float ax, float ay, float bx, float by, float t, std::uint32_t c, float u = 0.5f, float v0 = 0, float v1 = 1) const {
        if ((ax < x0 && bx < x0) || (ax > x1 && bx > x1) || (ay < y0 && by < y0) || (ay > y1 && by > y1)) return;
        const float dx = (bx - ax) / p.ax, dy = by - ay, len = std::hypot(dx, dy);
        if (len < 1e-4f) return;
        const float nx = -dy / len * t / 2 * p.ax, ny = dx / len * t / 2;
        const BoxPoint q[4] = {{ax + nx, ay + ny, u, v0}, {bx + nx, by + ny, u, v0}, {bx - nx, by - ny, u, v1}, {ax - nx, ay - ny, u, v1}};
        shape(image, q, 4, c);
    }
    // A plain filled shape.
    void fill(const BoxPoint* q, int n, std::uint32_t c) const { shape(g_art.white, q, n, c); }
    // A line as thick as shows on any window: `t` units, `px` pixels at least.
    float thick(float t, float px) const { return p.px_y > 0 ? std::fmax(t, px / p.px_y) : t; }
};

// ---------------------------------------------------------------------------------------------
// What is read of the game
// ---------------------------------------------------------------------------------------------

// The hero's sequences the scenes play (his class's own numbers, seen in play): standing, his walk
// and his run, a jump from the ground and back to it, crouched, stepping backward (strafing), a swing
// of his wrench, its throw and catch.
constexpr int kSeqIdle = 0, kSeqWalk = 3, kSeqRun = 4, kSeqJump = 7, kSeqCrouch = 13, kSeqBack = 20, kSeqSwing = 23, kSeqToss = 26;
constexpr int kBodySeqs[] = {kSeqIdle, kSeqWalk, kSeqRun, kSeqJump, kSeqCrouch, kSeqBack, kSeqSwing, kSeqToss};
// More, read where his class has them (it holds the sequences its level uses: the Swingshot's only
// where there is something to swing from): falling and landing; the double jump; the side flips
// (strafing to his left, to his right); the Swingshot's line fired (his arm out to it), and hanging
// from it as it draws him in.
constexpr int kSeqFall = 11, kSeqLand = 12, kSeqDouble = 22, kSeqFlipLeft = 28, kSeqFlipRight = 29, kSeqLine = 47, kSeqHang = 48;
constexpr int kMoreSeqs[] = {kSeqFall, kSeqLand, kSeqDouble, kSeqFlipLeft, kSeqFlipRight, kSeqLine, kSeqHang};
// Those his weapon arm has its own of (a set of the arm's joints only, laid over his pose while he
// holds a weapon: a pose layer of his moby). (It has no flips: he flips with his arms as his body's.)
constexpr int kArmSeqs[] = {kSeqIdle, kSeqWalk, kSeqRun, kSeqJump, kSeqCrouch, kSeqBack, kSeqDouble};
// How far a turn of each takes him (the world's units), as the game moves him: his run 5.95 a second
// with its 46 ticks; the others as fast as the game plays them at his speed.
constexpr float kRunCycle = 4.56f, kWalkCycle = 3.1f, kBackCycle = 2.7f;
constexpr float kHeroRun = 5.95f;  // his run, units a second
constexpr int kHandJoint = 56;     // his right wrist: what he holds stands in its frame
// A moby's fields read here (with kMobyClass, its class's number): its class's own data, its size, its
// pose layers (each: the class it poses, the one its frames are from, the next layer).
constexpr std::uint32_t kMobyModel = 0x24, kMobyScale = 0x2C, kMobyLayers = 0x50;
constexpr std::uint32_t kLayerPoses = 0x14, kLayerFrom = 0x18, kLayerNext = 0x1C;
constexpr std::uint32_t kGameMemory = 0x02000000u;
// Where the game's list of its classes is looked for (the executable's own data), and a weapon's class
// every level's data has a model of.
constexpr std::uint32_t kClassListFrom = 0x00100000u, kClassListTo = 0x00200000u;
constexpr int kUsualWeaponClass = 1490;
constexpr float kSwingshotScale = 0.1894f;  // the Swingshot's size in his hand (seen in play)

// A thing in his hand: its model as it was bound (so the game holds it at rest), thinned.
struct HeldThing {
    int cls = -1;  // the class read, or tried
    bool ok = false;
    float scale = 10.0f / 48.0f;  // the world's units a model unit (the game's own, read with it)
    hm::Lod lod;
    hm::Vec3 mid, tip;  // its middle; its far end from his hand (a weapon's muzzle)
};

struct Figures {
    bool model = false;  // his model, read
    int tried_level = -1;
    hm::Lod lods[3];  // for a large picture of him, a small one, a far one
    std::vector<hm::Mat34> inverse_bind;
    bool anims = false;  // his sequences, read
    std::uint32_t body_class = 0, arm_class = 0;
    int body_level = -1;
    hm::AnimSet body, arm;  // (arm.joints 0: none)
    HeldThing weapon, wrench, swingshot;
    int swingshot_level = -1;
    bool arm_listed = false, weapon_usual = false;  // his arm's set found in the class list; no weapon seen in his hand
    double seen_open = -1;
    bool told = false;
#ifdef DEAD_AIM_TEST_SHAPES  // (a test build: the scenes' own figure of shapes, as where the game's is not to be had)
    bool ready() const { return false; }
#else
    bool ready() const { return model && anims; }
#endif
};
Figures g_fig;

// A file of the level's own data (<data>/port/<version>/level_NN/<name>), as load_level_sky finds it.
bool level_file(const openrac::Mod& mod, int level, const char* name, std::vector<unsigned char>& out) {
    char tail[96];
    std::snprintf(tail, sizeof tail, "port/%s/level_%02d/%s", std::string(mod.version()).c_str(), level, name);
    return data_file(mod, tail, out, 16u << 20);
}

// A class's model for his hand: thinned until it is light to draw.
bool load_thing(const openrac::Mod& mod, int level, int cls, HeldThing& out) {
    out.cls = cls, out.ok = false;
    char name[40];
    std::snprintf(name, sizeof name, "mobys/moby_%d.glb", cls);
    std::vector<unsigned char> file;
    hm::RawModel raw;
    if (!level_file(mod, level, name, file) || !hm::read_glb(file, raw)) return false;
    bool made = false;
    for (const float cell : {0.0f, 0.1f, 0.15f, 0.22f, 0.32f, 0.45f}) {
        made = hm::thin(raw, cell, out.lod);
        if (made && out.lod.tris.size() <= 700) break;
    }
    if (!made || out.lod.tris.size() > 4000) return false;
    const hm::Vec3 lo = out.lod.low, hi = out.lod.high;
    out.mid = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};
    out.tip = out.mid;
    const float reach[3] = {hi.x - lo.x, hi.y - lo.y, hi.z - lo.z};
    if (reach[0] >= reach[1] && reach[0] >= reach[2]) out.tip.x = std::fabs(lo.x) > std::fabs(hi.x) ? lo.x : hi.x;
    else if (reach[1] >= reach[2]) out.tip.y = std::fabs(lo.y) > std::fabs(hi.y) ? lo.y : hi.y;
    else out.tip.z = std::fabs(lo.z) > std::fabs(hi.z) ? lo.z : hi.z;
    return out.ok = true;
}

void load_hero_model(const openrac::Mod& mod, int level) {
    std::vector<unsigned char> file;
    hm::RawModel raw;
    if (!level_file(mod, level, "mobys/moby_0.glb", file) || !hm::read_glb(file, raw)) return;
    static const float cells[3] = {0.3f, 0.5f, 0.8f};
    for (int i = 0; i < 3; ++i)
        if (!hm::thin(raw, cells[i], g_fig.lods[i])) return;
    g_fig.inverse_bind = std::move(raw.inverse_bind);
    g_fig.model = true;
    load_thing(mod, level, kWrenchClass, g_fig.wrench);
}

// His sequences as the game has them now, and what is in his hand: read as the page comes up.
void read_hero_anims(const openrac::Mod& mod, const openrac::Memory& memory, int level) {
    const hm::Ram ram{memory.base(), kGameMemory};
    const std::uint32_t moby = memory.read<gaddr>(kHeroMoby);
    if (!ram.has(moby, 0x100) || memory.read<std::uint8_t>(kHeroForm) != 0) return;
    const std::uint32_t cls = ram.u32(moby + kMobyModel);
    if (!ram.has(cls, 0x100)) return;
    if (!(g_fig.anims && cls == g_fig.body_class && level == g_fig.body_level)) {
        hm::AnimSet set;
        bool ok = hm::read_class(ram, cls, true, set) && set.joints == static_cast<int>(g_fig.inverse_bind.size()) && set.joints > kHandJoint;
        for (const int seq : kBodySeqs) {
            if (!ok) break;
            hm::Sequence q;
            ok = hm::read_sequence(ram, cls, seq, set.joints, q);
            set.seqs[seq] = std::move(q);
        }
        for (const int seq : kMoreSeqs) {
            if (!ok) break;
            hm::Sequence q;
            if (hm::read_sequence(ram, cls, seq, set.joints, q)) set.seqs[seq] = std::move(q);
            else if (const hm::Sequence* had = g_fig.anims ? g_fig.body.seq(seq) : nullptr) set.seqs[seq] = *had;  // (another level's: his skeleton is the one)
        }
        if (ok) {
            g_fig.body = std::move(set);
            g_fig.anims = true, g_fig.body_class = cls, g_fig.body_level = level;
            g_fig.arm_class = 0;  // (his arm's set read again below; the one had is kept till then: every level's is the same)
        }
    }
    if (!g_fig.anims) return;
    if (cls == g_fig.body_class && g_fig.arm_class == 0) {
        // A class as his weapon arm's set: fewer joints than he has, each laid onto one of his, its
        // sequences as long as his own (`need` of them at least).
        const auto arm_from = [&](std::uint32_t from, int need) {
            if (from == cls || !ram.has(from, 0x100)) return false;
            hm::AnimSet part;
            if (!hm::read_class(ram, from, false, part) || part.joints <= 0 || part.joints >= g_fig.body.joints) return false;
            for (const std::uint8_t j : part.onto)
                if (j >= g_fig.body.joints) return false;
            int got = 0;
            for (const int seq : kArmSeqs) {
                hm::Sequence q;
                const hm::Sequence* own = g_fig.body.seq(seq);  // (the double jump: where his class has it)
                if (own != nullptr && hm::read_sequence(ram, from, seq, part.joints, q) && q.frames.size() == own->frames.size()) part.seqs[seq] = std::move(q), ++got;
            }
            if (part.seq(kSeqIdle) == nullptr || got < need) return false;
            g_fig.arm = std::move(part), g_fig.arm_class = from;
            return true;
        };
        // With a weapon in his hand, a pose layer of his moby has it.
        bool found = false;
        std::uint32_t node = ram.u32(moby + kMobyLayers);
        for (int i = 0; i < 4 && !found && ram.has(node, 0x40); ++i, node = ram.u32(node + kLayerNext))
            found = ram.u32(node + kLayerPoses) == cls && arm_from(ram.u32(node + kLayerFrom), 1);
        // Without (his wrench out): the game's list of its classes has it next after his own (seen on
        // each disc), found by that.
        for (std::uint32_t at = kClassListFrom; !found && at < kClassListTo; at += 4)
            g_fig.arm_listed = found = ram.u32(at) == cls && arm_from(ram.u32(at + 4), 4);
    }
    const std::uint32_t hand = memory.read<gaddr>(kHeroHand);
    if (ram.has(hand, 0x100)) {
        const int id = ram.u16(hand + kMobyClass);
        const float scale = ram.f32(hand + kMobyScale);
        if (scale > 0.01f && scale < 10.0f && id > 0) {
            if (id == kWrenchClass) {
                g_fig.wrench.scale = scale;
            } else {
                if (id != g_fig.weapon.cls) load_thing(mod, level, id, g_fig.weapon);
                g_fig.weapon.scale = scale, g_fig.weapon_usual = false;
            }
        }
    }
    // (No weapon seen in his hand yet, his wrench out: one every level's data has, for the scenes he aims in.)
    if (g_fig.weapon.cls < 0) g_fig.weapon_usual = load_thing(mod, level, kUsualWeaponClass, g_fig.weapon);
}

// As the drawn page comes up: his model once (every level's folder has the same one), his sequences
// where the game has them now.
void figures_tick(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (!g_drawn || g_page_opened == g_fig.seen_open) return;
    g_fig.seen_open = g_page_opened;
    const auto status = mod.play_status();
    if (status.level < 0 || status.level >= kLevels || raw_level(status.level)) return;
    if (!g_fig.model && g_fig.tried_level != status.level) {
        g_fig.tried_level = status.level;
        load_hero_model(mod, status.level);
    }
    if (g_fig.model) read_hero_anims(mod, memory, status.level);
    if (g_fig.model && !g_fig.swingshot.ok && g_fig.swingshot_level != status.level) {  // the Swingshot, for the gadgets' scene
        g_fig.swingshot_level = status.level;
        if (load_thing(mod, status.level, kSwingshotClass, g_fig.swingshot)) g_fig.swingshot.scale = kSwingshotScale;
    }
    if (g_fig.ready() && !g_fig.told) {
        g_fig.told = true;
        mod.info("the previews' Ratchet: the game's own model (" + std::to_string(g_fig.lods[0].tris.size()) + " triangles of it drawn) and sequences" +
                 (g_fig.arm.joints != 0 ? g_fig.arm_listed ? ", his weapon arm's too (from the class list)" : ", his weapon arm's too" : "") +
                 (g_fig.weapon.ok ? "; his weapon, class " + std::to_string(g_fig.weapon.cls) + (g_fig.weapon_usual ? " (none in his hand)" : "") : "") +
                 (g_fig.body.seq(kSeqHang) != nullptr ? "; his Swingshot's too" : "") +
                 (g_fig.body.seq(kSeqFlipLeft) != nullptr && g_fig.body.seq(kSeqFlipRight) != nullptr ? "; his side flips" : "; no side flips (a jump for them)") +
                 (g_fig.body.seq(kSeqDouble) != nullptr ? ", his double jump" : ", no double jump (a jump for it)"));
    }
}

// ---------------------------------------------------------------------------------------------
// His pose
// ---------------------------------------------------------------------------------------------

// More of Ratchet's pose, for the actions the Buttons and Gameplay tabs play: crouched (0 to 1),
// off the floor (units) with his legs tucked (0 to 1), his wrench swung (0 to 1 through the swing;
// < 0: not in hand) or his arm out after a throw. For the game's own model: how far through his time in the air (0 to 1;
// < 0: on the ground), and through the game's own throw of his wrench (0 to 1; < 0: none. Thrown
// by the mod, on the run or standing, the game plays him no throw: he goes on as he was, his hands
// empty till it is back, seen in play).
// The Swingshot (seen in play): its line fired (`hang` 1), he hangs from it as it draws him in (2), let
// go he falls (3) and lands (4); `hang_ticks` how long into that, the game's ticks; `lean` his body
// tipped forward (radians) as it lies along the line. `air_seq`: what he plays in the air, a side
// flip or the double jump (else, or where his class has not it, the jump).
struct Moves {
    float crouch = 0, rise = 0, tuck = 0, swing = -1;
    bool thrown = false;
    float air = -1, toss = -1;
    int air_seq = -1;
    int hang = 0;
    float hang_ticks = 0, lean = 0;
    bool swingshot = false;  // the Swingshot in his hand, not swinging (the d-pad put it there)
};

// What a scene asks of him.
struct FigureAsk {
    V3 at;
    float facing = 0;    // radians, from +x toward +y
    float walked = 0;    // how far he has walked, units
    bool moving = false;
    float step_dir = 0;  // the way he steps, from where he faces
    bool aiming = false;
    bool lead = false;   // the scene's own Ratchet (the others stand)
    Moves mv;
};
struct FigurePose {
    hm::Mat34 root;                 // his frame in the world
    std::vector<hm::Mat34> joints;  // each joint's, in the model
    const HeldThing* held = nullptr;
};

inline float wrap_turn(float a) {
    a = std::fmod(a, 2 * kPi);
    return a > kPi ? a - 2 * kPi : a <= -kPi ? a + 2 * kPi : a;
}

// A sequence of his at `time` (ticks), his weapon arm's over it (its own of that sequence, else as
// he stands).
void figure_sample(int seq, float time, bool loop, bool arm, float clock_ticks, hm::Pose& out) {
    hm::sample(g_fig.body, *g_fig.body.seq(seq), time, loop, out);
    if (!arm || g_fig.arm.joints == 0) return;
    if (const hm::Sequence* own = g_fig.arm.seq(seq)) hm::sample(g_fig.arm, *own, time, loop, out);
    else hm::sample(g_fig.arm, *g_fig.arm.seq(kSeqIdle), clock_ticks, true, out);
}

// The scene's own Ratchet from one picture to the next: his gait eased in and out, his hips turned
// to the way he steps, what he was doing passed smoothly into what he does.
struct LeadState {
    double last = -1e9;
    float walked = 0, speed = kHeroRun, move = 0, back = 0, run = 1, turn = 0, facing = 0;
    bool settle = false;  // his speed not yet seen
    bool runs = true;     // his gait: his run, or his walk
    float still_for = 0;  // seconds his way has not gone on
    bool in_air = false;
    int air_seq = kSeqJump;  // what he played in the air
    float landed = 9;     // seconds since he came down
    bool tossing = false; // his wrench out, or just caught
    float caught = 9;     // seconds since he caught it
    int doing = 0;
    float fade = 0;
    hm::Pose from, was;
};

// His pose as the game would hold him. Standing he plays his idle; walking, the gait of his speed,
// as far through it as he has come (so his feet keep their place on the floor); stepping to a side
// he runs that way with his hips, his chest and his weapon kept ahead, as the game strafes him.
void figure_pose(const FigureAsk& ask, FigurePose& out) {
    static LeadState lead;
    static hm::Pose pose, other;
    const hm::AnimSet& body = g_fig.body;
    const Moves& mv = ask.mv;
    const double clock = art_clock();
    // (The others' time a little off his, by where they stand: they do not breathe as one.)
    const float ticks = static_cast<float>(std::fmod(clock, 3600.0) * 60.0) + (ask.lead ? 0.0f : std::fabs(ask.at.x * 7.3f + ask.at.y * 3.1f));
    const auto smooth = [](float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); };
    const auto toward = [](float& v, float to, float step) { v += std::clamp(to - v, -step, step); };
    const float way = wrap_turn(ask.step_dir);
    const bool backward = ask.moving && std::fabs(way) > 1.75f;
    const float turn_to = !ask.moving ? 0.0f : backward ? wrap_turn(way - kPi) : way;
    float move = 0, back = 0, run = 1, turn = 0, facing = ask.facing, dt = 0;
    bool fresh = true;
    if (ask.lead) {
        const double gap = clock - lead.last;
        fresh = gap < 0 || gap > 0.25;
        dt = static_cast<float>(std::clamp(gap, 0.0, 0.1));
        lead.last = clock;
        if (fresh) {
            lead.move = ask.moving ? 1.0f : 0.0f, lead.back = backward ? 1.0f : 0.0f, lead.turn = turn_to, lead.facing = ask.facing;
            lead.settle = true, lead.in_air = false, lead.landed = 9, lead.fade = 0, lead.doing = 0, lead.tossing = false, lead.still_for = 0;
        } else {
            // He walks while his way goes on: a scene that stops him leaves its count where it was, and
            // he stands. (A count begun again, a scene's loop: not a step.)
            const float gone = std::fabs(ask.walked - lead.walked);
            const bool step = gone < 1.0f;
            if (step && dt > 1e-4f) lead.still_for = gone / dt > 0.4f ? 0.0f : lead.still_for + dt;
            const bool going = ask.moving && lead.still_for < 0.06f;
            if (going && step && dt > 1e-4f) {
                const float speed = std::fmin(gone / dt, 12.0f);
                lead.speed = lead.settle ? speed : lead.speed + (speed - lead.speed) * std::fmin(1.0f, dt * 8);
                if (lead.settle) lead.runs = speed > 3.8f, lead.run = lead.runs ? 1.0f : 0.0f;
                lead.settle = false;
            }
            // (His run or his walk, not a mix of them as his speed wavers: one till it is well the other's.)
            if (lead.speed > 4.4f) lead.runs = true;
            else if (lead.speed < 3.2f) lead.runs = false;
            toward(lead.move, going ? 1.0f : 0.0f, dt / 0.14f);
            toward(lead.back, backward ? 1.0f : 0.0f, dt / 0.16f);
            toward(lead.run, lead.runs ? 1.0f : 0.0f, dt / 0.2f);
            lead.turn += wrap_turn(turn_to - lead.turn) * (1 - std::exp(-dt * 11));
            lead.facing += wrap_turn(ask.facing - lead.facing) * (1 - std::exp(-dt * 16));
        }
        lead.walked = ask.walked;
        move = lead.move, back = lead.back, run = lead.run, turn = lead.turn, facing = lead.facing;
    }
    const auto through = [&](int seq, float per) {
        const float turns = ask.walked / per;
        return (turns - std::floor(turns)) * body.seq(seq)->ticks;
    };
    figure_sample(kSeqIdle, ticks, true, ask.aiming, ticks, pose);
    if (move > 0.001f) {
        static hm::Pose gait;
        if (run < 0.999f) figure_sample(kSeqWalk, through(kSeqWalk, kWalkCycle), true, ask.aiming, ticks, gait);
        if (run > 0.001f) {
            figure_sample(kSeqRun, through(kSeqRun, kRunCycle), true, ask.aiming, ticks, other);
            if (run < 0.999f) hm::blend(gait, other, run);
            else gait = other;
        }
        if (back > 0.001f) {
            figure_sample(kSeqBack, through(kSeqBack, kBackCycle), true, ask.aiming, ticks, other);
            hm::blend(gait, other, back);
        }
        hm::blend(pose, gait, smooth(move));
    }
    if (mv.crouch > 0.001f) {
        figure_sample(kSeqCrouch, ticks, true, ask.aiming, ticks, other);
        hm::blend(pose, other, mv.crouch);
    }
    // A jump: up and over through his time in the air (its frames to where his feet come down), then
    // his landing played out. A flip or the double jump the same, by its own frames (off the floor
    // from its first; down in the crouch it lands in), its landing shorter: strafing on, the game
    // runs him again 2 ticks after he is down (seen in play).
    constexpr float kJumpOff = 4, kJumpDown = 54, kTurnOff = 2, kTurnDown = 47, kLanding = 0.4f, kTurnLanding = 0.25f;
    const int air_seq = mv.air_seq >= 0 && body.seq(mv.air_seq) != nullptr ? mv.air_seq : kSeqJump;
    const int down_seq = mv.air >= 0 || !ask.lead ? air_seq : lead.air_seq;
    const bool plain = down_seq == kSeqJump;
    const float landing = plain ? kLanding : kTurnLanding;
    if (ask.lead) {
        if (mv.air >= 0) lead.in_air = true, lead.landed = 0, lead.air_seq = air_seq;
        else if (lead.in_air && (lead.landed += dt) > landing) lead.in_air = false;
    }
    const float off = plain ? kJumpOff : down_seq == kSeqDouble ? 0.0f : kTurnOff, down = plain ? kJumpDown : kTurnDown;
    const bool arm = ask.aiming && (plain || g_fig.arm.seq(down_seq) != nullptr);
    if (mv.air >= 0) {
        figure_sample(down_seq, off + std::fmin(mv.air, 1.0f) * (down - off), false, arm, ticks, other);
        hm::blend(pose, other, 1.0f);
    } else if (ask.lead && lead.in_air) {
        const float u = lead.landed / landing;
        figure_sample(down_seq, down + u * (body.seq(down_seq)->ticks - down), false, arm, ticks, other);
        hm::blend(pose, other, 1.0f - smooth((u - 0.55f) / 0.45f));
    }
    if (mv.swing >= 0) {
        figure_sample(kSeqSwing, std::fmin(mv.swing, 1.0f) * body.seq(kSeqSwing)->ticks, false, false, ticks, other);
        hm::blend(pose, other, 1.0f);
    }
    // The game's own throw (Going Commando's crouch): the throw, his arm out for it while it flies (he
    // holds that, however long), then its catch as it comes back, played out after.
    constexpr float kTossOut = 53, kTossCatch = 96, kCatching = 0.75f;
    bool catching = false;
    if (ask.lead) {
        if (mv.toss >= 0) lead.tossing = true, lead.caught = 0;
        else if (lead.tossing && (lead.caught += dt) > kCatching) lead.tossing = false;
    }
    if (mv.toss >= 0) {
        const float v = std::fmin(mv.toss, 1.0f);
        figure_sample(kSeqToss, v < 0.8f ? v / 0.8f * kTossOut : kTossCatch - (1 - v) * 40.0f, false, false, ticks, other);
        hm::blend(pose, other, 1.0f);
    } else if (ask.lead && lead.tossing) {
        const float u = lead.caught / kCatching;
        figure_sample(kSeqToss, kTossCatch + u * (body.seq(kSeqToss)->ticks - kTossCatch), false, false, ticks, other);
        hm::blend(pose, other, 1.0f - smooth((u - 0.6f) / 0.4f));
        catching = true;
    }
    // The Swingshot: his arm out as its line flies; hanging from it; let go, his fall and his landing
    // (its last frames: a short drop). Where his class has not these, a jump's stand in.
    constexpr float kLandFrom = 36;
    if (mv.hang == 1) {
        if (const hm::Sequence* line = body.seq(kSeqLine)) {
            hm::sample(body, *line, std::fmin(mv.hang_ticks, line->ticks - 1), false, other);
            hm::blend(pose, other, 1.0f);
        }
    } else if (mv.hang == 2) {
        if (const hm::Sequence* hang = body.seq(kSeqHang)) hm::sample(body, *hang, mv.hang_ticks < 4 ? mv.hang_ticks : 4 + std::fmod(mv.hang_ticks - 4, 20.0f), false, other);
        else figure_sample(kSeqJump, kJumpOff + 0.3f * (kJumpDown - kJumpOff), false, false, ticks, other);
        hm::blend(pose, other, 1.0f);
    } else if (mv.hang == 3) {
        if (const hm::Sequence* fall = body.seq(kSeqFall)) hm::sample(body, *fall, mv.hang_ticks, true, other);
        else figure_sample(kSeqJump, kJumpOff + 0.8f * (kJumpDown - kJumpOff), false, false, ticks, other);
        hm::blend(pose, other, 1.0f);
    } else if (mv.hang == 4) {
        const hm::Sequence* land = body.seq(kSeqLand);
        const float last = land != nullptr ? land->ticks : body.seq(kSeqJump)->ticks, from = land != nullptr ? kLandFrom : kJumpDown;
        const float u = std::clamp(mv.hang_ticks / (last - from), 0.0f, 1.0f);
        if (land != nullptr) hm::sample(body, *land, from + u * (last - from - 1), false, other);
        else figure_sample(kSeqJump, from + u * (last - from - 1), false, false, ticks, other);
        hm::blend(pose, other, 1.0f - smooth((u - 0.6f) / 0.4f));
    }
    if (ask.lead) {
        const int doing = (mv.air >= 0 ? 1 : 0) | (mv.swing >= 0 ? 2 : 0) | (mv.toss >= 0 ? 4 : 0) | (mv.hang << 3) | (mv.air >= 0 ? air_seq << 6 : 0);
        if (!fresh && doing != lead.doing && lead.was.size() == pose.size()) lead.from = lead.was, lead.fade = 1;
        lead.doing = doing;
        if (lead.fade > 0 && lead.from.size() == pose.size()) {
            hm::blend(pose, lead.from, smooth(lead.fade));
            lead.fade -= dt / 0.14f;
        }
        lead.was = pose;
    }
    const hm::Twist twists[2] = {{2, -turn * 0.5f}, {4, -turn * 0.5f}};
    hm::joints_of(body, pose, twists, 2, out.joints);
    out.root = hm::stand_at({ask.at.x, ask.at.y, ask.at.z + mv.rise}, facing + turn, body.scale);
    if (mv.lean != 0) out.root = out.root * hm::tip_forward(mv.lean);
    // What is in his hand: the Swingshot while he swings (or the d-pad put it there); his wrench swung, caught, or carried (the
    // scene's own Ratchet, no weapon up); his weapon while he aims; nothing while his wrench is away.
    const bool away = mv.toss >= 0 || mv.thrown;
    out.held = mv.swingshot || (mv.hang >= 1 && mv.hang <= 3) ? &g_fig.swingshot
             : mv.swing >= 0 || catching ? &g_fig.wrench
             : away ? nullptr : ask.aiming ? &g_fig.weapon : ask.lead ? &g_fig.wrench : nullptr;
    if (out.held != nullptr && !out.held->ok) out.held = nullptr;
}

// ---------------------------------------------------------------------------------------------
// A model to draw: its vertices in the world, its triangles and edges
// ---------------------------------------------------------------------------------------------

struct MeshShot {
    struct Edge {
        std::uint32_t a, b;
        std::int32_t f0, f1;
    };
    struct Item {
        float depth;
        std::uint32_t ref;
        std::uint8_t kind;  // 0 a triangle, 1 an edge of the outline
    };
    std::vector<V3> v;
    std::vector<std::array<std::uint32_t, 3>> tris;
    std::vector<Edge> edges;
    // (Made as it is readied for a view: each vertex on the page, its shade; what is drawn, far to near.)
    std::vector<float> sx, sy, depth, shade;
    std::vector<V3> n;
    std::vector<std::uint8_t> facing;
    std::vector<Item> items;

    void clear() { v.clear(), tris.clear(), edges.clear(); }
    void add(const hm::Lod& lod, const std::vector<hm::Vec3>& world) {
        const std::uint32_t base = static_cast<std::uint32_t>(v.size());
        const std::int32_t face = static_cast<std::int32_t>(tris.size());
        for (const hm::Vec3& q : world) v.push_back({q.x, q.y, q.z});
        for (const auto& t : lod.tris) tris.push_back({base + t[0], base + t[1], base + t[2]});
        for (const auto& e : lod.edges) edges.push_back({base + e.a, base + e.b, face + e.f0, e.f1 < 0 ? -1 : face + e.f1});
    }
};
