// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): each frame: Aim
// Movement, turrets, the mouse's and gyro's turn, and the camera placed.

// Aim with movement: Going Commando's own first-person mode while the aim button is held (it walks
// with the left stick, looks with the right, fires at the center: docs/notes/rac2-aim-movement.md).
// In: the view put where the camera looked, the mode's word set (the player's own setting kept).
// Out: the setting put back, the gun back in his hand at once, the boom behind him along the view,
// close, easing out. If the game does not take it (a state that allows no first person), the aim
// button is the game's aim for that press.
constexpr BootData kHeroFirstPersonRates = kHero + 0x14F0;  // f32 pitch rate, +4 yaw rate
constexpr BootData kHeroFirstPersonEye = kHero + 0x151C;    // f32: the eye's height
constexpr BootData kHeroGunAway = kHero + 0x14F8;

// The first-person view set to look where the camera looks, no steeper than kSteepestView (true
// when it was).
bool view_from_camera(const openrac::Memory& memory, gaddr camera) {
    V3 f;
    if (s.boom_was_view && s.boom_wrote + 1 == s.frame_no) f = boom_look();
    else if (!view_of(memory, camera, f)) return false;
    // About the up the game's first person turns about (a planetoid's too).
    const Frame fr = frame_about(first_person_up(memory));
    V3 l = fr.to_local(f);
    l.z = std::clamp(l.z, -kSteepestView, kSteepestView);
    const float h = std::sqrt(l.x * l.x + l.y * l.y), wanted = std::sqrt(1.0f - l.z * l.z);
    if (h > 1e-6f) l = {l.x * wanted / h, l.y * wanted / h, l.z};
    write_v3(memory, kHeroFirstPersonAim, fr.to_world(l));
    memory.write<float>(kHeroFirstPersonRates, 0.0f);
    memory.write<float>(kHeroFirstPersonRates + 4, 0.0f);
    memory.write<float>(kHeroFirstPersonEye, 1.5f);
    return true;
}

// The boom's lift that looks `down` (radians): as much lower as Camera Position's own look down is (the lift
// of the look itself, that look down came on top of it: 3 to 6 degrees lower at each Aim let go).
float lift_looking(float down) {
    const float own = s.distance_style == 1 ? kStandardLookDown : 0.0f;
    return std::clamp(down - std::asin(std::clamp(own * std::cos(down), -1.0f, 1.0f)), kBoomLowest, kBoomHighest);
}

// First person: the follow camera kept behind the look all the while, as Up Your Arsenal keeps its two in
// step. Where the game ends first person by itself (a bot thrown, a turret, deep water), its next picture is
// that camera's, and it stood the way he faced as he began to look: a tick of another view, or one that stayed.
void camera_behind_look(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (!in_ram(state)) return;
    const Frame fr = frame_about(camera_up(mod, memory));
    const V3 look = fr.to_local(read_v3(memory, kHeroFirstPersonAim)), orbit = fr.to_local(read_v3(memory, state + kStateOrbits[1]));
    if (look.x * look.x + look.y * look.y < 1e-4f || orbit.x * orbit.x + orbit.y * orbit.y < 1e-4f) return;
    turn_camera(memory, camera, wrap_pi(std::atan2(-look.y, -look.x) - std::atan2(orbit.y, orbit.x)));
    // The Visibomb Gun in hand: the camera itself at his eyes along the look too. Its shot ends first person, and the
    // missile's camera (cam_follow_create, L00_0038F178) blends in from the follow camera: from behind him at its
    // length, Ratchet in the picture for two frames, then down to the ground (Aim Movement on; off, from the game's own
    // aim's camera at his eyes, as the game shipped: the user's playtest of 0.4.3, 2026-12-19; in 0.4.2 too). Its
    // springs put it back behind him in the tick after any other end of first person, under the boom's.
    const gaddr in_hand = memory.read<gaddr>(kHeroHand);
    if (!in_ram(in_hand) || memory.read<std::int16_t>(in_hand + kMobyClass) != kVisibombGunClass) return;
    const V3 aim = unit(read_v3(memory, kHeroFirstPersonAim), {0, 0, 0}), fwd = unit(read_v3(memory, camera), {0, 0, 0});
    if (length(aim) < 0.5f || length(fwd) < 0.5f) return;
    for (gaddr row = 0; row < 0x30; row += 0x10) write_v3(memory, camera + row, carry_turn(read_v3(memory, camera + row), fwd, aim));
    const float eye = memory.read<float>(kHeroFirstPersonEye);
    write_v3(memory, camera + kCamEye, vec::add(read_v3(memory, kHeroPosition), vec::mul(first_person_up(memory), eye > 0.5f && eye < 3.0f ? eye : 1.5f)));
}

// First person: his body turned after the look as strafing turns it, its turn carried on from tick to tick. The
// game's first person begins each tick from the turn the last strafe left there, and never keeps its own
// (rac2-decomp L00_002D3798-aim-g8.c:153-160 against L00_002B35A0.c:34-40): a strafe let go of in mid-turn held
// him aside the whole while, up to 100 degrees off his look, and a Charge Boots dash went that way.
void body_after_look(const openrac::Memory& memory) {
    memory.write<float>(kHeroStrafeTurn, memory.read<float>(kHeroTurnCarry));
}

constexpr float kCloseArm = 1.3f;  // the boom's length as first person ends
// Out of first person: the boom put behind him along the view, close, easing out (in the frame of
// the camera's up, a planetoid's too).
// The up the look was last turned by (first_person_carry, the tick before), not the camera's now: the
// boom turns its heading on from that up to the camera's in its own tick, its tilt kept. Measured
// by the camera's up now, the look missed this tick's turn, and the boom kept a tilt that much off (a
// Gravity Boots jump on Oozla's walkway, the camera's up turning 2 degrees a tick: 1.9, wide-3214 11/0).
void boom_behind_view(const openrac::Mod& mod, const openrac::Memory& memory) {
    const V3 v = read_v3(memory, kHeroFirstPersonAim);
    memory.write<std::int32_t>(kHeroAimMode, 0);
    memory.write<float>(kHeroGunAway, 0.0f);
    const V3 now = camera_up(mod, memory);
    // (Under the world's gravity too: easing back to straight up off a Gravity Boots surface, the look is carried by it.)
    const bool carried = std::fabs(length(s.fp_up) - 1.0f) < 1e-3f;
    const Frame fr = frame_about(carried && vec::dot(s.fp_up, now) >= kCarryMost ? s.fp_up : now);
    const V3 back = fr.to_local(vec::mul(v, -1.0f));
    const float h = std::sqrt(back.x * back.x + back.y * back.y);
    if (h <= 1e-3f) return;
    s.boom_yaw = std::atan2(back.y, back.x);
    s.boom_yaw_written = s.boom_yaw;
    s.boom_heading = s.boom_heading_written = fr.to_world({back.x / h, back.y / h, 0.0f});
    s.boom_up = fr.u;  // (the up this heading is across: on a planetoid, not the one he began to aim on)
    s.boom_turn = 0.0f;
    const float down = std::asin(std::clamp(back.z, -1.0f, 1.0f));
    s.boom_lift = lift_looking(down);
    // (His eyes look steeper than the boom stands: the picture keeps that look, and eases off it.)
    s.steeper = down;
    s.steeper_ease = s.boom_lift <= kBoomLowest || s.boom_lift >= kBoomHighest ? ticks_for(kTakeEaseTicks) : 0;
    s.take_ease = 0;
    s.take_shift_new = false;
    s.take_step = s.over_shown = 0.0f;
    s.boom_length = kCloseArm;
    s.boom_speed = s.boom_in_step = 0.0f;
    s.boom_out = ticks_for(kBoomOutTicks);  // (looking up, the ground behind lets it out a little at a time: it stopped, and went on a second later)
    eye_at(kCloseEye);  // (from the height his eyes were at, not over his head)
    s.close_drop = kHangHeight - kCloseEye;
    s.boom_clear = ticks_for(kBoomClearTicks);
    s.boom_owned = true;
    s.boom_placed = true;
    s.boom_fresh = false;
    for (float& w : s.want_ring) w = 1e9f;
    s.fp_grace = 10;
    // The game's hang point did not follow him while he looked in first person: put over his feet
    // now, still, so the first view back is not from where he started aiming (the jerk out of it).
    if (const gaddr camera = find_camera(mod); camera != 0) {
        if (const gaddr state = memory.read<gaddr>(camera + kCamState); in_ram(state)) {
            write_v3(memory, state + kStateAnchor, vec::add(read_v3(memory, state + kStateFeet), s.hero_step));
            for (gaddr off : kStateSmoothVel) write_v3(memory, state + off, {0, 0, 0});
        }
    }
}

// A menu over play has the game stopped, and the mod stands still with it: play goes on as it was (a turn
// of the view at its speed, Aim held on, a throw, the camera's eases and the springs it holds), as the
// game's own does. The tick a menu is asked for in is none of play's either: the game does nothing else in
// it (rac2-decomp levels/shared/L00_0036F488-g8.c returns before his update).
void stopped_frame() {
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const std::int32_t state = memory.read<std::int32_t>(kHeroState), ticks = memory.read<std::int32_t>(kHeroStateTicks);
    const bool no_update = state == s.stopped_state && ticks == s.stopped_ticks;
    s.stopped_state = state;
    s.stopped_ticks = ticks;
    const int phase = mod.play_status().phase;
    s.stopped = phase == OPENRAC_PLAY_MENU
        || (phase == OPENRAC_PLAY_PLAYING && no_update && memory.read<std::int32_t>(boot_global(mod, kModeAsked)) >= 0);
}

// Aim Movement's view held through a menu: the game's First Person Mode is the player's own while it is up
// (a row of one shows it; not in the weapon wheel, play's own picture behind it), and the view's again as play
// goes on (on_pad, frame), unless it was changed there, or Style or Aim Control were: the view begins anew.
void lend_first_person(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (s.first_person_lent || !(s.fp_active || s.tp_active) || mod.play_status().phase != OPENRAC_PLAY_MENU
        || memory.read<std::int32_t>(boot_global(mod, kMenuKind)) == kWheelKind) {
        return;
    }
    memory.write<std::int32_t>(boot_global(mod, kFirstPersonToggle), s.fp_saved);
    s.first_person_lent = true;
}

void menu_over(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (!s.first_person_lent) return;
    s.first_person_lent = false;
    const gaddr toggle = boot_global(mod, kFirstPersonToggle);
    if (memory.read<std::int32_t>(toggle) != s.fp_saved || !s.modern || !s.aim_move) {
        s.fp_active = s.tp_active = false;
        return;
    }
    memory.write<std::int32_t>(toggle, s.fp_active ? 1 : 0);
}

// Out of Aim's first person by the game itself (hurt where he stands), within the camera's own tick: the picture of
// that tick is its follow camera's, before the boom is put close behind the look at the tick's end (aim_move_tick).
// Kept behind the look all the while (camera_behind_look), that camera is still at its own length and height, 10
// away under a boss's: its arm and the point it hangs from are put where the boom's will be (boom_behind_view) and
// its view given whole along the look, so the tick is all but the boom's first. (Left, one tick of the far picture
// between first person and the boom: two cuts a tick apart, 9 degrees and 9.9 u, then 8.5 u back, and 87 degrees
// each where he looked steeply down; fp_hurt.py.)
void first_person_out(std::uint32_t camera) {
    if (!s.fp_active || s.mod == nullptr) return;
    const auto memory = s.mod->memory();
    if (memory.read<std::int32_t>(kHeroState) != kHurtState) return;
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    const V3 look = read_v3(memory, kHeroFirstPersonAim);
    const float ll = length(look);
    if (!in_ram(state) || ll < 0.5f) return;
    const V3 up = camera_up(*s.mod, memory);
    const Frame fr = frame_about(up);
    const V3 back = fr.to_local(vec::mul(look, -1.0f / ll));
    const float flat = std::sqrt(back.x * back.x + back.y * back.y);
    if (flat <= 1e-3f) return;
    const float lift = lift_looking(std::asin(std::clamp(back.z, -1.0f, 1.0f)));
    const float out = kCloseArm * std::cos(lift) / flat;
    const V3 arm = fr.to_world({out * back.x, out * back.y, kCloseArm * std::sin(lift)});
    // (The game hangs its arm its own height over the point written, align_view.)
    const V3 hang = vec::add(body_position(memory), vec::mul(up, kCloseEye - memory.read<float>(state + kStateHeight)));
    const V3 shift = vec::sub(vec::add(hang, arm), vec::add(read_v3(memory, state + kStateAnchor), read_v3(memory, state + kStateOrbits[1])));
    write_v3(memory, state + kStateAnchor, hang);
    write_v3(memory, state + kStateOrbits[1], arm);
    for (gaddr off : kStateEyes) write_v3(memory, state + off, vec::add(read_v3(memory, state + off), shift));
    write_v3(memory, camera + kCamEye, vec::add(read_v3(memory, camera + kCamEye), shift));
    write_v3(memory, camera + kCamViewBefore, vec::mul(look, 1.0f / ll));
    memory.write<float>(state + kStateStartShare, 1.0f);
    memory.write<std::int16_t>(state + kStateStartBlend, 2);
}

// Aim Movement: On. The aim button held switches to the other view: from third person to first person
// (where the player can keep moving), or, for a player who plays in first person (the game's own
// option on), to the Modern third-person camera and its crosshair. Let go, the view goes back,
// looking where it looked.
void aim_move_tick(openrac::Mod& mod) {
    const auto memory = mod.memory();
    const gaddr toggle = boot_global(mod, kFirstPersonToggle);
    // The Pulse Rifle and the Vaporizer do not fire, nor show their own reticle, for the first 40 ticks of first
    // person (rac2-decomp levels/shared/L00_003A2EE0-g8.c, L00_003E3A18-g8.c): about what the game's own aim
    // takes to come in. The mod's is in by then, and until 0.4.2 a Fire pressed in that time was lost. (The game
    // runs the gun in hand twice in the tick its first person begins, and the first run sets the wait anew.)
    const auto no_wait = [&] { memory.write<std::int32_t>(kHeroAimWait, 0); };
    if (s.fp_back > 0) {
        --s.fp_back;
        no_wait();
    }
    // Any item in hand (a weapon, the wrench, a gadget), as the game's own aim (L1's look) takes any.
    // On a planetoid too: the game's first person, its look carried round with him (first_person_carry).
    // (Not steering a bot or a missile: let go that very tick, or the bot's first view was his eyes'.)
    const bool held = s.fp_want && !s.fp_refused && memory.read<std::uint8_t>(kHeroForm) == 0
        && memory.read<gaddr>(kHeroVehicle) == 0 && mod.play_status().phase == OPENRAC_PLAY_PLAYING
        && memory.read<std::int32_t>(kHeroState) != kRemoteState;
    if (s.fp_grace > 0) --s.fp_grace;
    if (!held) s.fp_ease = 0;  // let go before it was in: the boom eases back out
    // The player's own first person, swapped for third person while held.
    if (s.tp_active) {
        if (held) return;
        const gaddr camera = find_camera(mod);
        if (camera != 0) view_from_camera(memory, camera);
        memory.write<std::int32_t>(toggle, s.fp_saved);
        s.tp_active = false;
        s.fp_back = 2;  // (into the player's own first person again, where there was no wait left)
        return;
    }
    // Hurt where he stands, the game leaves first person by itself for as long (hero_is_action_allowed): Aim's first
    // person ends with it that very tick, as it does let go, the boom close behind the look and easing out; and begins
    // again after it with Aim still held. (Left on through it, the game's follow camera had the picture from the
    // hit, kept behind the look at its full length (10 away under a boss's camera), and the boom's came behind the look
    // only as Aim was let go or the gate fell, up to 40 ticks on: two cuts, 25 to 54 degrees and up to 8.6 u in a
    // tick, soak1 seeds 9105, 9111, 9115, 9116 at Oozla's swamp monster; fp_hurt.py.)
    const bool hurt = memory.read<std::int32_t>(kHeroState) == kHurtState;
    if (held && !s.fp_active) {
        const gaddr camera = find_camera(mod);
        if (camera == 0) return;
        if (hurt && memory.read<std::int32_t>(toggle) == 0) return;  // (pressed in it: begun as it ends, not refused for the press)
        s.fp_saved = memory.read<std::int32_t>(toggle);
        if (s.fp_saved != 0) {
            // First person is the player's own setting: third person while held.
            if (!first_person_on(mod, memory)) return;  // the game shows no first person here
            boom_behind_view(mod, memory);
            memory.write<std::int32_t>(toggle, 0);
            s.tp_active = true;
            return;
        }
        // Under a set piece's camera (a slot that makes the shot: camera_overridden) the boom stands aside, so nothing
        // eased first person in or out: it came in a tick (6.6 to 9.4 u) and went in a tick (7.6 u, and up to 90 degrees
        // with the view turned), where the game's own aim eases in and out (hybrid_lock_off.py). The game's own aim for
        // this press there, as the game shipped: Aranos's prison fight, two of Snivelak's, the lifts and platforms.
        if (camera_overridden(mod, memory)) {
            s.fp_refused = true;
            return;
        }
        // Modern: first a short ease in, the boom along the view down into his eyes (Up Your Arsenal
        // blends into its look view over about 13 frames), then first person from there. (Hybrid, the
        // game's camera up: the boom takes the picture this tick as it is, and eases in from there.)
        const bool taking = s.take_picture && mod_camera_here(mod, memory, camera) && !aiming_now(mod, memory);
        if (s.modern && (s.boom_owned || taking) && s.fp_ease < ticks_for(kAimEaseTicks)) {
            if (s.fp_ease++ == 0) s.fp_ease_from = s.boom_length;
            return;
        }
        s.fp_ease = 0;
        s.fp_ease_speed = 0.0f;
        if (!view_from_camera(memory, camera)) return;
        memory.write<std::int32_t>(toggle, 1);
        s.fp_active = true;
        s.fp_wait = 0;
        return;
    }
    if (!s.fp_active) return;
    no_wait();  // (and a rifle taken in hand on the way)
    const bool on = held && !hurt;
    if (on) ++s.fp_wait;
    if (on && s.fp_wait == 3 && !first_person_on(mod, memory)) {
        // Not taken: back, and the game's own aim for the rest of this press.
        memory.write<std::int32_t>(toggle, s.fp_saved);
        s.fp_active = false;
        s.fp_refused = true;
        return;
    }
    if (on) return;
    memory.write<std::int32_t>(toggle, s.fp_saved);
    s.fp_active = false;
    boom_behind_view(mod, memory);
}

// Manned turrets (state 0x31; docs/notes/rac2-robot-and-turret-controls.md). Both fire on Circle and
// aim from the left stick only; the game poses their camera and their shots from their angles each
// tick, so the right stick, the mouse and the gyro turn them by writing those angles.
// - Joba's (class 0xC20; manned: state 5, +0xBC 1): yaw +0xF8, pitch vars+0x44 (> 0 up), +-30 degrees.
// - Snivelak's (class 0x10EE; the hero's vehicle; aimed by the player in state 3, its intro in 2):
//   yaw +0xF8, pitch vars+0x90 (> 0 down), -30 (up) to +20 (down) degrees, rates vars+0x80, +0x84.
constexpr std::int16_t kJobaTurretClass = 0xC20, kSnivelakTurretClass = 0x10EE;
constexpr std::int32_t kMountedState = 0x31;
struct Turret {
    gaddr moby = 0;
    bool snivelak = false;
};

Turret turret_now(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(kHeroState) != kMountedState) return {};
    const gaddr ride = memory.read<gaddr>(kHeroVehicle);
    if (in_ram(ride) && memory.read<std::int16_t>(ride + kMobyClass) == kSnivelakTurretClass) {
        return memory.read<std::uint8_t>(ride + 0x20) == 3 ? Turret{ride, true} : Turret{};
    }
    const auto joba = [&](gaddr m) {
        return in_ram(m) && memory.read<std::int16_t>(m + kMobyClass) == kJobaTurretClass
            && memory.read<std::uint8_t>(m + 0x20) == 5 && memory.read<std::uint8_t>(m + 0xBC) == 1;
    };
    const gaddr under = memory.read<gaddr>(kHero + 0x33C);  // what he stands on
    if (joba(under)) return {under, false};
    for (const gaddr m : moby_table(mod, memory)) {
        if (joba(m)) return {m, false};
    }
    return {};
}

// Turns the turret by `yaw` (> 0 left) and `pitch` (> 0 up), radians, within its limits.
void turret_aim(const openrac::Memory& memory, const Turret& t, float yaw, float pitch) {
    const gaddr vars = memory.read<gaddr>(t.moby + kMobyVars);
    if (!in_ram(vars)) return;
    memory.write<float>(t.moby + 0xF8, memory.read<float>(t.moby + 0xF8) + yaw);
    if (t.snivelak) {
        const float down = std::clamp(memory.read<float>(vars + 0x90) - pitch, -30.0f * kDeg, 20.0f * kDeg);
        memory.write<float>(vars + 0x90, down);
        if (yaw != 0.0f) memory.write<float>(vars + 0x80, 0.0f);
        if (pitch != 0.0f) memory.write<float>(vars + 0x84, 0.0f);
    } else {
        memory.write<float>(vars + 0x44, std::clamp(memory.read<float>(vars + 0x44) + pitch, -30.0f * kDeg, 30.0f * kDeg));
    }
}

// What OpenRAC's mouse and gyro ask of the view the mod turns itself (`mod_view`), by OpenRAC's own
// settings: elsewhere OpenRAC turns the game's cameras itself. The mouse: right turns right, down
// looks down (Invert Y the other way), by `mouse_share` of its sensitivity (the turn, the tilt). The
// gyro: the turn OpenRAC's filter gives (the sensitivity in it); set to "only while aiming", only
// while `aiming`.
Look builtin_look(const openrac::Input& input, bool mod_view, Look mouse_share, bool aiming, bool gyro_read, Look gyro) {
    Look look;
    if (!mod_view) return look;
    if (g_kbm.capture && input.raw().captured) {
        const float dx = mouse_share.yaw * input.mouse_dx(), dy = mouse_share.pitch * input.mouse_dy();
        look.mouse_yaw = -dx * g_kbm.sens_x * kRadiansPerPixel;
        look.yaw += look.mouse_yaw;
        look.pitch -= (g_kbm.invert_y ? -dy : dy) * g_kbm.sens_y * kRadiansPerPixel;
    }
    look.gyro = g_kbm.gyro != "aiming" || aiming;
    if (gyro_read && look.gyro) {
        look.yaw += gyro.yaw;
        look.pitch += gyro.pitch;
    }
    return look;
}

// Hybrid's game camera, turned by the mod (stick_x_owned): the game sees the stick's x at rest, and
// with the stick at rest it turns by its own steer (st+0x1DC: lock-on, ladders, and a pull back to
// its heading that undid the mod's turn: 0.8 degrees a tick held of 6.2). While the player pushes the
// stick, that steer is set aside, as the game's own stick sets it aside (FollowCamera_ReadStick: the
// float it turns by, `turn`).
// The turn itself, each tick the stick turns: the game's goal (st+0x160) and its eye (st+0x170) turned
// alike, so the eye is where the goal is at once, as the boom's is. What the game took back of that turn
// from the goal since (its walls hold it back: Barlow's run stopped it at a cliff while the eye went on
// round, 76 degrees past it) the eye gives back too, at most all of it: it stops where the goal stops.
// The rest of what the game does to the goal is its own, and its eye follows it by its own spring: all of
// it copied to the eye, a goal shaking against a wall on Endako shook the view to and fro by up to 15
// degrees a tick, and a jump back toward the camera swung it round 73 degrees in a sixth of a second
// (the game's own eye, 4 degrees a tick at most). A jump of the goal (kAutoJump) is the game's camera set
// anew, its eye with it (Aim let go or swung out of, looking ahead of him): turned by it once more, the
// view went half round, then back through every way between.
void hybrid_turn(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, float yaw) {
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (yaw == 0.0f || !in_ram(state)) {
        s.hybrid_goal_set = false;
        return;
    }
    hold_timed_steer(mod, memory);
    const V3 u = camera_up(mod, memory);
    if (s.hybrid_goal_set) {
        const auto flat = [u](V3 v) { return vec::sub(v, vec::mul(u, vec::dot(v, u))); };
        const V3 was = flat(s.hybrid_goal), now = flat(read_v3(memory, state + kStateOrbits[0]));
        if (length(was) > 0.1f && length(now) > 0.1f) {
            const float moved = std::atan2(vec::dot(u, vec::cross(was, now)), vec::dot(was, now));
            // (Only while the stick still turns that way, and no faster than it turns now: held into a wall the eye is a
            // tick's turn past the goal, and with the stick eased or turned back the whole of it came back at once, on top
            // of the new turn: the eye 7.3 degrees in a tick, 12.4 at a full turn back, and the view 17.9 in a slam's blend
            // from the view before, wide-3013 14/13, runs/hybrid_back.py. What is left the game's own spring takes in.)
            const float most = yaw * s.hybrid_yaw > 0.0f ? std::min(std::fabs(s.hybrid_yaw), std::fabs(yaw)) : 0.0f;
            const float back = s.hybrid_yaw > 0.0f ? std::clamp(moved, -most, 0.0f) : std::clamp(moved, 0.0f, most);
            if (std::fabs(moved) < per_tick(kAutoJump) && back != 0.0f) turn_eye(memory, camera, back);
        }
    }
    turn_camera(memory, camera, yaw);
    s.hybrid_goal = read_v3(memory, state + kStateOrbits[0]);
    s.hybrid_yaw = yaw;
    s.hybrid_goal_set = true;
}

void hybrid_turn_after(gaddr turn, gaddr tilt) {
    // (A let-go undone in this tick, hybrid_take_back: the stick is the boom's, the game's camera at rest.)
    if (s.hybrid_taken_back == static_cast<long long>(s.frame_no)) {
        s.mod->memory().write<float>(turn, 0.0f);
        s.mod->memory().write<float>(tilt, 0.0f);
        return;
    }
    if (s.stick_x_owned && deadlocked_shape(s.stick_x) != 0.0f) s.mod->memory().write<float>(turn, 0.0f);
}

// The controller's gyro, by OpenRAC's gyro settings: read every tick while those have one on, used or not (the
// game's own camera OpenRAC turns itself), so that its button's on and off and the rest it has learned stay
// OpenRAC's own: let go of with the wrench out, a press of that button then had the two the other way round.
// None beside Steam Deck Pack (its gyro is the right stick already) or with OpenRAC's keyboard, mouse and gyro
// turned off.
gyro::GyroOptions gyro_wanted() {
    gyro::GyroOptions options = kbm_gyro_options();
    if (!openrac_input() || others().steam_deck) options.enabled = false;
    return options;
}

// A menu's frame: what the menus' own pages need, and the gyro read on, its turn dropped.
void menu_frame(openrac::Mod& mod, const openrac::Memory& memory) {
    game_font_tick(mod, memory);
    figures_tick(mod, memory);
    kbm_refresh(mod);
    Look dropped;
    gyro_poll(mod, gyro_wanted(), dropped.yaw, dropped.pitch);
    lend_first_person(mod, memory);
}

// The picture's field of view over its usual one, at most 1: the game keeps it, and the one it goes to, in the
// record of its cameras (rac2-decomp src/game/0026FF08-rc2.c, cam_set_value_target: +0x3D8, +0x3D4).
constexpr float kUsualView = 1.1243411f;  // radians
constexpr int kRemoteGrace = 10;  // ticks after a thrown bot or a missile that the game still sets its cameras anew in
float view_zoom(const openrac::Mod& mod, const openrac::Memory& memory) {
    const float now = memory.read<float>(camera_slot(mod) + 0x248);  // (the record is 0x190 before the slot)
    return std::isfinite(now) && now > 0.0f ? std::clamp(now / kUsualView, 0.1f, 1.0f) : 1.0f;
}

void frame() {
    openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    if (s.stopped) {
        menu_frame(mod, memory);
        return;
    }
    menu_over(mod, memory);  // (a menu left for somewhere else than play: the player's own First Person Mode is put back below)
    ++s.frame_no;
    s.builtin_turn_before = s.builtin_turn;
    s.builtin_turn = 0.0f;
    s.builtin_lately *= 0.7f;
    s.mouse_turn_before = s.mouse_turn;
    s.mouse_turn = 0.0f;
    s.gyro_turn_before = s.gyro_turn;
    s.gyro_turn = 0.0f;
    s.gyro_shared = s.gyro_unwanted = false;
    // However the tick ends: the game's eye springs stilled for the next tick only if the boom wrote
    // the camera in this one.
    struct SpringGuard {
        ~SpringGuard() { hold_springs(s.boom_wrote == s.frame_no); }
    } spring_guard;
    {
        // His step each tick, whoever has the camera (the boom's hand-back after first person uses it).
        const V3 hero = read_v3(memory, kHeroPosition);
        // (Put somewhere else, whoever had the camera: back at a checkpoint after a death. The picture moved by the game
        // is taken from closer for a while after, camera.ipp.)
        if (s.hero_seen_frame > 0 && length(vec::sub(hero, s.hero_seen)) > kHangPut) s.put_tick = static_cast<long long>(s.frame_no);
        s.hero_step = s.hero_seen_frame + 1 == s.frame_no ? vec::sub(hero, s.hero_seen) : V3{0, 0, 0};
        if (vec::dot(s.hero_step, s.hero_step) > 4.0f * g_tick * g_tick) s.hero_step = {0, 0, 0};  // (2 u a 60th of a second)
        s.hero_seen = hero;
        s.hero_seen_frame = s.frame_no;
    }
    aim_move_tick(mod);
    {
        // The game's camera rows as Invert Settings is set, as the title comes up: a new game starts
        // with the title's (changed on the title's own Options page or not), a loaded game brings its
        // own. And at the start where there is no title: a level started straight into, not yet played.
        const bool title = mod.play_status().phase == OPENRAC_PLAY_FRONT_END;
        const bool first = s.frame_no == 1 && memory.read<std::int32_t>(boot_global(mod, kPlayTime)) < 60;
        if (title ? !s.at_title : first) {
            set_camera_invert(s.camera_invert);
            mod.info(std::string("a new game's Up/Down and Left/Right as Invert Settings ") + kInvertNames[s.camera_invert]);
        }
        s.at_title = title;
    }
    game_font_tick(mod, memory);  // the menu's text in the game's own font (mod interface 1.41 and newer)
    figures_tick(mod, memory);    // the previews' Ratchet as the game's own, read as the drawn page comes up
    first_person_carry(mod, memory);  // a planetoid's first person, level as he walks round
    aim_pull(mod, memory);            // Aim Assist on Off (Modern, Hybrid): the game's own first-person pull off too
    toss_tick(mod);  // Crouch: Deadlocked's wrench toss
    const auto status = mod.play_status();
    const auto input = mod.input();
    const bool playing = status.phase == OPENRAC_PLAY_PLAYING && !raw_level(status.level);
    kbm_refresh(mod);
    const gyro::GyroOptions gyro_options = gyro_wanted();
    Look gyro_turn;
    bool gyro_read = gyro_poll(mod, gyro_options, gyro_turn.yaw, gyro_turn.pitch);
    // Another window in front, or OpenRAC's own menu up: no turn, as OpenRAC's gyro has none then.
    if (!input.focused() || input.raw().overlay) gyro_turn = {};
    if (!gyro_options.enabled) s.gyro_live = 0;
    else if (gyro_read) s.gyro_live = kGyroLive;
    else if (s.gyro_live > 0) --s.gyro_live;
    // No motion from the reader for a while, not a tick's gap (Android): the gyro's tilt as OpenRAC
    // tilted the camera by it, read off the camera each tick there is one. (Its turn the boom takes
    // over by itself: camera.ipp, take_port_turn.)
    Look port_turn;
    const bool port_read = port_look_take(memory, port_turn.yaw, port_turn.pitch);
    const bool mouse_moved = input.mouse_dx() != 0.0f || input.mouse_dy() != 0.0f;
    g_port_look.mouse_still = mouse_moved ? 0 : g_port_look.mouse_still + 1;
    g_port_look.unread = gyro_read ? 0 : g_port_look.unread + 1;
    g_port_look.wanted = gyro_options.enabled && g_port_look.unread > kGyroLive;
    if (g_port_look.wanted && port_read && g_port_look.mouse_still > 2) gyro_turn.pitch = port_turn.pitch, gyro_read = true;
    // Out of play, or with no follow camera to be seen, the mod's hold on the pad's right stick and
    // the turret's Fire let go.
    const auto let_go = [] {
        s.stick_owned = false;
        s.stick_x_owned = false;
        s.camera_here = false;
        s.in_turret = false;
        s.turret_right = false;
    };
    if (!playing) {
        // A scene begun while the boom had him faded (in close) shows him whole.
        if (status.phase == OPENRAC_PLAY_SCENE) fade_hero(mod, memory, 0x80);
        // The boom no view through a scene or a load (a menu leaves the picture as it was): after it, the view
        // goes on from the game's picture, as from any camera of the game's. (Back at a checkpoint after a fall,
        // the boom went on from before the fall: for a tick the game drew its own eye with the boom's heading,
        // 32 to 75 degrees off him, then that eased back round.)
        if (status.phase != OPENRAC_PLAY_MENU) s.boom_was_view = s.boom_placed = false;
        let_go();
        s.remote_grace = 0;
        s.missile = false;
        return;
    }
    const gaddr camera = find_camera(mod);
    // Steering a thrown Spiderbot or Tankbot (Modern): the follow camera kept the game's camera (the
    // game would put its own, class 27, behind the bot), the boom hanging from the bot.
    const gaddr bot_before = g_bot.bot;
    // A bot thrown: from the throw on (his state, before the bot is the camera's body) and a moment
    // past its end, the game sets its own cameras anew, the follow camera's orbit with them. No turn
    // of that orbit is the view's there (boom_tick): the view keeps the way the player looked. So too
    // after the Visibomb Gun's missile (its flight is the game's own camera's): the view was level
    // after each, and behind him, wherever the player had looked.
    const bool remote = memory.read<std::int32_t>(kHeroState) == kRemoteState;
    const bool steering = remote && bot_glove(mod, memory) != 0;
    // (Kept on past his state's end until the follow camera's first tick, where missile_over takes the view: knocked out of
    // steering by a blow, he leaves the state a tick before the game's camera is back on him, and its blend back was shown
    // for that tick, then the boom's: two cuts, wide-1413 14/9. Over with the grace where no follow camera comes.)
    if (remote) s.missile = !steering;
    else if (s.remote_grace <= 1) s.missile = false;
    // (The boom: the view as it began, or put along the look as it ended Aim's first person, or the view since.)
    if (s.remote_grace == 0 || s.boom_was_view || s.boom_placed) s.remote_from_boom = s.boom_was_view || s.boom_placed;
    if (remote) s.remote_grace = kRemoteGrace;
    else if (s.remote_grace > 0) --s.remote_grace;
    // (Hybrid: the mod's camera from the tick the glove is in his hand, not from the next report
    // (hybrid_pad). Thrown in a jump and the wrench out by the landing, the game goes to the bot two
    // ticks after the glove is back in his hand: its own camera had a picture to itself first, from
    // somewhere else.)
    if (steering && camera != 0 && s.style == Style::Hybrid && !s.modern) {
        set_modern(true);
        s.hybrid_off_for = 0;
        s.take_picture = true;
    }
    if (g_bot.bot == 0) g_bot.toggled = false;  // (a new bot starts as Lock Strafe says)
    g_bot.bot = s.modern && camera != 0 && steering ? bot_now(mod, memory) : 0;
    if ((bot_before == 0) != (g_bot.bot == 0)) {
        // The boom's body changed (Ratchet to a bot, or back): straight to the new one's length and
        // eye height, the view's heading kept; over a bot, a gentle look down, and after it the tilt
        // from before it.
        s.robot_snap = true;
        s.take_lift = s.take_step = 0.0f;  // (an ease of Ratchet's tilt is none of its)
        eye_at(g_bot.bot != 0 ? kBotHang : kHangHeight);
        if (g_bot.bot != 0) {
            // (Its tilt is his look's only where it was the view: Hybrid's may be from long before, so there
            // the one the picture still has.)
            const V3 seen = unit(read_v3(memory, boot_global(mod, kDrawnForward)), {0, 0, 0});
            s.lift_before_bot = s.remote_from_boom ? s.boom_lift
                                                   : lift_looking(-std::asin(std::clamp(vec::dot(seen, camera_up(mod, memory)), -1.0f, 1.0f)));
            s.boom_lift = kBotLift;
        } else {
            s.boom_lift = s.lift_before_bot;
            // (On a planetoid the camera's up was the bot's (bot_up_to_camera): his own again at once, the view his.)
            if (memory.read<std::uint8_t>(kHeroGravityMode) == 2) write_v3(memory, camera_slot(mod) + 0x30, hero_up(memory));
        }
    }
    bot_up_to_camera(mod, memory);
    // (The game's own aim (Aim Movement on Standard) looks the way he faces, and he still faced the way he threw the
    // bot: Aim held on from it, or pressed as it ended, took the view round there. He faces the way the player looks.)
    if (!remote && s.remote_grace == kRemoteGrace - 1 && s.modern && !s.aim_move && camera_up(mod, memory).z > 0.95f) {
        const V3 look = boom_look();
        if (look.x * look.x + look.y * look.y > 1e-3f) face_node(memory, std::atan2(look.y, look.x));
    }
    if (g_bot.bot != 0) {
        memory.write<gaddr>(camera_slot(mod), camera);
        memory.write<std::int16_t>(camera_slot(mod) + kPhaseAboveSlot, 0);  // (and no blend to the game's bot camera)
    }
    if (camera == 0) {
        fade_hero(mod, memory, 0x80);
        let_go();
        return;
    }
    if (s.style != Style::Standard) swing_camera_free(mod, memory);
    const bool fp = first_person_on(mod, memory), aiming = aiming_now(mod, memory);
    if (aiming) s.aligned_at = s.frame_no;
    // Modern's third-person boom: where the mod turns the camera itself (else OpenRAC's mouse and
    // gyro turn it, and the game's stick).
    // A missile or a bot just done: the boom goes on the way he looked (boom_tick), at once. Where the game blends its
    // own camera back in first (Ratchet hit as he steered a Visibomb missile: three ticks), that blend's picture,
    // behind him, was shown, and the boom's after it: two cuts, four ticks apart (nkl-1103 39/13). The follow camera
    // in place, the blend is cut short, as it is for a bot (below).
    if (!remote && s.remote_grace > 0 && s.modern && !fp && camera != 0 && g_bot.bot == 0 && memory.read<gaddr>(camera_slot(mod)) == camera
        && memory.read<std::int16_t>(camera + kCamType) == 0 && memory.read<std::int16_t>(camera_slot(mod) + kPhaseAboveSlot) != 0)
        memory.write<std::int16_t>(camera_slot(mod) + kPhaseAboveSlot, 0);
    const bool here = s.camera_here = mod_camera_here(mod, memory, camera);
    // (The boom's view gone to the game's own follow camera this tick, the boom in close: that camera eased out of it.
    // So too as the game's own aim begins, Aim Movement off: its aim camera takes the view five ticks on, and until then
    // its follow camera draws alone, from the boom's eye. A quarter unit from his head as he landed from a glide at a
    // wall on Oozla, it looked 47 degrees round for one tick and back the next, soak4 9662 8/9. In 0.4.2 too.)
    const bool aim_gap = here && aiming && !fp;
    if ((!here || aim_gap) && s.boom_was_view && s.boom_wrote + 1 == s.frame_no && follow_live(mod, memory, camera)) give_begin(mod, memory, camera);
    const bool giving = give_tick(mod, memory, camera, fp || here != aiming);
    const Turret turret = turret_now(mod, memory);
    s.in_turret = turret.moby != 0;
    s.turret_snivelak = turret.snivelak;
    const bool boom_view = s.modern && here && !aiming && !fp;
    // The view back from a camera of the game's (its own aim let go, Aim Control on Standard; a place with a
    // camera of its own; a rail): the boom takes the picture as it is and eases on from there, as Hybrid's
    // does. At its own length and tilt at once, the camera jumped 1.3 back and 6 degrees up a second after
    // every such aim, and a tap of Aim, the game's way to look ahead of him, was two cuts, or showed the
    // way ahead for one tick. (Not where first person has just put the boom, nor for another body, nor back
    // from a bot: the game's cameras are set anew there, the way he looked is the boom's; but its own aim begun
    // as the bot ended, and let go again, is a tap like any other: the way ahead was shown for one tick.)
    const bool aim_over = !aiming && s.aligned_at + 1 == s.frame_no;
    if (boom_view && !s.boom_was_view && !s.boom_placed && (s.remote_grace == 0 || aim_over) && g_bot.bot == 0
        && memory.read<std::uint8_t>(kHeroForm) == 0) {
        s.boom_owned = false;
        s.take_picture = true;
    }
    // (A bot thrown out of another view, the player's own First Person Mode or the game's own aim: the way
    // that picture looked is the bot's view, not where the boom last was.)
    if (boom_view && !s.boom_was_view && !s.boom_placed && steering && !s.remote_from_boom) s.boom_owned = false;
    s.boom_was_view = boom_view;
    // (Put there in a camera of the game's, Aim let go on a swing: the boom's next view is not that one.)
    if (!boom_view) s.boom_placed = false;
    // Ratchet shown whole wherever the boom is not the view (it fades him only when it is in close):
    // first person, aiming, Standard, and every camera of the game's (but as it eases out of close: give_tick).
    if (!boom_view && !giving) fade_hero(mod, memory, 0x80);
    // Turrets aimed by the right stick, the mouse and the gyro: Modern's (Standard leaves every
    // camera, and every view, the game's).
    const bool turret_aim_on = s.in_turret && s.modern;
    // OpenRAC's own mouse and gyro, in a camera not its follow or first-person one (a turret's), are
    // the pad's right stick in the report the mod reads (it comes first): the side to side the tick's
    // motion, the up and down HELD where they leave it (its Camera tilt "Stays"), past the stick's
    // dead zone however small. Read as the stick's speed, that held tilt turned the turret on without
    // end (reported on 0.3.1). The mouse and gyro turn the turret themselves (builtin_look); the
    // stick's turn is the thumb's: the controller's own right stick where the mod's reader has it
    // open (a controller with a gyro), so stick and gyro (or mouse) work together. Else, from the
    // first motion of the mouse (captured) or while OpenRAC's gyro aims, the report's stick is theirs
    // until he leaves the turret, and none turns it. (OpenRAC's gyro "while aiming": L2 or R2 held,
    // as it reads them.)
    if (!s.in_turret) {
        s.turret_stick_theirs = false;
    } else if (openrac_input() && !others().steam_deck) {
        const bool mouse_moved_here = g_kbm.capture && input.raw().captured && mouse_moved;
        const bool gyro_aims = (g_kbm.gyro == "always" || (g_kbm.gyro == "aiming" && s.raw_strafe))
            && (gyro_read || !DEAD_AIM_GYRO_READER);  // (no reader: a gyro is taken to be there)
        if (mouse_moved_here || gyro_aims) s.turret_stick_theirs = true;
    }
    s.turret_right = turret_aim_on;
    if (turret_aim_on) {
        float thumb_x, thumb_y;
        if (reader_right_stick(thumb_x, thumb_y)) {
            s.stick_x = thumb_x, s.stick_y = thumb_y;
        } else if (s.turret_stick_theirs) {
            s.stick_x = s.stick_y = 0.0f;
            s.turret_right = false;  // (no thumb's stick to turn it by: the left one stays, turret_left_stick)
        }
    }
    const bool turret_stick = turret_aim_on;
    // Where the mod turns the view itself with OpenRAC's mouse and gyro: the boom, and first person,
    // Aim Movement's and the player's own (the game's First Person Mode): OpenRAC's mouse and gyro
    // do not turn that view, and the game's stick there reads its Up/Down option the other way round
    // from its third-person camera (as a new game has it with Dead Aim, up looked down: reported on
    // 0.4.1). So the right stick is held from the game there, and the mod turns the look at its own
    // speeds, the way Invert Settings has every other view.
    const bool mod_view = boom_view || (s.modern && fp) || turret_aim_on;
    // Modern, in third person (the follow camera, not aiming) and in first person: the right stick
    // is the mod's, as the mouse and gyro are.
    const bool third_person = here && !aiming && !fp;
    s.stick_owned = s.modern && (third_person || fp);
    // Hybrid with the game's camera up: its turn about up is the stick's at Dead Aim's Turn Speed, as
    // the boom's is, so the two turn alike (the game sees the stick's x at rest; its y still tilts the
    // game's camera the game's way).
    s.stick_x_owned = s.style == Style::Hybrid && !s.modern && third_person && !s.in_turret && g_bot.bot == 0;
    float stick_yaw = 0, stick_pitch = 0;
    s.zoom = s.in_turret ? 1.0f : view_zoom(mod, memory);
    // The aim assist (Modern's third person and Aim Movement's first person): its weight first, for the
    // stick's friction, and the view's follow of the enemy.
    float track_yaw = 0, track_pitch = 0;
    assist_tick(mod, memory, camera, s.stick_owned && !s.in_turret, track_yaw, track_pitch);
    // In a turret the right stick (which the game leaves alone there) turns it, as Modern's camera.
    if (s.stick_owned || turret_stick || s.stick_x_owned) modern_stick(mod, memory, stick_yaw, stick_pitch);
    if (!s.stick_owned && !turret_stick) s.stick_pitch_rate = 0;
    if (!s.stick_owned && !turret_stick && !s.stick_x_owned) s.stick_yaw_rate = 0;
    if (s.stick_x_owned) {
        hybrid_turn(mod, memory, camera, stick_yaw);
        stick_pitch = 0;  // (the game's tilt)
    } else {
        s.hybrid_goal_set = false;
    }
    // What the mouse and gyro ask for this tick.
    // OpenRAC's "only while aiming": in first person and while strafing, the game's L2 or R2 held. Here the
    // player's own Aim or Strafe button held (a steered bot's too), first person, or a turret, which is
    // nothing but aimed; the mod's lock-strafe, held with any weapon out, is not aiming.
    const bool aiming_for_gyro = s.aim_held || s.strafe_asked || (g_bot.bot != 0 && g_bot.aim) || turret_aim_on || fp || aiming || s.fp_active;
    // OpenRAC's Aim sensitivity, the mouse's share while aiming: in first person while the player's Aim is held.
    // (The boom's turn is the one OpenRAC makes, whole here: camera.ipp, take_port_turn; its tilt by the same share.)
    Look mouse_share;
    mouse_share.yaw = mouse_share.pitch = fp && s.aim_held ? g_kbm.aim_sens : 1.0f;
    if (boom_view) mouse_share.pitch = s.port_mouse_share;
    // (With Steam Deck Pack, its mouse is already the right stick: none of it again here.)
    const Look look = others().steam_deck || !openrac_input() ? Look{}
                                                              : builtin_look(input, mod_view, mouse_share, aiming_for_gyro, gyro_read, gyro_turn);
    if (look.yaw != 0.0f || look.pitch != 0.0f) s.looks_by_hand = true;  // (the aim assist's follow is the stick's)
    // (The boom not the view: whose camera had it, and whether the player looked, for the tilt it takes back, camera.ipp.)
    if (!boom_view) {
        const gaddr up = memory.read<gaddr>(camera_slot(mod));
        const std::int16_t type = in_ram(up) ? memory.read<std::int16_t>(up + kCamType) : 0;
        if (type != 0 && type != kAimCameraType) s.away_place = true;
        if (s.stick_live || look.yaw != 0.0f || look.pitch != 0.0f || aiming || fp || !s.modern) s.away_looked = true;
    }
    if (openrac_input() && !others().steam_deck) {
        s.builtin_turn = look.yaw;
        s.builtin_lately += std::fabs(look.yaw);
    }
    if (boom_view) {
        s.mouse_turn = look.mouse_yaw;
        s.gyro_turn = look.yaw - look.mouse_yaw;
        s.gyro_shared = s.gyro_live > 0 && look.gyro;
        s.gyro_unwanted = !look.gyro;
    }
    // The Reset camera key's swing (boom_tick): over as he turns the view himself, or it is another one than the
    // follow camera's; in the game's own camera it is OpenRAC's, and counted along for a gun drawn meanwhile.
    if (stick_yaw != 0.0f || stick_pitch != 0.0f || look.mouse_yaw != 0.0f || std::fabs(look.yaw - look.mouse_yaw) > per_tick(kResetOver)
        || !third_person || turret_aim_on) {
        s.reset_left = 0;
    } else if (!boom_view && s.reset_left > 0) {
        --s.reset_left;
    }
    const float yaw = stick_yaw + track_yaw + look.yaw, pitch = stick_pitch + track_pitch + look.pitch;
    const bool moved = yaw != 0.0f || pitch != 0.0f;
    if (turret_aim_on) {
        if (moved) turret_aim(memory, turret, yaw, pitch);
        return;
    }
    if (fp) {
        if (s.modern || s.lock != Lock::Off) body_after_look(memory);  // (else the game's own strafing, all of it)
        if (moved) first_person_tick(memory, yaw, pitch);
        if (here && s.style != Style::Standard) camera_behind_look(mod, memory, camera);
        return;
    }
    if (boom_view) {
        // Modern: the turn to the boom's direction, then the boom put out at it.
        if (yaw != 0.0f) apply_yaw(memory, camera, yaw);
        boom_tick(mod, memory, camera, pitch);
        if (g_bot.bot != 0 && g_bot.strafe) bot_face(memory, g_bot.bot, -s.boom_heading.x, -s.boom_heading.y);
    }
}
