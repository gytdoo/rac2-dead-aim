// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the pad: the
// player's buttons made the game's (on_pad).

// Hybrid: the boom camera while he strafes or aims, the game's otherwise. Decided on foot (a jump's
// air included; a swing, a scene, a menu keep the camera there was), and back to the game's only once
// he has stopped a moment: a quick swap through the wrench is no cut to the game's and back. A turret
// mounted or a thrown bot steered is aiming: Modern's there (its aim, its camera), however he came to it.
constexpr int kHybridLetGo = 12;  // ticks
constexpr float kHybridPointOff = 0.05f;          // units across: the game's look point that far off him keeps the boom
constexpr int kHybridPointMost = 8 * kHybridLetGo;  // ticks unwanted, at most, that it keeps it for
// Nor while the boom is in close (a wall at his back, a ledge under the view): the game's camera, given the view
// there, swings round toward its own place behind him, and from so near him its steps are wide ones. Aim let go
// in a heli glide by a ledge, it was given the view 0.34 from him and turned it 13 degrees in a tick; held until
// the boom was out at 1.5, 3 at most, as it turns at its own length.
constexpr float kHybridBackFrom = 1.5f;
// Nor while it is still on its way out from there (an ease out under way), short of kHybridBackOut: given the view on its
// way out, the game's camera met what had kept the boom in still at his side, and from so near him its look point went to
// and fro across him each tick. Let go as the boom came out past 1.5 at Barlow's group fight, the view rocked 7 to 12
// degrees a tick for a tenth of a second, hyb-6407 12/3; in 0.4.2 too. Let go at 3, its point stayed on him. Held at
// most as long again as the wait, from when it came out past 1.5.
constexpr float kHybridBackOut = 3.0f;
// Nor while the boom still eases off a picture of its own (a look steeper than it stands, Aim's first person let go; a
// picture just taken): the game's camera draws only its own, 70 degrees up or down at most, and given the view halfway
// through, the view jumped to it, 9.4 degrees in a tick (runs/steep_hand.py down). Nor while he goes fast for the boom's
// length: the game's camera takes him up with its eye at rest, and in its first ticks he goes on from it by a whole step
// a tick, which turns the view by that step's angle from the eye. Out of a fall into a slam, 0.43 a tick with the boom
// at 1.53, it turned 12.6 degrees in a tick (wide-1738/21/0). Held while his step across would turn it over 4 degrees,
// and the eases at most as long again as the wait.
constexpr float kHybridBackStep = 0.07f;  // (the tangent of 4 degrees)
// Nor while the boom's last sweep found well less room than the boom is long: something has come up behind him that the
// boom has not followed in yet, or is easing in to. Given the view there, the game's camera met the same thing in its
// first tick and came in at once. On Oozla's walkway, something a quarter unit behind him for five ticks as he came out
// of a jump, the boom on its way in from 5.9 (4.7 that tick): the game's eye 1.8 u nearer and the view 5 degrees round in
// the tick it was given, soak3 9480 14/11. Held as the eases are, at most as long again as the wait.
// (Nor in the tick the boom itself came in by as much, at once, a bank's face come between as the view turned: the
// boom's step in and the game's camera's own first step were one picture, 2.3 u and 6.7 degrees, 0.6 off the boom's
// line, on Oozla as he landed from a jump: soak8 10227 6/11. In 0.4.2 too. Given the view a tick on.)
constexpr float kHybridTouched = 0.5f;  // units
void hybrid_pad(strafe::Gate gate, bool strafing, bool aiming) {
    if (s.style != Style::Hybrid) {
        s.hybrid_off_for = s.hybrid_out_from = 0;
        return;
    }
    const auto memory = s.mod->memory();
    const bool steering = s.in_turret || (memory.read<std::int32_t>(kHeroState) == kRemoteState && bot_glove(*s.mod, memory) != 0);
    // (Aim on the Swingshot too: first person, as in Modern.)
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool swinging = group == 13 || group == 14 || group == 33;
    if (gate != strafe::Gate::Active && !steering && !(aiming && swinging && gate == strafe::Gate::Busy)) {
        // (The game's own camera the view meanwhile, a swim or a death: that is the camera there was, and a quick
        // swap's moment is over. Back from a drowning, the boom took the checkpoint's picture for a dozen ticks, and
        // gave it back.)
        if (!s.camera_here) s.hybrid_off_for = std::max(s.hybrid_off_for, kHybridLetGo);
        return;
    }
    // (The player's own First Person Mode is aiming too: Modern's first person, whatever is in hand.)
    const bool first_person = first_person_on(*s.mod, memory);
    const bool wanted = strafing || aiming || steering || s.fp_active || s.tp_active || first_person;
    // (A report a menu opens on is no tick of play: not counted.)
    s.hybrid_off_for = wanted ? 0 : s.hybrid_off_for + (s.frame_no != s.hybrid_counted ? 1 : 0);
    s.hybrid_counted = s.frame_no;
    // (Held for those only while the boom's picture is the view: with a camera of the game's up meanwhile, the boom's
    // length and eases are those of a picture no longer shown. Held by them, the boom stayed Hybrid's all through a
    // level's camera over a pit he fell down, long let go, took the follow camera's first picture as it came back, past
    // the boom's steepest, and gave it back a tick into its ease: the view turned 40 degrees in a tick, wide-2518 5/11.)
    const bool shown = s.modern && s.boom_owned && s.camera_here;
    const bool close = shown && s.boom_length < kHybridBackFrom;
    if (close || wanted) s.hybrid_out_from = s.hybrid_off_for;
    const bool coming_out = shown && s.boom_speed > 0.0f && s.boom_length < kHybridBackOut
                            && s.hybrid_off_for - s.hybrid_out_from < 2 * kHybridLetGo;
    const bool easing = shown && (s.steeper_ease > 0 || s.take_ease > 0) && s.hybrid_off_for < 3 * kHybridLetGo;
    const V3 up = s.view_up, step = s.hero_step;
    const V3 across = vec::sub(step, vec::mul(up, vec::dot(step, up)));
    // (By the boom's reach over the ground to him, not its length: tilted, the eye is that much nearer him across. Looking
    // 70 degrees down a boom of 6, 2 across, a step of 0.42 a tick turned the view 11.5 degrees, taken as 4 when level, and
    // it was let go: the game's camera, its point starting from rest behind him as he fell back under it, looked over the
    // top of him, 39 degrees in a tick, a Charge Boots dash off a ledge on Endako, up-4825 26/13.)
    const float reach = s.boom_length * std::cos(s.boom_lift);
    const bool quick = shown && length(across) > kHybridBackStep * g_tick * reach;
    const bool touched = shown && (s.last_want < s.boom_length - kHybridTouched || s.boom_in_step > kHybridTouched)
                         && s.hybrid_off_for < 3 * kHybridLetGo;
    const bool held = s.hybrid_off_for < kHybridLetGo || close || coming_out || easing || quick || touched;
    // (Nor while the game's own look point is off him (game_point_off): given its view then, the picture turned to that
    // point at once. Let go at the top of a thruster's high jump, the point 0.66 off him across, the view turned 29.5
    // degrees in a tick, and 28 back three ticks on as the glide set the point on him again, hunt-air2-14286 3/13; in
    // 0.4.2 too. Kept until the point is on him, a second and a half at most from when nothing else keeps it.)
    const bool lagging = s.modern && !held && shown && s.hybrid_off_for - s.hybrid_lag_from < kHybridPointMost
                         && game_point_off(*s.mod, memory) > kHybridPointOff;
    if (!lagging) s.hybrid_lag_from = s.hybrid_off_for;
    const bool modern = wanted || (s.modern && (held || lagging));
    if (modern != s.modern) {
        if (!modern) {
            auto& given = s.hybrid_given;
            given = {};
            // (Kept for hybrid_take_back where he is in the air, not on a surface yet: the boots may take him this tick.)
            if (memory.read<std::uint8_t>(kHeroWallWalk) == 0) {
                given.frame = static_cast<long long>(s.frame_no);
                given.owned = s.boom_owned, given.stick = s.stick_owned, given.stick_x = s.stick_x_owned;
                given.take = s.take_picture, given.assist = s.assist;
            }
            if (s.boom_owned) given.shortfall = give_length_back(*s.mod, memory);
        }
        set_modern(modern);
        if (!modern) s.stick_owned = false, s.stick_x_owned = true;  // (the stick's y the game's from this report)
        else if (s.stick_x_owned) s.stick_owned = true;  // (and the whole of it the mod's: the turn goes on without a tick's stop)
        // (Aiming too: the boom eases in to his eyes from there, aim_move_tick. The player's own first
        // person is none of the boom's. A bot just thrown is still Ratchet's picture: taken as it is; a
        // turret's, or a bot's own, is not.)
        s.take_picture = modern && !first_person && !s.in_turret && !(steering && g_bot.bot != 0);
    }
}

// Hybrid's let-go in this tick's report undone where the Gravity Boots took him in his update since (hero_update_hook,
// before the camera's tick): the game's look point, held back under him in the air, is set anew from the surface by its
// camera as it takes the view (game_point_off), and the picture turned with it. Let go in the very tick the boots took
// him in a double jump onto Oozla's walkway, the point 2.5 under him went 1.23 aside: 26 degrees in a tick, hunt-air2-14306
// 6/6 (PAL); in 0.4.2 too. The boom goes on as before; the next report lets go once the point is on him.
void hybrid_take_back(const openrac::Memory& memory) {
    auto& given = s.hybrid_given;
    if (given.frame != static_cast<long long>(s.frame_no)) return;
    given.frame = -10;
    if (s.modern || s.style != Style::Hybrid || memory.read<std::uint8_t>(kHeroWallWalk) == 0) return;
    s.modern = true;
    s.boom_owned = given.owned, s.stick_owned = given.stick, s.stick_x_owned = given.stick_x;
    s.take_picture = given.take, s.assist = given.assist;
    put_shortfall(*s.mod, memory, given.shortfall);
    // (The report's right stick went to the game with the let-go: its camera's read of it in this tick is put at rest,
    // as the boom's stick (hybrid_turn_after). Left the game's, the boom took the game's picture afresh as for a view
    // come back with the stick pushed, and let go the next tick all the same.)
    s.stick_live = false;
    s.hybrid_taken_back = static_cast<long long>(s.frame_no);
}

// The states a jump starts from when Jump is pressed (hero_try_start_move_from_buffer's callers,
// rac2-decomp decider.c:326, 399, 773, 1619): standing (0), walking (2, 0x2E, 0x70), 0x3D, and falling
// or landing (6, 0x2C); and the landing of a long jump (3), which his update can leave for a stand and
// take the jump from in the one tick: a Jump pressed a moment before he landed, his gun firing, was the
// strafing flip (hyb-1904/10/5). So too the hit a steered Visibomb or bot ends in (0x16) and the hurt where he stands
// (0x8C, kHurtState): left for a stand, the jump held ready taken in that same update. Strafe and Jump held through a
// Visibomb's flight, the stick full, it was the strafing flip as the flight ended, soak11 10752 3/1. In 0.4.2 too.
bool jump_starts_from(std::int32_t state) {
    return state == 0 || state == 2 || state == 3 || state == 0x2E || state == 0x70 || state == 0x3D || state == 6 || state == 0x2C
           || state == 0x16 || state == kHurtState;
}

// A turret's left stick, where the mod aims the turret (Classic leaves it the game's): off, the right
// stick turning it in its place (both did, each at its own speed: odd to play). Only while OpenRAC's
// mouse or gyro has the report's right stick, and no reader gives the thumb's (frame.ipp), is the left
// one still there, and turns it the way the right stick does (the camera's Up/Down and Left/Right
// options, as modern_stick reads them). Joba's reads Up/Down itself; Snivelak's looks down when pushed
// up whatever it says (as the game shipped, flight style); neither reads Left/Right (left turns
// left). Tested on the bench.
void turret_left_stick(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size) {
    if (!s.modern || size <= strafe::kLeftStickY) return;
    if (s.turret_right) {
        report[strafe::kLeftStickX] = report[strafe::kLeftStickY] = 0x80;
        return;
    }
    const bool up_looks_up = memory.read<std::uint8_t>(boot_global(mod, kCameraUpDown)) == 0;
    const bool left_looks_left = memory.read<std::uint8_t>(boot_global(mod, kCameraLeftRight)) == 0;
    const auto flip = [&](int at) { report[at] = static_cast<std::uint8_t>(std::min(0x100 - report[at], 0xFF)); };
    if (!left_looks_left) flip(strafe::kLeftStickX);
    if (s.turret_snivelak && up_looks_up) flip(strafe::kLeftStickY);
}

// The rifles' scope: the Pulse Rifle and the Vaporizer in first person. Their own update zooms it, by 0.01 a tick
// between 10 degrees and the view's own (rac2-decomp src/levels/shared/L00_003A2EE0-g8.c:214, L00_003E3A18-g8.c:223);
// zoomed by the buttons of strafe::scope_zoom, it is their own words that are moved, for the game's R1 has him
// crouch. The Pulse Rifle's has a sound each way (the Vaporizer's has none), kept up as its own update keeps it.
constexpr std::int16_t kPulseRifleClass = 1483, kVaporizerClass = 3076;
constexpr gaddr kScopeWidest = 0x08, kScopeZoom = 0x0C;  // f32 of their vars: radians
constexpr float kScopeClosest = 0.17453295f, kScopeStep = 0.01f;
// The game's PlayMobySound (a sound of the moby's class; flags 4 keeps it on; the moby; its voice, or -1), by level
// (rac2-decomp config/levels, config/us2/levels and config/pal/levels functions.tsv, func_002E5CF8), and the one that
// stops a voice (func_002E59F8), so far before it in every one of them.
constexpr PerLevel kPlayMobySound{
    {0x35F3A8, 0x355780, 0x366B30, 0x360A80, 0x382DF8, 0x371900, 0x3A0948, 0x355488, 0x36D8E0, 0x35C830,
     0x373710, 0x373CC0, 0x364DF8, 0x368E50, 0x369AD0, 0x378070, 0x357288, 0x3629B8, 0x37B6B0, 0x35D3D8,
     0x375480, 0, 0x362D38, 0x367450, 0x356A10, 0x36B940, 0x35ED98, 0, 0, 0,
     0x35FDB0},
    {0x3605F0, 0x356978, 0x367DF8, 0x361DC8, 0x383FF0, 0x372B50, 0x3A1C98, 0x356570, 0x36EB38, 0x35D9A8,
     0x374960, 0x374EB0, 0x365ED8, 0x36A110, 0x36ADA0, 0x3792C8, 0x3584D0, 0x363C80, 0x37C8D8, 0x35E400,
     0x3766C0, 0, 0x363F80, 0x368698, 0x357C50, 0x36CB90, 0x360060, 0, 0, 0,
     0x360E38},
    {0x361A50, 0x357C28, 0x3692D8, 0x3631A0, 0x3854B0, 0x373ED8, 0x3A3078, 0x357958, 0x36FFF0, 0x35EE68,
     0x375CE8, 0x376310, 0x367360, 0x36B4C8, 0x36C180, 0x37A718, 0x359818, 0x3650B0, 0x37DCD8, 0x35F7D8,
     0x377C58, 0, 0x365358, 0x369A70, 0x358FB8, 0x36DF18, 0x3614E0, 0, 0, 0,
     0x362378}};
constexpr gaddr kStopFromPlay = 0x300;
constexpr BootData kVoices{0x00188660};  // the voices, kVoiceRecord each: whether it plays (+0x74, u8), on what (+0x88)
constexpr int kVoiceCount = 52;
constexpr gaddr kVoiceRecord = 0x70;

// The rifle in his hand with its scope up, or 0.
gaddr scope_in_hand(const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(kHeroAimMode) == 0) return 0;
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (!moby_live(memory, gun) || !in_ram(memory.read<gaddr>(gun + kMobyVars))) return 0;
    const std::int16_t c = memory.read<std::int16_t>(gun + kMobyClass);
    return c == kPulseRifleClass || c == kVaporizerClass ? gun : 0;
}

// The scope of `gun` (0: none up) zoomed a tick `way` (-1 in, 1 out).
void scope_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr gun, int way) {
    static gaddr sounds_on = 0;
    static int voice = -1, sounds = 0;  // its voice, and the way it is of (0: none)
    if (gun == 0) way = 0;
    if (way != 0) {
        const gaddr vars = memory.read<gaddr>(gun + kMobyVars);
        const float zoom = memory.read<float>(vars + kScopeZoom), widest = memory.read<float>(vars + kScopeWidest);
        if (!(widest > kScopeClosest) || (way < 0 ? zoom <= kScopeClosest : zoom >= widest)) way = 0;  // (as far as it goes)
        else memory.write<float>(vars + kScopeZoom, std::clamp(zoom + static_cast<float>(way) * kScopeStep, kScopeClosest, widest));
    }
    if (way == 0 && sounds == 0) return;
    if (way != 0 && memory.read<std::int16_t>(gun + kMobyClass) != kPulseRifleClass) way = 0;
    const auto playing = [&] {
        if (voice < 0 || voice >= kVoiceCount) return false;
        const gaddr v = kVoices + static_cast<gaddr>(voice) * kVoiceRecord;
        return memory.read<gaddr>(v + 0x88) == sounds_on && memory.read<std::uint8_t>(v + 0x74) != 0;
    };
    const gaddr play = level_function(mod, kPlayMobySound);
    if ((way != sounds || gun != sounds_on) && sounds != 0) {
        const auto stop = play != 0 && playing() ? mod.function_at<void (*)(int)>(play - kStopFromPlay) : nullptr;
        if (stop != nullptr) stop(voice);
        voice = -1;
    }
    sounds = way;
    sounds_on = gun;
    if (way == 0 || play == 0 || playing()) return;
    const auto start = mod.function_at<int (*)(int, int, gaddr)>(play);
    if (start != nullptr) voice = start(way < 0 ? 2 : 3, 4, gun);
}

void menu_over(const openrac::Mod& mod, const openrac::Memory& memory);  // frame.ipp
bool camera_reset_pressed(const openrac::Mod& mod);                       // openrac_input.ipp

void on_pad(int port, std::uint8_t* report, int size) {
    if (port != 0 || report == nullptr) {
        return;
    }
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    s.intent = strafe::read_intent(report, size);
    const std::uint8_t raw_high = size >= 2 ? report[strafe::kButtonsHigh] : 0xFF, raw_low = size >= 2 ? report[strafe::kButtonsLow] : 0xFF;
    s.raw_strafe = strafe::held(raw_high, strafe::kL2) || strafe::held(raw_high, strafe::kR2);
    s.raw_look = size > kRightStickY && (std::abs(static_cast<int>(report[kRightStickX]) - 0x80) > kPortStickDead
                                         || std::abs(static_cast<int>(report[kRightStickY]) - 0x80) > kPortStickDead);
    s.intent_at = std::chrono::steady_clock::now();
    // In play, or with a menu over it, the game stopped: then the report is the menu's, and what the mod was
    // doing waits for the next one in play (frame.ipp, stopped_frame).
    const int phase = mod.play_status().phase;
    const bool playing = phase == OPENRAC_PLAY_PLAYING, stopped = phase == OPENRAC_PLAY_MENU;
    if (playing) menu_over(mod, memory);
    if (playing && camera_reset_pressed(mod)) s.reset_left = ticks_for(kResetTicks);
    const strafe::Gate gate = gate_now(mod);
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
    const bool masked = memory.read<std::int32_t>(kPadMode) == 2;  // (the weapon wheel's, where it does not pause the game)
    static bool asks_wheel = false;  // Triangle down, his own or a Quick Select button's, as the game had the pad last
    if (gate != strafe::Gate::Off || !(masked || stopped)) asks_wheel = false;
    latches.keeps_aim = stopped || asks_wheel;  // (a switched-on Aim is on past a menu, as a held one is)
    const strafe::Outcome done = strafe::rewrite(report, size, config, gate, &latches);
    // (Aim Control on Standard: the aim is the game's own, from its own camera and back to it; but the
    // robot's Aim is the mod's whatever is set.)
    hybrid_pad(gate, done.strafe, done.aim && (s.aim_move || form == kRobotForm));
    // The weapon wheel a Quick Select button opened: it masks the pad (its mode 2) or pauses the game, and
    // the buttons are the game's then, but Triangle stays down while that button is.
    static bool wheel = false;
    if (done.quick_select) {
        wheel = true;
    } else if (wheel) {
        wheel = gate == strafe::Gate::Off && (stopped || masked) && strafe::quick_select_only(report, size, config);
    }
    // In a turret, or steering the Visibomb Gun's missile (state 0x1C), the pad otherwise the game's: the
    // player's Fire is its Circle (the trigger; sets the missile off), and Jump its Cross (the missile
    // faster: strafe::fire_only). Steering a Spiderbot or a
    // Tankbot (the glove in his hand says which): the Tankbot's Fire shoots, Crouch and the wrench's
    // buttons charge, Jump and Wrench Throw blow the bot up (remote_bot). Only in play: paused, or
    // with the pad masked, the report is the menu's.
    const bool remote = memory.read<std::int32_t>(kHeroState) == kRemoteState;
    const bool in_play = playing && memory.read<std::int32_t>(kPadMode) == 0;
    const std::int16_t glove_class = remote ? bot_glove(mod, memory) : 0;
    const bool bot = glove_class != 0;
    if (s.bot_pad && !remote) hide_presses(memory);  // (the bot gone between his updates: for good)
    s.bot_pad = bot || (s.bot_pad && remote);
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
        // (Steering a bot, Triangle opens no Quick Select: it is the mod's, it blows the bot up.)
        if (bot) {
            const strafe::RemoteHeld held = strafe::remote_bot(report, size, config, glove_class == kTankbotGloveClass, stale);
            g_bot.aim = held.aim;
            g_bot.hold_strafe = held.hold_strafe;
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
        } else {
            strafe::fire_only(report, size, config, remote);
            if (s.in_turret) turret_left_stick(mod, memory, report, size);
        }
    }
    // What the mapping brings down with nothing pressed is held for the game, not pressed: a button held on
    // since before it changed what it does (Jump on a shoulder held as a bot blew up jumped him once the view
    // was his again; one held through a menu, a scene or a turret was a press of its own as play went on, and
    // one held as a menu opened a press in it). What the newly pressed buttons ask for, alone, is the player's:
    // not what one held on asks for as well. (Crouch on two buttons, one held through a swim, where the mapping
    // rests, and the other pressed as he jumped out: a press of Crouch for the boots' double tap, with Crouch
    // held all along, nkl-1103 9/4.)
    static std::uint8_t raw_was[2] = {0, 0}, game_was = 0;
    std::uint8_t carried = 0;
    if (size >= 2) {
        const std::uint8_t raw[2] = {static_cast<std::uint8_t>(~raw_low), static_cast<std::uint8_t>(~raw_high)};
        std::uint8_t pressed[2] = {static_cast<std::uint8_t>(~(raw[0] & ~raw_was[0])), static_cast<std::uint8_t>(~(raw[1] & ~raw_was[1]))};
        std::uint8_t kept[2] = {static_cast<std::uint8_t>(~(raw[0] & raw_was[0])), static_cast<std::uint8_t>(~(raw[1] & raw_was[1]))};
        for (std::uint8_t* asked : {pressed, kept}) {
            if (gate != strafe::Gate::Off) strafe::rewrite(asked, 2, config, gate);
            else if (bot && in_play) strafe::remote_bot(asked, 2, config, glove_class == kTankbotGloveClass);
            else if ((s.in_turret || remote) && in_play) strafe::fire_only(asked, 2, config, remote);
        }
        const std::uint8_t game = static_cast<std::uint8_t>(~report[strafe::kButtonsHigh]);
        carried = static_cast<std::uint8_t>(game & ~game_was & (pressed[strafe::kButtonsHigh] | ~kept[strafe::kButtonsHigh]));
        // (In play the strafe comes and goes by itself, and Aim held on aims.)
        if (gate != strafe::Gate::Off) carried = static_cast<std::uint8_t>(carried & ~(strafe::kL1 | strafe::kL2));
        if (carried != 0) as_held(memory, carried);
        for (int i = 0; i < 2; ++i) raw_was[i] = raw[i];
        game_was = game;
    }
    if (gate != strafe::Gate::Off) asks_wheel = size >= 2 && strafe::held(report[strafe::kButtonsHigh], strafe::kTriangle);
    // (A Fire in a throw is no Auto Gadget's, from the press till the weapon is back after the catch: in the wind-up it
    // is the throw's, kept from the game (throw_keeps); after it the game's, which draws the weapon from the wrench.
    // Taken, a Dynamo came in for the wrench the throw had brought out, and the wrench, not the weapon, came back after
    // it, wide-2514 12/4.)
    const bool in_throw = throw_winding(memory) || throw_item_before() != 0;
    if (form == 0) auto_pad(report, size, gate, (carried & strafe::kCircle) != 0 || in_throw);
    // Gadgets on the d-pad (D-Pad): as Ratchet, on foot in play, the pad his (not a turret's or a bot's).
    // (With Triangle down they are the weapon wheel's.)
    const bool dpad_his = form == 0 && in_play && !asks_wheel && gate != strafe::Gate::Off && !s.in_turret && !remote;
    // (In the rifles' scope, Up and Down are its zoom's; but off the ground a gadget's way is the gadget's: the
    // Swingshot's press there is a fall.)
    const gaddr scope = dpad_his ? scope_in_hand(memory) : 0;
    const bool scope_dpad = scope != 0 && (!dpad_on() || memory.read<std::int32_t>(kHeroOnGround) != 0);
    if (stopped) g_dpad.presses.hold_all(report, size);
    else dpad_pad(report, size, dpad_his, scope_dpad ? strafe::kScopeWays : 0);
    const bool r2_strafes = config.actions[strafe::kShoulderR2] == strafe::Action::HoldStrafe && (config.passed & (1u << strafe::kShoulderR2)) == 0;
    scope_tick(mod, memory, scope, strafe::scope_zoom(report, size, raw_low, scope_dpad, scope != 0 && r2_strafes && strafe::held(raw_high, strafe::kR2)));
    // Crouch: Deadlocked's on the run, and the wrench toss (crouch_pad). In play only: the game's own
    // throw being pressed for a Throw button stops where the report is none of his.
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool on_foot = form == 0 && in_play && gate == strafe::Gate::Active;
    const bool gliding = form == 0 && in_play && gate == strafe::Gate::Busy && group == kGlideGroup;
    if (stopped) {
        std::uint8_t his[2] = {raw_low, raw_high};
        const bool throwing = strafe::rewrite(his, 2, config, strafe::Gate::Active).throw_wrench;
        crouch_wait(his[strafe::kButtonsHigh], throwing, strafe::held(raw_high, strafe::kR1));
    } else {
        if (!in_play) g_toss.game_throw = 0;
        s.run_crouch.held_on((carried & strafe::kR1) != 0, (carried & strafe::kCross) != 0);  // (no tap of Crouch)
        if (carried & strafe::kSquare) g_toss.square_was = true;  // (nor a press for a throw)
        if (carried & strafe::kCircle) g_toss.circle_was = true;
        carried |= crouch_pad(mod, memory, report, size, s.crouch != CrouchMode::Standard && (on_foot || gliding), done.throw_wrench,
                              in_play && gate != strafe::Gate::Off, on_foot, done.strafe);
    }
    s.aim_held = done.aim;
    s.strafe_asked = done.strafe_asked || (bot && in_play && (g_bot.hold_strafe || g_bot.toggled));
    // Aim with movement: the aim button asks for the other view (first person, or third person for a
    // player in first person); the game's L1 and L2 kept from it (in first person they fire), and
    // its own strafing used (it strafes in first person). Started on foot or mid-swing (the
    // Swingshot: the game takes first person there); once on, kept through his busy moments (a throw
    // of the Chopper or Multi-Star is a state of its own: dropping it there zoomed out to show the
    // throw).
    const bool swinging = group == 13 || group == 14 || group == 33;
    s.fp_want = s.modern && s.aim_move && done.aim && form == 0
        && (gate == strafe::Gate::Active
            || ((s.fp_active || s.tp_active || swinging) && gate == strafe::Gate::Busy));
    if (!done.aim && !stopped) s.fp_refused = false;
    // In the game's first person (the player's own, or Aim Movement's) its L1 and L2 fire: the mod
    // never holds them there in play, lock-strafe included (the game strafes in first person itself).
    // In the third person a first-person player's Aim switches to, only L1 (the game's stand-still
    // aim) is kept from it: L2 is the strafe, as in any third person (he ran instead, turned from the
    // crosshair, his jumps flips or running jumps).
    const bool first_person = gate != strafe::Gate::Off && first_person_on(mod, memory);
    if (!stopped && ((s.fp_want && !s.fp_refused) || s.fp_active || s.tp_active || first_person)) {
        const bool strafes = s.tp_active && !first_person;
        const std::uint8_t kept = static_cast<std::uint8_t>(strafes ? strafe::kL1 : strafe::kL1 | strafe::kL2);
        if (size >= 2) report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | kept);
        if (size >= strafe::kFullReport) {
            report[strafe::kL1Pressure] = 0;
            if (!strafes) report[strafe::kL2Pressure] = 0;
        }
    }
    // The game's aim button (L1 once mapped) held: aiming starts next tick (its reticle swapped in time).
    s.aim_input = size >= 2 && ((report[strafe::kButtonsHigh] & strafe::kL1) == 0 || (s.fp_want && !s.fp_refused));
    s.stick_live = size > kRightStickY && (std::abs(static_cast<int>(report[kRightStickX]) - 0x80) >= 24
                                           || std::abs(static_cast<int>(report[kRightStickY]) - 0x80) >= 24);
    // (Live as the game reads it: past its dead zone, so moving him. From 24 off the middle, a stick resting just off it,
    // Ratchet standing still, had the aim assist follow an enemy: the view tilted 6 degrees by itself, up-2725 1/0.)
    s.left_live = size > strafe::kLeftStickY && (strafe::game_stick(report[strafe::kLeftStickX]) != 0.0f
                                                  || strafe::game_stick(report[strafe::kLeftStickY]) != 0.0f);
    if (size > kRightStickY) {
        s.stick_x = (static_cast<int>(report[kRightStickX]) - 0x80) / 127.0f;
        s.stick_y = (static_cast<int>(report[kRightStickY]) - 0x80) / 127.0f;
    }
    // Modern, in third person: the right stick is the mod's (its camera), the game's at rest.
    if (stopped) {
        // (the menu's)
    } else if (s.stick_owned && size > kRightStickY) {
        report[kRightStickX] = 0x80;
        report[kRightStickY] = 0x80;
        s.stick_live = false;
    } else if (s.stick_x_owned && size > kRightStickX) {
        report[kRightStickX] = 0x80;  // (Hybrid's game camera: turned by the mod, frame.ipp)
    }
    // Standard, in the player's own first person (the game's First Person Mode): the game reads its
    // Up/Down option there the other way round from every other view of its own, so with Invert
    // Settings' Vertical on (a new game's, with Dead Aim) up looked down there alone. Turned over, up
    // looks up in it too; with Vertical off (as the game comes) the game's stick as it is: up looks up.
    // (The weapon wheel without a pause leaves him the right stick.)
    if (!s.modern && !s.stick_owned && playing && size > kRightStickY && first_person_on(mod, memory)
        && memory.read<std::uint8_t>(boot_global(mod, kCameraUpDown)) == 0) {
        report[kRightStickY] = static_cast<std::uint8_t>(std::min(0x100 - report[kRightStickY], 0xFF));
    }
    // Strafe Jump: Deadlocked (strafe::StrafeJump), on the report as it goes to the game: strafing as
    // the game will count it this tick (L2 or R2 held, or its count not yet run out), on foot as
    // Ratchet, in a state his jump starts from.
    static strafe::StrafeJump strafe_jump;
    const bool game_strafes = (size > strafe::kButtonsHigh && (strafe::held(report[strafe::kButtonsHigh], strafe::kL2)
                                                              || strafe::held(report[strafe::kButtonsHigh], strafe::kR2)))
        || memory.read<std::int16_t>(kHeroStrafing) > 1;
    strafe_jump.step(report, size, s.strafe_jump == StrafeJumpMode::Deadlocked && form == 0 && in_play && game_strafes
                                       && jump_starts_from(memory.read<std::int32_t>(kHeroState)),
                     (carried & strafe::kCross) != 0);
    g_square_seen.step(size > strafe::kButtonsHigh && strafe::held(report[strafe::kButtonsHigh], strafe::kSquare), (carried & strafe::kSquare) != 0);
    g_circle_seen.step(size > strafe::kButtonsHigh && strafe::held(report[strafe::kButtonsHigh], strafe::kCircle), (carried & strafe::kCircle) != 0);
    // Jump coming down, as the game sees it: the double jump's press (double_jump_firing).
    static bool jump_was = false;
    const bool jump_down = size > strafe::kButtonsHigh && strafe::held(report[strafe::kButtonsHigh], strafe::kCross);
    s.jump_since = in_play && jump_down && !jump_was && (carried & strafe::kCross) == 0 ? 0 : std::min(s.jump_since + 1, 1000);
    if (s.jump_since == 0) s.double_tries = 0;
    jump_was = jump_down;
}
