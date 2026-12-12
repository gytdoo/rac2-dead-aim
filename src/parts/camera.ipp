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
constexpr ByDisc kOverrideIndex{0x1B1884, 0x1B1804, 0x1B1884}, kOverrideTable{0x1BB9F0, 0x1BB970, 0x1BBA30};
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
    for (gaddr o : {0x18u, 0x19u, 0x1Au, 0x1Eu}) flags = flags || memory.read<std::uint8_t>(slot + o) != 0;
    // Only the timed steer (+0x1F: the camera turned toward a place once the stick has rested two
    // seconds), the camera perhaps pulled back a little: a monster to be fought in the open, Tabora's
    // and Grelbin's leviathans (distance 7). Nothing of the shot is set: the boom's direction is the
    // player's, so it keeps the view, and the aim and the crosshair with it.
    const bool steer = memory.read<std::uint8_t>(slot + 0x1F) != 0;
    if (steer && !flags && tilt < 0.0f && !(height >= 0.0f && height < 1.0f) && distance <= 8.0f) return false;
    // Grelbin's leviathans take a slot of their own while they attack (L19_004160A0: distance 10,
    // height 0.1, tilt 0, the rest the allocator's -1, no flag, no steer): the camera pulled back
    // and down to show the monster, its direction still the player's. Kept by the boom, as
    // Tabora's is.
    if (level == 19 && !flags && !steer && std::fabs(distance - 10.0f) < 0.01f && std::fabs(height - 0.1f) < 0.01f
        && tilt == 0.0f && memory.read<float>(slot + 0x08) < 0.0f) {
        return false;
    }
    return tilt >= 0.0f || flags || steer || (height >= 0.0f && height < 1.0f) || distance > 6.0f;
}

// The timed steer's count (s16 +0x30, started again from +0x32): the game starts it again each tick
// its right stick reads moved (L00_002D71A0). Hybrid turns the game's camera itself (the game sees
// the stick's x at rest), so the count is started again for it while the mod turns, or the steer
// would pull the view back toward its place mid-turn (Tabora's and Grelbin's leviathans).
void hold_timed_steer(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t index = memory.read<std::int32_t>(level0_global(mod, kOverrideIndex));
    if (index < 0 || index >= 32) return;
    const gaddr slot = level0_global(mod, kOverrideTable) + static_cast<gaddr>(index) * 0x40;
    if (memory.read<std::uint8_t>(slot + 0x1F) == 0) return;
    memory.write<std::int16_t>(slot + 0x30, memory.read<std::int16_t>(slot + 0x32));
}

// Plain play for the mod's camera and aim: Ratchet, on foot or in a move of his own, the follow
// camera on screen, no override of the game's framing the shot (on a planetoid too).
bool mod_camera_here(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    // Grinding (15, 16) the game's camera follows the rail itself: it is left to it, as its other
    // set pieces are, and the boom takes the view back on stepping off. The Hypnomatic's robot rides
    // the same follow camera, with Ratchet's presets and a straight up (docs/notes/
    // rac2-robot-and-turret-controls.md 1c): the boom takes it too.
    // A thrown Spiderbot or Tankbot steered (frame.ipp keeps the follow camera on screen for it): the
    // boom takes the view, hanging from the bot, in an area that shapes the follow camera too (the
    // game's own bot camera, which it stands in for, is not shaped by one).
    const std::uint8_t form = memory.read<std::uint8_t>(kHeroForm);
    if (g_bot.bot != 0) return follow_live(mod, memory, camera);
    return follow_live(mod, memory, camera) && (form == 0 || form == kRobotForm)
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
    if (!in_ram(state) || yaw == 0.0f) return;
    // About the camera's up (straight up, or a planetoid's).
    const V3 pivot = read_v3(memory, state + kStatePivot);
    const V3 u = camera_up(*s.mod, memory);
    const float c = std::cos(yaw), sn = std::sin(yaw);
    for (gaddr off : kStateOrbits) turn_about(memory, state + off, {0, 0, 0}, u, c, sn);
    for (gaddr off : kStateEyes) turn_about(memory, state + off, pivot, u, c, sn);
    turn_about(memory, camera + kCamEye, pivot, u, c, sn);
}

// Turns only the follow camera's eye (its smoothed orbit, st+0x170, and the eye drawn) about up by `yaw`,
// its goal left where it is.
void turn_eye(const openrac::Memory& memory, gaddr camera, float yaw) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (!in_ram(state) || yaw == 0.0f) return;
    const V3 pivot = read_v3(memory, state + kStatePivot);
    const V3 u = camera_up(*s.mod, memory);
    const float c = std::cos(yaw), sn = std::sin(yaw);
    turn_about(memory, state + kStateOrbits[1], {0, 0, 0}, u, c, sn);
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
// A steered Spiderbot or Tankbot (a quarter of a moby's size): the boom hangs this far over it, this
// long (Aim: this near; the game's own camera for it is 2.8 off, 1.25 up).
constexpr float kBotHang = 0.7f, kBotBoom = 3.5f, kBotAimBoom = 1.8f;
constexpr float kBotLift = 12.0f * kDeg;  // the boom's tilt over the bot as the view takes it
// Deadlocked's eye (hero_eye_update; docs/notes/rac4-camera-review.md 1.4): its height springs
// (approach_eased) at this ramp and top speed, per tick; in a jump it is held level while he is under
// kJumpHold over where he left the ground.
constexpr float kEyeRamp = 32.0f / 3600.0f, kEyeTop = 64.0f / 60.0f, kJumpHold = 3.5f;
// Ours on top: on the ground under its height (landed higher than he left: a platform) it comes
// back up kEyeLandRamp times as quickly. Under kEyeGuardBelow over his feet (held through a jump up
// onto something), Deadlocked's eye guard: a 0.4 sphere from his chest to the eye, the eye kept
// where it stops (fps_cam_place; rac4-camera-review.md 1.5 step 1), mobys too (Oozla's platforms).
constexpr float kEyeLandRamp = 4.0f, kEyeGuardBelow = 1.15f;
constexpr float kEyeHeldLowest = 0.4f;  // the held eye's lowest over his feet: where the guard keeps it off a floor there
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
// s16: the view's start-up blend (the end of follow_camera_build_view): while non-zero, the view is
// eased from the one before (+0x40 of the camera) by what is left of it. A camera switch sets it.
constexpr gaddr kStateStartBlend = 0x20;
constexpr gaddr kStateLookHeightNow = 0x24, kStateHeightNow = 0x28, kStateLookHeightVel = 0x2C, kStateHeightVel = 0x30;
constexpr gaddr kStateLookAngle = 0x34, kStateLookAngleVel = 0x38, kStateExtraYaw = 0x48;
constexpr gaddr kStateLookAt = 0xA0;
constexpr float kLookAtFar = 0.5f;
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
constexpr float kPlatFloorBelow = 0.1f;  // a jump from a moby keeps its floor while he is no lower than this under it
constexpr float kSettleGap = 0.25f;    // the eye this far under its height on landing higher: still coming up
constexpr float kMobyRoom = 0.5f;          // the camera kept this far short of a moby it touches (Deadlocked's 0.5)
constexpr float kMobyTouch = 0.51f;        // the moby query round the camera (Deadlocked's 0.51)
constexpr float kFloorMet = 0.4f;     // the moby he stands on is his floor where the boom meets it this high (or lower)
constexpr float kFloorFacing = 0.5f;  // or a face of it turned up at him more than this
constexpr int kWantHold = 30;  // ticks the nearest want is held
constexpr float kAutoJump = 0.5f;  // radians in a tick: a turn this big in one tick is the game's own (a respawn, a door)
constexpr float kMouseSeen = 0.003f;  // radians: a mouse's turn in a tick (2 pixels) big enough to tell whose it was
constexpr float kRideTurnMost = 0.15f;  // radians in a tick: a moby turning faster under him is set anew, not ridden
// Hybrid's switch from the game's camera to the boom: the game's look down at his feet eased away over
// this long (its eye and view kept the tick it changes, boom_tick).
constexpr int kTakeEaseTicks = 24;
constexpr float kTakeDownMost = 1.2f;  // radians: the picture's look down taken at most this steep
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
constexpr ByDisc kDrawnEye{0x001B5340, 0x001B52C0, 0x001B5340};      // vec: g_camera_eye_state, the picture's eye
constexpr ByDisc kDrawnForward{0x001B5570, 0x001B54F0, 0x001B5570};  // vec: the active camera's matrix row 0, the picture's forward
constexpr float kRobotAimLength = 2.5f;  // the Hypnomatic's robot aiming: the camera this far in
constexpr float kRobotZoomTicks = 9.0f;  // and the ease in or out (0.15 s)
// Aim Movement's ease into first person: this many ticks, the boom in along the view to the shortest,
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
        const V3 hero = body_position(memory);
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
                  float& t_out, gaddr keep) {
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
    gaddr out[64];
    int found = 0;
    const int listed = c.mobys(q, 1, hero, 0, R);
    for (int i = 0; i < listed && i < 64; ++i) {
        const gaddr m = memory.read<gaddr>(c.block + kMobyList + 4 * static_cast<gaddr>(i));
        if (m == 0) break;
        out[found++] = m;
    }
    const std::int32_t next = memory.read<std::int32_t>(c.block + kCollStamp) + 1;
    for (int i = 0; i < found; ++i) {
        if (out[i] != keep) memory.write<std::int32_t>(out[i] + 0xA0, next);
    }
    const int n = c.sphere(q, mask | 0x50, hero, R);
    if (n >= kTrianglesMost && depth < 2) {
        // The list may be full: the piece in halves.
        float t = 1.0f;
        const Swept first = sweep_piece(c, memory, q, a, mid, r, mask, depth + 1, t, keep);
        if (first == Swept::Hit) t_out = t * 0.5f;
        if (first != Swept::Clear) return first;
        const Swept second = sweep_piece(c, memory, q, mid, b, r, mask, depth + 1, t, keep);
        if (second == Swept::Hit) t_out = 0.5f + t * 0.5f;
        return second;
    }
    float t_best = 1.0f;
    bool hit = false;
    for (int i = 0; i < n && i < kTrianglesMost; ++i) {
        const gaddr e = c.block + kTriangleList + 64 * static_cast<gaddr>(i);
        const V3 v0 = read_v3(memory, e), v1 = read_v3(memory, e + 0x10), v2 = read_v3(memory, e + 0x20);
        if (sweep_triangle(a, d, r, v0, v1, v2, t_best)) {
            hit = true;
        }
    }
    if (hit) t_out = t_best;
    return hit ? Swept::Hit : Swept::Clear;
}

// A sphere of radius r from A to B through the level (mobys passed over, but `keep`): how far it
// goes, as a fraction of A..B (1 = all the way). False when it could not be asked (then nothing is
// known).
bool sphere_sweep(const openrac::Mod& mod, const openrac::Memory& memory, V3 A, V3 B, float r, std::uint32_t mask,
                  float& fraction, gaddr keep = 0) {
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
        const Swept piece = sweep_piece(c, memory, q, a, b, r, mask, 0, t, keep);
        if (piece == Swept::Unknown) return false;
        if (piece == Swept::Hit) {
            fraction = (static_cast<float>(i) + t) / pieces;
            return true;
        }
    }
    return true;
}

// Whether a moby (not him, not `skip`) is within `r` of `p`: the moby query CollSphere uses (CollLine
// + 0x2C38), as Deadlocked asks it round its camera before letting a moby shorten the boom.
bool moby_touching(const openrac::Mod& mod, const openrac::Memory& memory, V3 p, float r, gaddr skip) {
    Coll c;
    if (!coll_for_level(mod, memory, c)) return false;
    for (float v : {p.x, p.y, p.z}) {
        if (v - r <= 0.0f || v + r >= 1024.0f) return false;
    }
    openrac::StackFrame frame(mod, 0x10);
    const gaddr q = frame.address();
    memory.write<float>(q, p.x);
    memory.write<float>(q + 4, p.y);
    memory.write<float>(q + 8, p.z);
    memory.write<float>(q + 12, 1.0f);
    const gaddr hero = memory.read<gaddr>(kHeroMoby);
    const int listed = c.mobys(q, 1, hero, 0, r);
    for (int i = 0; i < listed && i < 64; ++i) {
        const gaddr m = memory.read<gaddr>(c.block + kMobyList + 4 * static_cast<gaddr>(i));
        if (m == 0) break;
        if (m != skip) return true;
    }
    return false;
}

// Ratchet faded to `alpha` (0x80 his own): his model, his items and what he wears, Clank on his back.
// While faded it is given every tick, so an item drawn meanwhile fades too. Never faded, nothing is
// written (Standard's every tick; a new level's mobys come with their own).
void fade_hero(const openrac::Mod& mod, const openrac::Memory& memory, int alpha) {
    if (alpha == 0x80 && s.faded == 0x80) return;
    // Clank on his back: the one found, while it is still him (a new level's mobys, or his place
    // given to another, are not); else looked for, each half second a fade lasts without him.
    const auto clank = [&](gaddr m) {
        return moby_live(memory, m) && memory.read<std::int16_t>(m + kMobyClass) == kClankOnBack;
    };
    if (!clank(s.backpack)) {
        s.backpack = 0;
        if (alpha != 0x80 && s.frame_no >= s.backpack_seek) {
            s.backpack_seek = s.frame_no + 30;
            for (const gaddr m : moby_table(mod, memory)) {
                if (clank(m)) {
                    s.backpack = m;
                    break;
                }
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

// The follow camera's stick read (rac2.camera.follow.read_stick; development builds): inside the
// camera's tick, after Ratchet has moved and the camera has set its points from him, before it turns,
// moves its eye and builds its view (cam_follow_run_frame, rac2-decomp L00_00426340.c:160-171). The
// look point align_view put where he would be a tick on is put where he is: the view built this
// tick then looks along the boom exactly. (Pressed against something, Oozla's tall platforms, his
// steps come and go and that guess missed him by up to 0.3: close in, the view turned 10-14 degrees
// back and forth every few ticks.) On a build without it, align_view's guess stands.
void view_hook_after(std::uint32_t camera) {
    // (Only in the tick after one the boom wrote the camera in: on_frame, where it writes, follows each tick.)
    if (s.view_state == 0 || s.view_tick != static_cast<long long>(s.frame_no) || !s.boom_owned) return;
    const auto memory = s.mod->memory();
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (state != s.view_state) return;  // another camera than the boom's
    // A steered bot: the game's look point and heights are Ratchet's camera's; the view is to look
    // at the bot, from the bot's height (written here, just before the game's eye springs, which
    // otherwise pull the height up toward Ratchet's within the tick).
    if (g_bot.bot != 0) {
        write_v3(memory, state + kStateLookAt, body_position(memory));
        memory.write<float>(state + kStateHeight, kBotHang);
        memory.write<float>(state + kStateHeightNow, kBotHang);
        memory.write<float>(state + kStateLookHeightNow, kBotHang);
        memory.write<float>(state + kStateHeightVel, 0.0f);
        memory.write<float>(state + kStateLookHeightVel, 0.0f);
    }
    const V3 up = s.view_up;
    const V3 feet = body_position(memory);
    // The point the view aims at across (+0xA0): where he is, mostly; where his move would have put
    // him, on a tick something stopped him short. The eye's pivot put there across makes the view's
    // turn the boom's exactly. Far from him (a load, a warp: its first tick) his own place instead.
    const V3 look_at = read_v3(memory, state + kStateLookAt);
    const auto across_of = [up](V3 w) { return vec::sub(w, vec::mul(up, vec::dot(w, up))); };
    const V3 gap = across_of(vec::sub(look_at, feet));
    const V3 across = across_of(vec::dot(gap, gap) < kLookAtFar * kLookAtFar ? look_at : feet);
    write_v3(memory, state + kStateAnchor, vec::add(across, vec::mul(up, s.view_hang_up)));
    memory.write<std::int16_t>(state + kStateStartBlend, 0);  // (set by a switch this very tick: align_view's note)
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
    const V3 feet = body_position(memory);
    const V3 step = s.hero_step;
    const auto across = [up](V3 w) { return vec::sub(w, vec::mul(up, vec::dot(w, up))); };
    // Across: his feet a tick on. Up and down: the boom's hang point (the game's own smoothing,
    // lowered under a roof), less the height the game adds on.
    const V3 hang = vec::sub(anchor, vec::mul(up, height));
    write_v3(memory, state + kStateAnchor, vec::add(across(vec::add(feet, step)), vec::mul(up, vec::dot(hang, up))));
    s.view_up = up;
    s.view_hang_up = vec::dot(hang, up);
    s.view_state = state;
    s.view_tick = s.frame_no;
    for (gaddr off : kStateSmoothVel) {
        const V3 w = read_v3(memory, state + off);
        write_v3(memory, state + off, vec::sub(w, across(w)));
    }
    // A steered bot: the game's own height over the hang point (Ratchet's camera's) the bot's.
    if (g_bot.bot != 0) {
        memory.write<float>(state + kStateHeightNow, kBotHang);
        memory.write<float>(state + kStateHeightVel, 0.0f);
    }
    // The game's view aims at its look point, `look_drop` under the hang point (0: level along the
    // boom, Deadlocked's; Going Commando's own looks down at his head).
    memory.write<float>(state + kStateLookHeightNow, memory.read<float>(state + kStateHeightNow) - look_drop);
    memory.write<float>(state + kStateLookHeightVel, memory.read<float>(state + kStateHeightVel));
    memory.write<float>(state + kStateLookAngle, 0.0f);
    memory.write<float>(state + kStateLookAngleVel, 0.0f);
    memory.write<float>(state + kStateExtraYaw, 0.0f);
    // No start-up blend: the view is the boom's from its first tick. Taking over the Hypnomatic's
    // robot, the game eased the view down from its takeover shot over a second, the robot's
    // crosshair (in the middle of the picture) seeming to climb its body as it did.
    memory.write<std::int16_t>(state + kStateStartBlend, 0);
    if (g_bot.bot != 0) write_v3(memory, state + kStateLookAt, feet);  // (a steered bot: the view looks at it)
}

// The game's eye springs (cam_follow_move_eye, cam_follow_get_ease_speeds in rac2-decomp; level 0's
// data, 0x60 lower on v2.00, 0x10 higher on PAL): the turn and tilt stiffness and the length's, low and high. The game's
// camera still runs under the boom, and near a wall its probe re-aims its own goal and holds it at
// 1.5 or more (cam_follow_probe_collision, cam_follow_constrain_distance); its springs then tugged
// the eye toward that goal between the boom's writes, a few hundredths a tick and a new way each
// tick, which up close was a 4 to 6 degree shake (grinding the camera along a wall). While the boom
// writes the camera they are 0 (the boom zeroes their speeds too), so the eye is the boom's; they
// are put back the tick it lets go, and a level's load brings its own.
constexpr ByDisc kEyeSpringStiffness[4] = {{0x001B14E8, 0x001B14E8 - 0x60, 0x001B14E8 + 0x10}, {0x001B14F0, 0x001B14F0 - 0x60, 0x001B14F0 + 0x10},
                                           {0x001B14E0, 0x001B14E0 - 0x60, 0x001B14E0 + 0x10}, {0x001B1508, 0x001B1508 - 0x60, 0x001B1508 + 0x10}};

void hold_springs(bool hold) {
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const auto status = mod.play_status();
    gaddr at[4];
    for (int k = 0; k < 4; ++k) at[k] = level0_global(mod, kEyeSpringStiffness[k]);
    if (s.springs_held && status.loads != s.springs_loads) {
        // A load: the level's own again, but not where it started over in place (drowned), its program
        // as it was: the 0s are put back there.
        bool ours = true;
        for (int k = 0; k < 4; ++k) ours = ours && memory.read<float>(at[k]) == 0.0f;
        for (int k = 0; k < 4 && ours; ++k) memory.write<float>(at[k], s.springs_saved[k]);
        s.springs_held = false;
    }
    if (hold == s.springs_held) return;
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

// How far the moby he stands on turned since the last tick (radians about up, its rot.z): the boom
// turns with it. Siberius's convoy trucks turn along their road under him, and the game turns him
// with them; a boom held to the world swung round him all the way. Kept through a jump, a fall or a
// swing from it until he lands, with the moby he left (the convoy's swing nodes ride on the trucks;
// what he hangs from turns as he goes round it). 0 off a moby (grinding too), on a new one, and for
// a turn too quick to be a ride's (a reset, the slot reused).
constexpr gaddr kMobyRotZ = 0xF8;  // f32 of a moby: its heading (rot.z)
float ride_turn(const openrac::Memory& memory) {
    const gaddr under = memory.read<gaddr>(kHero + 0x33C);
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool swing = group == 13 || group == 14 || group == 33;
    gaddr m = in_ram(under) && !swing_or_grind(group) ? under : 0;
    if (m == 0 && s.carry_moby != 0 && (group == 2 || group == 4 || swing)) m = s.carry_moby;  // (in the air or a swing from it)
    float turn = 0.0f;
    if (m != 0) {
        const std::int16_t cls = memory.read<std::int16_t>(m + kMobyClass);
        const float yaw = memory.read<float>(m + kMobyRotZ);
        if (!std::isfinite(yaw)) {
            m = 0;
        } else {
            if (m == s.carry_moby && cls == s.carry_class) {
                const float d = wrap_pi(yaw - s.carry_yaw);
                if (std::fabs(d) < per_tick(kRideTurnMost)) turn = d;
            }
            s.carry_class = cls;
            s.carry_yaw = yaw;
        }
    }
    s.carry_moby = m;
    return turn;
}

void boom_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, float pitch) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (!in_ram(state)) return;
    // (Read every tick the boom is the view, so a turn is one tick's.)
    const float ride = ride_turn(memory);
    // (Called only where the boom is the view, frame.ipp.) The right stick still the game's this tick
    // (the view just came back to the boom with it pushed): taken afresh from the game's camera next tick.
    const bool game_has_it = s.stick_live;
    if (game_has_it) {
        fade_hero(mod, memory, 0x80);
        s.boom_owned = false;
        s.eye_written_ok = false;
        s.picture_off = 1e9f;
        s.picture_turn = 1e9f;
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
        // Taken at once, from where the game's camera is (the first time, on a change to Modern, and
        // where the view came back with the right stick pushed). Otherwise the boom keeps its own
        // lift and length across the game's cameras, and takes the game's direction only on a jump
        // of it (kAutoJump, below).
        s.boom_lift = std::atan2(orbit.z, ground);
        s.boom_length = std::sqrt(ground * ground + orbit.z * orbit.z);
        s.boom_owned = true;
        s.boom_fresh = true;
        // Taking over the Hypnomatic's robot: straight to the boom's own length, not eased out from
        // the game's close-in camera (the game cuts to the robot too).
        s.robot_snap = memory.read<std::uint8_t>(kHeroForm) == kRobotForm || g_bot.bot != 0;  // (a steered bot too)
        s.eye_h = g_bot.bot != 0 ? kBotHang : kHangHeight;  // (the eye from its own height, not mid-jump)
        s.eye_v = 0.0f;
        s.eye_jump = memory.read<std::int32_t>(kHeroGroup) == 4;
        s.eye_let_go = true;
        for (float& w : s.want_ring) w = 1e9f;
        s.take_ease = 0;
        s.take_yaw_set = false;
        if (s.take_picture) {
            // Hybrid's switch: from the picture as it was, not the game's orbit (its eye lags him on the
            // run, by its springs, and it looks down to his feet: from the orbit the eye jumped a unit and
            // the view turned 7 degrees). The boom put through the eye that was drawn, and the look down
            // that was drawn made the look point's drop, eased away (kTakeEaseTicks).
            const V3 seen = read_v3(memory, boot_global(mod, kDrawnEye));
            const V3 forward = fr.to_local(unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0}));
            const V3 d = fr.to_local(vec::sub(seen, vec::add(body_position(memory), vec::mul(fr.u, s.eye_h))));
            const float across = std::sqrt(d.x * d.x + d.y * d.y), far = length(d);
            if (far > 0.5f && far < 12.0f && across > 0.3f && length(forward) > 0.5f) {
                s.take_yaw = std::atan2(d.y, d.x);
                s.take_yaw_set = true;
                s.boom_lift = std::clamp(std::atan2(d.z, across), kBoomLowest, kBoomHighest);
                s.boom_length = far;
                const float down = std::clamp(-std::asin(std::clamp(forward.z, -1.0f, 1.0f)), -kTakeDownMost, kTakeDownMost);
                s.take_drop = across * std::tan(down) - d.z;
                s.take_ease = ticks_for(kTakeEaseTicks);
            }
        }
    }
    s.take_picture = false;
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
    // The ride's turn as the player's own (about the world's up: a moby's heading; not on a planetoid's).
    if (fr.u.z > 0.95f) s.boom_turn += ride;
    if (s.boom_fresh) {
        s.boom_yaw = s.take_yaw_set ? s.take_yaw : game_yaw;
        s.take_yaw_set = false;
    } else {
        s.boom_yaw += s.boom_turn;
        // OpenRAC's own mouse and gyro turn the game's orbit too, inside the tick, by the turn the
        // mod reads for itself: that much of it is no jump of the game's (a fast flick of the mouse,
        // past kAutoJump in a tick, was taken for one, and the boom given the turn twice). The turn
        // read for the tick just run, or this one's (the gyro's, where it is read off the camera).
        const float turned = wrap_pi(game_yaw - (s.boom_yaw_written + s.boom_turn));
        // Whether OpenRAC's own mouse turns the eye as well, seen in a tick the mouse alone turned
        // (the boom's write just before it): it did by that turn, or it did not turn at all.
        if (const float m = s.mouse_turn_before; std::fabs(m) > kMouseSeen && s.builtin_turn_before == m && s.boom_wrote + 1 == s.frame_no) {
            if (std::fabs(wrap_pi(turned - m)) < 0.25f * std::fabs(m)) s.builtin_mouse = true;
            else if (std::fabs(turned) < 0.25f * std::fabs(m)) s.builtin_mouse = false;
        }
        float jump = std::fabs(turned);
        for (const float own : {s.builtin_turn_before, s.builtin_turn}) jump = std::fmin(jump, std::fabs(wrap_pi(turned - own)));
        if (jump > per_tick(kAutoJump) && s.fp_grace == 0 && s.last_want >= kStuckLength) {
            s.boom_yaw = game_yaw;
        }
    }
    s.boom_fresh = false;
    s.boom_turn = 0.0f;
    // OpenRAC's own mouse turns the eye's two offsets about up once more this tick, after the camera's
    // stick read (port_look.ipp) and so after this write: by the mouse's turn, which the boom has
    // already. Written whole, the picture showed that turn twice until the next write took the second
    // away: a turn one tick ahead while the mouse moved, and a step back by the last tick's turn when
    // it stopped (a slam of the mouse and a stop: 8.6 degrees back after 100 pixels in a tick). So
    // the offsets are written that turn short, and OpenRAC's turn ends on the boom's heading. Where
    // OpenRAC's mouse leaves the eye alone (builtin_mouse, above), written whole.
    const float ahead = s.builtin_mouse ? s.mouse_turn : 0.0f;
    s.boom_yaw_written = s.boom_yaw - ahead;
    s.boom_heading = fr.to_world({std::cos(s.boom_yaw), std::sin(s.boom_yaw), 0.0f});
    s.boom_heading_written = fr.to_world({std::cos(s.boom_yaw_written), std::sin(s.boom_yaw_written), 0.0f});
    const float hx = std::cos(s.boom_yaw), hy = std::sin(s.boom_yaw);
    const V3 dir = fr.to_world({std::cos(s.boom_lift) * hx, std::cos(s.boom_lift) * hy, std::sin(s.boom_lift)});
    float distance = memory.read<float>(state + kStateDistance);
    if (!(distance > 0.5f && distance < 50.0f)) distance = std::fmax(s.boom_length, 1.0f);
    if (s.distance_style == 0) distance = kDeadlockedDistance;  // Deadlocked's boom, wherever he is
    if (g_bot.bot != 0) distance = kBotBoom;
    if (s.robot_snap) {
        s.boom_length = distance;
        s.robot_snap = false;
    }
    const float height = g_bot.bot != 0 ? kBotHang : kHangHeight;
    const V3 pivot = read_v3(memory, state + kStatePivot);
    // The eye hangs from Ratchet himself, as Deadlocked's does (hero_eye_update: his place + up x the
    // eye height; rac4-camera-review.md 1.4, R2): welded to him across, only its height sprung. Not
    // from the game's pivot (+0xC0): that lags him by its springs, and after a jump up onto something
    // (Oozla's tractor-beam platforms) it stayed at the ground he left, the eye under the floor he
    // stood on, every sweep from there meeting that floor's underside. In a jump the eye is held
    // level (its height less the height he has gained) while he is under kJumpHold over where he left
    // the ground, so it does not bob with each jump; then let go. On a platform he is carried, and so
    // is the eye. Then put only as far up from his chest as there is room under a ceiling or a
    // branch, eased back out (all or nothing, it flicked between the two under trees and in hallways:
    // the shake).
    const V3 hero_at = body_position(memory);
    {
        float target = height;
        if (memory.read<std::int32_t>(kHeroGroup) == 4) {  // a jump
            if (!s.eye_jump) {
                s.eye_jump = true;
                s.eye_let_go = false;
                s.eye_onto = false;
                s.eye_takeoff = hero_at;
                s.eye_held = height;
            }
            const float gained = vec::dot(vec::sub(hero_at, s.eye_takeoff), fr.u);
            if (gained >= kJumpHold) s.eye_let_go = true;
            if (!s.eye_let_go) {
                // Held still in the world: what he rose over the takeoff this tick comes off the eye's
                // height over him, so the spring has only the rest to do (the let-go, the landing).
                // Chasing a target that moved with him every tick, the spring rose with him 1.4 and
                // sank a unit under the takeoff before he landed: the camera bobbed on every jump.
                // Never under kEyeHeldLowest over his feet, though (Deadlocked's goes to 1.5 under
                // them): a jump (1.05 high) is held level all the way, a double jump (2.6) to 1.6;
                // higher, the eye goes up with him. Under his feet it was beside or inside whatever he
                // went up onto (Oozla's platforms, 3 up), lifted out at touchdown in a tick.
                const float held = std::fmax(kEyeHeldLowest, height - std::fmax(0.0f, gained));
                s.eye_h += held - s.eye_held;
                s.eye_held = held;
                target = held;
            }
        } else {
            s.eye_jump = false;
            s.eye_onto = false;
        }
        // approach_eased: speeding up by the ramp a tick to kEyeTop, slowing by the same into it.
        const float ramp = per_tick2((!s.eye_jump || s.eye_onto) && s.eye_h < target ? kEyeRamp * kEyeLandRamp : kEyeRamp);
        const float left = target - s.eye_h;
        const float most = std::fmin(per_tick(kEyeTop), std::sqrt(2.0f * ramp * std::fabs(left)));
        const float want_v = left >= 0.0f ? most : -most;
        s.eye_v += std::clamp(want_v - s.eye_v, -ramp, ramp);
        if (std::fabs(left) <= std::fabs(s.eye_v) || std::fabs(left) < 1e-4f) {
            s.eye_h = target;
            s.eye_v = 0.0f;
        } else {
            s.eye_h += s.eye_v;
        }
    }
    V3 anchor = vec::add(hero_at, vec::mul(fr.u, s.eye_h));
    // Up Your Arsenal's ceiling test for its eye (docs/notes/rac3-camera-review.md 3a): a 0.4 sphere
    // swept from his chest (0.7 over his feet) up to the hang point; anything over or beside his head
    // (a roof, a branch, the top of a wall just taller than him) brings the hang point down under it.
    // (The game's own clearance point looks only straight up, along a line.)
    // His chest from his own place (+0x80), which moves smoothly. The game camera's feet (+0x60) keep
    // the ground he left until he lands: jumping up a ledge they stayed below its top, the sweep
    // started inside it, took the ledge for a ceiling and dropped the eye 1.3 in a tick, then threw
    // it up 1.0 when the feet caught up (Barlow's doorway).
    const V3 chest = vec::add(body_position(memory), vec::mul(fr.u, kChestHeight));
    // The moby he stands on (or left in a jump, for a while: s.ground_moby) is as solid to the
    // camera's sweeps as the level is. Siberius's convoy ships carry him in their holds, walls, floor
    // and roof all the ship's; passed over as the other mobys are, the camera went out through the
    // hold's walls and floor.
    const gaddr under_now = memory.read<gaddr>(kHero + 0x33C);
    const gaddr solid = g_bot.bot != 0 ? 0 : in_ram(under_now) ? under_now : s.ground_moby;
    LineHit hit;
    const float pv[3] = {chest.x, chest.y, chest.z}, av[3] = {anchor.x, anchor.y, anchor.z};
    const V3 up{anchor.x - chest.x, anchor.y - chest.y, anchor.z - chest.z};
    const float up_len = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
    float room = 1.0f;
    const std::uint32_t sweep_mask = memory.read<std::uint32_t>(level0_global(mod, kCamPointMask));
    float frac = 1.0f;
    if (up_len > 1e-3f && sphere_sweep(mod, memory, chest, anchor, kHangRadius, sweep_mask, frac, solid)) {
        // (sphere_sweep says the sweep ran; frac 1 is nothing met: then all the room, no margin.
        // The margin taken off every tick sank the hang point 0.34 in the open.)
        room = frac < 1.0f ? std::clamp(frac - 0.02f / up_len, 0.0f, 1.0f) : 1.0f;
    } else if (up_len > 1e-3f && level_line(mod, memory, pv, av, hit) && hit.hit) {
        const float to_hit = std::sqrt((hit.point[0] - pv[0]) * (hit.point[0] - pv[0]) + (hit.point[1] - pv[1]) * (hit.point[1] - pv[1])
                                       + (hit.point[2] - pv[2]) * (hit.point[2] - pv[2]));
        room = std::clamp((to_hit - 0.3f) / up_len, 0.0f, 1.0f);
    }
    // Deadlocked's guard reaches mobys too (its mask 0x10004), where the sphere passes them: held low
    // through a jump up onto a platform, the eye stays over its top, not inside it.
    // (The game's line passes his own moby; Clank on his back is passed here too. Not level_line's
    // "on him" by distance: a platform under him may have its middle that near.)
    if (s.eye_h < kEyeGuardBelow && up_len > 1e-3f) {
        float from_at[3] = {pv[0], pv[1], pv[2]};
        LineHit m;
        for (int tries = 0; tries < 3 && game_line(mod, memory, from_at, av, m) && m.hit && in_ram(m.moby); ++tries) {
            if (memory.read<std::int16_t>(m.moby + kMobyClass) == kClankOnBack) {
                for (int k = 0; k < 3; ++k) from_at[k] = m.point[k] + (av[k] - pv[k]) / up_len * 0.05f;
                continue;
            }
            const float to_hit = std::sqrt((m.point[0] - pv[0]) * (m.point[0] - pv[0]) + (m.point[1] - pv[1]) * (m.point[1] - pv[1])
                                           + (m.point[2] - pv[2]) * (m.point[2] - pv[2]));
            room = std::fmin(room, std::clamp((to_hit - kHangRadius) / up_len, 0.0f, 1.0f));
            break;
        }
    }
    if (vec::dot(up, fr.u) < 0.0f) {
        // The eye under his chest (held through a jump up onto something): a floor under him stops it
        // at once (eased, as a roof is, it lagged inside an Oozla platform's top at touchdown and the
        // boom from there snapped to its shortest), and the hold lets go: he is going up onto it, not
        // back to where he left, so the eye comes up now (as quickly as on landing), not after.
        if (room < 1.0f && s.eye_jump) {
            s.eye_let_go = true;
            s.eye_onto = true;
        }
        anchor = {chest.x + up.x * room, chest.y + up.y * room, chest.z + up.z * room};
    } else if (room < s.anchor_room) {
        // Down: at once if the point is through the ceiling by much, else quickly.
        if (room < s.anchor_room - 0.9f) s.anchor_room = room;  // a teleport's
        else s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(g_tick / 60.0f) / kRoomInSeconds));
    } else {
        s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(g_tick / 60.0f) / kAnchorOutSeconds));
    }
    if (vec::dot(up, fr.u) >= 0.0f) anchor = {chest.x + up.x * s.anchor_room, chest.y + up.y * s.anchor_room, chest.z + up.z * s.anchor_room};
    // Coming in close (by last tick's length): toward his eyes, eased and rate-limited, never lower
    // than his eyes (a roof may have brought it down further already).
    {
        const float L = s.boom_length;  // (the boom's own by here)
        const float t = std::clamp((kCloseFrom - L) / (kCloseFrom - kCloseTo), 0.0f, 1.0f);
        const float want_drop = (kHangHeight - kCloseEye) * t * t * (3.0f - 2.0f * t);
        s.close_drop += std::clamp(want_drop - s.close_drop, -per_tick(kCloseRate), per_tick(kCloseRate));
        const float over_eye = vec::dot(vec::sub(anchor, body_position(memory)), fr.u) - kCloseEye;
        const float drop = std::clamp(s.close_drop, 0.0f, std::fmax(over_eye, 0.0f));
        anchor = vec::sub(anchor, vec::mul(fr.u, drop));
    }
    // Landed on something higher than he left (a jump up onto an Oozla platform), the eye still
    // coming up from where the jump held it: the length is found from where the eye is going (its
    // height over him, under any roof) and the camera hangs from where it is, so it rises into place
    // at the length it will keep, as Deadlocked's does. From the low eye every rule rightly found no
    // room for a look up (the platform's top, by the sweep and by the moby rules alike), took the
    // boom all the way in, and let it back out only once the eye was up: a dive and a slow return.
    // Only where the camera's way down from there to here is clear (a line straight down: else the
    // camera would be inside something, and the length is found from the eye where it is).
    const V3 cam_anchor = anchor;
    const bool stands_on_moby = g_bot.bot == 0 && in_ram(memory.read<gaddr>(kHero + 0x33C));  // (Ratchet, not a bot he steers)
    V3 probe = anchor;
    bool rising_onto = false;
    if (stands_on_moby && s.eye_h < kHangHeight - kSettleGap) {
        const float drop = std::clamp(s.close_drop, 0.0f, kHangHeight - kCloseEye);
        const float raise = vec::dot(hero_at, fr.u) + kHangHeight - drop - vec::dot(anchor, fr.u);
        if (raise > 0.05f) {
            const V3 top = vec::add(anchor, vec::mul(fr.u, raise));
            float f = 1.0f;
            if (sphere_sweep(mod, memory, anchor, top, kHangRadius, sweep_mask, f, solid)) {
                const float k = f < 1.0f ? std::fmax(0.0f, f - 0.02f / raise) : 1.0f;
                probe = vec::add(anchor, vec::mul(fr.u, raise * k));
                rising_onto = k > 0.0f;
            }
        }
    }
    float want = distance;
    for (int pass = rising_onto ? 0 : 1; pass < 2; ++pass) {
        anchor = pass == 0 ? probe : cam_anchor;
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
        want = distance;
        s.boom_inside = 1e9f;
        bool swept = false;
        {
            // The arm: a sphere along the boom (Up Your Arsenal's 0.4 hang guard and its arm sweep),
            // and the middle line only to tell whether the camera is behind a face already.
            const float far = distance + 0.1f;
            float frac = 1.0f;
            const V3 end{anchor.x + dir.x * far, anchor.y + dir.y * far, anchor.z + dir.z * far};
            const bool ok = sphere_sweep(mod, memory, anchor, end, kArmRadius, sweep_mask, frac, solid);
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
        s.last_want = want;
        want = std::clamp(want, kBoomMin, distance);
        // Mobys (crates, enemies, platforms, a ship overhead): Deadlocked's rule (fps_cam_place;
        // rac4-camera-review.md 1.5 step 4, R5): the boom passes through them, unless the camera already
        // touches one (a 0.51 moby query round where it is now): then the moby the line meets shortens it,
        // 0.5 short of it. So a crate or an enemy crossing the line, or a platform's thin floor, never
        // yanks it in. The moby he stands on is his floor where the boom meets it under his feet (a
        // platform, Joba's arena drum): the camera slides along it toward him as along the ground, never
        // through it (the eye starts over it: it hangs from him); its rails and frame over his feet are
        // passed.
        {
            const float a0[3] = {anchor.x, anchor.y, anchor.z};
            const float end[3] = {anchor.x + dir.x * want, anchor.y + dir.y * want, anchor.z + dir.z * want};
            if (const gaddr under = memory.read<gaddr>(kHero + 0x33C); in_ram(under)) {
                s.ground_moby = under;
                s.ground_moby_ticks = ticks_for(120);
            } else if (s.ground_moby_ticks > 0 && --s.ground_moby_ticks == 0) {
                s.ground_moby = 0;
            }
            LineHit in;
            if (level_line(mod, memory, a0, end, in, true) && in.hit && in.moby != 0) {
                const float e = (in.point[0] - a0[0]) * dir.x + (in.point[1] - a0[1]) * dir.y + (in.point[2] - a0[2]) * dir.z;
                const V3 met{in.point[0], in.point[1], in.point[2]};
                const float met_h = vec::dot(vec::sub(met, hero_at), fr.u);
                if (in.moby == s.ground_moby) {
                    // His floor where the boom meets it under his feet, or anywhere it faces up at him
                    // and the eye (Joba's drum curves up round him: met 0.4 to 1.5 over his feet, its
                    // floor was passed and the camera went under it for a moment). Its rails, posts
                    // and the undersides of its frames face across or down: passed.
                    const V3 n{in.normal[0], in.normal[1], in.normal[2]};
                    const bool faces_him = vec::dot(n, fr.u) > kFloorFacing && vec::dot(n, dir) < 0.0f;
                    if (met_h < kFloorMet || faces_him) {  // his floor: the camera slides along it, as along the ground
                        want = std::fmin(want, e - kMobyRoom);
                        s.boom_inside = std::fmin(s.boom_inside, e);
                    }
                } else if (moby_touching(mod, memory, read_v3(memory, camera + kCamEye), kMobyTouch, s.ground_moby)) {
                    want = std::fmin(want, e - kMobyRoom);
                }
                want = std::fmax(want, kBoomMin);
            }
        }
        // The top of the moby he stands on is a floor past its rim too (Oozla's tractor-beam platforms, a
        // lift, a crate): the camera, looking up, slides in toward him as over open ground, instead of
        // hanging out at its length under the rim until the boom met the top and it jumped in by
        // meters (and back out a degree lower). Kept through a jump from it while he is over it; eased
        // in, not at once (past the rim there is no face to be seen through; landing on one while
        // looking up, the camera comes up smoothly). Where the boom meets the top itself, the floor
        // rule above holds it as before.
        {
            const float feet_h = vec::dot(hero_at, fr.u);
            if (stands_on_moby) {
                s.plat_floor = true;
                s.plat_floor_h = feet_h;
            } else if (!(s.plat_floor && memory.read<std::int32_t>(kHeroGroup) == 4 && feet_h > s.plat_floor_h - kPlatFloorBelow)) {
                s.plat_floor = false;
            }
            const float sink = -vec::dot(dir, fr.u);  // how steeply the boom goes down from the eye
            // (Not from an eye under the top, still coming up after a jump onto it: no floor to measure.)
            if (s.plat_floor && sink > 0.05f && vec::dot(anchor, fr.u) > s.plat_floor_h) {
                const float e = (vec::dot(anchor, fr.u) - s.plat_floor_h) / sink;
                const float plat_want = std::fmax(e - kMobyRoom, kBoomMin);
                want = std::fmin(want, plat_want);
            }
        }
        // The nearest the way has been over the last half second: the length goes out only to that
        // (a side line grazing a floor or a wall comes and goes as he moves; going out each time it
        // went and in each time it came back was the shake).
        if (pass == 0) {
            // The camera's way from where the length was found down to where it will hang: clear at
            // this tick's length and at the one it goes to.
            bool clear = true;
            for (const float L : {std::fmax(s.boom_length, kBoomMin), want}) {
                const V3 hi = vec::add(probe, vec::mul(dir, L)), lo = vec::add(cam_anchor, vec::mul(dir, L));
                const float h3[3] = {hi.x, hi.y, hi.z}, l3[3] = {lo.x, lo.y, lo.z};
                LineHit down;
                if (!game_line(mod, memory, h3, l3, down) || down.hit) clear = false;
            }
            if (clear) {
                break;
            }
        }
    }
    anchor = cam_anchor;
    s.want_ring[s.want_at] = want;
    const int want_hold = ticks_for(kWantHold);  // (the ring's first want_hold: half a second)
    s.want_at = (s.want_at + 1) % want_hold;
    const float held = *std::min_element(s.want_ring, s.want_ring + want_hold);
    want = std::fmin(want, held);
    // In at once; out only once the way has been clear a moment and by more than a little, then
    // eased (a length that goes in and out by a hair each tick is the shake).
    if (want < s.boom_length - 0.05f) {
        // In: at once only if the camera would be behind a level face (seen through it); else
        // quickly but smoothly, so a ledge or a pillar passing does not jerk it.
        // A wall come at steadily (backing into it) is followed as it is: eased, the length lagged it
        // by half a unit, crossed the face and snapped the rest each few ticks (a staircase).
        if (s.boom_length > s.boom_inside || s.boom_length - want <= per_tick(kBoomFollowIn)) s.boom_length = want;
        else s.boom_length += (want - s.boom_length) * (1.0f - std::exp(-(g_tick / 60.0f) / kBoomInSeconds));
        s.boom_clear = 0;
        s.boom_speed = 0.0f;
    } else if (want > s.boom_length + (s.boom_speed > 0.0f ? 0.0f : kBoomSlack)) {
        // Out, once clear a moment; an ease under way goes on until it arrives.
        if (s.boom_speed > 0.0f || ++s.boom_clear >= ticks_for(kBoomClearTicks)) {
            const float left = want - s.boom_length;
            // Up Your Arsenal's (fps_cam_place, approach_eased; NTSC): from rest, speeding up by
            // kEaseAccel a tick to kEaseTop, slowing by the same into the length.
            float v = std::fmin(s.boom_speed + per_tick2(kEaseAccel), per_tick(kEaseTop));
            v = std::fmin(v, std::sqrt(2.0f * per_tick2(kEaseAccel) * left));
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
        const float e = static_cast<float>(s.fp_ease) / static_cast<float>(ticks_for(kAimEaseTicks)), k = e * e * (3.0f - 2.0f * e);
        s.boom_length = std::fmin(s.boom_length, s.fp_ease_from + (kBoomMin - s.fp_ease_from) * k);
        s.boom_speed = 0.0f;
        const V3 feet = read_v3(memory, state + kStateFeet);
        const float above = vec::dot(vec::sub(anchor, feet), fr.u) - kAimEaseEye;
        if (above > 0.0f) anchor = vec::sub(anchor, vec::mul(fr.u, above * k));
    }
    // The Hypnomatic's robot aiming (Aim held: the game's own look would stand it still and take the
    // camera): the camera eased in over it to kRobotAimLength and as quickly back out, walking and the
    // crosshair kept. The length shown, under the boom's: walls still win.
    // Aim on a body the mod's camera follows that has no look of its own (the robot, a bot): the boom
    // eased in over its shoulder.
    const bool zoom_wanted = (memory.read<std::uint8_t>(kHeroForm) == kRobotForm && s.aim_held) || (g_bot.bot != 0 && g_bot.aim);
    s.robot_zoom = std::clamp(s.robot_zoom + (zoom_wanted ? 1.0f : -1.0f) * g_tick / kRobotZoomTicks, 0.0f, 1.0f);
    const float zk = s.robot_zoom * s.robot_zoom * (3.0f - 2.0f * s.robot_zoom);
    const float zoom_to = g_bot.bot != 0 ? kBotAimBoom : kRobotAimLength;
    const float shown = s.boom_length + (std::fmin(zoom_to, s.boom_length) - s.boom_length) * zk;
    if (g_bot.bot != 0) {
        fade_hero(mod, memory, 0x80);  // (Ratchet is not where the boom is)
    } else {
        const float t = std::clamp((shown - kFadeNear) / (kFadeFar - kFadeNear), 0.0f, 1.0f);
        fade_hero(mod, memory, kFadeAlpha + static_cast<int>(std::lround(t * (0x80 - kFadeAlpha))));
    }
    const V3 v{dir.x * shown, dir.y * shown, dir.z * shown};
    memory.write<float>(state + kStateHeight, kHangHeight);
    memory.write<float>(state + kStateHeightNow, kHangHeight);
    memory.write<float>(state + kStateHeightVel, 0.0f);
    // Camera Position: Going Commando's own looks 6.3 degrees down at its length (its look point 0.5
    // under its eye at 4.65), the same angle however far the boom is in.
    float look_drop = s.distance_style == 1 ? shown * kStandardLookDown : 0.0f;
    if (s.take_ease > 0) {
        const float e = static_cast<float>(s.take_ease--) / static_cast<float>(ticks_for(kTakeEaseTicks));
        look_drop += (s.take_drop - look_drop) * e * e * (3.0f - 2.0f * e);
    }
    align_view(memory, state, fr.u, anchor, height, look_drop);
    // (Short of OpenRAC's own mouse turn to come, above: the same boom turned back about up by it.)
    V3 w = v;
    if (ahead != 0.0f) {
        const V3 l = fr.to_local(v);
        const float c = std::cos(-ahead), sn = std::sin(-ahead);
        w = fr.to_world({l.x * c - l.y * sn, l.x * sn + l.y * c, l.z});
    }
    write_v3(memory, state + kStateOrbits[0], w);
    write_v3(memory, state + kStateOrbits[1], w);
    write_v3(memory, state + kStateEyes[0], {pivot.x + w.x, pivot.y + w.y, pivot.z + w.z});
    write_v3(memory, state + kStateEyes[1], {pivot.x + w.x, pivot.y + w.y, pivot.z + w.z});
    // Where the picture is drawn from (the active camera's eye, g_camera_eye_state, after the game's
    // blend between cameras) against where the boom put the camera the tick before. Taking over the
    // Hypnomatic's robot, the game eases the picture from its takeover shot (looking down from high
    // over the robot) to the follow camera over a second: the robot's crosshair, in the middle of the
    // picture, waits for the two to meet (aim.ipp), else it looked to rise up the robot as it eased.
    // The ease is in the picture's turn as well: its eye was the boom's at once, its view still the
    // takeover shot's, looking down at the robot. So its forward (the active camera's matrix) against
    // the follow camera's from the same tick too.
    if (s.eye_written_ok) {
        s.picture_off = length(vec::sub(read_v3(memory, boot_global(mod, kDrawnEye)), s.eye_written));
        const V3 drawn = unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0}), view = unit(read_v3(memory, camera), {0, 0, 0});
        s.picture_turn = std::acos(std::clamp(vec::dot(drawn, view), -1.0f, 1.0f));
    }
    s.eye_written = {anchor.x + v.x, anchor.y + v.y, anchor.z + v.z};  // (where the picture's eye is to be, OpenRAC's turn made)
    s.eye_written_ok = true;
    write_v3(memory, camera + kCamEye, {anchor.x + w.x, anchor.y + w.y, anchor.z + w.z});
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
