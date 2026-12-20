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
// A steered bot on a planetoid: the planet's up where the bot is. The game's camera keeps the up of where Ratchet
// stands (cam_update_follow_hero springs it to his gravity), and the bot's view, turned and hung about that up, leaned
// into the planet the farther round it went; and the game builds its picture about that up too (the look point's
// height along it, the rows crossed with it: cam_follow_update_orientation, rac2-decomp L00_004224D0.c), so with the
// boom's turned, the eye sank into the ground 76 degrees round and the picture turned over past 90 (the user's
// playtest of 0.4.3 on the Jamming Array, 2026-12-19; bot_planet.py). It is written into the camera's up for the game
// too (bot_up_to_camera). (The planet's center: the hero's copy, hero+0xB0, set at his init, gravity_center.)
bool bot_planet_up(const openrac::Memory& memory, V3& up) {
    if (g_bot.bot == 0 || memory.read<std::uint8_t>(kHeroGravityMode) != 2) return false;
    const V3 d = vec::sub(read_v3(memory, g_bot.bot + 0x10), read_v3(memory, kHero + 0xB0));
    const float l = length(d);
    if (!(l > 1.0f && l < 2000.0f)) return false;
    up = V3{d.x / l, d.y / l, d.z / l};
    return true;
}
void bot_up_to_camera(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (V3 u; bot_planet_up(memory, u)) write_v3(memory, camera_slot(mod) + 0x30, u);
}
V3 camera_up(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (V3 b; bot_planet_up(memory, b)) return b;
    const V3 u = read_v3(memory, camera_slot(mod) + 0x30);
    const float l = length(u);
    return l > 0.5f && l < 1.5f ? V3{u.x / l, u.y / l, u.z / l} : V3{0, 0, 1};
}

// The game's camera override slots (docs/notes/rac2-camera-situations-2.md): bosses, arenas,
// zones, vehicles set the follow camera's distance, height and tilt through one of 32 slots of
// 0x40 bytes (the selected one's index at the first address, -1 none), chosen at the start of each
// camera tick. One that makes the shot (a tilt given, the look locked, the stick masked, the camera
// steered each tick) is the game's own framing: the boom stands aside for it. One that only pulls
// the camera back or up for a fight is not: the boom keeps the view, the player's to turn.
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
    // Grelbin's leviathans take a slot of their own while they attack (L19_004160A0: distance 10,
    // height 0.1, tilt 0, the rest the allocator's -1, no flag, no steer): the camera pulled back
    // and down to show the monster, its direction still the player's. Kept by the boom, as
    // Tabora's is.
    const bool look_locked = memory.read<std::uint8_t>(slot + 0x19) != 0, masked = memory.read<std::int16_t>(slot + 0x1A) != 0;
    const bool steered = memory.read<std::uint8_t>(slot + 0x1E) != 0;
    if (level == 19 && !look_locked && !masked && !steered && memory.read<std::uint8_t>(slot + 0x18) == 0
        && memory.read<std::uint8_t>(slot + 0x1F) == 0 && std::fabs(distance - 10.0f) < 0.01f && std::fabs(height - 0.1f) < 0.01f
        && tilt == 0.0f && memory.read<float>(slot + 0x08) < 0.0f) {
        return false;
    }
    // The rest. A boss's slot pulls the camera back and up to show the monster, and may follow him
    // tightly (+0x18), widen the view, or turn the camera toward the monster once the stick has rested
    // two seconds (+0x1F, the timed steer): Oozla's two (L01_003D4270's zone: distance 10, height 3.5,
    // tight, a timed steer; L01_003C09C0: distance 10 or 20, a wider view, a timed steer), Endako's
    // (L03_003F64E8: distance 8, height 3), Siberius's (L07_003F4578: the same), Tabora's leviathans
    // (distance 7, a timed steer). Nothing of the shot is set: the direction is the player's, so the
    // boom keeps the view, and the aim and the crosshair with it (it stood aside for all but the
    // leviathans' until 0.4.3: reported on 0.4.2). What makes the shot the game's own: a tilt given,
    // the look locked (+0x19), the stick masked (+0x1A), the camera steered every tick (+0x1E): the
    // lifts of Smolg, Oozla's launcher corridor, Joba's platform.
    // The game's group fights come under the same rule (class 2329, field_override_update: a box
    // round a fight that takes a slot while Ratchet is in it and its group of enemies lives).
    // Barlow's at the end of its first path pulls the camera 10 back and 5 up, its follow tight, and
    // one of Snivelak's 7 back and 5 up: kept by the boom (it stood aside for the whole fight until
    // 0.4.2: issue #2, which had a rule of its own for them until 0.4.3's made it this one). The rest
    // mask the stick and steer the camera to a side view (Aranos's prison, Snivelak's other two):
    // still the game's.
    return tilt >= 0.0f || look_locked || masked || steered;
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

V3 turned_about(V3 v, V3 u, float yaw) {
    const float c = std::cos(yaw), sn = std::sin(yaw);
    return vec::add(vec::add(vec::mul(v, c), vec::mul(vec::cross(u, v), sn)), vec::mul(u, vec::dot(u, v) * (1.0f - c)));
}

// Turns the follow camera about up by `yaw` (radians), as the Keyboard and mouse mod does in
// Ratchet & Clank: the orbit and its smoothed copy, and the eyes carried round the pivot.
void turn_camera(const openrac::Memory& memory, gaddr camera, float yaw) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (!in_ram(state) || yaw == 0.0f) return;
    s.port_own += yaw;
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
constexpr std::uint32_t kTurnLock = 1;  // of that word: no turn by the stick (nor, where it is set, by OpenRAC's mouse and gyro)
constexpr float kFullTilt = 0.6981318f;  // the game's tilt at a full stick (40 degrees)
constexpr float kTiltDeadZone = 0.3f;

// The game's tilt asked for through its override: `t` of a full stick (-1..1, > 0 the eye high),
// past the stick's dead zone as the game takes the stick's.
void ask_tilt(const openrac::Memory& memory, gaddr state, float t) {
    memory.write<std::uint32_t>(state + kStateTiltMask, memory.read<std::uint32_t>(state + kStateTiltMask) | 2u);
    memory.write<float>(state + kStateTiltOverride,
                        t == 0.0f ? 0.0f : kFullTilt * std::copysign(kTiltDeadZone + (1.0f - kTiltDeadZone) * std::fabs(t), t));
}

// OpenRAC's own mouse and gyro turn the eye's two offsets about up once more in the tick, right after its
// stick read (port_look.ipp) and so after the boom's write: by the turn the boom has already. Written whole,
// the picture showed that turn twice until the next write took the second away: a turn one tick ahead while
// the hand moved, and a step back by the last tick's turn as it stopped (a slam of the mouse and a stop: 8.6
// degrees back after 100 pixels in a tick; the gyro's every unevenness three times over, back and forth). So
// the offsets are written that turn short, and OpenRAC's turn ends on the boom's heading. (Not kept from it
// by the game's own lock on the turn: its frames between ticks, where the player has them, go by that turn.)
//
// Whether it will turn it: not while the right stick is past its dead zone, nor within two ticks of the
// game's own aim (its camera has them then), nor where the level locks the turn; and its gyro "only while
// aiming" by its own rule, L2 or R2 held.
constexpr std::uint32_t kPortAlignedTicks = 2;
bool port_turns() {
    return openrac_input() && !others().steam_deck && !s.raw_look && s.frame_no >= s.aligned_at + kPortAlignedTicks;
}
bool port_gyro_turns() {
    return port_turns() && (g_kbm.gyro == "always" || (g_kbm.gyro == "aiming" && s.raw_strafe));
}
float port_turn_to_come(bool locked) {
    s.port_on = !locked && port_turns();
    s.mouse_left = s.port_on && s.builtin_mouse;
    s.gyro_left = !locked && s.gyro_shared && !s.gyro_alone && port_gyro_turns();
    return (s.mouse_left ? s.mouse_turn : 0.0f) + (s.gyro_left ? s.gyro_turn : 0.0f);
}

// A steered Spiderbot's or Tankbot's view: OpenRAC's mouse and gyro are kept from turning it, and the boom turns by
// the mod's own reading of them, whole. OpenRAC turns its pictures about Ratchet's place: at a tick that is the eye's
// offsets, turned about up, and the boom is written to end where they end; but with its Low-latency mouse camera on,
// the frames it draws between ticks are turned by the motion not yet read about where Ratchet stands (its
// camera_latch.cpp: the pivot is openrac_game_hero_position), and the bot is somewhere else: the eye swung aside
// about Ratchet and came back at each tick, by more the faster the hand and the farther the bot (reported on 0.4.2 as
// a stutter of the bot's camera with the mouse, worse at higher sensitivities). With the game's lock on the turn
// OpenRAC's frames between ticks are the plain ones, eased from tick to tick. (Not where OpenRAC's gyro turns and
// the mod has no reading of its own of it: it is all there is there.)
bool bot_view_locked() {
    return g_bot.bot != 0 && (!port_gyro_turns() || s.gyro_shared);
}

// The turn OpenRAC's mouse and gyro made in the tick just run, as it made it: from the eye's offset as the stick
// read left it (view_hook_after) to where it is now, less the mod's own turn of it since. (The game only moves
// it by its springs then, which the boom stills.) False where that was not seen.
bool port_turned(const openrac::Memory& memory, gaddr state, float& turn) {
    turn = 0.0f;
    if (s.port_eye_state != state || s.port_eye_tick + 1 != s.frame_no) return false;
    const V3 u = s.port_eye_up, now = read_v3(memory, state + kStateOrbits[1]);
    const V3 a = vec::sub(s.port_eye, vec::mul(u, vec::dot(s.port_eye, u))), b = vec::sub(now, vec::mul(u, vec::dot(now, u)));
    if (length(a) < 0.1f || length(b) < 0.1f) return false;
    turn = wrap_pi(std::atan2(vec::dot(u, vec::cross(a, b)), vec::dot(a, b)) - s.port_own);
    return true;
}

// That turn taken over: it is what the picture showed, so the boom goes on from there, and each picture is turned
// by what OpenRAC turned it by, as without the mod. The mouse's is the mod's own reading of it, but for OpenRAC's
// aim sensitivity (its own Aim key held). The gyro's is of the same hand and not of the same moment: a sample or
// two, or a whole tick's (a wireless controller's come in bursts), is in another tick's for one of the two, and with
// the turn left out by the one and taken back by the next, a third of an unevenly read gyro's was lost, and the view
// stepped back and forth. Where the mod reads no gyro at all (Android) it is all there is. Where OpenRAC does not turn
// by the one or the other, the boom's own turn stands and is written whole: the mouse's, seen in a tick of it; the
// gyro's, over a few (the controller read is not OpenRAC's then).
constexpr float kPortSeen = 0.003f;  // radians in a tick: enough to tell whose turn it was
void take_port_turn(float turn) {
    if (!s.port_on) return;
    const float mouse = s.mouse_turn_before, gyro = s.gyro_turn_before;
    if (std::fabs(mouse) > kPortSeen && s.builtin_turn_before == mouse) {
        s.builtin_mouse = std::fabs(turn) > 0.05f * std::fabs(mouse);
        s.port_mouse_share = std::fabs(turn / mouse - g_kbm.aim_sens) < 0.1f * g_kbm.aim_sens ? g_kbm.aim_sens : 1.0f;
        if (!s.builtin_mouse && s.mouse_left) return;
    }
    const float theirs = wrap_pi(turn - (s.mouse_left ? mouse : 0.0f));
    if (s.gyro_alone && std::fabs(gyro) > kPortSeen) {
        s.gyro_seen = std::fabs(theirs - gyro) < 0.25f * std::fabs(gyro) ? s.gyro_seen + 1 : 0;
        if (s.gyro_seen >= 2) {
            s.gyro_alone = false;
            s.gyro_apart = 0.0f;
        }
    } else if (s.gyro_left) {
        s.gyro_most = std::fmax(0.8f * s.gyro_most, std::fmax(std::fabs(theirs), std::fabs(gyro)));
        s.gyro_apart = 0.8f * s.gyro_apart + theirs - gyro;
        if (std::fabs(s.gyro_apart) > 4.0f * s.gyro_most) {
            s.gyro_alone = s.gyro_most > kPortSeen;
            return;
        }
    }
    s.boom_yaw += wrap_pi(turn - s.boom_ahead);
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
constexpr float kLandingStep = 1.0f;     // a step down of his in the tick he lands, at most (more: put somewhere else)
constexpr float kEyeHeldKnee = 0.3f;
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
constexpr gaddr kStateStartBlend = 0x20, kStateStartShare = 0x44;  // f32: the share of it a tick
constexpr gaddr kCamViewBefore = 0x40;                             // vec of a camera: that view before
constexpr gaddr kStateLookHeightNow = 0x24, kStateHeightNow = 0x28, kStateLookHeightVel = 0x2C, kStateHeightVel = 0x30;
constexpr gaddr kStateLookAngle = 0x34, kStateLookAngleVel = 0x38, kStateExtraYaw = 0x48;
constexpr gaddr kStateLookAt = 0xA0;
// The height the game would look at, its spring's target (1.5, or what the level asks for where he is), and
// the share of the way to it that spring takes in a tick from rest (the same on all three discs).
constexpr gaddr kStateLookHeight = 0x110;
constexpr float kLookSpring = 0.004f;
constexpr float kBoomMargin = 0.35f, kBoomMin = 0.25f;
// Where there is little room behind him the camera comes in close, into his head at the closest,
// and he fades (his model, the item in his hand and Clank on his back, by the game's own alpha,
// +0x23 of a moby: 0x80 opaque) from kFadeFar in to kFadeAlpha at kFadeNear, or he would fill the
// picture. (The stock camera stops at 1.5 and lets the walls in.)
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
// The ship at a landing pad (0xD54) and the parts fitted to it (0x10D4-0x10DC): passed by the boom even where
// the camera touches them, as the game's camera passes them (Deadlocked's own rule passes class 0xD54 too:
// rac4-camera-review.md 1.5 step 4). Taken for a moby the camera touched, the hull bobbing just over his head
// at Oozla's pad had the boom dive into his head every few seconds.
bool passed_moby(std::int16_t cls) { return cls == 0xD54 || (cls >= 0x10D4 && cls <= 0x10DC); }
constexpr float kInsideMoby = 0.02f;       // a moby met this near the eye's own point: that point is inside it
constexpr float kTouchMoved = 0.25f;       // a moby's touch holds the boom in till he has moved this far,
constexpr float kTouchTurned = 0.9976f;    // or the boom has turned 4 degrees (cosine)
constexpr float kFloorMet = 0.4f;     // the moby he stands on is his floor where the boom meets it this high (or lower)
constexpr float kFloorFacing = 0.5f;  // or a face of it turned up at him more than this
constexpr int kWantHold = 30;  // ticks the nearest want is held
constexpr int kInWayTicks = 4;  // in the way: in two of the last so many ticks
constexpr float kBoomRecede = 0.35f;  // u a tick: the way out growing by no more than this, what was in it falls back
constexpr float kHangRose = 0.02f;  // the point the boom hangs from this much higher: what was in its way from lower down is not held
constexpr float kAutoJump = 0.5f;  // radians in a tick: a turn this big in one tick is the game's own (a respawn, a door)
constexpr float kGameSet = 0.05f;  // radians: the follow camera's orbit found turned this far off the boom's within the tick
constexpr int kFreshSettle = 8;    // ticks after the boom starts over from the game's camera: a jump of its own is its settling
constexpr float kJumpDrawn = 0.17f;  // radians: the picture this near the way the game turned to is drawn from there
// The boom turned to the game's way by more than this in one tick, the game's picture not taken: the room the old way had
// says nothing of the new one, and the length comes in to what is there at once. Brought in as for a wall come at (seen
// two ticks running, then eased), the eye stood 6 u out, past what stood behind him, for two ticks after a Visibomb's
// flight: the game's own aim (Aim Movement off, pressed as he landed) fired it with him facing 119 degrees from the view,
// and the game set its camera anew behind him as the flight ended, msl 5223 16/11. In 0.4.2 too. Out it eases as ever.
constexpr float kTurnedIn = 0.26f;  // radians
constexpr float kRideTurnMost = 0.15f;  // radians in a tick: a moby turning faster under him is set anew, not ridden
// Hybrid's switch from the game's camera to the boom: the game's look down at his feet eased away over
// this long (its eye and view kept the tick it changes, boom_tick).
constexpr int kTakeEaseTicks = 24;
constexpr float kTakeDownMost = 1.2f;  // radians: the picture's look down taken at most this steep
constexpr float kSteepestLook = 86.0f * kDeg;  // up or down, off his eyes (a little over the steepest they have: kSteepestView)
constexpr float kSteepestView = 0.98f;  // the z of a unit view in first person at its steepest (frame.ipp, view_from_camera)
// The boom the view this many ticks ago (or a place's own camera since, the player's look untouched), and its tilt this
// near the picture's: gone back to over that ease.
constexpr int kTakeLiftTicks = 12;
constexpr float kTakeLiftNear = 10.0f * kDeg;
// A picture taken from under a floor he is over (boom_tick: the eye under his chest), the point stopped at it by more than
// this: its eye slid from the picture's to the boom's.
constexpr float kTakeFloorStep = 0.05f;
// A picture farther than kTakeNear is taken only as a view of him (looking his way across the ground within kTakeAimed,
// and up or down within kTakeTilted of the line to him): a place's own camera, high over a pit as he falls through it
// (Oozla, 32 degrees over him). Another one, a scene's or the place he was put away from, is not.
constexpr float kTakeNear = 12.0f, kTakeFarthest = 30.0f, kTakeAimed = 30.0f * kDeg, kTakeTilted = 45.0f * kDeg;
constexpr float kHangRadius = 0.4f, kArmRadius = 0.35f;  // the sweeps' spheres (UYA: 0.4 and the arm)
constexpr float kChestHeight = 0.7f;  // UYA's ceiling test starts this far over his feet
constexpr float kRoofRadius = 0.15f;  // what a sphere this wide meets on its way up is over him, not beside him
constexpr float kHangPut = 4.0f;      // the hang point this far from him: he was put somewhere else
constexpr float kExtraKept = 0.05f;   // radians: the game's extra yaw this near the boom's, its picture at a put the boom's carried
constexpr float kTakeSteepest = 85.0f * kDeg;  // a picture's lift over or under him taken at most this steep
constexpr float kTakeSideMost = 1.57f;  // radians: a picture's look across off him past this looks on away from him
constexpr float kTakeAcrossLeast = 0.05f;  // a picture's look across under this share of it: straight down or up, no way across
constexpr float kPictureMoved = 3.0f;  // the picture's eye this far from where the boom put it: moved by the game itself
constexpr float kPictureMovedPut = 0.5f;  // and in the half second after he was put somewhere else
constexpr int kPutSettle = 30;           // (ticks)
constexpr float kPressedIn = 1.0f;     // a picture's eye nearer than this to where it hangs, right over or under him: pressed in
constexpr float kAskewNear = 1.5f;     // one this near, at any place across, its look this far off the line to where it hangs: askew
constexpr float kTakeAskew = 20.0f * kDeg;
constexpr float kPassedOver = 0.18f;   // a picture's eye across from him under this share of its height over him: a line to him within 10 degrees of straight
constexpr float kOverRoof = 0.03f;
constexpr float kEaseAccel = 0.00556f, kEaseTop = 0.333f;  // u a tick, a tick; u a tick (UYA NTSC)
constexpr float kBoomRadius = 0.3f;   // the lines round the middle one
constexpr float kBoomSlack = 0.15f;   // out only when the way is clear by more than this
constexpr float kBoomInSeconds = 0.08f;  // in, smoothly, when nothing is in front of it yet
constexpr float kBoomFollowIn = 0.25f;   // in by no more than this a tick: followed as it is
constexpr float kComingIn = 0.002f;      // the way in shorter than the tick before's by this, two ticks running: coming in
// Coming in close: the hang point eased down from over his head (kHangHeight) toward his eyes
// (kCloseEye, the first-person eye's height) as the boom shortens from kCloseFrom to kCloseTo, at
// most kCloseRate a tick, so the camera closes in on him and not on a point over his head.
constexpr float kCloseFrom = 2.5f, kCloseTo = 0.6f, kCloseEye = 1.5f, kCloseRate = 0.04f;
constexpr float kArmMet = 0.05f;  // the way out behind his head met short of the boom by more than this (boom_tick)
float close_share() { return 1.0f - std::pow(0.7f, g_tick); }  // of what is left of that way, in a tick (no step as it arrives)
constexpr int kBoomClearTicks = 6;   // and has been for this long
constexpr int kBoomOutTicks = 40;    // out of first person: on its way out from the first tick, for this long
constexpr float kBoomHighest = 70.0f * kDeg, kBoomLowest = -60.0f * kDeg;  // the camera above / below
constexpr ByDisc kDrawnEye{0x001B5340, 0x001B52C0, 0x001B5340};      // vec: g_camera_eye_state, the picture's eye
constexpr ByDisc kDrawnForward{0x001B5570, 0x001B54F0, 0x001B5570};  // vec: the active camera's matrix row 0, the picture's forward
constexpr float kRobotAimLength = 2.5f;  // the Hypnomatic's robot aiming: the camera this far in
constexpr float kRobotZoomTicks = 9.0f;  // and the ease in or out (0.15 s)
// Aim Movement's ease into first person: this many ticks, the boom in along the view to the shortest,
// its hang point down to the first-person eye's height (the one view_from_camera gives the game).
constexpr int kAimEaseTicks = 10;
constexpr float kAimEaseEye = kCloseEye;
// How far in it is, 0 to 1.
float fp_ease_part() {
    const float e = static_cast<float>(s.fp_ease) / static_cast<float>(ticks_for(kAimEaseTicks));
    return e * e * (3.0f - 2.0f * e);
}

// The held eye's height over him in a jump, `h` the one that keeps it level: never under
// kEyeHeldLowest, the bend round kEyeHeldKnee either side of it (a corner there was a dead stop: the
// eye, brought down with him from a double jump, stood still from one tick to the next).
float held_over(float h) {
    const float in = h - (kEyeHeldLowest - kEyeHeldKnee);
    if (in <= 0.0f) return kEyeHeldLowest;
    return in >= 2.0f * kEyeHeldKnee ? h : kEyeHeldLowest + in * in / (4.0f * kEyeHeldKnee);
}

// The boom's eye put at rest, `h` over the feet of the one it hangs from: standing, the whole way up to
// it free, not in close.
void eye_at(float h) {
    s.eye_h = s.eye_stand = h;
    s.eye_v = 0.0f;
    s.eye_jump = s.eye_let_go = s.eye_onto = false;
    s.eye_short = 0.0f;
    s.close_drop = 0.0f;
    s.ease_off = 0.0f;
    s.anchor_room = 1.0f;
    s.arm_cap = 1e9f;
}

// In the air of a jump: its own states (group 4), and what they lead into until he lands: a glide (its
// last bit down is already his standing state), a fall, the wrench brought down, a throw, a knock. Let
// go at the end of the jump's states, the eye rose to its full height over him in the air, four times
// as quickly as it is let go elsewhere, and came down with him (a hyper-strike swung the camera 2.7 up
// and down; the game's own moves 0.7). Not what has hold of him: a ledge, a swing, a rail, water, death.
constexpr BootData kHeroAirTicks = kHero + 0x34E;  // s16: ticks since he left the ground, 0 on it
bool off_the_ground(const openrac::Memory& memory) { return memory.read<std::int16_t>(kHeroAirTicks) > 0; }
bool in_jump(const openrac::Memory& memory) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    if (group == 4) return true;
    const bool free = (group >= 0 && group <= 2) || (group >= 5 && group <= 8) || group == 10 || group == 12;
    return s.eye_jump && free && off_the_ground(memory);
}


// The world as the boom sees it: a moby the line meets is passed and the line goes on from just
// past it; with `mobys`, only a moby on Ratchet (Clank on his back, his gun) and the camera object are,
// and further out a moby (a crate, the ship) stops it as the level does, so the camera is not put
// inside one for the game to push out again (that pushing shook it).
constexpr float kNearMoby = 2.0f;  // a moby this near Ratchet is on him
// The game's camera object (camera_marker_update in rac2-decomp): an invisible solid thing kept at the
// camera's eye, and at Ratchet's height there as he runs at the camera, so that he cannot run through
// it. Nothing of the level: the mod's lines pass it, and it is not a thing its camera touches. (Until
// 0.4.2 it was taken for Clank on his back: every look down "touched a moby", and one crossing the
// line then shortened the boom; camera_object_away, below, is the rest.)
constexpr std::int16_t kCameraObject = 1007;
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
            || memory.read<std::int16_t>(out.moby + kMobyClass) == kCameraObject;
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
// lowers t_best (start it at 1) on an earlier contact. The test of rac2-sphere-collision.md 7b,
// which matched a brute-force reference there; here a face already touched at t 0 counts only
// when moving into it, and no normal is kept.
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
    // Asked with the sweep's own mask (its collision set, 0x4, and two-sided faces), less the listing bit:
    // asked with 1 alone it went by each moby's other set (the notes' flag table), and a moby the camera's
    // set reaches but that one does not was never left out. The ship at Oozla's pad, its hull bobbing over
    // his head, stopped the arm 0.4 from it every few seconds: the camera dove into his head and crept back.
    const int listed = c.mobys(q, (mask | 0x11) & ~0x40u, hero, 0, R);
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

// Whether the moby `which` is within `r` of `p`: the moby query CollSphere uses (CollLine + 0x2C38), as
// Deadlocked asks it round its camera before letting a moby shorten the boom.
bool moby_touching(const openrac::Mod& mod, const openrac::Memory& memory, V3 p, float r, gaddr which) {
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
        if (m == which) return true;
    }
    return false;
}

// The camera object put out of the way, where the game itself puts it (15, 15, 15), before his update:
// while the mod's camera is the view, and after that (or first person) until the game's camera is clear
// of him. The game's own never comes this near him; the mod's does (a wall behind him, Aim let go), and
// as he turned to run at it the object stood inside him: it threw him 0.6 a tick, up and across the floor.
constexpr float kCameraClear = 1.5f;       // across him, from its middle
// The game deletes the object while a camera other than its follow camera is up (its own aim's, a level's: camera type
// not 0, moby_toggle_effect in rac2-decomp game/0026EA00.c) and makes another as the follow camera returns, the boom
// then at its closest: the new one is looked for every tick. Until 0.4.3 once in 60: for up to a second after the
// game's own aim (Aim Movement off) it stood inside him unseen, and a flip at the camera in Endako's wall-jump
// shaft threw him 14 u up, 0.7 a tick, Hybrid, soak1 9177 20/7.
constexpr std::uint32_t kCameraObjectSeek = 1;  // ticks from one look for it to the next
constexpr gaddr kMobyFlags = 0x34;         // u16 of a moby; 2: the shop's (the other of its class in a level)
void camera_object_away(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (s.boom_owned) s.camera_close = true;
    if (!s.camera_close) return;
    const gaddr camera = find_camera(mod);
    if (camera == 0) return;
    const V3 up = camera_up(mod, memory), him = body_position(memory);
    const auto across = [&](V3 p) {
        const V3 d = vec::sub(p, him);
        return length(vec::sub(d, vec::mul(up, vec::dot(d, up))));
    };
    if (!s.boom_owned && !s.fp_active && across(read_v3(memory, camera + kCamEye)) > kCameraClear) s.camera_close = false;
    const auto it = [&](gaddr m) {
        return moby_live(memory, m) && memory.read<std::int16_t>(m + kMobyClass) == kCameraObject && (memory.read<std::uint16_t>(m + kMobyFlags) & 2) == 0;
    };
    if (!it(s.camera_object)) {
        s.camera_object = 0;
        if (s.frame_no < s.camera_object_seek) return;
        s.camera_object_seek = s.frame_no + kCameraObjectSeek;
        for (const gaddr m : moby_table(mod, memory)) {
            if (it(m)) {
                s.camera_object = m;
                break;
            }
        }
        if (s.camera_object == 0) return;
    }
    if (across(read_v3(memory, s.camera_object + 0x10)) < kCameraClear) write_v3(memory, s.camera_object + 0x10, {15.0f, 15.0f, 15.0f});
}

// Ratchet faded to `alpha` (0x80 his own): his model, his items and what he wears, Clank on his back
// (the pack's second moby).
// While faded it is given every tick, so an item drawn meanwhile fades too. Never faded, nothing is
// written (Standard's every tick; a new level's mobys come with their own).
void fade_hero(const openrac::Mod& mod, const openrac::Memory& memory, int alpha) {
    if (alpha == 0x80 && s.faded == 0x80) return;
    const auto set = [&](gaddr m) {
        if (moby_live(memory, m)) memory.write<std::uint8_t>(m + 0x23, static_cast<std::uint8_t>(alpha));
    };
    set(memory.read<gaddr>(kHeroMoby));
    // His item slots (hero +0x1220, seven of 0x50 bytes, each with up to four mobys: an item's and what
    // goes with it): the gun in hand and what he wears.
    for (gaddr i = 0; i < 7; ++i) {
        for (gaddr k = 0; k < 4; ++k) set(memory.read<gaddr>(kHeroHand + 4 * k + i * 0x50));
    }
    s.faded = alpha;
}

// Boldan's streets (its level, with him under 120): the game pushes its follow camera's eye out of whatever is
// within 0.3 of it, up to three times (cam_follow_move_eye, the same on all three discs). How far it will push
// an eye at `eye`, by its own test.
constexpr int kBoldan = 13;
constexpr float kStreetsUnder = 120.0f, kStreetsRoom = 0.3f;
constexpr std::uint32_t kEyePushMask = 54;
constexpr gaddr kCollPush = 0x30;  // vec of the collision block: where the sphere last asked about is pushed to
V3 street_push(const openrac::Mod& mod, const openrac::Memory& memory, V3 eye) {
    const V3 none{0.0f, 0.0f, 0.0f};
    if (mod.play_status().level != kBoldan) return none;
    const gaddr him = memory.read<gaddr>(kHeroMoby);
    Coll c;
    if (!in_ram(him) || !(memory.read<float>(him + 0x18) < kStreetsUnder) || !coll_for_level(mod, memory, c)) return none;
    openrac::StackFrame frame(mod, 0x10);
    const gaddr q = frame.address();
    V3 at = eye;
    for (int i = 0; i < 3; ++i) {
        for (float v : {at.x, at.y, at.z}) {
            if (!(v - kStreetsRoom > 0.0f && v + kStreetsRoom < 1024.0f)) return none;
        }
        write_v3(memory, q, at);
        memory.write<float>(q + 12, 1.0f);
        if (c.sphere(q, kEyePushMask, 0, kStreetsRoom) == 0) break;
        at = read_v3(memory, c.block + kCollPush);
    }
    return vec::sub(at, eye);
}

// Where the boom looks, as it last put the camera. Not read back off the game's view: that trails the boom's
// height by a hair, and a hair at the boom's shortest is half a degree (first person began, and left the
// view, that much lower at each Aim).
V3 boom_look() {
    const Frame fr = frame_about(s.boom_up);
    const float lift = s.boom_lift + s.over_shown, across = std::cos(lift), yaw = s.boom_yaw + s.boom_extra;
    return unit(fr.to_world({-across * std::cos(yaw), -across * std::sin(yaw), -std::sin(lift) - s.boom_drop}), {0, 0, 0});
}

// The follow camera's stick read (rac2.camera.follow.read_stick; OpenRAC 1.2.0 on): inside the
// camera's tick, after Ratchet has moved and the camera has set its points from him, before it turns,
// moves its eye and builds its view (cam_follow_run_frame, rac2-decomp L00_00426340.c:160-171). The
// points align_view put where he would be a tick on are put where he is: the view built this tick
// then looks along the boom exactly, from where the boom hangs. (Pressed against something, Oozla's
// tall platforms, his steps come and go and that guess missed him by up to 0.3: close in, the view
// turned 10-14 degrees back and forth every few ticks.) On a build without it, align_view's guess stands.
void view_hook_after(std::uint32_t camera) {
    // (Only in the tick after one the boom wrote the camera in: on_frame, where it writes, follows each tick.)
    if (s.view_state == 0 || s.view_tick != static_cast<long long>(s.frame_no) || !s.boom_owned) return;
    const auto memory = s.mod->memory();
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (state != s.view_state) return;  // another camera than the boom's
    bot_up_to_camera(*s.mod, memory);  // (before the game builds its picture about its up)
    // Set anew by the game in this very tick, the boom's mark gone from it (cam_follow_init): he was put somewhere
    // else, back at a checkpoint after a fall out of the level. The picture is the game's own, behind him where he is
    // now, and the boom goes on from it. (Written over as below, its eye hung where he had been: one picture of
    // nothing, a hundred units off, and the view then left looking down at him as he fell.)
    // (Only where he was put somewhere: the game sets its follow camera anew where he stands too. As he landed in a
    // crouch from a double jump on Aranos's first lift, the lift starting under him in that tick, the rows it left
    // looked along its fresh state's way from the boom's eye, 89 degrees off the view, for a tick, and the boom, taking
    // that picture, turned back over a third of a second: soak7 10107 0/7. In 0.4.2 too. Which of the game's paths set
    // it anew there is not found: not its aim's (below), and neither a tap of Crouch nor the lift's start alone does
    // it. The boom's mark put back, the view is the boom's as in any tick.)
    if (memory.read<std::int16_t>(state + kStateNoSweep) == 0 && g_bot.bot == 0 && s.remote_grace == 0) {
        const bool put = s.boom_body_tick < 0 || length(vec::sub(body_position(memory), s.boom_body)) > kHangPut
                         || static_cast<long long>(s.frame_no) <= s.put_tick + ticks_for(kPutSettle);
        // (Its own aim let go as a tap is the game's look ahead of him: with the view 80 degrees or more round from
        // his back it sets its camera anew behind him (cam_check_trigger_hit, rac2-decomp L00_00426C78-g8.c:95), and
        // that picture is the boom's to take as ever, boom_tick's `looked`. Written over here, the tap showed the old
        // view from the game's length for a tick and then cut to the boom's own length and tilt, tried 2026-12-18.)
        const bool tapped = s.looking_at == static_cast<long long>(s.frame_no);
        if (put || tapped) {
            s.view_anew = static_cast<long long>(s.frame_no);
            return;
        }
        memory.write<std::int16_t>(state + kStateNoSweep, 1);
    }
    // A steered bot: the game's look point and heights are Ratchet's camera's; the view is to look
    // at the bot, from the bot's height (written here, just before the game's eye springs, which
    // otherwise pull the height up toward Ratchet's within the tick).
    if (g_bot.bot != 0) {
        write_v3(memory, state + kStateLookAt, body_position(memory));
        memory.write<float>(state + kStateHeight, kBotHang);
        memory.write<float>(state + kStateHeightNow, kBotHang);
        memory.write<float>(state + kStateHeightVel, 0.0f);
    }
    // Ratchet's: the height the game hangs its eye by, and its orbit, set anew in its own tick before this: both put back
    // to the boom's. (Gliding after a thruster's high jump on Notak, the game's pivot fell 2.9 under his feet for two
    // ticks; it hung its eye from there and drew it 2.9 lower and 1.3 further off. The boom took that picture and went
    // back up 1.65 two ticks on, nk-2047 33/14. Not as he is put somewhere else, nor in the half second after: the game's
    // picture of him there is one the boom may take; nor aiming, just after a bot or a missile, or on a planetoid.)
    else if (std::fabs(memory.read<float>(state + kStateHeightNow) - s.view_added) > 0.01f && s.remote_grace == 0 && s.view_up.z > 0.95f
             && memory.read<std::int32_t>(kHeroState) != kAimState && static_cast<long long>(s.frame_no) > s.put_tick + ticks_for(kPutSettle)
             && !(s.boom_body_tick >= 0 && length(vec::sub(body_position(memory), s.boom_body)) > kHangPut)) {
        memory.write<float>(state + kStateHeight, s.view_added);
        memory.write<float>(state + kStateHeightNow, s.view_added);
        memory.write<float>(state + kStateHeightVel, 0.0f);
        // (The orbit's length and rise put back, its way across left as the game set it: a turn of the game's in the same
        // tick is the put-back's below to find and keep for boom_tick (hook_orbit). Put back whole here, it never saw one.)
        const Frame about = frame_about(s.view_up);
        const V3 w = about.to_local(s.orbit_written);
        const float wa = std::hypot(w.x, w.y);
        for (gaddr off : kStateOrbits) {
            const V3 g = about.to_local(read_v3(memory, state + off));
            const float ga = std::hypot(g.x, g.y);
            write_v3(memory, state + off, about.to_world(ga > 1e-4f ? V3{g.x / ga * wa, g.y / ga * wa, w.z} : w));
        }
    }
    // The height looked at, short of the step the game's spring is about to take from it (align_view's is the
    // last tick's: in the tick the game began to ask for another height, the view dipped by up to a degree, up close).
    const float look = g_bot.bot != 0 ? kBotHang : s.view_look + s.look_step;
    memory.write<float>(state + kStateLookHeightNow, (look - kLookSpring * memory.read<float>(state + kStateLookHeight)) / (1.0f - kLookSpring));
    memory.write<float>(state + kStateLookHeightVel, 0.0f);
    const V3 up = s.view_up;
    // OpenRAC's mouse and gyro, about to turn the eye, by this tick's own report: the boom written short of
    // what they will turn it by and no more. Kept from it for the tick (the game takes its lock off again at
    // the tick's end): a gyro read "only while aiming", by OpenRAC's rule (L2 or R2 held) and not by the mod's
    // (Fire on R2 had the picture shake with the hand); OpenRAC's Reset camera key, whose swing is the
    // boom's own (boom_tick), OpenRAC's given up at the first lock it meets; and a steered bot's view
    // (bot_view_locked).
    bool theirs = false;  // (whether they may turn it: the gyro's samples are not the mod's, nor always read by it)
    {
        const std::uint32_t locks = memory.read<std::uint32_t>(state + kStateTiltMask);
        bool locked = (locks & kTurnLock) != 0;
        if (locked) s.reset_left = 0;
        if (!locked && (s.reset_left > 0 || bot_view_locked() || (s.gyro_unwanted && port_gyro_turns()))) {
            memory.write<std::uint32_t>(state + kStateTiltMask, locks | kTurnLock);
            locked = true;
        }
        const float ahead = port_turn_to_come(locked), back = s.boom_ahead - ahead;
        if (back != 0.0f) {
            const float c = std::cos(back), sn = std::sin(back);
            for (gaddr off : kStateOrbits) turn_about(memory, state + off, {0, 0, 0}, up, c, sn);
            s.boom_yaw_written += back;
            s.boom_heading_written = turned_about(s.boom_heading_written, up, back);
            s.boom_ahead = ahead;
        }
        theirs = ahead != 0.0f || (!locked && port_gyro_turns());
    }
    // The game's orbit set elsewhere in its own tick, both copies at once, with no stick of its turning it (Notak's
    // checkpoint, back from the sea: 17.7 degrees for two ticks, then back): the eye it makes from there, with the
    // boom's look (below), was a picture of neither, 2.1 off the boom's (nkl-1102 25/14). Put back along the boom's
    // way; boom_tick reads the game's as it was set (hook_orbit) and takes it or not as before, and a turn of the
    // game's that it takes is drawn whole a tick later. (Not as he is put somewhere else: the game's picture of him
    // there is one the boom may take; nor aiming, a bot steered or just after a bot or a missile, or on a planetoid.)
    if (g_bot.bot == 0 && !s.stick_live && s.remote_grace == 0 && up.z > 0.95f && memory.read<std::int32_t>(kHeroState) != kAimState
        && !(s.boom_body_tick >= 0 && length(vec::sub(body_position(memory), s.boom_body)) > kHangPut)) {
        // (Their ways across the up, as the boom turns about it: by the world's level, an up leaning as he jumped out of
        // Oozla's mud (the game's camera's, 13 degrees and more) made the orbit's rise a turn of 26 degrees, and it was put
        // "back" by that, the eye 1.4 off the boom's, until the lean passed this test's and it came back in a tick: std-1402 11/10.)
        const Frame about = frame_about(up);
        const V3 o = about.to_local(read_v3(memory, state + kStateOrbits[1])), h = about.to_local(s.boom_heading_written);
        const float set = wrap_pi(std::atan2(o.y, o.x) - std::atan2(h.y, h.x));
        if (std::fabs(set) > kGameSet && o.x * o.x + o.y * o.y > 1e-4f && h.x * h.x + h.y * h.y > 1e-4f) {
            s.hook_orbit = read_v3(memory, state + kStateOrbits[1]);
            s.hook_orbit_tick = static_cast<long long>(s.frame_no);
            const float c = std::cos(-set), sn = std::sin(-set);
            for (gaddr off : kStateOrbits) turn_about(memory, state + off, {0, 0, 0}, up, c, sn);
        }
    }
    const V3 feet = body_position(memory);
    // The eye's pivot and the point the view aims at (+0xA0), both across where he is now: the view's
    // turn is then the boom's exactly, and the eye stays with him. (Both at the point the game had made
    // of align_view's guess, the eye overshot each sudden change of his way: strafing the other way, or
    // stopped, the picture jumped by up to 0.3 for a tick and back.)
    const V3 look_at = read_v3(memory, state + kStateLookAt);
    const V3 across = vec::add(vec::sub(feet, vec::mul(up, vec::dot(feet, up))), s.view_shift);  // (and a picture's slide: align_view)
    write_v3(memory, state + kStateAnchor, vec::add(across, vec::mul(up, s.view_hang_up)));
    write_v3(memory, state + kStateLookAt, vec::add(across, vec::mul(up, vec::dot(look_at, up))));
    // The view itself, given whole as the game's start-up blend from another one (it counts one down, then looks).
    // The game's own takes its tilt through an arc cosine, coarse where the look is level, as the boom's rest is:
    // it wavered by up to a tenth of a degree as the view turned. And it goes no steeper than 70 degrees, where his
    // eyes do: that limit comes before the blend. Left to the game, and the blend off (align_view's note), where
    // OpenRAC's mouse is still to turn the eye in this tick, or its gyro may: the view goes with what they turn it by.
    const bool whole = !theirs || s.steeper_tick == static_cast<long long>(s.frame_no);
    if (whole) {
        write_v3(memory, camera + kCamViewBefore, boom_look());
        memory.write<float>(state + kStateStartShare, 1.0f);
    }
    memory.write<std::int16_t>(state + kStateStartBlend, whole ? 2 : 0);
    // The game ends its eye's move with a push out of whatever is within a quarter unit of it, where the view is
    // steep (over 30 degrees up or down to him, by the camera's up row as the last tick left it), and looks from
    // there at a point it has not pushed along: a boom eased in at a wall, for that while nearer to it than it
    // keeps, had the view shake by up to a degree. The boom keeps its own room; with no up row (the view, built
    // next, makes it anew) the game takes the view for a level one, and leaves the eye where it is.
    write_v3(memory, camera + kCamUp, {0.0f, 0.0f, 0.0f});
    // Not so in Boldan's streets, where it pushes however the view lies: there the point looked at goes along.
    const V3 orbit = turned_about(read_v3(memory, state + kStateOrbits[1]), up, s.boom_ahead);
    const V3 eye = vec::add(vec::add(read_v3(memory, state + kStateAnchor), vec::mul(up, memory.read<float>(state + kStateHeight))), orbit);
    const V3 push = street_push(*s.mod, memory, eye);
    if (push.x != 0.0f || push.y != 0.0f || push.z != 0.0f) {
        write_v3(memory, state + kStateLookAt, vec::add(read_v3(memory, state + kStateLookAt), vec::sub(push, vec::mul(up, vec::dot(push, up)))));
    }
    s.port_eye = read_v3(memory, state + kStateOrbits[1]);
    s.port_eye_up = up;
    s.port_eye_state = state;
    s.port_eye_tick = s.frame_no;
    s.port_own = 0.0f;
}

// The game's view made the boom's for the next tick: its smoothed hang point put across where he
// will be (his feet, +0x60, a tick on), so that it no longer trails him (its smoothing up and down,
// jumps' and steps', kept; lowered under a roof as the boom's is), and its look point's height,
// extra yaw and look angle taken out. It then looks from the eye along the boom at any length, and
// he walks along it (his run follows the view's turn), as in Up Your Arsenal and Deadlocked.
constexpr float kLookEaseMost = 0.02f;  // (more than the spring's step from rest, from any height: not that)
// (`shift`: the hang point moved off him, across and up, by a picture's slide back over him as the boom takes it; `anchor`
// has it already.)
void align_view(const openrac::Memory& memory, gaddr state, V3 up, V3 anchor, float height, float look_drop, V3 shift) {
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
    s.view_shift = across(shift);  // (both points off where he is by it: view_hook_after too)
    write_v3(memory, state + kStateAnchor, vec::add(across(vec::add(vec::add(feet, step), s.view_shift)), vec::mul(up, vec::dot(hang, up))));
    const bool last_tick = s.view_state == state && s.view_tick + 1 == s.frame_no;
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
    // (Within the tick the game's spring takes that height a step toward its own, 0.002 of a unit: less than
    // nothing at the boom's length, half a degree down in close, as Aim brings the boom in to his eyes. So
    // it is written that step, the last one seen, short.)
    const float step_seen = memory.read<float>(state + kStateLookHeightNow) - s.view_look;
    if (last_tick && std::fabs(step_seen) < kLookEaseMost) s.look_step = step_seen;
    s.view_look = memory.read<float>(state + kStateHeightNow) - look_drop - s.look_step;
    memory.write<float>(state + kStateLookHeightNow, s.view_look);
    memory.write<float>(state + kStateLookHeightVel, memory.read<float>(state + kStateHeightVel));
    memory.write<float>(state + kStateLookAngle, 0.0f);
    memory.write<float>(state + kStateLookAngleVel, 0.0f);
    memory.write<float>(state + kStateExtraYaw, s.boom_extra);  // (0 but as a take eases off the picture's: boom_tick)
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

// The view given back to the game's camera (Hybrid, the strafe and the aim let go): what the boom was short
// of its length is the game's to have back. The boom writes it as the game's own shortfall (what a wall
// keeps from it), which the game gives back over seconds: an aim with the wrench in hand let go left the
// camera on his back for four. Only what there is no room for is left, and its springs do the rest. What was
// there before, -1 if nothing was written (for put_shortfall).
float give_length_back(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr camera = find_camera(mod);
    const gaddr state = camera != 0 ? memory.read<gaddr>(camera + kCamState) : 0;
    if (!in_ram(state)) return -1.0f;
    const float own = memory.read<float>(state + kStateDistance);
    if (!(own > 0.5f && own < 50.0f)) return -1.0f;
    const float was = memory.read<float>(state + kStateShortfall);
    memory.write<float>(state + kStateShortfall, std::clamp(own - s.last_want, 0.0f, own));
    return was;
}
void put_shortfall(const openrac::Mod& mod, const openrac::Memory& memory, float shortfall) {
    const gaddr camera = find_camera(mod);
    const gaddr state = camera != 0 ? memory.read<gaddr>(camera + kCamState) : 0;
    if (in_ram(state) && shortfall >= 0.0f) memory.write<float>(state + kStateShortfall, shortfall);
}

// How far across from him the game's own look point would be, were the view given back now. Its look is built from
// its point +0x60 (cam_follow_update_collision, rac2-decomp L00_00421C50.c), which it moves by its own rules each
// tick, whatever is written there: on him in most moves, but held back in some while the boom shows him where he is
// (0.66 off him across at the top of a thruster's high jump). Off him along up is none of the view's turn (the boom
// looks at the game's height already), but on a Gravity Boots surface it is: the game sets the point anew from the
// surface as its camera takes the view, and one held back under him there went aside. (In a double jump the boots took,
// 2.5 under him, it went 1.23 aside in the first tick of the game's: 25 degrees in a tick, hunt-air2-14306 6/6, PAL.
// On a surface's ground the point is on him; in the jumps off it, 0x6E, it is held back under him as anywhere.)
float game_point_off(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr camera = find_camera(mod);
    const gaddr state = camera != 0 ? memory.read<gaddr>(camera + kCamState) : 0;
    if (!in_ram(state)) return 0.0f;
    const V3 up = s.view_up, off = vec::sub(read_v3(memory, state + kStateFeet), body_position(memory));
    if (memory.read<std::uint8_t>(kHeroWallWalk) != 0) return length(off);
    return length(vec::sub(off, vec::mul(up, vec::dot(off, up))));
}

// The view taken by the game's own follow camera (a swim, a death, a rail, a place's own framing: the boom no longer
// here) with the boom in close, nearer him than the stock camera ever is: its goal arm is never shorter than 1.5, but
// the arm its eye hangs from, smoothed toward that, starts at the boom's. Until that is out to 1.5 it is eased out as
// the boom's own goes out, Ratchet faded by it as the boom fades him, and the view held to the boom's last look,
// turned as the arm turns; then the game's own look is eased in. (The game looks from its eye at his look point: in
// his head, a quarter unit from it, a lag of its anchor of as much across turned the view 70 degrees and back,
// falling into Notak's sea under a ledge, nk-3445 0/11. Put out to 1.5 at once, the eye cut back out a few ticks
// after the boom had come in, nk-3749 17/14, nk-3759 29/1. And left as it was, Ratchet was shown whole round the eye.)
constexpr float kStockShortest = 1.5f;
constexpr int kGiveMost = 90;     // ticks at most
constexpr int kGiveRelease = 12;  // ticks: the game's own look eased in over them
void give_begin(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    const float l = length(s.orbit_written);
    if (!in_ram(state) || !(l > 0.01f && l < kStockShortest)) return;
    const V3 o = frame_about(camera_up(mod, memory)).to_local(read_v3(memory, state + kStateOrbits[1]));
    s.give_left = ticks_for(kGiveMost);
    s.give_camera = camera;
    s.give_frame = static_cast<long long>(s.frame_no) - 1;
    s.give_look = boom_look();
    s.give_heading = std::atan2(o.y, o.x);
    s.give_turn = 0.0f;
    s.give_len = length(o);
    s.give_speed = 0.0f;
}

// Each tick of it (from the tick it is begun in): false once it is over or given up (the boom back, first person, the
// game's aim camera or another one), and Ratchet's fade is no longer its.
bool give_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, bool stop) {
    if (s.give_left <= 0) return false;
    const gaddr state = camera != 0 ? memory.read<gaddr>(camera + kCamState) : 0;
    if (stop || camera != s.give_camera || s.give_frame + 1 != static_cast<long long>(s.frame_no) || !in_ram(state)
        || !follow_live(mod, memory, camera)) {
        s.give_left = 0;
        return false;
    }
    s.give_frame = static_cast<long long>(s.frame_no);
    --s.give_left;
    const V3 up = camera_up(mod, memory);
    const Frame fr = frame_about(up);
    // The arm out at least as far as the boom's ease would have it (kEaseAccel a tick to kEaseTop), further where the
    // game's spring has it: the eyes carried out with it.
    const V3 o = read_v3(memory, state + kStateOrbits[1]);
    const float l = length(o);
    s.give_speed = std::fmin(s.give_speed + per_tick2(kEaseAccel), per_tick(kEaseTop));
    s.give_len = std::fmin(s.give_len + s.give_speed, kStockShortest);
    const float arm = std::fmax(l, s.give_len);
    if (l > 0.01f && arm > l) {
        const V3 out = vec::mul(o, arm / l - 1.0f);
        write_v3(memory, state + kStateOrbits[1], vec::add(o, out));
        for (gaddr off : kStateEyes) write_v3(memory, state + off, vec::add(read_v3(memory, state + off), out));
        write_v3(memory, camera + kCamEye, vec::add(read_v3(memory, camera + kCamEye), out));
    }
    // The look: the boom's last, turned as the arm has turned (straight up or down it has no way: as last).
    const V3 ol = fr.to_local(o);
    if (ol.x * ol.x + ol.y * ol.y > 1e-6f) s.give_turn = wrap_pi(std::atan2(ol.y, ol.x) - s.give_heading);
    write_v3(memory, camera + kCamViewBefore, turned_about(s.give_look, up, s.give_turn));
    // (The game's start-up blend: it counts one down, then looks that share of the way to the view written. Out, the
    // share falls a step a tick from the whole of it.)
    const bool out_now = arm >= kStockShortest - 1e-3f || s.give_left == 0;
    const int release = ticks_for(kGiveRelease);
    memory.write<float>(state + kStateStartShare, out_now ? 1.0f / static_cast<float>(release) : 1.0f);
    memory.write<std::int16_t>(state + kStateStartBlend, static_cast<std::int16_t>(out_now ? release + 1 : 2));
    if (out_now) s.give_left = 0;
    const float t = std::clamp((arm - kFadeNear) / (kFadeFar - kFadeNear), 0.0f, 1.0f);
    fade_hero(mod, memory, kFadeAlpha + static_cast<int>(std::lround(t * (0x80 - kFadeAlpha))));
    return true;
}

// What is left of a take's ease: 1 as it is taken, 0 at its end, smoothed.
float take_left() {
    const float e = static_cast<float>(s.take_ease) / static_cast<float>(std::max(1, s.take_ticks));
    return e * e * (3.0f - 2.0f * e);
}

void boom_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, float pitch) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (!in_ram(state)) return;
    // (Read every tick the boom is the view, so a turn is one tick's.)
    const float ride = ride_turn(memory);
    // (Called only where the boom is the view, frame.ipp.) The right stick still the game's this tick
    // (the view just came back to the boom with it pushed): taken afresh from the game's camera next tick.
    // (Not going to a bot, nor back from one or from a missile: the follow camera, off screen until now, has
    // no picture worth a tick; and OpenRAC's mouse and gyro were that stick in the missile's camera.)
    const bool game_has_it = s.stick_live && g_bot.bot == 0 && s.remote_grace == 0;
    if (game_has_it) {
        fade_hero(mod, memory, 0x80);
        s.boom_owned = false;
        s.eye_written_ok = false;
        s.picture_off = 1e9f;
        s.picture_turn = 1e9f;
        s.last_want = 1e9f;
        s.boom_turn = 0.0f;
        s.fp_ease = 0;  // (Aim's ease in begins with the boom, next tick: begun now, it went in from where the last one had ended)
        return;
    }
    // Put somewhere else while the boom was the view (back at a checkpoint after a death, a dozen units off): what held
    // the boom in at the old place is nothing at the new one. Where the game has drawn a picture of him there of its own,
    // the boom starts over from it (below: the picture moved by the game); else it keeps the way the player looked, as
    // long at once as the new place leaves it. (Kept, its length from the old place, pressed in to a quarter of a unit
    // by a wall there, put the view in his head at the new one, and it backed out of it over a second.)
    {
        const V3 body = body_position(memory);
        // (Since its last tick, whenever that was: there was none while the level loaded him back after a death.)
        const bool put = s.boom_owned && g_bot.bot == 0 && s.boom_body_tick >= 0 && length(vec::sub(body, s.boom_body)) > kHangPut;
        // (The picture there the boom's own, carried along with him as it was: not one of the game's. Carried across, its
        // eye as high over him as before or as high as before: the game's camera follows him up or down a tick late. Put
        // 3.6 lower, it drew the boom's eye carried across with him at the height before; taken, the boom hung from that
        // height and looked 44 degrees down. Not by the ground alone: back at a level's start after a fall, the game's own
        // picture lay 0.45 across from where the boom's had been, 4.3 lower; refused, the view kept the tilt he fell with.)
        const V3 up = camera_up(mod, memory);
        const V3 off_put = vec::sub(vec::sub(read_v3(memory, boot_global(mod, kDrawnEye)), body), vec::sub(s.eye_written, s.boom_body));
        const float off_up = vec::dot(off_put, up), put_up = vec::dot(vec::sub(body, s.boom_body), up);
        // (And only with the game's orbit still the one the boom wrote: the game's camera moved with him. Notak's level set
        // its own behind him at a return from drowning, level and 4.6 long, where the boom's had been 5.2 long and 31 degrees
        // up: across it lay where the boom's eye would have been carried, and about as high as it had been. Refused as
        // carried, the boom went back to the tilt from before a tick on, 25 degrees at once, nkm-1824/5/13.)
        const V3 game_orbit = s.hook_orbit_tick + 1 == static_cast<long long>(s.frame_no) ? s.hook_orbit : read_v3(memory, state + kStateOrbits[1]);
        const bool orbit_kept = length(vec::sub(game_orbit, s.orbit_written)) < 0.5f;
        // (And its extra yaw still the boom's: the boom alone writes it. Notak's level set its camera at a return from the
        // sea with the boom's orbit to 0.23, its eye 0.47 from where the boom's would have been carried, looking 32.5 degrees
        // past him by an extra yaw of its own. Refused as carried, the boom looked at him again a tick on: a cut of 32.7
        // degrees, nk-5253 16/11.)
        const bool extra_kept = std::fabs(wrap_pi(memory.read<float>(state + kStateExtraYaw) - s.boom_extra)) < kExtraKept;
        const bool carried = s.eye_written_ok && orbit_kept && extra_kept && length(vec::sub(off_put, vec::mul(up, off_up))) < 0.5f
                             && (std::fabs(off_up) < 0.5f || std::fabs(off_up + put_up) < 0.5f);
        s.boom_body = body;
        s.boom_body_tick = static_cast<long long>(s.frame_no);
        if (put) {
            s.boom_put = true;  // (the length the new place leaves, below, unless the game's picture is taken)
            s.boom_put_carried = carried;
            for (float& w : s.want_ring) w = 1e9f;
        }
    }
    // Everything measured in the frame of the camera's up: straight up, or on a planetoid its own.
    const Frame fr = frame_about(camera_up(mod, memory));
    const auto heading_yaw = [&fr](V3 h) {
        const V3 l = fr.to_local(h);
        return std::atan2(l.y, l.x);
    };
    // (The game's as it set it, where view_hook_after put the boom's back in the tick just run.)
    const V3 orbit = fr.to_local(s.hook_orbit_tick + 1 == static_cast<long long>(s.frame_no) ? s.hook_orbit : read_v3(memory, state + kStateOrbits[1]));
    const float ground = std::sqrt(orbit.x * orbit.x + orbit.y * orbit.y);
    // The boom put where the picture was drawn from, not where the game's orbit is (its eye lags him on
    // the run, by its springs, and it looks down to his feet: from the orbit the eye jumped a unit and the
    // view turned 7 degrees): through the eye that was drawn, and the look down that was drawn made the
    // look point's drop, eased away (kTakeEaseTicks). Its heading in s.take_yaw. `own`: the boom's tilt where
    // it was the view a moment ago, or before a place's own camera the player did not look in (else null): the
    // game's camera only drifted from it meanwhile, and the view eases back to it (each tap of the game's own aim
    // left a steep view up to 3 degrees off).
    // `apply` false: only whether it would be taken. `hang`: the height over his feet it is taken as hung from.
    // `springs_low`: that height the game's own, its springs not yet up (take_the_picture).
    const auto take_hung = [&](const float* own, bool apply, float hang, bool anew_view, bool springs_low) -> bool {
        const V3 seen = read_v3(memory, boot_global(mod, kDrawnEye));
        const V3 forward = fr.to_local(unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0}));
        const V3 feet = body_position(memory);
        const V3 d = fr.to_local(vec::sub(seen, feet));
        const float rise = d.z - hang;
        const float across = std::sqrt(d.x * d.x + d.y * d.y), far = std::sqrt(across * across + rise * rise);
        // (Refused beyond kTakeNear, a place's camera high over a pit ended as he fell on through it: the eye cut in 8
        // units and the view 4 degrees up in a tick, onto the boom where the game's own camera was meanwhile.)
        // (Its look across the ground toward him: up and down it may pass over him, the tilt's ease takes that away.
        // Oozla's, a slam into the pit: 32 degrees over the line to him, straight toward him across.)
        const V3 to_him{-d.x, -d.y, hang - d.z};
        const float look_across = std::hypot(forward.x, forward.y), him_across = std::hypot(to_him.x, to_him.y);
        // (Up or down, not past kTakeTilted: moved a dozen units up in a tick, the game drew him from 13 under his
        // feet, looking level his way. Taken, the boom lay under him at its lowest, the view up at the sky.)
        // (But from far over him, looking down his way less steeply than the line to him, at most level: a place's camera
        // over a pit as he falls on down out of its picture. The boom hangs over him from it and its look eases down
        // to him. Refused, Strafe held as that camera let go, the boom started from the game's orbit: the eye cut 10.4
        // down in a tick, the look 47.6 degrees over the line to him, hyb-2933 5/6. Not one near him: right over his
        // head as the game's aim let go by a wall, looking level, taken so the boom rose over him and the view ended
        // 70 degrees down; refused, it is taken from the standing height, below, aim_wall.py.)
        const float look_tilt = std::atan2(forward.z, look_across), line_tilt = std::atan2(to_him.z, him_across);
        const float tilt_off = look_tilt - line_tilt;
        const bool at_him = look_across < 0.2f * length(forward) || him_across < 0.2f * length(to_him)
                                ? forward.z * to_him.z > 0.0f
                                : forward.x * to_him.x + forward.y * to_him.y > std::cos(kTakeAimed) * look_across * him_across
                                      && (std::fabs(tilt_off) < kTakeTilted
                                          || (far >= kTakeNear && to_him.z < 0.0f && forward.z <= 0.0f && tilt_off > 0.0f));
        // (Its eye right over or under where it hangs (across under 0.3): which way it is off him tells nothing, the way
        // it looks does, where it looks across at all. Pressed in on him by a roof: taken from its eye, a thruster's hover
        // under a ceiling as the game's aim gave the view back, the boom lay at its lowest under him, the view 50 degrees
        // up at the ceiling at once. High over him and looking down his way: refused, Hybrid's switch from the game's
        // camera, which he had run in under, started the boom from the game's orbit, 16 degrees off the picture. So too
        // where it has passed on over him, the line down to him steep and the look on away past him: set to look back
        // at him, the view turned half round in a tick (41 degrees, looking 70 down); by the way it looks, its eye goes
        // back over him to the boom's side instead, as far as it was across and the boom's steepest leaves.)
        const float off_line = wrap_pi(std::atan2(forward.y, forward.x) - std::atan2(-d.y, -d.x));
        const bool passed_over = std::fabs(off_line) >= kTakeSideMost && across < kPassedOver * std::fabs(rise);
        const bool over_him = (across <= 0.3f || passed_over) && look_across > 0.2f * length(forward);
        // (Nearer than half a unit across from him too, the way to its eye tells little and its look tells all: the game's
        // camera in the water hangs at his head, and strafing as he leapt out, Hybrid's switch found its eye 0.497 off and
        // 0.47 across; refused, the boom started from the game's orbit, 21.5 degrees in a tick, nkm-1826/31/6.)
        const bool near_in = far < 0.5f && look_across > 0.2f * length(forward);
        // (And near him with its look far off the line to where it hangs, however far across: the same camera, squeezed to his
        // head by the wall as the game's aim let go, 0.30 to 0.47 across where he faced 5 degrees or more another way.
        // Taken as a boom's own from the game's low springs, a unit under its eye, the boom rose over him and the view ended
        // 61 to 70 degrees down; from the full height, its eye half a unit under that, it lay under him and the view ended
        // 18 to 42 degrees up: aim_wall.py, each facing. From low springs it is refused, for the standing height below.
        // Only where its look is the nearer to level of the two: the game's camera brought in close at its own height
        // looks down at a point half a unit under where it hangs, 27 degrees at a unit, and the boom taken by that look
        // would keep that tilt as it goes out again; taken as it hangs, its look eases off, as before.)
        // (Nor where they lie either side of level, the line steep: its look down while its eye is under where it hangs,
        // or up from over it. Taken by the way to its eye, the boom lay on the other side of him from its look: the boom
        // right over his head looking 70 degrees down by the player's stick, the game's aim (Aim Control Standard) had the
        // view three ticks, its eye then 0.31 across and 0.4 under where it hung; taken so, the boom went under him, and
        // the look eased from 70 down to 52 up within 19 ticks, soak19-14408 13/2 (PAL). 0.4.2 on that course: its view
        // was 38 down by then, and no cut.)
        const bool across_level = look_tilt * line_tilt < 0.0f && std::fabs(line_tilt) > kTakeAskew;
        const bool askew = far < kAskewNear && look_across > 0.2f * length(forward) && std::fabs(tilt_off) > kTakeAskew
                           && (std::fabs(look_tilt) < std::fabs(line_tilt) || across_level);
        const bool by_look = over_him || near_in || (askew && !springs_low);
        const bool pressed_in = ((over_him || near_in) && far < kPressedIn) || (askew && !springs_low);
        // (Pressed in, it is taken nearer than half a unit too, from the boom's shortest: its tilt and heading are its
        // look's, not the way to its eye. A level's own camera giving the view back in a double jump left the game's set
        // anew 0.498 straight under where it hangs; refused, the boom started from the game's orbit, which lay under him:
        // the view looked 60 degrees up at once, hyb-1606/25/2.)
        if (!(far > (pressed_in ? kBoomMin : 0.5f) && (far < kTakeNear || (far < kTakeFarthest && at_him)) && ((across > 0.3f && !(askew && springs_low)) || pressed_in || (over_him && at_him))
              && length(forward) > 0.5f))
            return false;
        // (Put somewhere else: the picture of where he was is not one of him, nor the boom's own carried along. One the game
        // has set anew where he is now, a respawn's, is, though it looks past him: `anew_view`. So is one the level set there
        // itself, its eye moved far from where the boom put it, looking his way across: Notak's after a drowning looked 32
        // degrees past him; refused, the boom went back to the look from before a tick on, 33 degrees at once, nkm-1809/36/14.)
        const bool set_there = s.eye_written_ok && length(vec::sub(seen, s.eye_written)) > kHangPut && std::fabs(off_line) < kTakeSideMost;
        if (s.boom_put && ((!at_him && !anew_view && !set_there) || s.boom_put_carried)) return false;
        if (!apply) return true;
        s.boom_put = false;
        s.taken_tick = static_cast<long long>(s.frame_no);
        eye_at(kHangHeight);
        // (The hang point where the picture hung it, a tick ago: a roof the boom finds over him brings it down as any
        // roof does, eased, not at once as for a place he was put in. Taken as he climbed out of the sea under a ledge,
        // the eye fell 1.4 in a tick.)
        s.hang_at = vec::add(feet, vec::mul(fr.u, hang));
        s.hang_tick = static_cast<long long>(s.frame_no) - 1;
        for (bool& m : s.roof_met) m = false;
        for (float& w : s.want_ring) w = 1e9f;
        s.boom_distance = 0.0f;
        s.take_yaw = by_look ? std::atan2(-forward.y, -forward.x) : std::atan2(d.y, d.x);
        s.take_yaw_set = true;
        // (Past the boom's highest or lowest, an overhead camera's down a shaft at 85 degrees: shown from there at first,
        // eased in with the look's tilt. Put at 70 at once, the eye went 2.5 across in a tick. Never straight over him.
        // Passed on over him: at the steepest, the eye's step back over him the least it can be.)
        const float full = std::clamp(pressed_in    ? -std::asin(std::clamp(forward.z / length(forward), -1.0f, 1.0f))
                                      : passed_over ? std::copysign(kTakeSteepest, rise)
                                                    : std::atan2(rise, across),
                                      -kTakeSteepest, kTakeSteepest);
        const float lift = std::clamp(full, kBoomLowest, kBoomHighest);
        s.take_over = full - lift;
        s.take_lift = own != nullptr && std::fabs(*own - lift) < kTakeLiftNear ? *own - lift : 0.0f;
        s.take_step = 0.0f;
        s.boom_lift = lift;
        s.boom_length = far;
        s.boom_speed = s.boom_in_step = 0.0f;
        const float looked = -std::asin(std::clamp(forward.z, -1.0f, 1.0f));
        const float down = std::clamp(looked, -kTakeDownMost, kTakeDownMost);
        s.take_drop = std::cos(full) * std::tan(down) - std::sin(full);
        // (Past that, its look is kept as it was and eased off, as first person's look steeper than the boom stands is
        // (steeper). Hybrid's switch as he landed out of a slam, Aim held, the game's camera left over him looking 81.5
        // degrees down: taken at 68.8 at once, with the turn across below that was 28 degrees in a tick, hyb-3904 11/4.)
        // (And none from before: a steeper look the boom still eased off, out of first person or an earlier take, is not this
        // picture's. Kept, a take while the boom had the view, the game's camera set anew, mixed the old look into it.)
        if (std::fabs(looked) > kTakeDownMost) {
            s.steeper = std::clamp(looked, -kSteepestLook, kSteepestLook);
            s.steeper_ease = ticks_for(kTakeEaseTicks);
        } else {
            s.steeper_ease = 0;
        }
        // And the way it looked across, off him: a respawn's camera, turned by the game's extra yaw, looks past him
        // (21 degrees at one, a checkpoint by water), and set straight at once that was a turn in a tick. (Off his feet,
        // where the boom looks: the game's own look point is a little off them, and up close that was 17 degrees.)
        // (Looking on away from him, past a right angle: the boots' camera as a dash ended, which he had run on past, 144
        // degrees off. Set straight at once, that was a half turn in a tick: eased out too, over longer the further round.)
        // (A steep look's too, all but straight down or up: the slam's above, 81.5 degrees down and 138 off him across, was
        // set to look his way at once.)
        const float side = look_across > kTakeAcrossLeast * length(forward) && !by_look ? off_line : 0.0f;
        s.take_extra = side;
        s.take_ticks = static_cast<int>(std::lround(static_cast<float>(ticks_for(kTakeEaseTicks)) * std::fmax(1.0f, std::fabs(side) / kTakeSideMost)));
        s.take_ease = s.take_ticks;
        // (Over him, the boom's own eye is where its steepest leaves it, on its side of him, or pressed in on him where the
        // look's tilt leaves it: put there at once, passed on over him the eye went 0.98 across in a tick, 7 over him looking
        // 70 down, the picture slid 8 degrees; right over him on the boom's side, 0.36; pressed in at his head as the game's
        // aim let go, 0.6 up. From the picture's eye instead, eased to the boom's.)
        s.take_shift = {0, 0, 0};
        s.take_shift_new = by_look;
        s.take_seen = seen;
        s.eye_h = hang;
        if (hang < s.eye_stand && off_the_ground(memory)) {
            s.eye_jump = true;
            s.eye_takeoff = vec::sub(feet, vec::mul(fr.u, s.eye_stand - hang));
            s.eye_held = held_over(hang);
            s.eye_short = 0.0f;
        }
        if (s.fp_ease == 1) s.fp_ease_from = far;  // (Free Movement easing in from here: Hybrid, the game's camera up)
        // (And begun again from a picture taken while it eases: Notak's level camera set 1.6 back along the look three ticks
        // after a return from the sea, Aim held; taken there, the ease's own length from before pulled the boom back in two
        // ticks on, 3.2 at once: a flash of the level's picture, nk-2460 30/5.)
        else if (s.fp_ease > 1) s.fp_ease = 1, s.fp_ease_from = far;
        return true;
    };
    const auto take_the_picture = [&](const float* own, bool apply = true, bool anew_view = false) -> bool {
        // The height over his feet the game hangs its own view from: the eye's here at first. In a
        // jump the game keeps it at the ground he left, and so does the boom until he lands: taken
        // from the boom's height over him in mid-air, the eye was that much too low for it, and the
        // boom, put through it, was left lying under him, the view up at the sky (a gun drawn in a
        // jump: 20 degrees up once he stood, and as much again with the next).
        float hang = vec::dot(vec::sub(read_v3(memory, state + kStatePivot), body_position(memory)), fr.u);
        if (!(hang > -kJumpHold && hang < 2.5f * kHangHeight)) hang = kHangHeight;
        // (Refused so, on the ground under his chest, the game's camera set anew, its springs not yet up: once more from the
        // boom's own standing height. Aim Control Standard's aim let go with his back to a wall hung it 0.57 over his feet,
        // the picture's eye at his head a unit over that, refused as pressed in by a hair, and the boom started from the
        // game's orbit, which lay under him: the view looked 54 degrees up at once and stayed there (811/36/1). Not for
        // every such picture: one taken as it hangs keeps its tilt (put somewhere, the game's camera set anew low: taken
        // from the standing height the view kept another tilt from then on, and a Lancer's lock missed its creature.)
        // (Off the ground too where that orbit, the boom's start instead, lies under him: Notak's water camera hangs at his
        // head, and as he jumped out of the sea the picture's eye was 1.02 over where it hung, refused by a hair; the view
        // looked 56 degrees up at once and stayed there, nk-5023 17/7.)
        const bool low = hang < kChestHeight && (!off_the_ground(memory) || orbit.z < 0.0f);
        return take_hung(own, apply, hang, anew_view, low) || (low && take_hung(own, apply, s.eye_stand, anew_view, false));
    };
    // The picture's eye moved by the game itself from where the boom put it in the last tick: Dobbo, three ticks after
    // he is back from the mud, the level sets its camera at a place of its own. The boom goes on from that picture, as
    // from a camera of the game's. (Kept, the picture had the game's eye with the boom's look for two ticks, then the
    // boom's own eye again: three cuts where the shipped game has one.) One it would not take leaves the boom as it
    // was, the player's own view: let go of for it, the boom started over from the game's orbit there. (In the half
    // second after he was put somewhere else, a move of half a unit is the game's too: Notak, three ticks after he is
    // back from drowning, the level set its camera 1.6 back along the look; kept, its picture flashed for two ticks,
    // nkm-1801/33/0 and five more.)
    const bool lately_put = static_cast<long long>(s.frame_no) <= s.put_tick + ticks_for(kPutSettle);
    if (s.boom_owned && s.eye_written_ok && s.boom_wrote + 1 == s.frame_no && g_bot.bot == 0
        && length(vec::sub(read_v3(memory, boot_global(mod, kDrawnEye)), s.eye_written)) > (lately_put ? kPictureMovedPut : kPictureMoved)
        && take_the_picture(nullptr, false)) {
        s.boom_owned = false;
        s.take_picture = true;
    }
    if (!s.boom_owned) {
        // Taken at once, from where the game's camera is (the first time, on a change to Modern, and
        // where the view came back with the right stick pushed). Otherwise the boom keeps its own
        // lift and length across the game's cameras, and takes the game's direction only on a jump
        // of it (kAutoJump, below).
        const float own = s.boom_lift;
        const bool just_now = s.boom_wrote + static_cast<std::uint32_t>(ticks_for(kTakeLiftTicks)) >= s.frame_no;
        // (Or back from a place's own camera however long it had the view, the player's look untouched meanwhile and he not
        // put anywhere: the tilt it left is the place's, not the player's. Kept, a place's camera on Aranos that let the eye
        // down a unit as he ran by it left the view 8 degrees up from then on, up-3825 0/5.)
        const bool placed = s.away_place && !s.away_looked && s.put_tick < static_cast<long long>(s.boom_wrote);
        s.boom_lift = std::atan2(orbit.z, ground);
        s.boom_length = std::sqrt(ground * ground + orbit.z * orbit.z);
        s.boom_owned = true;
        s.boom_fresh = true;
        // Taking over the Hypnomatic's robot: straight to the boom's own length, not eased out from
        // the game's close-in camera (the game cuts to the robot too).
        s.robot_snap = memory.read<std::uint8_t>(kHeroForm) == kRobotForm || g_bot.bot != 0;  // (a steered bot too)
        eye_at(g_bot.bot != 0 ? kBotHang : kHangHeight);
        for (float& w : s.want_ring) w = 1e9f;
        s.boom_distance = 0.0f;
        s.take_ease = s.steeper_ease = 0;
        s.take_shift = {0, 0, 0};
        s.take_shift_new = false;
        s.take_extra = s.take_over = 0.0f;
        s.take_step = 0.0f;
        s.take_yaw_set = false;
        if (g_bot.bot != 0) {
            s.boom_lift = kBotLift;  // (the picture is still Ratchet's, or the game's own for the bot: not this body's)
        } else if (s.take_picture) {
            take_the_picture(just_now || placed ? &own : nullptr);  // (Hybrid's switch, and the view back from a camera of the game's)
        }
    }
    s.take_picture = s.boom_placed = false;
    // The game's own aim (Aim Control on Standard) let go before its camera came, a tap: it looks ahead of
    // him in that tick, its follow camera set anew there, whichever way and however near he looked.
    // (Let go in the tick just run. Remembered from the boom's last tick, however long ago, a Visibomb fired out of those
    // first ticks of aim and over two ticks on was taken for a tap: the boom, at its own length the moment before, started
    // over from the game's camera, 1.2 nearer, a second cut three ticks after the flight's own, soak6 9929 6/5. In 0.4.2
    // too.)
    // (So too a Visibomb's flight over that was shot out of the game's own aim, its camera the view (missile_over): the
    // boom's heading is from before that aim, and the turn since, the right stick's, was the game's camera's and his. Left
    // at its own, the view came back 18 degrees round from where he had aimed and turned him there; remote_view.py
    // "missile, Aim held" with Aim Movement off. In 0.4.2 the remembered tap took the game's way there.)
    const bool looking = memory.read<std::int32_t>(kHeroState) == kLookState;
    const bool looked = (!looking && s.looking_at + 1 == static_cast<long long>(s.frame_no)) || s.aim_shot_over;
    if (looking) s.looking_at = static_cast<long long>(s.frame_no);
    const bool anew = s.view_anew + 1 == static_cast<long long>(s.frame_no);  // (by the game, in the tick just run: view_hook_after)
    // Looking up (pitch > 0) takes the camera down.
    s.boom_lift = std::clamp(s.boom_lift - pitch + s.take_step, kBoomLowest, kBoomHighest);
    s.take_step = 0.0f;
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
    s.boom_turned = false;
    if (s.boom_fresh) {
        s.boom_yaw = s.take_yaw_set ? s.take_yaw + s.boom_turn : game_yaw;  // (the picture's way, and this tick's turn)
        if (!s.take_yaw_set && s.remote_grace > 0) {
            // Taken as a bot is thrown (Hybrid, from the game's camera): the game's orbit is already
            // set anew, so the way the picture looked is the boom's, not the orbit's.
            const V3 f = fr.to_local(unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0}));
            if (f.x * f.x + f.y * f.y > 0.04f) s.boom_yaw = std::atan2(-f.y, -f.x);
        }
        s.take_yaw_set = false;
        s.fresh_at = static_cast<long long>(s.frame_no);
    } else {
        s.boom_yaw += s.boom_turn;
        // OpenRAC's own mouse and gyro turn the game's orbit too, inside the tick, by the turn the
        // mod reads for itself: that much of it is no jump of the game's (a fast flick of the mouse,
        // past kAutoJump in a tick, was taken for one, and the boom given the turn twice). The turn
        // read for the tick just run, or this one's (the gyro's, where it is read off the camera).
        const float turned = wrap_pi(game_yaw - (s.boom_yaw_written + s.boom_turn));
        // (And as it was measured, a burst of the gyro's that the mod read in another tick among it.)
        float port = 0.0f;
        const bool port_seen = s.boom_wrote + 1 == s.frame_no && port_turned(memory, state, port);
        float jump = std::fabs(turned);
        for (const float own : {s.builtin_turn_before, s.builtin_turn}) jump = std::fmin(jump, std::fabs(wrap_pi(turned - own)));
        if (port_seen && std::fabs(port) < 1.5f * s.builtin_lately) jump = std::fmin(jump, std::fabs(wrap_pi(turned - port)));
        // (Not while a thrown bot is steered, or just after: the game sets its cameras anew at the
        // throw, and that orbit was taken for the view's: every bot's view looked the same way of
        // the level, wherever the player had been looking; reported on 0.4.)
        // (Nor as the game's camera settles, just after the boom started over from it: Notak's, back from the sea, set
        // itself 32 degrees round three ticks after the boom took its picture, and the view went with it, a second cut:
        // nkl-1102 25/14. Set anew there, it is taken: `anew`.)
        const bool settling = static_cast<long long>(s.frame_no) - s.fresh_at <= ticks_for(kFreshSettle);
        if (looked || anew || (jump > per_tick(kAutoJump) && s.fp_grace == 0 && s.remote_grace == 0 && s.last_want >= kStuckLength && !settling)) {
            const float yaw_was = s.boom_yaw;
            bool taken = false;
            s.boom_yaw = game_yaw;
            // The picture drawn from there already (a tap of the game's own aim: it looks ahead of him; a
            // respawn): gone on from as it is, eased out to the boom's length. At that length at once, the
            // cut was two, a tick apart. (A respawn's camera, set anew by the game, may look well past the way
            // it turned to, by the game's extra yaw: Notak's, back from the sea, 33 degrees. Not taken, its
            // picture was shown a tick and the boom's turned from it the next: nkl-1101 19/5.)
            const V3 f = fr.to_local(unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0}));
            if (g_bot.bot == 0 && memory.read<std::uint8_t>(kHeroForm) == 0 && f.x * f.x + f.y * f.y > 0.04f
                && (std::fabs(wrap_pi(std::atan2(-f.y, -f.x) - game_yaw)) < kJumpDrawn || (anew && take_the_picture(nullptr, false, true)))) {
                const float own = s.boom_lift;
                taken = take_the_picture(&own, true, anew);
                if (s.take_yaw_set) s.boom_yaw = s.take_yaw + s.boom_turn;
                s.take_yaw_set = false;
            }
            if (!taken && std::fabs(wrap_pi(game_yaw - yaw_was)) > kTurnedIn) s.boom_turned = true;
        } else if (port_seen) {
            take_port_turn(port);
        }
    }
    // OpenRAC's Reset camera key: behind him (or the bot) and level, as long as OpenRAC's own takes. (Left to
    // OpenRAC, it turned the eye a share of the way and the boom took that back each tick: the view went out
    // further and further, whipped round in the last ticks, or snapped back from where it was going.)
    if (s.reset_left > 0) {
        const V3 ahead = g_bot.bot != 0             ? read_v3(memory, g_bot.bot + 0xC0)
                         : world_up(mod, memory) ? V3{std::cos(memory.read<float>(kHeroFacing)), std::sin(memory.read<float>(kHeroFacing)), 0.0f}
                                                 : read_v3(memory, kHeroLookRow);
        const float share = 1.0f / static_cast<float>(s.reset_left--);
        s.boom_yaw += wrap_pi(heading_yaw(vec::mul(ahead, -1.0f)) - s.boom_yaw) * share;
        s.boom_lift += ((g_bot.bot != 0 ? kBotLift : 0.0f) - s.boom_lift) * share;
    }
    s.boom_fresh = false;
    s.boom_turn = 0.0f;
    // (Short of OpenRAC's own turn to come, by the last report; view_hook_after has this tick's.)
    const float ahead = s.boom_ahead = port_turn_to_come((memory.read<std::uint32_t>(state + kStateTiltMask) & kTurnLock) != 0 || bot_view_locked());
    s.boom_yaw_written = s.boom_yaw - ahead;
    s.boom_heading = fr.to_world({std::cos(s.boom_yaw), std::sin(s.boom_yaw), 0.0f});
    s.boom_heading_written = fr.to_world({std::cos(s.boom_yaw_written), std::sin(s.boom_yaw_written), 0.0f});
    const float hx = std::cos(s.boom_yaw), hy = std::sin(s.boom_yaw);
    // (A take's lift past the highest or lowest, as it eases off: take_the_picture.)
    s.over_shown = s.take_ease > 0 ? s.take_over * take_left() : 0.0f;
    const float lift_shown = s.boom_lift + s.over_shown;
    const V3 dir = fr.to_world({std::cos(lift_shown) * hx, std::cos(lift_shown) * hy, std::sin(lift_shown)});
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
        // Coming in close (by last tick's length) its height is less, toward his own eyes', never under
        // them, eased and rate-limited. (Where it is going, not taken off where it is: the eye coming up
        // from a jump stopped dead at his eyes' height, then went on up.)
        {
            const float t = std::clamp((kCloseFrom - s.boom_length) / (kCloseFrom - kCloseTo), 0.0f, 1.0f);
            const float want_drop = std::fmax(height - kCloseEye, 0.0f) * t * t * (3.0f - 2.0f * t);
            const float was = s.close_drop;
            s.close_drop += std::clamp((want_drop - s.close_drop) * close_share(), -per_tick(kCloseRate), per_tick(kCloseRate));
            if (s.fp_ease > 0 || s.fp_ease_speed > 0.0f) s.close_drop = std::fmax(s.close_drop, was);  // (the boom still coming in: not up, then down again)
        }
        const float stand = height - s.close_drop, stood = s.eye_stand;
        s.eye_stand = stand;
        float target = stand;
        const bool jump = in_jump(memory), grounded = !off_the_ground(memory);
        const auto jump_from = [&](float held) {
            s.eye_takeoff = hero_at;
            s.eye_held = held;
            s.eye_short = std::fmax(0.0f, held - s.eye_h);
            s.eye_let_go = s.eye_onto = false;
        };
        if (jump && !s.eye_jump) {
            s.eye_jump = true;
            jump_from(stood);
        }
        if (s.eye_jump) {  // (the tick he lands too: the rest of his way down comes off the eye's height)
            const float gained = vec::dot(vec::sub(hero_at, s.eye_takeoff), fr.u);
            if (gained >= kJumpHold) s.eye_let_go = true;
            if (s.eye_let_go) {
                // (Never under where it stood, while he is over the ground he left: let go at the top of a slam
                // out of a double jump, PAL's 3.51 high, it was still low over him, sank with him to 0.4
                // under that and came up again as he landed. Where it stood, not where it stands: taken
                // from where he touched a ledge, the eye still low from the hold on his way up onto it and
                // the hold let go there, that was 1.55 up in a tick.)
                s.eye_h = std::fmax(s.eye_h + stand - stood, stand - s.eye_short - std::fmax(0.0f, gained));
            } else {
                // Held still in the world: what he rose over the takeoff this tick comes off the eye's
                // height over him, so the spring has only the rest to do (the let-go, the landing).
                // Chasing a target that moved with him every tick, the spring rose with him 1.4 and
                // sank a unit under the takeoff before he landed: the camera bobbed on every jump.
                // Never under kEyeHeldLowest over his feet, though (Deadlocked's goes to 1.5 under
                // them): a jump (1.05 high) is held level all the way, a double jump (2.6) to 1.6;
                // higher, the eye goes up with him. Under his feet it was beside or inside whatever he
                // went up onto (Oozla's platforms, 3 up), lifted out at touchdown in a tick.
                const float held = held_over(stand - std::fmax(0.0f, gained));
                if (!grounded || std::fabs(held - s.eye_held) < kLandingStep) s.eye_h += held - s.eye_held;
                s.eye_held = held;
                target = held;
            }
            // On the ground (a jump's first ticks, and its last): held from here, the eye to its height.
            if (grounded) {
                jump_from(stand);
                target = stand;
            }
            if (!jump) s.eye_jump = s.eye_onto = false;
        } else {
            s.eye_h += stand - stood;
        }
        // approach_eased: speeding up by the ramp a tick to kEyeTop, slowing by the same into it.
        const float ramp = per_tick2((!jump || grounded || s.eye_onto) && s.eye_h < target ? kEyeRamp * kEyeLandRamp : kEyeRamp);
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
        if (frac < 1.0f) {
            // Over him, or only beside him: a thinner sphere goes up past what is beside him, and what that one
            // meets is a roof, the point as far under it as the wide one stays. (Along a wall whose foot is open,
            // at 0.4 from its lower edge, the wide one was stopped at his chest: the camera fell 1.3 in a tick.)
            // Down too, the point under his chest: what the thinner meets there is a floor under him. (The game's
            // picture taken from 1.4 under his feet in a double jump, the wide one was stopped by what was beside
            // him, taken for a floor: the eye went 1.7 up in a tick and sank back: wide-1419 27/13.)
            const float more = kHangRadius - kRoofRadius;
            float thin = 1.0f;
            const V3 past = vec::mul(fr.u, vec::dot(up, fr.u) > 0.0f ? more : -more);
            if (sphere_sweep(mod, memory, chest, vec::add(anchor, past), kRoofRadius, sweep_mask, thin, solid)) {
                frac = thin < 1.0f ? std::clamp((thin * (up_len + more) - more) / up_len, frac, 1.0f) : 1.0f;
            }
        }
        room = frac < 1.0f ? std::clamp(frac - 0.02f / up_len, 0.0f, 1.0f) : 1.0f;
    } else if (up_len > 1e-3f && level_line(mod, memory, pv, av, hit) && hit.hit) {
        const float to_hit = std::sqrt((hit.point[0] - pv[0]) * (hit.point[0] - pv[0]) + (hit.point[1] - pv[1]) * (hit.point[1] - pv[1])
                                       + (hit.point[2] - pv[2]) * (hit.point[2] - pv[2]));
        room = std::clamp((to_hit - 0.3f) / up_len, 0.0f, 1.0f);
    }
    // Deadlocked's guard reaches mobys too (its mask 0x10004), where the sphere passes them: held low
    // through a jump up onto a platform, the eye stays over its top, not inside it.
    // (The game's line passes his own moby; the camera object is passed here too. Not level_line's
    // "on him" by distance: a platform under him may have its middle that near.)
    if (s.eye_h < kEyeGuardBelow && up_len > 1e-3f) {
        float from_at[3] = {pv[0], pv[1], pv[2]};
        LineHit m;
        for (int tries = 0; tries < 3 && game_line(mod, memory, from_at, av, m) && m.hit && in_ram(m.moby); ++tries) {
            if (memory.read<std::int16_t>(m.moby + kMobyClass) == kCameraObject) {
                for (int k = 0; k < 3; ++k) from_at[k] = m.point[k] + (av[k] - pv[k]) / up_len * 0.05f;
                continue;
            }
            const float to_hit = std::sqrt((m.point[0] - pv[0]) * (m.point[0] - pv[0]) + (m.point[1] - pv[1]) * (m.point[1] - pv[1])
                                           + (m.point[2] - pv[2]) * (m.point[2] - pv[2]));
            if (to_hit < kInsideMoby) break;  // (his chest is inside it: no roof of his)
            room = std::fmin(room, std::clamp((to_hit - kHangRadius) / up_len, 0.0f, 1.0f));
            break;
        }
    }
    // A roof is what is over him in two of the last few ticks at least: a rail he slipped past, over his chest for
    // one, took the point half a unit down and it was a second coming up again. (Room as it is now for the boom's way
    // out below: the first tick of a real one counts there.)
    const float room_now = room;
    if (vec::dot(up, fr.u) > 0.0f && up_len > 1e-3f) {
        const bool put = s.hang_tick + 1 != static_cast<long long>(s.frame_no) || length(vec::sub(s.hang_at, chest)) > kHangPut;
        float lowest = 1.0f, second = 1.0f;
        s.roof_at[s.frame_no % kInWayTicks] = vec::add(chest, vec::mul(up, room));
        s.roof_met[s.frame_no % kInWayTicks] = room < 1.0f;
        for (int i = 0; i < kInWayTicks; ++i) {
            if (put && i != static_cast<int>(s.frame_no % kInWayTicks)) s.roof_met[i] = false;
            const float share = s.roof_met[i] ? std::clamp(vec::dot(vec::sub(s.roof_at[i], chest), fr.u) / up_len, 0.0f, 1.0f) : 1.0f;
            second = std::fmin(second, std::fmax(lowest, share));
            lowest = std::fmin(lowest, share);
        }
        if (!put) room = second;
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
        // (Not by a step of the picture, though, where the boom took the game's picture in this very tick, hung from the
        // ground he left (the game keeps its point there through a jump): the picture's eye stays where it was, slid up to
        // the boom's with the take's ease, its look kept (take_shift). Taken as he came out of a flip onto a ledge 0.9 over
        // the ground he left, the eye went 1.34 up in a tick, hyb-6432 10/14 (Oozla); in 0.4.2 too.)
        if (room < 1.0f && s.taken_tick == static_cast<long long>(s.frame_no) && (1.0f - room) * up_len > kTakeFloorStep) {
            s.take_shift_new = true;
        }
    } else if (room < s.anchor_room) {
        // Down: quickly, not in a tick; put somewhere else, at once. And never up through the roof on the way
        // there: the eye rising to its height under one (after the game's own aim, on a lift) went a quarter
        // unit into it by the ease, and from in there the boom found no way out: it dived into him and came
        // back out a second later.
        const V3 was = vec::sub(s.hang_at, chest);
        if (s.hang_tick + 1 != static_cast<long long>(s.frame_no) || length(was) > kHangPut) s.anchor_room = room;
        else {
            s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(g_tick / 60.0f) / kRoomInSeconds));
            if (up_len > 1e-3f) s.anchor_room = std::clamp(s.anchor_room, 0.0f, std::fmax(room, vec::dot(was, fr.u) / up_len));
        }
    } else {
        s.anchor_room += (room - s.anchor_room) * (1.0f - std::exp(-(g_tick / 60.0f) / kAnchorOutSeconds));
    }
    if (vec::dot(up, fr.u) >= 0.0f) anchor = {chest.x + up.x * s.anchor_room, chest.y + up.y * s.anchor_room, chest.z + up.z * s.anchor_room};
    // (How far it still is over where the roof lets it be.)
    const float over_roof = vec::dot(up, fr.u) >= 0.0f ? up_len * std::fmax(0.0f, s.anchor_room - std::fmin(room, room_now)) : 0.0f;
    const bool roof_new = room_now < room;  // (there in this tick only, so far)
    s.hang_at = anchor;
    s.hang_tick = static_cast<long long>(s.frame_no);
    // Free Movement easing in: to his own eyes' height, where first person is, by its end, from over
    // them or (held low in a jump) under, and from wherever the ease before this one had left it. Let go
    // before it was in, back from there at the close-in drop's rate (at once, the view jumped 0.35 up,
    // then sank and rose again); raised, quicker, and no higher than his eyes (no roof was looked for).
    if (s.fp_ease > 0 || s.ease_off != 0.0f) {
        const float over = vec::dot(vec::sub(anchor, hero_at), fr.u) - kCloseEye;
        if (s.fp_ease == 1) s.ease_from = s.ease_off;
        if (s.fp_ease > 0) {
            s.ease_off = s.ease_from + (over - s.ease_from) * fp_ease_part();
        } else {
            const float most = per_tick(s.ease_off < 0.0f ? 3.0f * kCloseRate : kCloseRate);
            if (!(s.fp_ease_speed > 0.0f)) s.ease_off -= std::clamp(s.ease_off * close_share(), -most, most);
            s.ease_off = std::fmax(s.ease_off, std::fmin(over, 0.0f));
            if (std::fabs(s.ease_off) < 1e-3f) s.ease_off = 0.0f;
        }
        anchor = vec::sub(anchor, vec::mul(fr.u, s.ease_off));
    }
    // Landed on something higher than he left (a jump up onto an Oozla platform), the eye still
    // coming up from where the jump held it: the length is found from where the eye is going (its
    // height over him, under any roof) and the camera hangs from where it is, so it rises into place
    // at the length it will keep, as Deadlocked's does. From the low eye every rule rightly found no
    // room for a look up (the platform's top, by the sweep and by the moby rules alike), took the
    // boom all the way in, and let it back out only once the eye was up: a dive and a slow return.
    // Only where the camera's way down from there to here is clear (a line straight down: else the
    // camera would be inside something, and the length is found from the eye where it is).
    // The way out behind his head, as the hang point rises (the boom going out lifts it from his eyes' height: above): it
    // rises only as high as that way lets it. Lifted into an overhang half a unit behind his head, which the lower point
    // had passed under, the boom met it and came in; the point sank with it, the way was clear again, and half a second
    // on the boom went out once more: in and out by half a unit, over and over, the sticks let go (wide-983, Oozla). The
    // roof over him (above) does not see it: it is not over him. Held where the way was clear the tick before, while from
    // where it would be the way is still met short of the boom; then let up, at the close-in drop's rate.
    {
        const long long frame = static_cast<long long>(s.frame_no);
        const float over = vec::dot(vec::sub(anchor, hero_at), fr.u);
        const auto way_out = [&](const V3& from) {  // how far the boom's sphere goes from there before it meets the level
            const float far = s.boom_length + 0.1f;
            float f = 1.0f;
            return sphere_sweep(mod, memory, from, vec::add(from, vec::mul(dir, far)), kArmRadius, sweep_mask, f, solid) ? f * far - 0.05f : far;
        };
        const float met = s.boom_length - kArmMet;
        // (Off the ground a hold lets up at that rate whatever the way out, and none starts: let go at once as he walked
        // off an edge under the overhang, the point went 1.3 up in a tick and the boom 1.9 in, wide-2012 29/1.)
        const bool air = off_the_ground(memory);
        if (s.arm_tick + 1 != frame || s.boom_put || s.fp_ease > 0 || s.ease_off != 0.0f || g_bot.bot != 0) {
            s.arm_cap = 1e9f;
        } else if (s.arm_cap < 1e8f) {
            if (over > s.arm_cap && (air || !(way_out(anchor) < met))) s.arm_cap += per_tick(kCloseRate);
            if (over > s.arm_cap) anchor = vec::sub(anchor, vec::mul(fr.u, over - s.arm_cap));
            else s.arm_cap = 1e9f;
        } else if (!air && over > s.arm_over + 1e-3f && way_out(anchor) < met) {
            const V3 low = vec::sub(anchor, vec::mul(fr.u, over - s.arm_over));
            if (!(way_out(low) < met)) {
                s.arm_cap = s.arm_over;
                anchor = low;
            }
        }
        s.arm_over = vec::dot(vec::sub(anchor, hero_at), fr.u);
        s.arm_tick = frame;
    }
    const V3 cam_anchor = anchor;
    const bool stands_on_moby = g_bot.bot == 0 && in_ram(memory.read<gaddr>(kHero + 0x33C));  // (Ratchet, not a bot he steers)
    V3 probe = anchor;
    bool rising_onto = false;
    if (stands_on_moby && s.eye_h < s.eye_stand - kSettleGap) {
        const float raise = vec::dot(hero_at, fr.u) + s.eye_stand - vec::dot(anchor, fr.u);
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
    // So too while it is still on its way down under a roof: found from in it, there was no way out at all.
    // (A thing over him in this tick only: from both, the longer. He may only be slipping past it.)
    const bool either = !rising_onto && over_roof > kOverRoof && roof_new;
    if (!rising_onto && over_roof > kOverRoof) {
        probe = vec::sub(anchor, vec::mul(fr.u, over_roof));
        rising_onto = true;
    }
    float want = distance, probe_want = 0.0f, probe_inside = 0.0f;
    // (A moby that touched the camera and took the boom in keeps it from going back out to there, 0.5 short of where it
    // touched, while he, the boom's way and the moby are as they were: the moby still touches where the camera was. The
    // touch is asked only where the camera is: in, it touched no more (in close the boom hangs lower, under the moby too),
    // and half a second on it went back out, touched the moby again and came in by a third of a unit, over and over with
    // the sticks let go (lr-1007, a step of Oozla's spiral stair just behind his head).)
    const bool carried = s.boom_touched != 0 && s.boom_touched_tick + 1 == static_cast<long long>(s.frame_no)
                         && length(vec::sub(hero_at, s.touched_hero)) < kTouchMoved && vec::dot(dir, s.touched_dir) > kTouchTurned
                         && moby_touching(mod, memory, s.touched_eye, kMobyTouch, s.boom_touched);
    gaddr touched = 0;
    float touched_want = 0.0f;  // (what the touch asks: 0.5 short of where the boom's line meets the moby)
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
        // Mobys (crates, enemies, platforms; not his own ship, passed_moby): Deadlocked's rule (fps_cam_place;
        // rac4-camera-review.md 1.5 step 4, R5): the boom passes through them, unless the camera already
        // touches one (a 0.51 moby query round where it is now): then that one shortens it, to 0.5 short of
        // where the line meets it. So a crate or an enemy crossing the line, or a platform's thin floor, never
        // yanks it in. (That one, and not whichever the line meets first: with a creature at the camera, a
        // guard's head on Todano's ceiling, reaching down over him for a tick, had it dive to a quarter unit.
        // Nor one the eye's own point is inside: there is no way out of that along the boom.) The moby he stands on is his floor where the boom meets it under his feet (a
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
            float from_at[3] = {a0[0], a0[1], a0[2]};
            for (int tries = 0; tries < 4 && level_line(mod, memory, from_at, end, in, true) && in.hit && in.moby != 0; ++tries) {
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
                        want = std::fmax(std::fmin(want, e - kMobyRoom), kBoomMin);
                        s.boom_inside = std::fmin(s.boom_inside, e);
                    }
                    break;
                }
                if (e > kInsideMoby && !passed_moby(memory.read<std::int16_t>(in.moby + kMobyClass))
                    && moby_touching(mod, memory, read_v3(memory, camera + kCamEye), kMobyTouch, in.moby)) {
                    want = std::fmax(std::fmin(want, e - kMobyRoom), kBoomMin);
                    touched = in.moby;
                    touched_want = std::fmax(e - kMobyRoom, kBoomMin);
                    break;
                }
                from_at[0] = in.point[0] + dir.x * 0.05f, from_at[1] = in.point[1] + dir.y * 0.05f, from_at[2] = in.point[2] + dir.z * 0.05f;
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
            } else if (!(s.plat_floor && s.eye_jump && feet_h > s.plat_floor_h - kPlatFloorBelow)) {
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
                if (!level_line(mod, memory, h3, l3, down, true) || down.hit) clear = false;  // (not for the camera object: it is at this very eye)
            }
            if (clear && !either) {
                break;
            }
            if (clear) probe_want = want, probe_inside = s.boom_inside;
        }
    }
    if (either && probe_want > want) {
        want = probe_want;
        s.boom_inside = probe_inside;
    }
    if (touched != 0) {
        s.boom_touched = touched;
        s.touched_len = s.boom_length;  // (where the camera is: this tick's length is still to come)
        s.touched_eye = read_v3(memory, camera + kCamEye);
        s.touched_hero = hero_at;
        s.touched_dir = dir;
        s.touched_want = touched_want;
        s.boom_touched_tick = static_cast<long long>(s.frame_no);
    } else if (carried) {
        // (Never further in than the touch itself asked: a moby the boom's line meets past the camera asks for little or
        // nothing, and 0.5 short of where the camera was, then again from there at the next touch, walked the boom in to
        // 1.27 with 2.1 free behind him, down to a quarter unit in a level's run: stuck.py, Maktar 2/1 at 60 and -20.)
        want = std::fmin(want, std::fmax(s.touched_want, std::fmax(s.touched_len - kMobyRoom, kBoomMin)));
        s.boom_touched_tick = static_cast<long long>(s.frame_no);
    } else {
        s.boom_touched = 0;
    }
    anchor = cam_anchor;
    const bool open = want >= distance - 1e-3f;
    const float hang_high = vec::dot(anchor, fr.u), hang_over = hang_high - vec::dot(hero_at, fr.u);
    s.want_ring[s.want_at] = open ? 1e9f : want;  // (only what is in the way is held, not the game's own distance easing)
    s.want_over[s.want_at] = hang_over;
    s.want_high[s.want_at] = hang_high;
    const int want_hold = ticks_for(kWantHold);  // (the ring's first want_hold: half a second)
    s.want_at = (s.want_at + 1) % want_hold;
    // (Not one from lower down: the point it hangs from comes up again as the boom goes out, and with it the way out
    // over the ground behind him. Held to what the lower one had let it, the boom went out after a look up, Aim let
    // go, in four steps with half a second between them.)
    // (And it holds the boom from going out only: in, it goes for what is there, in two of the last few ticks at
    // least. Held for that too, one tick's touch of an edge he ran past took it from 6 to a quarter unit and back.)
    // (Nor one of a thing that only falls back behind him, a wall he has just come past: its way out grows by a
    // little each tick, and what it was before is over. Held, the camera stood in his head for most of a second.)
    float held = 1e9f, nearest = 1e9f, in_way = 1e9f, later = want;
    bool receding = true;
    for (int i = 0; i < want_hold; ++i) {
        const int at = (s.want_at + want_hold - 1 - i) % want_hold;  // (this tick's first, then the one before)
        const float then = std::fmin(s.want_ring[at], distance);
        receding = receding && then <= later + 1e-3f && later - then <= per_tick(kBoomRecede);
        later = then;
        if (hang_over > s.want_over[at] + kHangRose && hang_high > s.want_high[at] + kHangRose) continue;
        if (i < kInWayTicks) {
            in_way = std::fmin(in_way, std::fmax(nearest, s.want_ring[at]));
            nearest = std::fmin(nearest, s.want_ring[at]);
        }
        if (!receding) held = std::fmin(held, s.want_ring[at]);
    }
    const float now = want;
    want = std::fmin(want, held);
    const bool under_way = s.boom_speed > 0.0f || s.boom_out > 0;
    if (s.boom_out > 0) --s.boom_out;
    const float before = s.boom_distance, short_by = before - s.boom_length, length_before = s.boom_length;
    s.boom_distance = distance;
    // (Coming in two ticks running, by however little: followed as it comes, each tick. Held for a step of 0.05 first, a
    // wall met aslant as the view turned slowly, or a creature walking into the camera, brought it in by a twentieth
    // every other tick, a judder of the picture for a second or more. A length that goes in and out by a hair never
    // comes in two ticks running.)
    bool coming_in = true;
    for (int i = 0; i < 2; ++i) {
        const int at = (s.want_at + want_hold - 1 - i) % want_hold, then = (at + want_hold - 1) % want_hold;
        coming_in = coming_in && s.want_ring[at] < s.want_ring[then] - kComingIn;
    }
    if (open && held > distance && s.boom_speed <= 0.0f && short_by <= kBoomSlack && std::fabs(distance - before) <= per_tick(kBoomFollowIn)) {
        // Nothing in the way, and at its full length: that length followed as it changes (Camera
        // Position on Standard has the game's own, which eases as he moves), what is left of the way to
        // it eased. By the rules for walls below, the game's smooth ease came in steps of 0.05.
        s.boom_length = distance - short_by * std::exp(-(g_tick / 60.0f) / kBoomInSeconds);
        s.boom_clear = 0;
    // In at once; out only once the way has been clear a moment and by more than a little, then
    // eased (a length that goes in and out by a hair each tick is the shake).
    } else if (now < s.boom_length - 0.05f || in_way < s.boom_length - 0.05f || (coming_in && now < s.boom_length - kComingIn)) {
        // In: at once only if the camera would be behind a level face (seen through it); else
        // quickly but smoothly, so a ledge or a pillar passing does not jerk it.
        // A wall come at steadily (backing into it) is followed as it is: eased, the length lagged it
        // by half a unit, crossed the face and snapped the rest each few ticks (a staircase).
        // (Not where it has just taken the picture over from a camera of the game's, which stood there
        // already: after a swing at Barlow's start that was a step of 0.9 in the tick he landed, at most.)
        const bool behind = s.boom_length > s.boom_inside && s.take_ease == 0;
        if (behind || s.boom_length - now <= per_tick(kBoomFollowIn)) s.boom_length = std::fmin(s.boom_length, now);
        else if (in_way < s.boom_length) s.boom_length += (in_way - s.boom_length) * (1.0f - std::exp(-(g_tick / 60.0f) / kBoomInSeconds));
        // (Coming in already, and the way in shorter again by more than is followed at once: in the tick that waits to see
        // it a second time, on in as it was going. It stood still that tick: a stutter of the picture, in by 0.11, still,
        // in by 0.11, as a creature came up behind the camera.)
        else if (coming_in) s.boom_length = std::fmax(now, s.boom_length - s.boom_in_step);
        s.boom_clear = 0;
        s.boom_speed = 0.0f;
    } else if (want > s.boom_length + (under_way ? 0.0f : kBoomSlack)) {
        // Out, once clear a moment; an ease under way goes on until it arrives.
        if (under_way || ++s.boom_clear >= ticks_for(kBoomClearTicks)) {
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
    s.boom_in_step = std::fmax(0.0f, length_before - s.boom_length);
    if (s.boom_put) {  // (put somewhere else: above)
        s.boom_length = std::fmin(now, distance);
        s.boom_speed = s.boom_in_step = 0.0f;
        s.boom_clear = 0;
        s.boom_put = false;
    }
    if (s.boom_turned && now < s.boom_length) {  // (turned to the game's way in one step: kTurnedIn)
        s.boom_length = now;
        s.boom_speed = s.boom_in_step = 0.0f;
        s.boom_clear = 0;
    }
    if (s.fp_ease > 0) {
        // Free Movement easing in: the boom in along the view (its hang point down to his eyes: above).
        const float was = s.boom_length;
        s.boom_length = std::fmin(s.boom_length, s.fp_ease_from + (kBoomMin - s.fp_ease_from) * fp_ease_part());
        s.fp_ease_speed = was - s.boom_length;
        s.boom_speed = 0.0f;
    } else if (s.fp_ease_speed > 0.0f) {
        // Let go before it was in: at rest over a few ticks, then back out.
        s.fp_ease_speed *= std::pow(0.5f, g_tick);
        if (s.fp_ease_speed < 0.01f) s.fp_ease_speed = 0.0f;
        s.boom_length = std::fmax(std::fmin(s.boom_length, kBoomMin), s.boom_length - s.fp_ease_speed);
        s.boom_speed = 0.0f;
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
    // The height the game adds on over the hang point: the boom's own, but in the first tick it writes the camera after the
    // game's own had it, the game's as it left it, and the hang point put that much lower. (The game may put its own back
    // within that frame: back from a scene at Endako's checkpoint, its 2.79 again in the tick the boom took its picture,
    // the eye was drawn 0.79 over the boom's for that tick alone, and back down the next.)
    const float game_added = memory.read<float>(state + kStateHeightNow);
    const bool first_write = !(s.view_state == state && s.view_tick + 1 == s.frame_no);
    const float added = g_bot.bot == 0 && first_write && game_added > 0.5f && game_added < 5.0f ? game_added : kHangHeight;
    memory.write<float>(state + kStateHeight, added);
    memory.write<float>(state + kStateHeightNow, added);
    s.view_added = added;
    memory.write<float>(state + kStateHeightVel, 0.0f);
    // Camera Position: Going Commando's own looks 6.3 degrees down at its length (its look point 0.5
    // under its eye at 4.65), the same angle however far the boom is in. (Over him: a bot's is level.)
    float look_drop = s.distance_style == 1 && g_bot.bot == 0 ? shown * kStandardLookDown : 0.0f;
    float extra = 0.0f;  // (the picture's turn across, as it eases off)
    const float shift_left = s.take_ease > 0 ? take_left() : 0.0f;  // (the picture's eye off the boom's: its share still shown)
    if (s.take_ease > 0) {
        const float now = take_left();
        look_drop += (s.take_drop * shown - look_drop) * now;  // (by its length: the same angle as the boom comes in)
        extra = s.take_extra * now;
        if (s.fp_ease == 0) {  // (Aim easing in: the look it was pressed at stays, into first person)
            --s.take_ease;
            s.take_step = s.take_lift * (now - take_left());
        }
    }
    if (s.steeper_ease > 0) {
        const float e = static_cast<float>(s.steeper_ease) / static_cast<float>(ticks_for(kTakeEaseTicks));
        // (By the lift shown: a take's past the highest or lowest, as it eases off.)
        const float rise = std::sin(s.boom_lift + s.over_shown), across = std::cos(s.boom_lift + s.over_shown);
        const float rest = std::atan2(rise + look_drop / std::fmax(shown, 0.05f), across);
        // (Into first person meanwhile, the look kept: brought to first person's steepest as the boom goes in, not cut to it as
        // first person begins. A slam's 81.7 degrees down, taken whole, was 78.5 a tick after the ease, hyb-3904 11/4. Kept as
        // brought: Aim let go before it was in, the look goes on from there, not back to the steeper one at once.)
        if (s.fp_ease > 0) {
            const float most = std::asin(kSteepestView);
            s.steeper += (std::clamp(s.steeper, -most, most) - s.steeper) * fp_ease_part();
        }
        const float down = std::clamp(rest + (s.steeper - rest) * e * e * (3.0f - 2.0f * e), -kSteepestLook, kSteepestLook);
        look_drop = shown * (across * std::tan(down) - rise);
        s.steeper_tick = static_cast<long long>(s.frame_no);
        if (s.fp_ease == 0) --s.steeper_ease;
    }
    s.boom_drop = look_drop / std::fmax(shown, 0.05f);
    s.boom_extra = g_bot.bot == 0 ? extra : 0.0f;
    // A picture over him: its eye off the boom's, found in this first tick, eased out with the take. The eye and the point
    // it looks at both moved by it: the picture slides over him to the boom's side, its look kept.
    if (s.take_shift_new) {
        s.take_shift = vec::sub(s.take_seen, vec::add(anchor, v));
        s.take_shift_new = false;
        s.shift_eased = s.fp_ease > 0 ? fp_ease_part() : 0.0f;
    }
    // (Into first person meanwhile, where the take's ease waits: brought down with that ease, none left by its end, as
    // first person is from his own eyes. Kept whole through it, the view would step by all of it as first person began.
    // Aim let go before it was in, what is left of it eases out with the take, from there.)
    if (s.fp_ease > 0) {
        const float part = fp_ease_part();
        if (part > s.shift_eased) {
            s.take_shift = vec::mul(s.take_shift, part < 1.0f ? (1.0f - part) / (1.0f - s.shift_eased) : 0.0f);
            s.shift_eased = part;
        }
    } else {
        s.shift_eased = 0.0f;
    }
    const V3 slide = vec::mul(s.take_shift, shift_left), drawn_at = vec::add(anchor, slide);
    align_view(memory, state, fr.u, drawn_at, g_bot.bot != 0 ? height : added, look_drop, slide);
    // (Short of OpenRAC's own mouse turn to come, above: the same boom turned back about up by it.)
    V3 w = v;
    if (ahead != 0.0f) {
        const V3 l = fr.to_local(v);
        const float c = std::cos(-ahead), sn = std::sin(-ahead);
        w = fr.to_world({l.x * c - l.y * sn, l.x * sn + l.y * c, l.z});
    }
    write_v3(memory, state + kStateOrbits[0], w);
    write_v3(memory, state + kStateOrbits[1], w);
    s.orbit_written = w;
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
    s.eye_written = vec::add(drawn_at, v);  // (where the picture's eye is to be, OpenRAC's turn made)
    s.eye_written_ok = true;
    write_v3(memory, camera + kCamEye, vec::add(drawn_at, w));
    for (gaddr off : kStateEyeSprings) memory.write<float>(state + off, 0.0f);
    s.boom_wrote = s.frame_no;
    s.away_place = s.away_looked = false;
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

// The Swingshot's camera (the game's own) is moved each tick from where it was toward its place behind him,
// pushed out of whatever it meets, so it can stay behind a pillar he swings past until he lands. Begun from
// the game's own camera it seldom does; from the mod's, in close at a wall or off to a side, it often did.
// Hung up so, it is put on his side of the thing: as a swing begins at once (the picture is still at the
// camera before it), and later on with the glide the game has between two of its cameras.
constexpr std::int16_t kSwingCamera = 7;
constexpr gaddr kCamLastEye = 0x64;                                      // vec of a camera: where that move begins
constexpr gaddr kSwingWay = 0x70, kSwingBack = 0xA0, kSwingOver = 0xB0;  // of its state: the way it looks, how far behind him, how high
constexpr gaddr kSwingHeld = 0xC0;                                       // the node he hangs on
constexpr gaddr kBlockEye = 0x50, kBlockRows = 0x1E0;                    // the picture's eye under the slot, its three rows above it
constexpr gaddr kBlockBefore = 0x04, kBlockGlide = 0x103, kBlockGlideTicks = 0x184;  // the camera before this one; the next glide's kind (2: round him), its ticks
constexpr float kHungOff = 0.7f, kHungFar = 1.5f;  // the camera off its place, and the level between him and it or it so much farther from him
constexpr int kHungTicks = 3, kHungGlideTicks = 24;
void swing_camera_free(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr slot = camera_slot(mod), camera = memory.read<gaddr>(slot);
    const int before = std::exchange(s.swing_hung, 0);
    const gaddr held = std::exchange(s.swing_node, 0);
    if (!in_ram(camera) || memory.read<std::int16_t>(camera + kCamType) != kSwingCamera) return;
    const gaddr state = memory.read<gaddr>(camera + kCamState), last = memory.read<gaddr>(slot + kBlockBefore);
    if (!in_ram(state) || !in_ram(last) || last == camera) return;
    s.swing_node = memory.read<gaddr>(state + kSwingHeld);
    const bool begun = s.swing_node != held;
    const V3 way = unit(read_v3(memory, state + kSwingWay), {0, 0, 0});
    const float back = memory.read<float>(state + kSwingBack), over = memory.read<float>(state + kSwingOver);
    if (length(way) < 0.5f || !(back > 1.0f && back < 12.0f) || !(over > -1.0f && over < 6.0f)) return;
    const V3 eye = read_v3(memory, camera + kCamEye), him = vec::add(body_position(memory), {0, 0, over});
    const V3 place = vec::sub(him, vec::mul(way, back));
    if (length(vec::sub(eye, place)) < kHungOff) return;
    if (length(vec::sub(eye, him)) < back + kHungFar) {
        // (Both ways: the level's faces have one side, and a ledge he fell past is seen from above alone.)
        const float a[3] = {him.x, him.y, him.z}, b[3] = {eye.x, eye.y, eye.z};
        LineHit there, again;
        if (!level_line(mod, memory, a, b, there) || !level_line(mod, memory, b, a, again)) return;
        if (!there.hit && !again.hit) return;
    }
    s.swing_hung = before + 1;
    if (!begun && s.swing_hung < ticks_for(kHungTicks)) return;
    float room = 1.0f;
    if (!sphere_sweep(mod, memory, him, place, kMobyRoom, memory.read<std::uint32_t>(level0_global(mod, kCamPointMask)), room)) return;
    const float out = room < 1.0f ? room * back - 0.05f : back;
    if (out < 1.0f) return;  // (no room on his side either)
    const V3 spot = vec::sub(him, vec::mul(way, out));
    if (length(vec::sub(eye, spot)) < kHungOff) return;  // (it is as near as it can be)
    s.swing_hung = -ticks_for(kHungGlideTicks);          // (one at a time)
    write_v3(memory, camera + kCamLastEye, spot);
    if (begun) return;
    // The glide begins at the camera before this one: that one, at rest, given the picture as it is.
    for (gaddr row = 0; row < 0x30; row += 0x10) write_v3(memory, last + row, read_v3(memory, slot + kBlockRows + row));
    write_v3(memory, last + kCamEye, read_v3(memory, slot - kBlockEye));
    memory.write<std::uint8_t>(slot + kBlockGlide, 2);
    memory.write<std::int32_t>(slot + kBlockGlideTicks, ticks_for(kHungGlideTicks));
    memory.write<std::int16_t>(slot + kPhaseAboveSlot, 1);
}

// The game's follow camera set up anew in its other state record, its blend from the last picture begun (the phase over
// the slot), the boom the view until then: that tick's picture would be the game's fresh one, not the boom's. The boom
// is put in the new record first and the blend cut, as at a missile's end (missile_over). Two ticks after a Visibomb's
// flight under a boss's camera slot, the game's picture 16 units back and level, one tick between two of the boom's,
// bossD 13512 5/5. (Not where the follow camera is no longer the boom's: a place's own camera's blend goes on.)
void record_swapped(gaddr camera, gaddr turn, gaddr tilt) {
    if (s.mod == nullptr || !s.modern || !s.boom_owned || s.view_state == 0 || s.view_tick != static_cast<long long>(s.frame_no)
        || g_bot.bot != 0)
        return;
    const auto memory = s.mod->memory();
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    const gaddr slot = camera_slot(*s.mod);
    if (!in_ram(state) || state == s.view_state || memory.read<gaddr>(slot) != camera) return;
    const std::int16_t phase = memory.read<std::int16_t>(slot + kPhaseAboveSlot);
    memory.write<std::int16_t>(slot + kPhaseAboveSlot, 0);
    if (!mod_camera_here(*s.mod, memory, camera)) {
        memory.write<std::int16_t>(slot + kPhaseAboveSlot, phase);
        return;
    }
    memory.write<float>(turn, 0.0f);
    memory.write<float>(tilt, 0.0f);
    boom_tick(*s.mod, memory, camera, 0.0f);
    hold_springs(true);
}

// The Visibomb Gun's missile over: in that very tick the game sets its follow camera anew behind him and
// draws it. The boom is put there first (in the camera's tick, before view_hook_after), as it was at the
// shot, or that picture had a tick to itself before the boom's. What the game read off the stick for this
// tick (`turn`, `tilt`) was the missile's.
void missile_over(gaddr camera, gaddr turn, gaddr tilt) {
    if (!s.missile || !s.modern || !s.boom_owned) return;
    const auto memory = s.mod->memory();
    if (memory.read<std::int32_t>(kHeroState) == kRemoteState) return;
    // (A burst near him and the game eases back from the missile's camera to its own over a second, level
    // whichever way he looked: none of that, the view is the boom's at once, as after the others.)
    const gaddr slot = camera_slot(*s.mod);
    if (memory.read<gaddr>(slot) != camera) return;
    const std::int16_t phase = memory.read<std::int16_t>(slot + kPhaseAboveSlot);
    memory.write<std::int16_t>(slot + kPhaseAboveSlot, 0);
    if (!mod_camera_here(*s.mod, memory, camera)) {
        memory.write<std::int16_t>(slot + kPhaseAboveSlot, phase);
        return;
    }
    s.missile = false;
    memory.write<float>(turn, 0.0f);
    memory.write<float>(tilt, 0.0f);
    // (Shot out of the game's own aim, Aim Movement off, its camera the view: the way he aimed is the game's camera's,
    // set anew behind him in this tick. The boom's own heading is from before that aim (boom_tick's `looked`).)
    s.aim_shot_over = !s.remote_from_boom && !s.aim_move;
    boom_tick(*s.mod, memory, camera, 0.0f);
    s.aim_shot_over = false;
    hold_springs(true);  // (the game moves its eye after this, in this tick: 2.7 degrees off for it, with the boom short)
}
