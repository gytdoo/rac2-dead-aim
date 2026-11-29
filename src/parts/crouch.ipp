// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): Crouch Behavior:
// Deadlocked's crouch, and the wrench tossed on the run.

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
// from Christian's RC1 wrench-throw mod. Started on the run only, as Deadlocked throws.

// The launch, by level (rac2-decomp config/levels/functions.tsv and config/us2/levels/functions.tsv:
// the same code, fingerprint 4c09cfa931c9e530, on both discs).
constexpr PerLevel kWrenchLaunch{
    {0x2BA508, 0x2B9EF0, 0x2BD988, 0x2BF620, 0x2E01D8, 0x2D2D88, 0x2F9C88, 0x2B8348,
     0x2CB418, 0x2BC1C0, 0x2D5288, 0x2D1FF8, 0x2BFD38, 0x2C5490, 0x2C1E08, 0x2D3388,
     0x2B9D20, 0x2BBA10, 0x2D7380, 0x2BC780, 0x2CD658, 0, 0x2BEEE0, 0x2C35E0,
     0x2B9608, 0x2CD708, 0x2BAC88, 0, 0, 0, 0x2C1308},
    {0x2BA610, 0x2BA0F8, 0x2BDB10, 0x2BF828, 0x2E03E0, 0x2D2E90, 0x2F9E90, 0x2B8450,
     0x2CB620, 0x2BC348, 0x2D5390, 0x2D2200, 0x2BFE40, 0x2C5618, 0x2C1F90, 0x2D3490,
     0x2B9E28, 0x2BBB98, 0x2D7488, 0x2BC888, 0x2CD760, 0, 0x2BEFE8, 0x2C36E8,
     0x2B9710, 0x2CD810, 0x2BAE10, 0, 0, 0, 0x2C1310}};
constexpr gaddr kHeroCatch = kHero + 0x1200;      // vec: his hand's catch point (attachment 0's place)
constexpr gaddr kHeroWallWalk = kHero + 0x348;    // u8: walking a magnetic wall (Gravity Boots)
constexpr gaddr kMobyPosition = 0x10;             // vec of a moby
constexpr gaddr kMobyState = 0x20;                // u8 of a moby: the thrown wrench's 0 in hand, 11 coming back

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
    bool square_eaten = false; // the press the toss took, kept from the game until let go
    int swap = 0;              // ticks since the wrench was asked for, to toss once in hand (0 none)
    std::int32_t weapon = 0;   // the menu's choice before that ask, put back once the wrench is in hand
    int weapon_ticks = 0;      // and how long it has waited for it
};
Toss g_toss;

// Whether the wrench in hand can be tossed now, or (`start` false) a toss already going can go on:
// on foot as Ratchet, nothing stopping his hand, the wrench in it and ready; to start, on the run
// (or, Joe Wrench, in the air).
bool toss_ok(const openrac::Mod& mod, const openrac::Memory& memory, bool start) {
    if (mod.play_status().phase != OPENRAC_PLAY_PLAYING || level_function(mod, kWrenchLaunch) == 0) return false;
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup), state = memory.read<std::int32_t>(kHeroState);
    const bool air = group == 2 || group == 4;
    if (start ? !(group == 1 || (air && s.crouch == CrouchMode::JoeWrench)) : !(group == 0 || group == 1 || air || group == 12)) return false;
    if (state == 1 || state == 0x1D || state == 0x31 || state == 0x61) return false;  // aiming, mounted
    if (!in_ram(memory.read<gaddr>(kHeroMoby)) || memory.read<std::int32_t>(kHeroHealth) <= 0
        || memory.read<gaddr>(kHeroVehicle) != 0 || memory.read<std::uint8_t>(kHeroForm) != 0) {
        return false;
    }
    if (memory.read<std::uint8_t>(kHeroWrenchForced) != 0 || memory.read<std::uint8_t>(kHeroBlocked) != 0
        || memory.read<std::uint8_t>(kHeroNoUpdate) != 0 || memory.read<std::uint8_t>(kHeroTucked) != 0
        || memory.read<std::int32_t>(kPadMode) != 0 || memory.read<std::uint8_t>(kHeroWallWalk) != 0) {
        return false;
    }
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    if (!moby_live(memory, hand) || memory.read<std::int32_t>(kHeroHandMode) != 2
        || memory.read<std::int32_t>(kHeroItem) != kWrenchItem || memory.read<std::uint32_t>(kHeroHandButton) != strafe::kSquare
        || memory.read<std::int16_t>(hand + kMobyClass) != kWrenchClass) {
        return false;
    }
    if (start && memory.read<std::uint8_t>(kHeroMelee) != 0) return false;
    const std::int32_t request = memory.read<std::int32_t>(kHeroRequest), chosen = memory.read<std::int32_t>(kHeroChosen);
    return (request == 0 || request == kWrenchItem) && (chosen == 0 || chosen == kWrenchItem);
}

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

// Each tick, after the pad: the swing stepped, the game's launch at its release, the arm posed.
void toss_tick(const openrac::Mod& mod) {
    const auto memory = mod.memory();
    if (s.crouch == CrouchMode::Standard || !toss_ok(mod, memory, false)) {
        g_toss.sampled = false;
        if (g_toss.hand != 0 || g_toss.posed) toss_cancel(mod);
        return;
    }
    if (!g_toss.sampled) return;
    g_toss.sampled = false;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    const auto status = mod.play_status();
    if (hand != g_toss.hand || status.loads != g_toss.loads || status.level != g_toss.level) {
        toss_cancel(mod);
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
    const toss::Step step = g_toss.motion.step(g_toss.aim, ready, reach, caught);
    if (step.launch) {
        const gaddr at = level_function(mod, kWrenchLaunch);
        const auto launch = at != 0 ? mod.function_at<void (*)()>(at) : nullptr;
        if (launch != nullptr) {
            launch();
            g_toss.in_flight = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
        }
    }
    toss_pose(mod, step.pose);
}

// The pad's part, in on_pad after the player's buttons are the game's: Crouch held back on the run
// (strafe::RunCrouch), Square with it tossing the wrench (taken from the game until let go); with
// another item in hand, the wrench swapped in first, on the run.
constexpr int kSwapTicks = 45;  // the longest the wrench may take to come out for a toss
void crouch_pad(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size, bool deadlocked) {
    const auto down = [&](std::uint8_t bit) { return size >= 2 && (report[strafe::kButtonsHigh] & bit) == 0; };
    const bool crouch = down(strafe::kR1), square = down(strafe::kSquare);
    const bool press = square && !g_toss.square_was;
    g_toss.square_was = square;
    // Asking for the wrench makes it the menu's choice too, the item Fire brings back after the
    // wrench: the weapon put back as the game's own Square leaves it, once the wrench is in hand.
    if (g_toss.weapon != 0) {
        const std::int32_t item = memory.read<std::int32_t>(kHeroItem);
        if (item == kWrenchItem) {
            if (memory.read<std::int32_t>(kMenuChoice) == kWrenchItem) memory.write<std::int32_t>(kMenuChoice, g_toss.weapon);
            g_toss.weapon = 0;
        } else if ((item != 0 && item != g_toss.weapon) || ++g_toss.weapon_ticks > 2 * kSwapTicks) {
            g_toss.weapon = 0;  // something else chosen meanwhile, or the wrench never came
        }
    }
    if (!deadlocked) {
        s.run_crouch.reset();
        g_toss.aim = g_toss.square_eaten = false;
        g_toss.swap = 0;
        return;
    }
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool moving = group == 1 || group == 2 || group == 4;  // running, or in the air
    const bool can_toss = crouch && toss_ok(mod, memory, true);
    g_toss.aim = can_toss;
    bool used = false, to_game = false;
    const bool tossing_here = group == 1 || (moving && s.crouch == CrouchMode::JoeWrench);
    if (press && crouch && tossing_here) {
        if (can_toss) {
            g_toss.motion.request();
            g_toss.square_eaten = used = true;
        } else if (group == 1 && memory.read<std::int32_t>(kHeroItem) != kWrenchItem && can_equip(mod, memory)
                   && memory.read<std::int32_t>(kHeroRequest) == 0) {
            // Another item in hand: the wrench asked for (the game swaps it in as he runs, Crouch
            // still held back), and tossed as soon as it is ready.
            const std::int32_t choice = memory.read<std::int32_t>(kMenuChoice);
            g_toss.weapon = choice != kWrenchItem ? choice : 0;
            g_toss.weapon_ticks = 0;
            memory.write<std::int32_t>(kHeroRequest, kWrenchItem);
            g_toss.swap = 1;
            g_toss.square_eaten = used = true;
        } else if (group == 1) {
            to_game = true;  // no toss to be had: the game's own throw (it brings the wrench out)
        }
    } else if (g_toss.swap > 0) {
        // The swap under way: tossed once the wrench is ready; given up if Crouch is let go, he stops
        // or it takes too long (the wrench stays in hand).
        if (can_toss) {
            g_toss.motion.request();
            g_toss.swap = 0;
            used = true;
        } else if (!crouch || !moving || ++g_toss.swap > kSwapTicks) {
            g_toss.swap = 0;
        } else {
            used = true;
        }
    }
    if (!square) g_toss.square_eaten = false;
    if (g_toss.square_eaten && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kSquare);
        if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = 0;
    }
    g_toss.sampled = true;
    using R1 = strafe::RunCrouch::R1;
    const R1 r1 = s.run_crouch.step(moving, crouch, down(strafe::kCross), to_game, used);
    if (r1 == R1::Hide && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0;
    } else if (r1 == R1::Press && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] & ~strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0xFF;
    }
}
