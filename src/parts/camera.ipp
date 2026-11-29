// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the camera: the
// follow camera, the Modern camera's boom and the sphere it sweeps.

// ---------------------------------------------------------------------------------------------
// The camera
// ---------------------------------------------------------------------------------------------

// The follow camera on screen now: the camera in use, settled (no other camera blending in or out:
// the block's phase).
bool follow_live(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const gaddr slot = camera_slot(mod);
    return camera != 0 && memory.read<gaddr>(slot) == camera && memory.read<std::int16_t>(camera + kCamType) == 0
        && memory.read<std::int16_t>(slot + kPhaseAboveSlot) == 0;
}

// The world's up as the follow camera has it (the block's up, 0x30 above the slot, sprung toward
// the hero's own on a planetoid or in an arena's gravity): straight up but there.
bool world_up(const openrac::Mod& mod, const openrac::Memory& memory) {
    const float z = memory.read<float>(camera_slot(mod) + 0x38);
    return !(z < 0.999f && z > -2.0f);  // unset (0 or junk) taken as straight up
}

// That up itself (straight up where it is unset).
V3 camera_up(const openrac::Mod& mod, const openrac::Memory& memory) {
    const V3 u = read_v3(memory, camera_slot(mod) + 0x30);
    const float l = length(u);
    return l > 0.5f && l < 1.5f ? V3{u.x / l, u.y / l, u.z / l} : V3{0, 0, 1};
}

// The game's camera override slots (docs/notes/rac2-camera-situations-2.md): bosses, arenas,
// zones, vehicles set the follow camera's distance, height and tilt through one of 32 slots of
// 0x40 bytes (the selected one's index at the first address, -1 none), chosen at the start of each
// camera tick. One that shapes the shot (a tilt given, a lock or steer flag, a low or far camera)
// is the game's own framing: the boom stands aside for it (in the arenas, only for a set piece).
constexpr ByDisc kOverrideIndex{0x1B1884, 0x1B1804}, kOverrideTable{0x1BB9F0, 0x1BB970};
bool camera_overridden(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t index = memory.read<std::int32_t>(level0_global(mod, kOverrideIndex));
    if (index < 0 || index >= 32) return false;
    const gaddr slot = level0_global(mod, kOverrideTable) + static_cast<gaddr>(index) * 0x40;
    const float distance = memory.read<float>(slot), height = memory.read<float>(slot + 0x04), tilt = memory.read<float>(slot + 0x0C);
    // Maktar's and Joba's arenas (levels 2 and 11) set the follow camera's distance, height and
    // look height per fight (L02_003F5430: the Chainblade's, the B2 Brawler's, the rest's), and
    // Joba's steers it toward the arena's middle (L11_0043E1A0): the boom keeps the camera there,
    // the player's to turn. A slot that masks the stick, locks the view or gives a tilt (a set
    // piece, as Joba's moving platform) is still the game's.
    const int level = mod.play_status().level;
    if (level == 2 || level == 11) {
        return tilt >= 0.0f || memory.read<std::uint8_t>(slot + 0x18) != 0 || memory.read<std::uint8_t>(slot + 0x19) != 0
            || memory.read<std::int16_t>(slot + 0x1A) != 0;
    }
    bool flags = false;
    for (gaddr o : {0x18u, 0x19u, 0x1Au, 0x1Eu, 0x1Fu}) flags = flags || memory.read<std::uint8_t>(slot + o) != 0;
    return tilt >= 0.0f || flags || (height >= 0.0f && height < 1.0f) || distance > 6.0f;
}

// Plain play for the mod's camera and aim: Ratchet, on foot or in a move of his own, the follow
// camera on screen, no override of the game's framing the shot (on a planetoid too).
bool mod_camera_here(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    // Grinding (15, 16) the game's camera follows the rail itself: it is left to it, as its other
    // set pieces are, and the boom takes the view back on stepping off.
    return follow_live(mod, memory, camera) && memory.read<std::uint8_t>(kHeroForm) == 0
        && memory.read<gaddr>(kHeroVehicle) == 0 && (foot_group(group) || move_group(group)) && group != 15 && group != 16
        && !scripted_state(memory.read<std::int32_t>(kHeroState)) && !camera_overridden(mod, memory);
}

// Turns the point at `a` about the line through `p` along `u` (a unit vector) by an angle of
// cosine c and sine sn (Rodrigues).
void turn_about(const openrac::Memory& memory, gaddr a, V3 p, V3 u, float c, float sn) {
    const V3 v = vec::sub(read_v3(memory, a), p);
    const V3 t = vec::add(vec::add(vec::mul(v, c), vec::mul(vec::cross(u, v), sn)), vec::mul(u, vec::dot(u, v) * (1.0f - c)));
    write_v3(memory, a, vec::add(p, t));
}

// Turns the follow camera about up by `yaw` (radians), as the Keyboard and mouse mod does in
// Ratchet & Clank: the orbit and its smoothed copy, and the eyes carried round the pivot.
void turn_camera(const openrac::Memory& memory, gaddr camera, float yaw) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (state == 0 || yaw == 0.0f) return;
    // About the camera's up (straight up, or a planetoid's).
    const V3 pivot = read_v3(memory, state + kStatePivot);
    const V3 u = camera_up(*s.mod, memory);
    const float c = std::cos(yaw), sn = std::sin(yaw);
    for (gaddr off : kStateOrbits) turn_about(memory, state + off, {0, 0, 0}, u, c, sn);
    for (gaddr off : kStateEyes) turn_about(memory, state + off, pivot, u, c, sn);
    turn_about(memory, camera + kCamEye, pivot, u, c, sn);
}

// The game's tilt override (docs/notes/rac2-follow-camera-tilt.md): with bit 2 of +0x1D0 set the
// tilt steps toward +0x1E4 / kFullTilt through the stick's dead zone instead of the stick's y. The
// boom sets it to its own lift, so the game's tilt never pulls against it.
constexpr gaddr kStateTiltMask = 0x1D0, kStateTiltOverride = 0x1E4;
constexpr float kFullTilt = 0.6981318f;  // the game's tilt at a full stick (40 degrees)
constexpr float kTiltDeadZone = 0.3f;

// The game's tilt asked for through its override: `t` of a full stick (-1..1, > 0 the eye high),
// past the stick's dead zone as the game takes the stick's.
void ask_tilt(const openrac::Memory& memory, gaddr state, float t) {
    memory.write<std::uint32_t>(state + kStateTiltMask, memory.read<std::uint32_t>(state + kStateTiltMask) | 2u);
    memory.write<float>(state + kStateTiltOverride,
                        t == 0.0f ? 0.0f : kFullTilt * std::copysign(kTiltDeadZone + (1.0f - kTiltDeadZone) * std::fabs(t), t));
}

// The boom camera (Modern), as Up Your Arsenal keeps its lock-strafe camera out of the
// world (docs/notes/rac3-strafe-camera.md) on Going Commando's follow camera (docs/notes/
// rac2-spring-arm.md): the camera is not moved through the level and pushed out after; each tick
// it is put afresh on a boom from the hero's camera pivot (+0xB0, which the game keeps clear), at
// the player's turn and lift, as long as the game's follow distance (+0x18C) unless a sphere swept
// along the boom (docs/notes/rac2-sphere-collision.md) meets the level first: then just short of it.
// It comes in at once behind a wall, quickly otherwise, and goes out once the way has been clear a
// moment, eased as Up Your Arsenal's. Written to the goal and smoothed orbits alike (the eye goes
// only by the springs from one to the other, so it stays), the eyes, with the springs stopped, the
// game's shortfall and sweep told to leave the length be, and its tilt made the lift's.
constexpr gaddr kStateAnchor = 0xC0, kStateDistance = 0x18C, kStateHeight = 0x190;
// The boom's hang point over the game's smoothed point: Up Your Arsenal's eye height (docs/notes/
// rac3-strafe-camera.md: eyeH 2.0). The game hangs its view from that point by its own height (the
// height spring, +0x28, eased toward +0x190), which a level may set otherwise: 4 on the Jamming
// Array's planetoids, where the game tips its view down to him. So the boom holds both at its own.
constexpr float kHangHeight = 2.0f;
constexpr gaddr kStateEyeSprings[3] = {0x180, 0x184, 0x188};
constexpr gaddr kStateShortfall = 0x220, kStateShortTimer = 0x224, kStateShortLock = 0x22A;
constexpr gaddr kStateNoSweep = 0x23E;
// What the game's view is built from (rac2-decomp src/levels/shared/L00_004224D0-follow-g8.c,
// follow_camera_build_view): it looks from the eye (+0xC0 smoothed + up x height + the orbit) toward
// his look point (+0xA0, unlagged) across, and by the orbit's rise plus the height less the look
// height (springs +0x28 and +0x24) up and down, turned by an extra yaw (+0x48) and a look angle
// (+0x34). Its own lag across, that half unit, and those two turns are what tipped the view off
// the boom, the more the shorter it was (39 degrees at its shortest).
constexpr gaddr kStateFeet = 0x60, kStateSmoothVel[2] = {0xD0, 0xE0};
constexpr gaddr kStateLookHeightNow = 0x24, kStateHeightNow = 0x28, kStateLookHeightVel = 0x2C, kStateHeightVel = 0x30;
constexpr gaddr kStateLookAngle = 0x34, kStateLookAngleVel = 0x38, kStateExtraYaw = 0x48;
constexpr float kBoomMargin = 0.35f, kBoomMin = 0.25f;
// Where there is little room behind him the camera comes in close, into his head at the closest,
// and he fades (his model, the item in his hand and Clank on his back, by the game's own alpha,
// +0x23 of a moby: 0x80 opaque) from kFadeFar in to kFadeAlpha at kFadeNear, as Deadlocked fades
// its player. (The stock camera stops at 1.5 and lets the walls in.)
constexpr float kFadeFar = 0.9f, kFadeNear = 0.35f;
constexpr int kFadeAlpha = 0x14;
// The game's own camera, though the boom places the view, still runs, and once it finds itself
// against the walls (its arm is never shorter than 1.5) it sets itself anew on the far side of him.
// With less than kStuckLength behind him the tick before, a jump of its direction is that rescue,
// not a respawn or a door, and is not taken: taking it spun the view round him.
constexpr float kStuckLength = 2.0f;
constexpr float kAnchorOutSeconds = 0.5f;
constexpr float kRoomInSeconds = 0.05f;  // the hang point lowered under a roof: eased, not snapped
constexpr float kMobyRoom = 0.45f;         // the camera kept this far off a moby's faces
constexpr int kWantHold = 30;  // ticks the nearest want is held
constexpr float kAutoJump = 0.5f;  // radians in a tick: a turn this big in one tick is the game's own (a respawn, a door)
constexpr float kHangRadius = 0.4f, kArmRadius = 0.35f;  // the sweeps' spheres (UYA: 0.4 and the arm)
constexpr float kChestHeight = 0.7f;  // UYA's ceiling test starts this far over his feet
constexpr float kEaseAccel = 0.00556f, kEaseTop = 0.333f;  // u a tick, a tick; u a tick (UYA NTSC)
constexpr float kBoomRadius = 0.3f;   // the lines round the middle one
constexpr float kBoomSlack = 0.15f;   // out only when the way is clear by more than this
constexpr float kBoomInSeconds = 0.08f;  // in, smoothly, when nothing is in front of it yet
constexpr float kBoomFollowIn = 0.25f;   // in by no more than this a tick: followed as it is
// Coming in close: the hang point eased down from over his head (kHangHeight) toward his eyes
// (kCloseEye, the first-person eye's height) as the boom shortens from kCloseFrom to kCloseTo, at
// most kCloseRate a tick, so the camera closes in on him and not on a point over his head.
constexpr float kCloseFrom = 2.5f, kCloseTo = 0.6f, kCloseEye = 1.5f, kCloseRate = 0.04f;
constexpr int kBoomClearTicks = 6;   // and has been for this long
constexpr float kBoomHighest = 70.0f * kDeg, kBoomLowest = -60.0f * kDeg;  // the camera above / below
// Free Movement's ease into first person: this many ticks, the boom in along the view to the shortest,
// its hang point down to the first-person eye's height (the one view_from_camera gives the game).
constexpr int kAimEaseTicks = 10;
constexpr float kAimEaseEye = 1.5f;



// The world as the boom sees it: a moby the line meets is passed and the line goes on from just
// past it; with `mobys`, only a moby on Ratchet (Clank on his back, his gun) is, and further out a
// moby (a crate, the ship) stops it as the level does, so the camera is not put inside one for the
// game to push out again (that pushing shook it).
constexpr float kNearMoby = 2.0f;  // a moby this near Ratchet is on him
constexpr std::int16_t kClankOnBack = 1007;
bool level_line(const openrac::Mod& mod, const openrac::Memory& memory, const float from[3], const float to[3], LineHit& out,
                bool mobys = false) {
    float start[3] = {from[0], from[1], from[2]};
    const float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length < 1e-4f) {
        out = LineHit{};
        return true;
    }
    for (int tries = 0; tries < 6; ++tries) {
        if (!game_line(mod, memory, start, to, out)) return false;
        if (!out.hit || !in_ram(out.moby)) return true;
        // A moby on Ratchet (Clank on his back, his gun) is passed: its place is his.
        const V3 hero = read_v3(memory, kHeroPosition);
        const V3 at = read_v3(memory, out.moby + 0x10);
        const float mx = at.x - hero.x, my = at.y - hero.y, mz = at.z - hero.z;
        const bool on_him = !mobys || mx * mx + my * my + mz * mz < kNearMoby * kNearMoby
            || memory.read<std::int16_t>(out.moby + kMobyClass) == kClankOnBack;
        if (!on_him) return true;
        for (int k = 0; k < 3; ++k) start[k] = out.point[k] + d[k] / length * 0.05f;
        const float left[3] = {to[0] - start[0], to[1] - start[1], to[2] - start[2]};
        if (left[0] * d[0] + left[1] * d[1] + left[2] * d[2] <= 0.0f) {
            out = LineHit{};
            return true;
        }
    }
    out = LineHit{};
    return true;
}


// ---- A sphere swept through the level (docs/notes/rac2-sphere-collision.md) ----
// Going Commando has no sweep, but CollSphere (each level's copy at CollLine + 0x1060) lists the
// triangles within a radius of a point (flags 0x40; two-sided with 0x10) at block + 0x5280, 64 bytes
// each (V0, V1, V2). The sweep is Up Your Arsenal's: the path cut in pieces of 3 u or less, each
// piece's triangles listed and swept exactly here. Unlike a line, a sphere meets an edge, a branch or
// a grazing floor continuously as it moves: no flicker. Mobys are left out as the game's camera
// leaves them out (it passes over the ship and crates): the mobys round the piece (the moby query,
// CollLine + 0x2C38, list at block + 0x4080) are stamped with the next query's stamp, which the
// query skips (moby+0xA0 == stamp).
using CollSphereFn = int (*)(gaddr pos, std::uint32_t flags, gaddr skip, float r);
using CollHitFn = int (*)(gaddr pos, std::uint32_t flags, gaddr skip, gaddr event, float r);
constexpr gaddr kSphereFromLine = 0x1060, kMobyQueryFromLine = 0x2C38;
constexpr gaddr kTriangleList = 0x5280, kMobyList = 0x4080, kCollStamp = 0x10;
constexpr int kTrianglesMost = 63;


// Smallest t in [0, tmax) with a t^2 + b t + c = 0; c <= 0 is touching at t = 0, which counts only
// when moving in (b < 0): a sphere that starts against a wall and moves away is not stopped by it
// (else a boom starting in a tight hallway never leaves its start).
bool first_root(float a, float b, float c, float tmax, float& t) {
    if (c <= 0.0f) {
        if (b >= 0.0f) return false;
        t = 0.0f;
        return true;
    }
    if (a <= 1e-12f) return false;
    const float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) return false;
    const float r = (-b - std::sqrt(disc)) / (2.0f * a);
    if (r < 0.0f || r >= tmax) return false;
    t = r;
    return true;
}

// A sphere of radius r moving from A to A + d (t 0..1) against the triangle v0 v1 v2, two-sided:
// lowers t_best (start it at 1) on an earlier contact. (Checked against brute force: the notes.)
bool sweep_triangle(V3 A, V3 d, float r, V3 v0, V3 v1, V3 v2, float& t_best) {
    using namespace vec;
    V3 n = cross(sub(v1, v0), sub(v2, v0));
    const float nl = std::sqrt(dot(n, n));
    if (!(nl > 1e-12f)) return false;
    n = mul(n, 1.0f / nl);
    float d0 = dot(sub(A, v0), n);
    if (d0 < 0.0f) {
        n = mul(n, -1.0f);
        d0 = -d0;
    }
    const float nd = dot(d, n);
    const V3 tn = cross(sub(v1, v0), sub(v2, v0));
    const auto inside = [&](V3 q) {
        return dot(cross(sub(v1, v0), sub(q, v0)), tn) >= 0 && dot(cross(sub(v2, v1), sub(q, v1)), tn) >= 0
            && dot(cross(sub(v0, v2), sub(q, v2)), tn) >= 0;
    };
    bool hit = false;
    if (d0 >= r) {
        if (nd >= 0.0f) return false;
        const float t0 = (d0 - r) / -nd;
        if (t0 >= t_best) return false;
        if (inside(sub(add(A, mul(d, t0)), mul(n, r)))) {
            t_best = t0;
            return true;
        }
    } else if (inside(sub(A, mul(n, d0)))) {
        // Already against the face: a contact only when moving into it.
        if (nd >= 0.0f) return false;
        t_best = 0.0f;
        return true;
    }
    const V3 vs[3] = {v0, v1, v2};
    const float dd = dot(d, d);
    for (int i = 0; i < 3; ++i) {
        float t;
        const V3 w = sub(A, vs[i]);
        if (first_root(dd, 2.0f * dot(d, w), dot(w, w) - r * r, t_best, t)) {
            t_best = t;
            hit = true;
        }
        const V3 e = sub(vs[(i + 1) % 3], vs[i]);
        const float ee = dot(e, e), ed = dot(e, d), ew = dot(e, w);
        const float a = ee * dd - ed * ed, b = 2.0f * (ee * dot(d, w) - ed * ew);
        const float c = ee * (dot(w, w) - r * r) - ew * ew;
        if (ee > 1e-12f && first_root(a, b, c, t_best, t)) {
            const float f = (ew + ed * t) / ee;
            if (f >= 0.0f && f <= 1.0f) {
                t_best = t;
                hit = true;
            }
        }
    }
    return hit;
}

struct Coll {
    CollSphereFn sphere = nullptr;
    CollHitFn mobys = nullptr;
    gaddr block = 0;
};

// The level's CollSphere and moby query, and the results block (as game_line finds CollLine's).
bool coll_for_level(const openrac::Mod& mod, const openrac::Memory& memory, Coll& out) {
    const gaddr line = coll_line_function(mod);
    if (line == 0) return false;
    out.block = collision_block(mod, memory);
    if (out.block == 0 || memory.read<gaddr>(out.block) == 0 || memory.read<std::int32_t>(out.block + kCollStamp) < 0) return false;
    out.sphere = mod.function_at<CollSphereFn>(line + kSphereFromLine);
    out.mobys = mod.function_at<CollHitFn>(line + kMobyQueryFromLine);
    return out.sphere != nullptr && out.mobys != nullptr;
}

// What a piece of the sweep met: nothing, the level (`t_out` the first contact, 0..1 along it), or
// a place the game's collision cannot be asked about (its sphere past 0..1024 on an axis).
enum class Swept { Clear, Hit, Unknown };

// One piece [a, b] (with its triangles listed round its middle).
Swept sweep_piece(const Coll& c, const openrac::Memory& memory, gaddr q, V3 a, V3 b, float r, std::uint32_t mask, int depth,
                  float& t_out) {
    using namespace vec;
    const V3 d = sub(b, a);
    const float len = std::sqrt(dot(d, d));
    const V3 mid = add(a, mul(d, 0.5f));
    const float R = r + len * 0.5f + 0.05f;
    if (R > 10.0f) return Swept::Unknown;
    for (float v : {mid.x, mid.y, mid.z}) {
        if (v - R <= 0.0f || v + R >= 1024.0f) return Swept::Unknown;
    }
    memory.write<float>(q, mid.x);
    memory.write<float>(q + 4, mid.y);
    memory.write<float>(q + 8, mid.z);
    memory.write<float>(q + 12, 1.0f);
    const gaddr hero = memory.read<gaddr>(kHeroMoby);
    std::vector<gaddr> out;
    const int listed = c.mobys(q, 1, hero, 0, R);
    for (int i = 0; i < listed && i < 64; ++i) {
        const gaddr m = memory.read<gaddr>(c.block + kMobyList + 4 * static_cast<gaddr>(i));
        if (m == 0) break;
        out.push_back(m);
    }
    const std::int32_t next = memory.read<std::int32_t>(c.block + kCollStamp) + 1;
    for (gaddr m : out) memory.write<std::int32_t>(m + 0xA0, next);
    const int n = c.sphere(q, mask | 0x50, hero, R);
    if (n >= kTrianglesMost && depth < 2) {
        // The list may be full: the piece in halves.
        float t = 1.0f;
        const Swept first = sweep_piece(c, memory, q, a, mid, r, mask, depth + 1, t);
        if (first == Swept::Hit) t_out = t * 0.5f;
        if (first != Swept::Clear) return first;
        const Swept second = sweep_piece(c, memory, q, mid, b, r, mask, depth + 1, t);
        if (second == Swept::Hit) t_out = 0.5f + t * 0.5f;
        return second;
    }
    float t_best = 1.0f;
    bool hit = false;
    for (int i = 0; i < n && i < kTrianglesMost; ++i) {
        const gaddr e = c.block + kTriangleList + 64 * static_cast<gaddr>(i);
        const V3 v0 = read_v3(memory, e), v1 = read_v3(memory, e + 0x10), v2 = read_v3(memory, e + 0x20);
        if (sweep_triangle(a, d, r, v0, v1, v2, t_best)) hit = true;
    }
    if (hit) t_out = t_best;
    return hit ? Swept::Hit : Swept::Clear;
}

// A sphere of radius r from A to B through the level (mobys passed over): how far it goes, as a
// fraction of A..B (1 = all the way). False when it could not be asked (then nothing is known).
bool sphere_sweep(const openrac::Mod& mod, const openrac::Memory& memory, V3 A, V3 B, float r, std::uint32_t mask,
                  float& fraction) {
    using namespace vec;
    Coll c;
    if (!coll_for_level(mod, memory, c)) return false;
    const V3 d = sub(B, A);
    const float len = std::sqrt(dot(d, d));
    fraction = 1.0f;
    if (len < 1e-4f) return true;
    const int pieces = std::max(1, static_cast<int>(std::ceil(len / 3.0f)));
    openrac::StackFrame frame(mod, 0x10);
    const gaddr q = frame.address();
    for (int i = 0; i < pieces; ++i) {
        const V3 a = add(A, mul(d, static_cast<float>(i) / pieces)), b = add(A, mul(d, static_cast<float>(i + 1) / pieces));
        float t = 1.0f;
        const Swept piece = sweep_piece(c, memory, q, a, b, r, mask, 0, t);
        if (piece == Swept::Unknown) return false;
        if (piece == Swept::Hit) {
            fraction = (static_cast<float>(i) + t) / pieces;
            return true;
        }
    }
    return true;
}

// Ratchet faded to `alpha` (0x80 his own): his model, his items and what he wears, Clank on his back.
// While faded it is given every tick, so an item drawn meanwhile fades too; a new level's mobys (or
// the same level's made again) are given it once whatever it is.
void fade_hero(const openrac::Mod& mod, const openrac::Memory& memory, int alpha) {
    const auto loads = mod.play_status().loads;
    if (loads != s.faded_loads) {
        s.faded_loads = loads;
        s.faded = -1;
    }
    if (alpha == 0x80 && s.faded == 0x80) return;
    if (loads != s.backpack_loads) {
        s.backpack_loads = loads;
        s.backpack = 0;
        for (const gaddr m : moby_table(mod, memory)) {
            if (memory.read<std::uint8_t>(m + 0x20) < 0x80 && memory.read<std::int16_t>(m + kMobyClass) == kClankOnBack) {
                s.backpack = m;
                break;
            }
        }
    }
    const auto set = [&](gaddr m) {
        if (moby_live(memory, m)) memory.write<std::uint8_t>(m + 0x23, static_cast<std::uint8_t>(alpha));
    };
    set(memory.read<gaddr>(kHeroMoby));
    set(s.backpack);
    // His item slots (hero +0x1220, seven of 0x50 bytes: each an item's moby and its holster): the
    // gun in hand and what he wears.
    for (gaddr i = 0; i < 7; ++i) {
        set(memory.read<gaddr>(kHeroHand + i * 0x50));
        set(memory.read<gaddr>(kHeroHand + 4 + i * 0x50));
    }
    s.faded = alpha;
}

// The game's view made the boom's for the next tick: its smoothed hang point put across where he
// will be (his feet, +0x60, a tick on), so that it no longer trails him (its smoothing up and down,
// jumps' and steps', kept; lowered under a roof as the boom's is), and its look point's height,
// extra yaw and look angle taken out. It then looks from the eye along the boom at any length, and
// he walks along it (his run follows the view's turn), as in Up Your Arsenal and Deadlocked.
void align_view(const openrac::Memory& memory, gaddr state, V3 up, V3 anchor, float height, float look_drop) {
    // His own place and last step (hero +0x80), not the follow camera's feet point (+0x60): the game
    // pushes its camera's points off a floor or ceiling the eye touches (a wall, too, when the view is
    // tipped far up or down), +0x60 among them, and taking that push for a step put the hang point
    // further out the next tick, which the next push answered: a shudder that grew, wedged into a
    // corner looking up (Barlow's pool room). (Its smoothing up and down is kept, below.)
    const V3 feet = read_v3(memory, kHeroPosition);
    const V3 step = s.hero_step;
    const auto across = [up](V3 w) { return vec::sub(w, vec::mul(up, vec::dot(w, up))); };
    // Across: his feet a tick on. Up and down: the boom's hang point (the game's own smoothing,
    // lowered under a roof), less the height the game adds on.
    const V3 hang = vec::sub(anchor, vec::mul(up, height));
    write_v3(memory, state + kStateAnchor, vec::add(across(vec::add(feet, step)), vec::mul(up, vec::dot(hang, up))));
    for (gaddr off : kStateSmoothVel) {
        const V3 w = read_v3(memory, state + off);
        write_v3(memory, state + off, vec::sub(w, across(w)));
    }
    // The game's view aims at its look point, `look_drop` under the hang point (0: level along the
    // boom, Deadlocked's; Going Commando's own looks down at his head).
    memory.write<float>(state + kStateLookHeightNow, memory.read<float>(state + kStateHeightNow) - look_drop);
    memory.write<float>(state + kStateLookHeightVel, memory.read<float>(state + kStateHeightVel));
    memory.write<float>(state + kStateLookAngle, 0.0f);
    memory.write<float>(state + kStateLookAngleVel, 0.0f);
    memory.write<float>(state + kStateExtraYaw, 0.0f);
}

// The game's eye springs (cam_follow_move_eye, cam_follow_get_ease_speeds in rac2-decomp; level 0's
// data, 0x60 lower on v2.00): the turn and tilt stiffness and the length's, low and high. The game's
// camera still runs under the boom, and near a wall its probe re-aims its own goal and holds it at
// 1.5 or more (cam_follow_probe_collision, cam_follow_constrain_distance); its springs then tugged
// the eye toward that goal between the boom's writes, a few hundredths a tick and a new way each
// tick, which up close was a 4 to 6 degree shake (grinding the camera along a wall). While the boom
// writes the camera they are 0 (the boom zeroes their speeds too), so the eye is the boom's; they
// are put back the tick it lets go, and a level's load brings its own.
constexpr ByDisc kEyeSpringStiffness[4] = {{0x001B14E8, 0x001B14E8 - 0x60}, {0x001B14F0, 0x001B14F0 - 0x60},
                                           {0x001B14E0, 0x001B14E0 - 0x60}, {0x001B1508, 0x001B1508 - 0x60}};

void hold_springs(bool hold) {
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const auto status = mod.play_status();
    if (s.springs_held && status.loads != s.springs_loads) s.springs_held = false;  // a load: the level's own again
    if (hold == s.springs_held) return;
    gaddr at[4];
    for (int k = 0; k < 4; ++k) at[k] = level0_global(mod, kEyeSpringStiffness[k]);
    if (hold) {
        float saved[4];
        for (int k = 0; k < 4; ++k) {
            saved[k] = memory.read<float>(at[k]);
            if (!(saved[k] > 0.0f && saved[k] < 1.0f)) return;  // not the springs' (another build): left alone
        }
        for (int k = 0; k < 4; ++k) {
            s.springs_saved[k] = saved[k];
            memory.write<float>(at[k], 0.0f);
        }
        s.springs_held = true;
        s.springs_loads = status.loads;
    } else {
        for (int k = 0; k < 4; ++k) memory.write<float>(at[k], s.springs_saved[k]);
        s.springs_held = false;
    }
}

void boom_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, float pitch) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (state == 0) return;
    const bool game_has_it = s.stick_live || !mod_camera_here(mod, memory, camera);
    if (game_has_it) {
        fade_hero(mod, memory, 0x80);
        s.boom_owned = false;
        s.last_want = 1e9f;
        s.boom_turn = 0.0f;
        return;
    }
    // Everything measured in the frame of the camera's up: straight up, or on a planetoid its own.
    const Frame fr = frame_about(camera_up(mod, memory));
    const auto heading_yaw = [&fr](V3 h) {
        const V3 l = fr.to_local(h);
        return std::atan2(l.y, l.x);
    };
    const V3 orbit = fr.to_local(read_v3(memory, state + kStateOrbits[1]));
    const float ground = std::sqrt(orbit.x * orbit.x + orbit.y * orbit.y);
    if (!s.boom_owned) {
        // Taken at once, from where the game's camera is (after a scene, a swing, Clank: no stock
        // camera until the player turns it, as Up Your Arsenal hands back).
        s.boom_lift = std::atan2(orbit.z, ground);
        s.boom_length = std::sqrt(ground * ground + orbit.z * orbit.z);
        s.boom_owned = true;
        s.boom_fresh = true;
        for (float& w : s.want_ring) w = 1e9f;
    }
    // Looking up (pitch > 0) takes the camera down.
    s.boom_lift = std::clamp(s.boom_lift - pitch, kBoomLowest, kBoomHighest);
    // The boom's direction is the player's (Up Your Arsenal's: collision never turns it). Taken from
    // the game's orbit when the boom takes over, then turned only by the player's turns; the game's
    // own camera re-aims its orbit away from walls each tick, and following that while holding the
    // player's direction made the two take turns: the view flicked from side to side every tick.
    // A jump of the game's is taken: the smoothed orbit read here follows the game's re-aiming only
    // through its springs (a few percent a tick), so a jump of kAutoJump in one tick is the camera
    // set anew (a respawn, a door, a reset; docs/notes/rac2-camera-situations-2.md).
    const float game_yaw = ground > 1e-4f ? std::atan2(orbit.y, orbit.x)
                                          : heading_yaw(vec::mul(read_v3(memory, camera), -1.0f));
    // The up turned since the last tick (jumping onto a wall of Joba's drum, walking round a
    // planetoid): the headings turned with it, the shortest way, so the boom keeps its place behind
    // him. Left as they were, they can lie along the new up (a wall jumped onto ahead: the camera's
    // side of him is the wall's up), and then they point no way across it.
    if (!s.boom_fresh) {
        s.boom_heading = carry_turn(s.boom_heading, s.boom_up, fr.u);
        s.boom_heading_written = carry_turn(s.boom_heading_written, s.boom_up, fr.u);
    }
    s.boom_up = fr.u;
    // The headings carried into this tick's frame.
    if (!s.boom_fresh) {
        s.boom_yaw = heading_yaw(s.boom_heading);
        s.boom_yaw_written = heading_yaw(s.boom_heading_written);
    }
    if (s.boom_fresh) {
        s.boom_yaw = game_yaw;
    } else {
        s.boom_yaw += s.boom_turn;
        const float jump = wrap_pi(game_yaw - (s.boom_yaw_written + s.boom_turn));
        if (std::fabs(jump) > kAutoJump && s.fp_grace == 0 && s.last_want >= kStuckLength) s.boom_yaw = game_yaw;
    }
    s.boom_fresh = false;
    s.boom_turn = 0.0f;
    s.boom_yaw_written = s.boom_yaw;
    s.boom_heading = s.boom_heading_written = fr.to_world({std::cos(s.boom_yaw), std::sin(s.boom_yaw), 0.0f});
    const float hx = std::cos(s.boom_yaw), hy = std::sin(s.boom_yaw);
    const V3 dir = fr.to_world({std::cos(s.boom_lift) * hx, std::cos(s.boom_lift) * hy, std::sin(s.boom_lift)});
    float distance = memory.read<float>(state + kStateDistance);
    if (!(distance > 0.5f && distance < 50.0f)) distance = std::fmax(s.boom_length, 1.0f);
    if (s.distance_style == 0) distance = kDeadlockedDistance;  // Deadlocked's boom, wherever he is
    const float height = kHangHeight;
    const V3 pivot = read_v3(memory, state + kStatePivot);
    // The eye hangs from the anchor (+0xC0, up by the height), put only as far up from his chest as
    // there is room under a ceiling or a branch, eased back out (all or nothing, it flicked between
    // the two under trees and in hallways: the shake).
    V3 anchor = vec::add(read_v3(memory, state + kStateAnchor), vec::mul(fr.u, height));
    // Up Your Arsenal's ceiling test for its eye (docs/notes/rac3-camera-review.md 3a): a 0.4 sphere
    // swept from his chest (0.7 over his feet) up to the hang point; anything over or beside his head
    // (a roof, a branch, the top of a wall just taller than him) brings the hang point down under it.
    // (The game's own clearance point looks only straight up, along a line.)
    // His chest from his own place (+0x80), which moves smoothly. The game camera's feet (+0x60) keep
    // the ground he left until he lands: jumping up a ledge they stayed below its top, the sweep
    // started inside it, took the ledge for a ceiling and dropped the eye 1.3 in a tick, then threw
    // it up 1.0 when the feet caught up (Barlow's doorway).
    const V3 chest = vec::add(read_v3(memory, kHeroPosition), vec::mul(fr.u, kChestHeight));
    LineHit hit;
    const float pv[3] = {chest.x, chest.y, chest.z}, av[3] = {anchor.x, anchor.y, anchor.z};
    const V3 up{anchor.x - chest.x, anchor.y - chest.y, anchor.z - chest.z};
    const float up_len = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
    float room = 1.0f;
    const std::uint32_t sweep_mask = memory.read<std::uint32_t>(level0_global(mod, kCamPointMask));
    float frac = 1.0f;
    if (up_len > 1e-3f && sphere_sweep(mod, memory, chest, anchor, kHangRadius, sweep_mask, frac)) {
        // (sphere_sweep says the sweep ran; frac 1 is nothing met: then all the room, no margin.
        // The margin taken off every tick sank the hang point 0.34 in the open.)
        room = frac < 1.0f ? std::clamp(frac - 0.02f / up_len, 0.0f, 1.0f) : 1.0f;
    } else if (up_len > 1e-3f && level_line(mod, memory, pv, av, hit) && hit.hit) {
        const float to_hit = std::sqrt((hit.point[0] - pv[0]) * (hit.point[0] - pv[0]) + (hit.point[1] - pv[1]) * (hit.point[1] - pv[1])
                                       + (hit.point[2] - pv[2]) * (hit.point[2] - pv[2]));
        room = std::clamp((to_hit - 0.3f) / up_len, 0.0f, 1.0f);
    }
    if (room < s.anchor_room) {
        // Down: at once if the point is through the ceiling by much, else quickly.
        if (room < s.anchor_room - 0.9f) s.anchor_room = room;  // a teleport's
        else s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(1.0f / 60.0f) / kRoomInSeconds));
    } else {
        s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(1.0f / 60.0f) / kAnchorOutSeconds));
    }
    anchor = {chest.x + up.x * s.anchor_room, chest.y + up.y * s.anchor_room, chest.z + up.z * s.anchor_room};
    // Coming in close (by last tick's length): toward his eyes, eased and rate-limited, never lower
    // than his eyes (a roof may have brought it down further already).
    {
        const float L = s.boom_owned ? s.boom_length : distance;
        const float t = std::clamp((kCloseFrom - L) / (kCloseFrom - kCloseTo), 0.0f, 1.0f);
        const float want_drop = (kHangHeight - kCloseEye) * t * t * (3.0f - 2.0f * t);
        s.close_drop += std::clamp(want_drop - s.close_drop, -kCloseRate, kCloseRate);
        const float over_eye = vec::dot(vec::sub(anchor, read_v3(memory, kHeroPosition)), fr.u) - kCloseEye;
        const float drop = std::clamp(s.close_drop, 0.0f, std::fmax(over_eye, 0.0f));
        anchor = vec::sub(anchor, vec::mul(fr.u, drop));
    }
    // Where the sphere cannot be asked: lines out along the boom, a margin past its length, its middle
    // and four round it (kBoomRadius off it: one thin line flickers between meeting an edge and
    // missing it as the hero moves). The nearest of them sets the length.
    const float reach = distance + kBoomMargin / 0.25f;
    const V3 side = unit(vec::cross(dir, fr.u), fr.f);
    const V3 rise = vec::cross(side, dir);
    const V3 offsets[5] = {{0, 0, 0},
                           {side.x * kBoomRadius, side.y * kBoomRadius, side.z * kBoomRadius},
                           {-side.x * kBoomRadius, -side.y * kBoomRadius, -side.z * kBoomRadius},
                           {rise.x * kBoomRadius, rise.y * kBoomRadius, rise.z * kBoomRadius},
                           {-rise.x * kBoomRadius, -rise.y * kBoomRadius, -rise.z * kBoomRadius}};
    float want = distance;
    s.boom_inside = 1e9f;
    bool swept = false;
    {
        // The arm: a sphere along the boom (Up Your Arsenal's 0.4 hang guard and its arm sweep),
        // and the middle line only to tell whether the camera is behind a face already.
        const float far = distance + 0.1f;
        float frac = 1.0f;
        const V3 end{anchor.x + dir.x * far, anchor.y + dir.y * far, anchor.z + dir.z * far};
        const bool ok = sphere_sweep(mod, memory, anchor, end, kArmRadius, sweep_mask, frac);
        if (ok) {
            swept = true;
            want = std::fmin(distance, frac * far - 0.05f);
            const float from[3] = {anchor.x, anchor.y, anchor.z}, to[3] = {end.x, end.y, end.z};
            if (level_line(mod, memory, from, to, hit) && hit.hit) {
                s.boom_inside = (hit.point[0] - anchor.x) * dir.x + (hit.point[1] - anchor.y) * dir.y + (hit.point[2] - anchor.z) * dir.z;
            }
        }
    }
    for (int i = 0; i < 5 && !swept; ++i) {
        const V3 o{anchor.x + offsets[i].x, anchor.y + offsets[i].y, anchor.z + offsets[i].z};
        const float from[3] = {o.x, o.y, o.z};
        const float to[3] = {o.x + dir.x * reach, o.y + dir.y * reach, o.z + dir.z * reach};
        if (level_line(mod, memory, from, to, hit) && hit.hit) {
            const float along = (hit.point[0] - o.x) * dir.x + (hit.point[1] - o.y) * dir.y + (hit.point[2] - o.z) * dir.z;
            const float facing = i == 0 ? std::fabs(dir.x * hit.normal[0] + dir.y * hit.normal[1] + dir.z * hit.normal[2]) : 1.0f;
            want = std::fmin(want, along - kBoomMargin / std::fmax(facing, 0.5f));
            if (i == 0) s.boom_inside = std::fmin(s.boom_inside, along);
        }
    }
    // Room behind the camera's spot, past the usual length, for putting it behind a moby.
    const float level_room = std::fmin(want, reach - kBoomMargin);
    s.last_want = want;
    want = std::clamp(want, kBoomMin, distance);
    // A moby (a crate, a tree, a pillar) the camera would sit in: the line along the boom meets
    // it before the camera's spot, and the line back from past the spot meets its far side after
    // it. The camera goes to the nearer side of it, in front or behind (if the level leaves room),
    // and keeps to that side while it is in the same one. A moby only passed through (the ship
    // overhead, Ratchet under it) is left alone, as the game's camera leaves it.
    {
        const float a0[3] = {anchor.x, anchor.y, anchor.z};
        const float end[3] = {anchor.x + dir.x * want, anchor.y + dir.y * want, anchor.z + dir.z * want};
        LineHit in;
        bool inside = false;
        float front = 0, back = 0;
        gaddr which = 0;
        if (const gaddr under = memory.read<gaddr>(kHero + 0x33C); in_ram(under)) {
            s.ground_moby = under;
            s.ground_moby_ticks = 120;
        } else if (s.ground_moby_ticks > 0 && --s.ground_moby_ticks == 0) {
            s.ground_moby = 0;
        }
        if (level_line(mod, memory, a0, end, in, true) && in.hit && in.moby != 0) {
            const float e = (in.point[0] - a0[0]) * dir.x + (in.point[1] - a0[1]) * dir.y + (in.point[2] - a0[2]) * dir.z;
            const float far_len = std::fmin(want + 2.5f, level_room + 2.0f);
            const float far[3] = {anchor.x + dir.x * far_len, anchor.y + dir.y * far_len, anchor.z + dir.z * far_len};
            LineHit out_hit;
            float x = -1.0f;
            if (game_line(mod, memory, far, a0, out_hit) && out_hit.hit && out_hit.moby == in.moby) {
                x = (out_hit.point[0] - a0[0]) * dir.x + (out_hit.point[1] - a0[1]) * dir.y + (out_hit.point[2] - a0[2]) * dir.z;
            }
            if (in.moby == s.ground_moby) {
                // His floor (the drum of Joba's arena is a moby, a thin shell): never passed
                // through, however thin; the camera comes in to his side of it at once.
                inside = true;
                which = in.moby;
                front = e - kMobyRoom;
                back = 1e9f;
                s.boom_inside = std::fmin(s.boom_inside, e);
            } else if (e < want + kMobyRoom && (x < 0.0f || x > want - kMobyRoom)) {
                inside = true;
                which = in.moby;
                front = e - kMobyRoom;
                back = x < 0.0f ? 1e9f : x + kMobyRoom;
            }
        }
        if (inside) {
            const bool back_ok = back <= level_room && back <= distance + 2.0f;
            int side = (back_ok && back - want < want - front) ? 1 : -1;
            if (which == s.moby_in && s.moby_side == 1 && back_ok) side = 1;
            if (which == s.moby_in && s.moby_side == -1) side = -1;
            if (which == s.ground_moby) side = -1;  // his floor: his side of it
            s.moby_in = which;
            s.moby_side = side;
            want = std::clamp(side > 0 ? back : front, kBoomMin, distance + 2.0f);
        } else {
            s.moby_side = 0;
            s.moby_in = 0;
        }
    }
    // The nearest the way has been over the last half second: the length goes out only to that
    // (a side line grazing a floor or a wall comes and goes as he moves; going out each time it
    // went and in each time it came back was the shake).
    s.want_ring[s.want_at] = want;
    s.want_at = (s.want_at + 1) % kWantHold;
    const float held = *std::min_element(s.want_ring, s.want_ring + kWantHold);
    want = std::fmin(want, held);
    // In at once; out only once the way has been clear a moment and by more than a little, then
    // eased (a length that goes in and out by a hair each tick is the shake).
    if (want < s.boom_length - 0.05f) {
        // In: at once only if the camera would be behind a level face (seen through it); else
        // quickly but smoothly, so a ledge or a pillar passing does not jerk it.
        // A wall come at steadily (backing into it) is followed as it is: eased, the length lagged it
        // by half a unit, crossed the face and snapped the rest each few ticks (a staircase).
        if (s.boom_length > s.boom_inside || s.boom_length - want <= kBoomFollowIn) s.boom_length = want;
        else s.boom_length += (want - s.boom_length) * (1.0f - std::exp(-(1.0f / 60.0f) / kBoomInSeconds));
        s.boom_clear = 0;
        s.boom_speed = 0.0f;
    } else if (want > s.boom_length + (s.boom_speed > 0.0f ? 0.0f : kBoomSlack)) {
        // Out, once clear a moment; an ease under way goes on until it arrives.
        if (s.boom_speed > 0.0f || ++s.boom_clear >= kBoomClearTicks) {
            const float left = want - s.boom_length;
            // Up Your Arsenal's (fps_cam_place, approach_eased; NTSC): from rest, speeding up by
            // kEaseAccel a tick to kEaseTop, slowing by the same into the length.
            float v = std::fmin(s.boom_speed + kEaseAccel, kEaseTop);
            v = std::fmin(v, std::sqrt(2.0f * kEaseAccel * left));
            s.boom_speed = std::fmax(v, 1e-4f);
            s.boom_length = std::fmin(s.boom_length + s.boom_speed, want);
            if (s.boom_length >= want - 1e-3f) s.boom_speed = 0.0f;
        }
    } else {
        s.boom_clear = 0;
        s.boom_speed = 0.0f;
    }
    if (s.fp_ease > 0) {
        // Free Movement easing in: the boom in along the view, and its hang point down to his eyes.
        const float e = static_cast<float>(s.fp_ease) / kAimEaseTicks, k = e * e * (3.0f - 2.0f * e);
        s.boom_length = std::fmin(s.boom_length, s.fp_ease_from + (kBoomMin - s.fp_ease_from) * k);
        s.boom_speed = 0.0f;
        const V3 feet = read_v3(memory, state + kStateFeet);
        const float above = vec::dot(vec::sub(anchor, feet), fr.u) - kAimEaseEye;
        if (above > 0.0f) anchor = vec::sub(anchor, vec::mul(fr.u, above * k));
    }
    {
        const float t = std::clamp((s.boom_length - kFadeNear) / (kFadeFar - kFadeNear), 0.0f, 1.0f);
        fade_hero(mod, memory, kFadeAlpha + static_cast<int>(std::lround(t * (0x80 - kFadeAlpha))));
    }
    const V3 v{dir.x * s.boom_length, dir.y * s.boom_length, dir.z * s.boom_length};
    memory.write<float>(state + kStateHeight, kHangHeight);
    memory.write<float>(state + kStateHeightNow, kHangHeight);
    memory.write<float>(state + kStateHeightVel, 0.0f);
    // Camera Position: Going Commando's own looks 6.3 degrees down at its length (its look point 0.5
    // under its eye at 4.65), the same angle however far the boom is in.
    align_view(memory, state, fr.u, anchor, height, s.distance_style == 1 ? s.boom_length * kStandardLookDown : 0.0f);
    write_v3(memory, state + kStateOrbits[0], v);
    write_v3(memory, state + kStateOrbits[1], v);
    write_v3(memory, state + kStateEyes[0], {pivot.x + v.x, pivot.y + v.y, pivot.z + v.z});
    write_v3(memory, state + kStateEyes[1], {pivot.x + v.x, pivot.y + v.y, pivot.z + v.z});
    write_v3(memory, camera + kCamEye, {anchor.x + v.x, anchor.y + v.y, anchor.z + v.z});
    for (gaddr off : kStateEyeSprings) memory.write<float>(state + off, 0.0f);
    s.boom_wrote = s.frame_no;
    memory.write<float>(state + kStateShortfall, distance - s.boom_length);
    memory.write<std::int16_t>(state + kStateShortTimer, 2000);
    memory.write<std::int16_t>(state + kStateShortLock, 0);
    memory.write<std::int16_t>(state + kStateNoSweep, 1);
    // The game's tilt, the lift's (> 0 the camera high), with no step.
    const float t = std::clamp(s.boom_lift / kFullTilt, -1.0f, 1.0f);
    ask_tilt(memory, state, t);
    memory.write<float>(state + kStateTilt, t);
    memory.write<float>(state + kStateTiltSpeed, 0.0f);
}
