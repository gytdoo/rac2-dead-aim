// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): Wrench/Crouch:
// Deadlocked's crouch, and the wrench tossed without stopping.

// ---------------------------------------------------------------------------------------------
// Crouch: Deadlocked's, and the wrench tossed on the run (wrench_toss.hpp)
// ---------------------------------------------------------------------------------------------
//
// Deadlocked never crouches a running hero: Crouch held on the run is a modifier (strafe::RunCrouch
// holds the game's R1 back). With it, Square and the wrench in hand toss the wrench without
// stopping him: the game's own launch (rac2-decomp func_L00_002BA508,
// hero_setup_attached_object_transform, which sends the wrench in hand off along his facing and
// back to him), his right arm posed over his run through OpenRAC's joint offsets. Adapted from
// Joebannerlord's Contextual Wrench and Fire (GPL-3.0-or-later), which launches it the same way,
// from Christian's RC1 wrench-throw mod. Started standing, crouched or on the run (Joe Wrench: in the
// air too; throw_place).

// The launch, by level (rac2-decomp config/levels/functions.tsv and config/us2/levels/functions.tsv:
// the same code, fingerprint 4c09cfa931c9e530, on both USA discs; PAL's
// differs by addresses and a 50 Hz constant).
constexpr PerLevel kWrenchLaunch{
    {0x2BA508, 0x2B9EF0, 0x2BD988, 0x2BF620, 0x2E01D8, 0x2D2D88, 0x2F9C88, 0x2B8348,
     0x2CB418, 0x2BC1C0, 0x2D5288, 0x2D1FF8, 0x2BFD38, 0x2C5490, 0x2C1E08, 0x2D3388,
     0x2B9D20, 0x2BBA10, 0x2D7380, 0x2BC780, 0x2CD658, 0, 0x2BEEE0, 0x2C35E0,
     0x2B9608, 0x2CD708, 0x2BAC88, 0, 0, 0, 0x2C1308},
    {0x2BA610, 0x2BA0F8, 0x2BDB10, 0x2BF828, 0x2E03E0, 0x2D2E90, 0x2F9E90, 0x2B8450,
     0x2CB620, 0x2BC348, 0x2D5390, 0x2D2200, 0x2BFE40, 0x2C5618, 0x2C1F90, 0x2D3490,
     0x2B9E28, 0x2BBB98, 0x2D7488, 0x2BC888, 0x2CD760, 0, 0x2BEFE8, 0x2C36E8,
     0x2B9710, 0x2CD810, 0x2BAE10, 0, 0, 0, 0x2C1310},
    {0x2BA480, 0x2B9E60, 0x2BD900, 0x2BF590, 0x2E01D0, 0x2D2C80, 0x2F9C80, 0x2B8338, 0x2CB410, 0x2BC1B0,
     0x2D5180, 0x2D1FE8, 0x2BFC30, 0x2C5408, 0x2C1D80, 0x2D3300, 0x2B9C10, 0x2BB988, 0x2D72C8, 0x2BC6C0,
     0x2CD620, 0, 0x2BEDD8, 0x2C34D8, 0x2B9500, 0x2CD600, 0x2BAC80, 0, 0, 0,
     0x2C1280}};
constexpr BootData kHeroCatch = kHero + 0x1200;      // vec: his hand's catch point (attachment 0's place)
constexpr BootData kHeroWallWalk = kHero + 0x348;    // u8: walking a magnetic wall (Gravity Boots)
constexpr gaddr kMobyPosition = 0x10;             // vec of a moby
constexpr gaddr kMobyState = 0x20;                // u8 of a moby: the thrown wrench's 0 in hand, 11 coming back

// A throw asked (a Throw button, or Square with Crouch held where Wrench/Crouch tosses), in steps,
// each tick (throw_steps): another item in hand, the wrench brought out first; the toss; after the
// catch, that item given back (as the game's own throw gives it back).
enum class ThrowStep : std::uint8_t { None, Swapping, Thrown, GivingBack };

struct Toss {
    toss::Motion motion;
    gaddr hand = 0;  // the wrench thrown, and the load and level it was in
    std::uint32_t loads = 0;
    int level = -1;
    bool aim = false;          // Crouch held on the run with the wrench: the arm raised
    bool sampled = false;      // a pad report since the last tick
    bool in_flight = false;    // the mod's toss away
    bool posed = false;        // the arm turned
    bool square_was = true;    // Square last report (a press is its going down)
    bool square_eaten = false; // the press a throw took, kept from the game until let go
    bool throw_was = false;    // the Throw action held last report (a press is its going down)
    int game_throw = 0;        // the game's own throw being pressed for it: reports into it (0 none)
    ThrowStep step = ThrowStep::None;
    int step_ticks = 0;            // ticks in this step
    std::int32_t before = 0;       // the item in hand before the wrench came out for the throw (0 none)
    std::int32_t menu_before = 0;  // the menu's choice then: Fire's item after the wrench
    bool at_aim = false;           // asked while strafing: thrown at the crosshair's point
};

Toss g_toss;

// The item a throw under way brought the wrench out from (0 none): lock-strafe keeps to it, as it
// keeps to an Auto Gadget's weapon, so he strafes on through the throw.
std::int32_t throw_item_before() { return g_toss.step != ThrowStep::None ? g_toss.before : 0; }

// The game's own throw for a Throw press where the mod tosses nothing (Wrench/Crouch on Going
// Commando, or a Gravity Boots surface without Joe Wrench): Crouch held, then Square pressed while it
// is (the game throws from its crouch).
constexpr int kGameThrowReports = 12, kGameThrowSquareFrom = 3, kGameThrowSquareTo = 7;
void game_throw_buttons(std::uint8_t* report, int size) {
    if (g_toss.game_throw <= 0 || size < 2) return;
    const int at = g_toss.game_throw - 1;
    std::uint8_t b = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] & ~strafe::kR1);
    if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0xFF;
    if (at >= kGameThrowSquareFrom && at < kGameThrowSquareTo) {
        b = static_cast<std::uint8_t>(b & ~strafe::kSquare);
        if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = 0xFF;
    }
    report[strafe::kButtonsHigh] = b;
    if (++g_toss.game_throw > kGameThrowReports) g_toss.game_throw = 0;
}

// Where a throw of the mod's starts: on foot as Ratchet standing, crouched or on the run, and with
// Joe Wrench in the air too (Joebannerlord's throws in any jump, high and long ones included).
bool throw_place(const openrac::Memory& memory) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    return group == 0 || group == 1 || group == 12 || ((group == 2 || group == 4) && s.crouch == CrouchMode::JoeWrench);
}

// A Gravity Boots surface where the mod tosses nothing (Wrench/Crouch on Deadlocked; toss_ok).
bool wall_without_toss(const openrac::Memory& memory) {
    return memory.read<std::uint8_t>(kHeroWallWalk) != 0 && s.crouch != CrouchMode::JoeWrench;
}

// Whether the wrench in hand can be tossed now, or (`start` false) a toss already going can go on:
// on foot as Ratchet, nothing stopping his hand, the wrench in it and ready, no item being switched
// to; to start, where a throw of the mod's starts (throw_place).
bool toss_ok(const openrac::Mod& mod, const openrac::Memory& memory, bool start) {
    if (mod.play_status().phase != OPENRAC_PLAY_PLAYING || level_function(mod, kWrenchLaunch) == 0) return false;
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup), state = memory.read<std::int32_t>(kHeroState);
    const bool air = group == 2 || group == 4;
    if (start ? !throw_place(memory) : !(group == 0 || group == 1 || air || group == 12)) return false;
    if (state == 1 || state == 0x1D || state == 0x31 || state == 0x61) return false;  // aiming, mounted
    if (!in_ram(memory.read<gaddr>(kHeroMoby)) || memory.read<std::int32_t>(kHeroHealth) <= 0
        || memory.read<gaddr>(kHeroVehicle) != 0 || memory.read<std::uint8_t>(kHeroForm) != 0) {
        return false;
    }
    if (memory.read<std::uint8_t>(kHeroWrenchForced) != 0 || memory.read<std::uint8_t>(kHeroBlocked) != 0
        || memory.read<std::uint8_t>(kHeroNoUpdate) != 0 || memory.read<std::uint8_t>(kHeroTucked) != 0
        || memory.read<std::int32_t>(kPadMode) != 0) {
        return false;
    }
    // On a Gravity Boots surface (Joba's arena drum walls too) the game's own throw still starts and
    // its wrench flies by his own up there (rac2-decomp L00_002CB3A8-decider.c:1088-1090,
    // L00_0038BF18-g8.c:285-291): Joe Wrench tosses there as well. Deadlocked's stays off it (whether
    // Deadlocked threw on its gravity walls isn't known): the game's own throw is pressed there
    // instead (crouch_pad).
    if (wall_without_toss(memory)) return false;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    if (!moby_live(memory, hand) || memory.read<std::int32_t>(kHeroHandMode) != 2
        || memory.read<std::int32_t>(kHeroItem) != kWrenchItem || memory.read<std::uint32_t>(kHeroHandButton) != strafe::kSquare
        || memory.read<std::int16_t>(hand + kMobyClass) != kWrenchClass) {
        return false;
    }
    if (start && memory.read<std::uint8_t>(kHeroMelee) != 0) return false;
    // (Not the item chosen for after the wrench, kHeroChosen: the game keeps the weapon there while
    // the wrench is out, and asking it to be the wrench refused every throw after a swap.)
    const std::int32_t request = memory.read<std::int32_t>(kHeroRequest);
    return request == 0 || request == kWrenchItem;
}

constexpr int kSwapTicks = 45;      // the longest the wrench may take to come out for a throw
constexpr int kGiveBackTicks = 60;  // and the item before it to come back

void toss_pose(const openrac::Mod& mod, const toss::ArmPose& pose) {
    std::vector<openrac_joint_offset> joints;
    for (const toss::JointTurn& j : toss::arm(pose)) {
        joints.push_back({j.joint, {j.rotation[0], j.rotation[1], j.rotation[2], j.rotation[3]}, {0.0f, 0.0f, 0.0f}});
    }
    if ((!joints.empty() || g_toss.posed) && mod.hero_set_joints(joints)) g_toss.posed = !joints.empty();
}

void toss_cancel(const openrac::Mod& mod) {
    g_toss.motion.cancel();
    g_toss.in_flight = false;
    g_toss.hand = 0;
    if (g_toss.posed) toss_pose(mod, {});
}

bool crosshair_point(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, V3& at);  // aim.ipp

// The wrench sent off: the game's launch, which sends it along his facing; its flight goes along
// the wrench's vars +0x40 at the speed at +0x60 and back (rac2-decomp L00_0038BF18-g8.c
// wrench_update, states 10 and 11). A throw asked while strafing, Modern: that way turned to the
// crosshair's point, as the guns aim (strafing, his facing is held, not where the shot should go).
void toss_launch(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr at = level_function(mod, kWrenchLaunch);
    const auto launch = at != 0 ? mod.function_at<void (*)()>(at) : nullptr;
    if (launch == nullptr) return;
    launch();
    g_toss.in_flight = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
    if (!g_toss.in_flight || !g_toss.at_aim || !s.modern) return;
    const gaddr wrench = memory.read<gaddr>(kHeroHand);
    const gaddr camera = find_camera(mod);
    V3 point;
    if (!moby_live(memory, wrench) || camera == 0 || !crosshair_point(mod, memory, camera, point)) return;
    const gaddr vars = memory.read<gaddr>(wrench + 0x68);
    if (!in_ram(vars)) return;
    const V3 d = vec::sub(point, read_v3(memory, wrench + kMobyPosition));
    const float len = std::sqrt(vec::dot(d, d));
    if (len < 1.0f) return;  // the point at his hand: the game's way
    write_v3(memory, vars + 0x40, vec::mul(d, 1.0f / len));
}

// A throw that brought the wrench out given up before the toss: the wrench no longer asked for (were
// the game yet to take the request, it would bring it out after all), the item before given back.
void throw_give_up(const openrac::Memory& memory) {
    if (g_toss.step == ThrowStep::Swapping && memory.read<std::int32_t>(kHeroRequest) == kWrenchItem) {
        memory.write<std::int32_t>(kHeroRequest, 0);
    }
    g_toss.step = ThrowStep::GivingBack;
    g_toss.step_ticks = 0;
}

// A throw's steps, each tick, whatever the pad does meanwhile.
void throw_steps(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem), request = memory.read<std::int32_t>(kHeroRequest);
    const ThrowStep was = g_toss.step;
    switch (g_toss.step) {
        case ThrowStep::None:
            break;
        case ThrowStep::Swapping:
            if (item == kWrenchItem && toss_ok(mod, memory, true)) {
                g_toss.motion.request();
                g_toss.step = ThrowStep::Thrown;
                // Fire's item after the wrench: the one before, as the game's own Square leaves it.
                if (memory.read<std::int32_t>(kMenuChoice) == kWrenchItem && g_toss.menu_before != 0) {
                    memory.write<std::int32_t>(kMenuChoice, g_toss.menu_before);
                }
            } else if (++g_toss.step_ticks > kSwapTicks || !foot_group(memory.read<std::int32_t>(kHeroGroup))) {
                throw_give_up(memory);  // no toss came of it
            }
            break;
        case ThrowStep::Thrown:
            if (!g_toss.in_flight && !g_toss.motion.swinging() && !g_toss.motion.pending()) {
                g_toss.step = g_toss.before != 0 ? ThrowStep::GivingBack : ThrowStep::None;  // caught (or never thrown)
            }
            break;
        case ThrowStep::GivingBack:
            if (g_toss.before == 0 || item == g_toss.before) {
                if (g_toss.before != 0 && memory.read<std::int32_t>(kMenuChoice) == kWrenchItem && g_toss.menu_before != 0) {
                    memory.write<std::int32_t>(kMenuChoice, g_toss.menu_before);
                }
                g_toss.step = ThrowStep::None;
            } else if (++g_toss.step_ticks > kGiveBackTicks || !item_owned(mod, memory, g_toss.before)) {
                g_toss.step = ThrowStep::None;  // gone, or the game would not
            } else if (request == g_toss.before || item == 0) {
                // the switch under way
            } else if (item != kWrenchItem) {
                g_toss.step = ThrowStep::None;  // something else chosen meanwhile
            } else if (request == 0 && can_equip(mod, memory)) {
                memory.write<std::int32_t>(kHeroRequest, g_toss.before);
            }
            break;
    }
    if (g_toss.step != was) {
        g_toss.step_ticks = 0;
        if (g_toss.step == ThrowStep::None) g_toss.before = 0;
    }
}

// A throw asked, where the mod's throw starts (throw_place).
void throw_ask(const openrac::Mod& mod, const openrac::Memory& memory, bool strafing) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem);
    if (g_toss.step == ThrowStep::Swapping || g_toss.step == ThrowStep::GivingBack) return;  // on its way
    if (g_toss.in_flight || g_toss.motion.swinging()) {
        g_toss.motion.request();  // the wrench out: thrown again if back within a moment (wrench_toss.hpp kWait)
        return;
    }
    if (item == kWrenchItem) {
        if (!toss_ok(mod, memory, true)) return;
        g_toss.motion.request();
        g_toss.at_aim = strafing;
        if (g_toss.step == ThrowStep::None) g_toss.before = 0;
        g_toss.step = ThrowStep::Thrown;
        g_toss.step_ticks = 0;
        return;
    }
    // Another item in hand: the wrench asked for, tossed once ready, the item given back after. An
    // Auto Gadget in hand is on loan: what comes back is the item it took the hand from (none, were
    // that the wrench), as its own use would have given back.
    if (memory.read<std::int32_t>(kHeroRequest) != 0 || !can_equip(mod, memory)) return;
    g_toss.before = item;
    g_toss.menu_before = memory.read<std::int32_t>(kMenuChoice);
    if (g_auto.phase != AutoPhase::Idle && g_auto.gadget != Gadget::None && item == gadget_info(g_auto.gadget).item
        && g_auto.previous != 0) {
        const bool wrench = g_auto.previous == kWrenchItem;
        g_toss.before = wrench ? 0 : g_auto.previous;
        g_toss.menu_before = wrench ? g_auto.menu_choice : g_auto.previous;
    }
    g_toss.at_aim = strafing;
    memory.write<std::int32_t>(kHeroRequest, kWrenchItem);
    g_toss.step = ThrowStep::Swapping;
    g_toss.step_ticks = 0;
}

// Each tick, after the pad: the throw's steps; the swing stepped, the game's launch at its release,
// the arm posed.
void toss_tick(const openrac::Mod& mod) {
    const auto memory = mod.memory();
    if (s.crouch == CrouchMode::Standard && (g_toss.step == ThrowStep::Swapping || g_toss.step == ThrowStep::Thrown)) {
        // The setting changed in the middle of a throw: the throw dropped, the weapon given back.
        toss_cancel(mod);
        throw_give_up(memory);
    }
    // (Paused, its waits wait too.)
    if (mod.play_status().phase == OPENRAC_PLAY_PLAYING) throw_steps(mod, memory);
    if (s.crouch == CrouchMode::Standard || !toss_ok(mod, memory, false)) {
        g_toss.sampled = false;
        // (A throw asked a moment before too: left waiting, it went off whenever he next could.)
        if (g_toss.hand != 0 || g_toss.posed || g_toss.motion.pending()) toss_cancel(mod);
        return;
    }
    if (!g_toss.sampled) return;
    g_toss.sampled = false;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    const auto status = mod.play_status();
    if (hand != g_toss.hand || status.loads != g_toss.loads || status.level != g_toss.level) {
        // A new wrench in hand (each swap brings one) starts afresh, but a throw asked for it stands:
        // dropping it here lost every throw that brought the wrench out.
        const bool wanted = g_toss.motion.pending();  // (asked a moment ago: it lasts a third of a second)
        toss_cancel(mod);
        if (wanted) g_toss.motion.request();
        g_toss.hand = hand;
        g_toss.loads = status.loads;
        g_toss.level = status.level;
    }
    const std::uint8_t wrench = memory.read<std::uint8_t>(hand + kMobyState);
    const bool ready = wrench == 0 && memory.read<std::uint8_t>(kHeroMelee + 1) == 0;
    const bool caught = g_toss.in_flight && ready;
    if (caught) g_toss.in_flight = false;
    float reach = 0.0f;
    if (g_toss.in_flight && wrench == 11) {
        const V3 off = vec::sub(read_v3(memory, hand + kMobyPosition), read_v3(memory, kHeroCatch));
        reach = toss::catch_reach(std::sqrt(vec::dot(off, off)));
    }
    g_toss.motion.set_tick(g_tick);
    const toss::Step step = g_toss.motion.step(g_toss.aim, ready, reach, caught);
    if (step.launch) toss_launch(mod, memory);
    toss_pose(mod, step.pose);
}

// The pad's part, in on_pad after the player's buttons are the game's: Crouch held back on the run
// (strafe::RunCrouch), and the throws: a Throw button (`throwing` held, in play on foot) and Square
// with Crouch held ask one (throw_ask) where the mod's throw starts, the Square kept from the game
// (its Comet Strike crouches him and holds him a second; in the air its Square is the Hyper Strike).
// Wrench/Crouch on Going Commando, the game's own throw is pressed for a Throw button, on the ground.
void crouch_pad(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size, bool deadlocked,
                bool throwing, bool strafing) {
    const auto down = [&](std::uint8_t bit) { return size >= 2 && (report[strafe::kButtonsHigh] & bit) == 0; };
    const bool crouch = down(strafe::kR1), square = down(strafe::kSquare);
    const bool press = square && !g_toss.square_was;
    g_toss.square_was = square;
    const bool throw_press = throwing && !g_toss.throw_was;
    g_toss.throw_was = throwing;
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    if (!deadlocked) {
        s.run_crouch.reset();
        g_toss.aim = g_toss.square_eaten = false;
        if (throw_press && g_toss.game_throw == 0 && (group == 0 || group == 1 || group == 12)) g_toss.game_throw = 1;
        game_throw_buttons(report, size);
        return;
    }
    const bool moving = group == 1 || group == 2 || group == 4;  // running, or in the air
    g_toss.aim = crouch && group != 0 && group != 12 && memory.read<std::int32_t>(kHeroItem) == kWrenchItem
        && toss_ok(mod, memory, true);
    bool used = false;
    if ((throw_press || (press && crouch)) && throw_place(memory)) {
        if (press && crouch) g_toss.square_eaten = true;
        if (wall_without_toss(memory)) {
            if (g_toss.game_throw == 0) g_toss.game_throw = 1;  // the game's own throw, pressed for it
        } else {
            throw_ask(mod, memory, strafing);
        }
        used = true;
    }
    if (g_toss.step == ThrowStep::Swapping && crouch) used = true;  // Crouch held back while the wrench comes out
    if (!square) g_toss.square_eaten = false;
    if (g_toss.square_eaten && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kSquare);
        if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = 0;
    }
    g_toss.sampled = true;
    using R1 = strafe::RunCrouch::R1;
    const R1 r1 = s.run_crouch.step(moving, crouch, down(strafe::kCross), used);
    if (r1 == R1::Hide && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0;
    } else if (r1 == R1::Press && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] & ~strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0xFF;
    }
    game_throw_buttons(report, size);  // (one begun before a change of setting finishes)
}
