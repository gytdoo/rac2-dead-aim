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
constexpr float kSteepestView = 0.98f;  // the z of a unit view
bool view_from_camera(const openrac::Memory& memory, gaddr camera) {
    V3 f;
    if (!view_of(memory, camera, f)) return false;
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

// Out of first person: the boom put behind him along the view, close, easing out (in the frame of
// the camera's up, a planetoid's too).
void boom_behind_view(const openrac::Mod& mod, const openrac::Memory& memory) {
    const V3 v = read_v3(memory, kHeroFirstPersonAim);
    memory.write<std::int32_t>(kHeroAimMode, 0);
    memory.write<float>(kHeroGunAway, 0.0f);
    const Frame fr = frame_about(camera_up(mod, memory));
    const V3 back = fr.to_local(vec::mul(v, -1.0f));
    const float h = std::sqrt(back.x * back.x + back.y * back.y);
    if (h <= 1e-3f) return;
    s.boom_yaw = std::atan2(back.y, back.x);
    s.boom_yaw_written = s.boom_yaw;
    s.boom_heading = s.boom_heading_written = fr.to_world({back.x / h, back.y / h, 0.0f});
    s.boom_up = fr.u;  // (the up this heading is across: on a planetoid, not the one he began to aim on)
    s.boom_turn = 0.0f;
    s.boom_lift = std::clamp(std::asin(std::clamp(back.z, -1.0f, 1.0f)), kBoomLowest, kBoomHighest);
    s.boom_length = 1.3f;
    s.boom_speed = 0.0f;
    s.boom_clear = ticks_for(kBoomClearTicks);
    s.boom_owned = true;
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

// Aim Movement: On. The aim button held switches to the other view: from third person to first person
// (where the player can keep moving), or, for a player who plays in first person (the game's own
// option on), to the Modern third-person camera and its crosshair. Let go, the view goes back,
// looking where it looked.
void aim_move_tick(openrac::Mod& mod) {
    const auto memory = mod.memory();
    const gaddr toggle = boot_global(mod, kFirstPersonToggle);
    // Any item in hand (a weapon, the wrench, a gadget), as the game's own aim (L1's look) takes any.
    // On a planetoid too: the game's first person, its look carried round with him (first_person_carry).
    const bool held = s.fp_want && !s.fp_refused && memory.read<std::uint8_t>(kHeroForm) == 0
        && memory.read<gaddr>(kHeroVehicle) == 0 && mod.play_status().phase == OPENRAC_PLAY_PLAYING;
    if (s.fp_grace > 0) --s.fp_grace;
    if (!held) s.fp_ease = 0;  // let go before it was in: the boom eases back out
    // The player's own first person, swapped for third person while held.
    if (s.tp_active) {
        if (held) return;
        const gaddr camera = find_camera(mod);
        if (camera != 0) view_from_camera(memory, camera);
        memory.write<std::int32_t>(toggle, s.fp_saved);
        s.tp_active = false;
        return;
    }
    if (held && !s.fp_active) {
        const gaddr camera = find_camera(mod);
        if (camera == 0) return;
        s.fp_saved = memory.read<std::int32_t>(toggle);
        if (s.fp_saved != 0) {
            // First person is the player's own setting: third person while held.
            if (!first_person_on(mod, memory)) return;  // the game shows no first person here
            boom_behind_view(mod, memory);
            memory.write<std::int32_t>(toggle, 0);
            s.tp_active = true;
            return;
        }
        // Modern: first a short ease in, the boom along the view down into his eyes (Up Your Arsenal
        // blends into its look view over about 13 frames), then first person from there.
        if (s.modern && s.boom_owned && s.fp_ease < ticks_for(kAimEaseTicks)) {
            if (s.fp_ease++ == 0) s.fp_ease_from = s.boom_length;
            return;
        }
        s.fp_ease = 0;
        if (!view_from_camera(memory, camera)) return;
        memory.write<std::int32_t>(toggle, 1);
        s.fp_active = true;
        s.fp_wait = 0;
        return;
    }
    if (!s.fp_active) return;
    if (held) ++s.fp_wait;
    if (held && s.fp_wait == 3 && !first_person_on(mod, memory)) {
        // Not taken: back, and the game's own aim for the rest of this press.
        memory.write<std::int32_t>(toggle, s.fp_saved);
        s.fp_active = false;
        s.fp_refused = true;
        return;
    }
    if (held) return;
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
// looks down (Invert Y the other way). The gyro: the turn OpenRAC's filter gives (the sensitivity in
// it); set to "only while aiming", only while `aiming`.
Look builtin_look(const openrac::Input& input, bool mod_view, bool aiming, bool gyro_read, Look gyro) {
    Look look;
    if (!mod_view) return look;
    if (g_kbm.capture && input.raw().captured) {
        const float dx = input.mouse_dx(), dy = input.mouse_dy();
        look.mouse_yaw = -dx * g_kbm.sens_x * kRadiansPerPixel;
        look.yaw += look.mouse_yaw;
        look.pitch -= (g_kbm.invert_y ? -dy : dy) * g_kbm.sens_y * kRadiansPerPixel;
    }
    if (gyro_read && (g_kbm.gyro != "aiming" || aiming)) {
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
// alike, so the eye is where the goal is at once, as the boom's is. What the game did to the goal since
// (its walls hold it back: Barlow's run stopped it at a cliff while the eye went on round, 76 degrees
// past it; its lazy follow as he runs) the eye is turned by too: it stops where the goal stops.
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
            turn_eye(memory, camera, moved);
        }
    }
    turn_camera(memory, camera, yaw);
    s.hybrid_goal = read_v3(memory, state + kStateOrbits[0]);
    s.hybrid_goal_set = true;
}

void hybrid_turn_after(gaddr turn) {
    if (s.stick_x_owned && deadlocked_shape(s.stick_x) != 0.0f) s.mod->memory().write<float>(turn, 0.0f);
}

void frame() {
    openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    ++s.frame_no;
    s.builtin_turn_before = s.builtin_turn;
    s.builtin_turn = 0.0f;
    s.mouse_turn_before = s.mouse_turn;
    s.mouse_turn = 0.0f;
    // However the tick ends: the game's eye springs stilled for the next tick only if the boom wrote
    // the camera in this one.
    struct SpringGuard {
        ~SpringGuard() { hold_springs(s.boom_wrote == s.frame_no); }
    } spring_guard;
    {
        // His step each tick, whoever has the camera (the boom's hand-back after first person uses it).
        const V3 hero = read_v3(memory, kHeroPosition);
        s.hero_step = s.hero_seen_frame + 1 == s.frame_no ? vec::sub(hero, s.hero_seen) : V3{0, 0, 0};
        if (vec::dot(s.hero_step, s.hero_step) > 4.0f * g_tick * g_tick) s.hero_step = {0, 0, 0};  // (2 u a 60th of a second)
        s.hero_seen = hero;
        s.hero_seen_frame = s.frame_no;
    }
    aim_move_tick(mod);
    {
        // A new game: the first tick of play after the title (or the start) with no save slot (a
        // loaded game has its slot): the game's camera rows as Invert Settings is set.
        const int phase = mod.play_status().phase;
        if (phase == OPENRAC_PLAY_FRONT_END) s.invert_pending = true;
        if (s.invert_pending && phase == OPENRAC_PLAY_PLAYING) {
            s.invert_pending = false;
            if (mod.save_slot_current() < 0) {
                set_camera_invert(s.camera_invert);
                mod.info(std::string("a new game: the camera's Up/Down and Left/Right as Invert Settings ") + kInvertNames[s.camera_invert]);
            }
        }
    }
    game_font_tick(mod, memory);  // the menu's text in the game's own font (mod interface 1.41 and newer)
    figures_tick(mod, memory);    // the previews' Ratchet as the game's own, read as the drawn page comes up
    first_person_carry(mod, memory);  // a planetoid's first person, level as he walks round
    toss_tick(mod);  // Crouch: Deadlocked's wrench toss
    const auto status = mod.play_status();
    const auto input = mod.input();
    const bool playing = status.phase == OPENRAC_PLAY_PLAYING && !raw_level(status.level);
    kbm_refresh(mod);
    // The controller's gyro, by OpenRAC's gyro settings: read every tick while a gyro is wanted, used
    // or not. Only where its turn is used: Modern's views (Standard's camera OpenRAC turns itself),
    // and nowhere beside Steam Deck Pack (its gyro is the right stick already) or with OpenRAC's
    // keyboard, mouse and gyro turned off.
    gyro::GyroOptions gyro_options = kbm_gyro_options();
    if (!openrac_input() || !s.modern || others().steam_deck) gyro_options.enabled = false;
    Look gyro_turn;
    bool gyro_read = gyro_poll(mod, gyro_options, gyro_turn.yaw, gyro_turn.pitch);
    // Another window in front, or OpenRAC's own menu up: no turn, as OpenRAC's gyro has none then.
    if (!input.focused() || input.raw().overlay) gyro_turn = {};
    // No motion from the reader for a while, not a tick's gap (Android): the gyro's turn as OpenRAC
    // turned the camera by it, read off the camera each tick there is one.
    Look port_turn;
    const bool port_read = port_look_take(memory, port_turn.yaw, port_turn.pitch);
    const bool mouse_moved = input.mouse_dx() != 0.0f || input.mouse_dy() != 0.0f;
    g_port_look.mouse_still = mouse_moved ? 0 : g_port_look.mouse_still + 1;
    g_port_look.unread = gyro_read ? 0 : g_port_look.unread + 1;
    g_port_look.wanted = gyro_options.enabled && g_port_look.unread > 60;
    if (g_port_look.wanted && port_read && g_port_look.mouse_still > 2) gyro_turn = port_turn, gyro_read = true;
    // Out of play, or with no follow camera to be seen, the mod's hold on the pad's right stick and
    // the turret's Fire let go.
    const auto let_go = [] {
        s.stick_owned = false;
        s.stick_x_owned = false;
        s.in_turret = false;
    };
    if (!playing) {
        // A scene begun while the boom had him faded (in close) shows him whole.
        if (status.phase == OPENRAC_PLAY_SCENE) fade_hero(mod, memory, 0x80);
        let_go();
        return;
    }
    const gaddr camera = find_camera(mod);
    // Steering a thrown Spiderbot or Tankbot (Modern): the follow camera kept the game's camera (the
    // game would put its own, class 27, behind the bot), the boom hanging from the bot.
    const gaddr bot_before = g_bot.bot;
    if (g_bot.bot == 0) g_bot.toggled = false;  // (a new bot starts as Lock Strafe says)
    g_bot.bot = s.modern && camera != 0 && memory.read<std::int32_t>(kHeroState) == kRemoteState && bot_glove(memory) != 0
        ? bot_now(mod, memory) : 0;
    if ((bot_before == 0) != (g_bot.bot == 0)) {
        // The boom's body changed (Ratchet to a bot, or back): straight to the new one's length and
        // eye height, the view's heading kept; over a bot, a gentle look down.
        s.robot_snap = true;
        s.eye_h = g_bot.bot != 0 ? kBotHang : kHangHeight;
        s.eye_v = 0.0f;
        if (g_bot.bot != 0) s.boom_lift = kBotLift;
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
    const bool fp = first_person_on(mod, memory), aiming = aiming_now(mod, memory);
    // Modern's third-person boom: where the mod turns the camera itself (else OpenRAC's mouse and
    // gyro turn it, and the game's stick).
    const bool here = mod_camera_here(mod, memory, camera);
    const Turret turret = turret_now(mod, memory);
    s.in_turret = turret.moby != 0;
    s.turret_snivelak = turret.snivelak;
    const bool boom_view = s.modern && here && !aiming && !fp;
    // Ratchet shown whole wherever the boom is not the view (it fades him only when it is in close):
    // first person, aiming, Standard, and every camera of the game's.
    if (!boom_view) fade_hero(mod, memory, 0x80);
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
    if (turret_aim_on) {
        float thumb_x, thumb_y;
        if (reader_right_stick(thumb_x, thumb_y)) {
            s.stick_x = thumb_x, s.stick_y = thumb_y;
        } else if (s.turret_stick_theirs) {
            s.stick_x = s.stick_y = 0.0f;
        }
    }
    const bool turret_stick = turret_aim_on;
    // Where the mod turns the view itself with OpenRAC's mouse and gyro: the boom, and the first
    // person of Free Movement (OpenRAC's built-in drives that view through the right stick, which the
    // mod holds there for its own stick speed).
    const bool mod_view = boom_view || (s.fp_active && fp) || turret_aim_on;
    // Modern, in third person (the follow camera, not aiming or in first person): the right stick
    // is the mod's, as the mouse and gyro are.
    const bool third_person = here && !aiming && !fp;
    s.stick_owned = s.modern && (third_person || (s.fp_active && fp));
    // Hybrid with the game's camera up: its turn about up is the stick's at Dead Aim's Turn Speed, as
    // the boom's is, so the two turn alike (the game sees the stick's x at rest; its y still tilts the
    // game's camera the game's way).
    s.stick_x_owned = s.style == Style::Hybrid && !s.modern && third_person && !s.in_turret && g_bot.bot == 0;
    float stick_yaw = 0, stick_pitch = 0;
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
    // OpenRAC's "only while aiming": the game's aim (a strafe button held, or first person). Here the
    // player's Aim button held, or first person; the mod's lock-strafe, held with any weapon out, is
    // not aiming.
    const bool aiming_for_gyro = s.aim_held || fp || aiming || s.fp_active;
    // (With Steam Deck Pack, its mouse is already the right stick: none of it again here.)
    const Look look = others().steam_deck || !openrac_input() ? Look{}
                                                              : builtin_look(input, mod_view, aiming_for_gyro, gyro_read, gyro_turn);
    if (openrac_input() && !others().steam_deck) s.builtin_turn = look.yaw;
    if (boom_view) s.mouse_turn = look.mouse_yaw;
    const float yaw = stick_yaw + track_yaw + look.yaw, pitch = stick_pitch + track_pitch + look.pitch;
    const bool moved = yaw != 0.0f || pitch != 0.0f;
    if (turret_aim_on) {
        if (moved) turret_aim(memory, turret, yaw, pitch);
        return;
    }
    if (fp) {
        if (moved) first_person_tick(memory, yaw, pitch);
        return;
    }
    if (boom_view) {
        // Modern: the turn to the boom's direction, then the boom put out at it.
        if (yaw != 0.0f) apply_yaw(memory, camera, yaw);
        boom_tick(mod, memory, camera, pitch);
        if (g_bot.bot != 0 && g_bot.strafe) bot_face(memory, g_bot.bot, -s.boom_heading.x, -s.boom_heading.y);
    }
}
