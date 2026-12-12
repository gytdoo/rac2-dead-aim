// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the pad: the
// player's buttons made the game's (on_pad).

// Hybrid: the boom camera while he strafes or aims, the game's otherwise. Decided on foot (a jump's
// air included; a swing, a scene, a menu keep the camera there was), and back to the game's only once
// he has stopped a moment: a quick swap through the wrench is no cut to the game's and back. A turret
// mounted or a thrown bot steered is aiming: Modern's there (its aim, its camera), however he came to it.
constexpr int kHybridLetGo = 12;  // reports
void hybrid_pad(strafe::Gate gate, bool strafing, bool aiming) {
    if (s.style != Style::Hybrid) {
        s.hybrid_off_for = 0;
        return;
    }
    const auto memory = s.mod->memory();
    const bool steering = s.in_turret || (memory.read<std::int32_t>(kHeroState) == kRemoteState && bot_glove(memory) != 0);
    if (gate != strafe::Gate::Active && !steering) return;
    const bool wanted = strafing || aiming || steering || s.fp_active || s.tp_active;
    s.hybrid_off_for = wanted ? 0 : s.hybrid_off_for + 1;
    const bool modern = wanted || (s.modern && s.hybrid_off_for < kHybridLetGo);
    if (modern != s.modern) {
        set_modern(modern);
        if (!modern) s.stick_owned = false, s.stick_x_owned = true;  // (the stick's y the game's from this report)
        s.take_picture = modern && !aiming && !steering;  // (aiming: first person, or the aim's own view)
    }
}

// The states a jump starts from when Jump is pressed (hero_try_start_move_from_buffer's callers,
// rac2-decomp decider.c:326, 399, 773, 1619): standing (0), walking (2, 0x2E, 0x70), 0x3D, and falling
// or landing (6, 0x2C).
bool jump_starts_from(std::int32_t state) {
    return state == 0 || state == 2 || state == 0x2E || state == 0x70 || state == 0x3D || state == 6 || state == 0x2C;
}

// A turret's left stick turns it the way the right stick does (the camera's Up/Down and Left/Right
// options, as modern_stick reads them). Joba's reads Up/Down itself; Snivelak's looks down when pushed
// up whatever it says (as the game shipped, flight style); neither reads Left/Right (left turns
// left). Tested on the bench. Where the mod aims the turret only (Classic leaves it the game's).
void turret_left_stick(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size) {
    if (!s.modern || size <= strafe::kLeftStickY) return;
    const bool up_looks_up = memory.read<std::uint8_t>(boot_global(mod, kCameraUpDown)) == 0;
    const bool left_looks_left = memory.read<std::uint8_t>(boot_global(mod, kCameraLeftRight)) == 0;
    const auto flip = [&](int at) { report[at] = static_cast<std::uint8_t>(std::min(0x100 - report[at], 0xFF)); };
    if (!left_looks_left) flip(strafe::kLeftStickX);
    if (s.turret_snivelak && up_looks_up) flip(strafe::kLeftStickY);
}

void on_pad(int port, std::uint8_t* report, int size) {
    if (port != 0 || report == nullptr) {
        return;
    }
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    s.intent = strafe::read_intent(report, size);
    const std::uint8_t raw_high = size >= 2 ? report[strafe::kButtonsHigh] : 0xFF, raw_low = size >= 2 ? report[strafe::kButtonsLow] : 0xFF;
    s.raw_strafe = strafe::held(raw_high, strafe::kL2) || strafe::held(raw_high, strafe::kR2);
    s.intent_at = std::chrono::steady_clock::now();
    const bool menu = strafe::opening_menu(report, size);
    const strafe::Gate gate = menu ? strafe::Gate::Off : gate_now(mod);
    // On the mod's pages (out of play only: the d-pad picks weapons in play) the left stick moves the
    // cursor up and down as on the game's own menus.
    static strafe::MenuStick menu_stick;
    if (g_shown != -2 && gate == strafe::Gate::Off) strafe::menu_stick(report, size, menu_stick);
    else menu_stick = strafe::MenuStick{};
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem);
    strafe::Config config = s.config;
    config.passed = others_shoulders();
    // (Through an Auto Gadget's use, or a wrench throw's, the weapon it took the hand from.)
    const std::int32_t lent = g_auto.phase != AutoPhase::Idle && g_auto.previous != 0 ? g_auto.previous : throw_item_before();
    config.lock_strafe = s.lock == Lock::Always
        || (s.lock == Lock::Weapon && gate != strafe::Gate::Off && is_weapon(lent != 0 ? lent : item));
    // The Hypnomatic's robot: the player's layout on its buttons. Fire is its gun (Square; the
    // Receiver Bot's too, as played); Wrench is the beam (Circle); the face buttons swapped so
    // Circle shoots and Square beams, as Ratchet's fire and wrench sit. Crouch (it has none) is the
    // beam too: every layout has Crouch on a shoulder, so the beam always is; the strafe follows the
    // lock and the player's own strafe buttons, as Ratchet's. Aim is kept from the game (its look stands
    // the robot still and takes the camera): the mod's camera zooms in over its shoulder instead,
    // walking and strafing on.
    const std::uint8_t form = memory.read<std::uint8_t>(kHeroForm);
    if (form == kRobotForm) {
        config.lock_strafe = s.lock != Lock::Off && gate != strafe::Gate::Off;
        config.fire_button = strafe::kSquare;
        config.wrench_button = strafe::kCircle;
        config.swap_circle_square = true;
        config.crouch_is_wrench = true;
        config.aim_to_game = false;
    }
    // The drawn page: L1 / R1 change the tab, Square asks to restore the defaults (taken in its frame).
    if (g_drawn && g_shown == -1 && size >= 2) {
        const std::uint8_t pressed = static_cast<std::uint8_t>(~report[strafe::kButtonsHigh]);
        const std::uint8_t fresh = static_cast<std::uint8_t>(pressed & ~s.page_buttons);
        if (fresh & strafe::kL1) g_tab_step = -1;
        if (fresh & strafe::kR1) g_tab_step = 1;
        if (fresh & strafe::kSquare) g_square = true;
        s.page_buttons = pressed;
        if (g_confirm) {
            // The page's own Restore Defaults confirm: Cross yes, Circle no (Triangle comes to the page
            // as its Back, on_main: no too); the port sees none of the page's buttons, the d-pad or the
            // stick meanwhile (no row changed behind it).
            if (fresh & strafe::kCross) g_confirm_answer = 1;
            else if (fresh & strafe::kCircle) g_confirm_answer = 0;
            report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kCross | strafe::kCircle
                                                                    | strafe::kSquare | strafe::kL1 | strafe::kR1);
            report[strafe::kButtonsLow] = static_cast<std::uint8_t>(report[strafe::kButtonsLow] | strafe::kUp | strafe::kDown | strafe::kLeft | strafe::kRight);
            if (size > strafe::kLeftStickY) report[strafe::kLeftStickX] = report[strafe::kLeftStickY] = 0x80;
            if (size >= strafe::kFullReport) {  // (their pressures too: the game's menus read those)
                for (int i = strafe::kRightPressure; i <= strafe::kR1Pressure; ++i) {
                    if (i != strafe::kTrianglePressure) report[i] = 0;
                }
            }
            g_tab_step = 0;
            g_square = false;
        }
    }
    static strafe::Latches latches;  // Strafe on/off and Aim on/off, between reports
    const strafe::Outcome done = strafe::rewrite(report, size, config, gate, &latches);
    hybrid_pad(gate, done.strafe, done.aim);
    // The weapon wheel a Quick Select button opened: it masks the pad (its mode 2) or pauses the game, and
    // the buttons are the game's then, but Triangle stays down while that button is.
    static bool wheel = false;
    if (done.quick_select) {
        wheel = true;
    } else if (wheel) {
        const bool up = mod.play_status().phase == OPENRAC_PLAY_MENU || memory.read<std::int32_t>(kPadMode) == 2;
        wheel = !menu && gate == strafe::Gate::Off && up && strafe::quick_select_only(report, size, config);
    }
    // In a turret, or steering a thrown Visibomb (state 0x1C), the pad otherwise the game's: the
    // player's Fire is its Circle (the trigger; the remote's detonation). Steering a Spiderbot or a
    // Tankbot (the glove in his hand says which): the Tankbot's Fire shoots, Crouch and the wrench's
    // buttons charge, Jump and Wrench Throw blow the bot up (remote_bot). Only in play: paused, or
    // with the pad masked, the report is the menu's.
    const bool remote = memory.read<std::int32_t>(kHeroState) == kRemoteState;
    const bool in_play = mod.play_status().phase == OPENRAC_PLAY_PLAYING && memory.read<std::int32_t>(kPadMode) == 0;
    const std::int16_t glove_class = remote ? bot_glove(memory) : 0;
    const bool bot = glove_class != 0;
    // The buttons held since before the bot was steered, or since a pause while it was (remote_bot):
    // the Cross or Triangle that left the pause menu blows up no bot.
    static bool bot_was = false;
    static std::uint8_t stale[2] = {0, 0};
    if (size >= 2) {
        const std::uint8_t down[2] = {static_cast<std::uint8_t>(~raw_high), static_cast<std::uint8_t>(~raw_low)};
        for (int i = 0; i < 2; ++i) stale[i] = !bot ? 0 : bot_was ? static_cast<std::uint8_t>(stale[i] & down[i]) : down[i];
    }
    bot_was = bot && in_play;
    if ((s.in_turret || remote) && in_play && gate == strafe::Gate::Off) {
        // Steering a bot, Triangle opens no Quick Select: it is the mod's (it blows the bot up), and
        // only Start leaves the report raw.
        const bool pausing = size >= 2 && strafe::held(report[strafe::kButtonsLow], strafe::kStart);
        if (bot && !pausing) {
            const strafe::RemoteHeld held = strafe::remote_bot(report, size, config, glove_class == kTankbotGloveClass, stale);
            g_bot.aim = held.aim;
            // Strafing as Ratchet does: by Lock Strafe (the glove a weapon: With weapon or Always),
            // the other way while Hold to strafe is held or Toggle strafe has switched it.
            if (held.toggle_strafe && !g_bot.toggle_was) g_bot.toggled = !g_bot.toggled;
            g_bot.toggle_was = held.toggle_strafe;
            g_bot.strafe = s.modern && g_bot.bot != 0 && ((s.lock != Lock::Off) != (held.hold_strafe || g_bot.toggled));
            // Strafing, the bot is faced before the game's tick where the stick says against the view
            // (it then walks straight that way, no turn), and after it along the view (frame.ipp).
            if (g_bot.strafe && size > strafe::kLeftStickY) {
                const float x = (static_cast<int>(report[strafe::kLeftStickX]) - 0x80) / 127.0f;
                const float f = -(static_cast<int>(report[strafe::kLeftStickY]) - 0x80) / 127.0f;
                const V3 fwd = vec::mul(s.boom_heading, -1.0f);  // the view's way, across
                const V3 right{fwd.y, -fwd.x, 0.0f};
                if (std::fabs(x) > 0.15f || std::fabs(f) > 0.15f) {
                    bot_face(memory, g_bot.bot, fwd.x * f + right.x * x, fwd.y * f + right.y * x);
                } else {
                    bot_face(memory, g_bot.bot, fwd.x, fwd.y);
                }
            }
        } else if (!bot && !menu) {
            strafe::fire_only(report, size, config);
            if (s.in_turret) turret_left_stick(mod, memory, report, size);
        }
    }
    if (form == 0) auto_pad(report, size, gate);
    // Gadgets on the d-pad (D-Pad): as Ratchet, on foot in play, the pad his (not a turret's or a bot's).
    dpad_pad(report, size, form == 0 && in_play && !menu && gate != strafe::Gate::Off && !s.in_turret && !remote);
    // Crouch: Deadlocked's on the run, and the wrench toss (crouch_pad). In play only: the game's own
    // throw being pressed for a Throw button stops where the report is a menu's.
    const bool on_foot = form == 0 && in_play && !menu && gate == strafe::Gate::Active;
    if (!in_play || menu) g_toss.game_throw = 0;
    crouch_pad(mod, memory, report, size, s.crouch != CrouchMode::Standard && on_foot, done.throw_wrench && on_foot, done.strafe);
    s.aim_held = done.aim;
    // Aim with movement: the aim button asks for the other view (first person, or third person for a
    // player in first person); the game's L1 and L2 kept from it (in first person they fire), and
    // its own strafing used (it strafes in first person). Started on foot or mid-swing (the
    // Swingshot: the game takes first person there); once on, kept through his busy moments (a throw
    // of the Chopper or Multi-Star is a state of its own: dropping it there zoomed out to show the
    // throw).
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool swinging = group == 13 || group == 14 || group == 33;
    s.fp_want = s.modern && s.aim_move && done.aim && form == 0
        && (gate == strafe::Gate::Active
            || ((s.fp_active || s.tp_active || swinging) && gate == strafe::Gate::Busy));
    if (!done.aim) s.fp_refused = false;
    // In the game's first person (the player's own, or Aim Movement's) its L1 and L2 fire: the mod
    // never holds them there in play, lock-strafe included (the game strafes in first person itself).
    if ((s.fp_want && !s.fp_refused) || s.fp_active || s.tp_active
        || (gate != strafe::Gate::Off && first_person_on(mod, memory))) {
        if (size >= 2) report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kL1 | strafe::kL2);
        if (size >= strafe::kFullReport) report[strafe::kL2Pressure] = report[strafe::kL1Pressure] = 0;
    }
    // The game's aim button (L1 once mapped) held: aiming starts next tick (its reticle swapped in time).
    s.aim_input = size >= 2 && ((report[strafe::kButtonsHigh] & strafe::kL1) == 0 || (s.fp_want && !s.fp_refused));
    s.stick_live = size > kRightStickY && (std::abs(static_cast<int>(report[kRightStickX]) - 0x80) >= 24
                                           || std::abs(static_cast<int>(report[kRightStickY]) - 0x80) >= 24);
    s.left_live = size > strafe::kLeftStickY && (std::abs(static_cast<int>(report[strafe::kLeftStickX]) - 0x80) >= 24
                                                  || std::abs(static_cast<int>(report[strafe::kLeftStickY]) - 0x80) >= 24);
    if (size > kRightStickY) {
        s.stick_x = (static_cast<int>(report[kRightStickX]) - 0x80) / 127.0f;
        s.stick_y = (static_cast<int>(report[kRightStickY]) - 0x80) / 127.0f;
    }
    // Modern, in third person: the right stick is the mod's (its camera), the game's at rest.
    if (s.stick_owned && size > kRightStickY) {
        report[kRightStickX] = 0x80;
        report[kRightStickY] = 0x80;
        s.stick_live = false;
    } else if (s.stick_x_owned && size > kRightStickX) {
        report[kRightStickX] = 0x80;  // (Hybrid's game camera: turned by the mod, frame.ipp)
    }
    // Strafe Jump: Deadlocked (strafe::StrafeJump), on the report as it goes to the game: strafing as
    // the game will count it this tick (L2 or R2 held, or its count not yet run out), on foot as
    // Ratchet, in a state his jump starts from.
    static strafe::StrafeJump strafe_jump;
    const bool game_strafes = (size > strafe::kButtonsHigh && (strafe::held(report[strafe::kButtonsHigh], strafe::kL2)
                                                              || strafe::held(report[strafe::kButtonsHigh], strafe::kR2)))
        || memory.read<std::int16_t>(kHeroStrafing) > 1;
    strafe_jump.step(report, size, s.strafe_jump == StrafeJumpMode::Deadlocked && form == 0 && in_play && !menu && game_strafes
                                       && jump_starts_from(memory.read<std::int32_t>(kHeroState)));
}
