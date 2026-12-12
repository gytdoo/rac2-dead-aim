// SPDX-License-Identifier: GPL-3.0-or-later
#include "controls.hpp"
#include "wrench_toss.hpp"

#include <array>
#include <cstdio>

using namespace strafe;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

using Report = std::array<std::uint8_t, kFullReport>;

// A full report with the sticks at rest and `high` / `low` buttons held (bits set = held), each
// held shoulder at a pressure of its own.
Report report(std::uint8_t high = 0, std::uint8_t low = 0) {
    Report r{};
    r[kButtonsLow] = static_cast<std::uint8_t>(~low);
    r[kButtonsHigh] = static_cast<std::uint8_t>(~high);
    r[2] = r[3] = r[4] = r[5] = 0x80;
    if (high & kL1) r[kL1Pressure] = 210;
    if (high & kR1) r[kR1Pressure] = 190;
    if (high & kL2) r[kL2Pressure] = 200;
    if (high & kR2) r[kR2Pressure] = 180;
    return r;
}

bool down(const Report& r, std::uint8_t bit) { return (r[kButtonsHigh] & bit) == 0; }
bool down_low(const Report& r, std::uint8_t bit) { return (r[kButtonsLow] & bit) == 0; }

Report run(std::uint8_t high, const Config& config, Gate gate = Gate::Active) {
    Report r = report(high);
    rewrite(r.data(), kFullReport, config, gate);
    return r;
}

}  // namespace

// Gadgets on the d-pad: a direction asks for its gadget; again with it in hand (or asked for), the
// weapon or wrench held last, never a gadget before it; presses one at a time, a held one once.
void dpad_tests() {
    constexpr int kWrench = 10, kGun = 30, kDynamo = 36, kTractor = 46, kSwing = 13, kTherm = 39;
    check(dpad_item(kDynamo, kGun, kGun, kWrench) == kDynamo, "dpad: Up with a gun in hand: the Dynamo");
    check(dpad_item(kDynamo, kDynamo, kGun, kWrench) == kGun, "dpad: Up again: the gun back");
    // Up, Left, Left: the gun, not the Dynamo (the last weapon or wrench is kept through gadgets).
    int last = kGun, now = kGun;
    now = dpad_item(kDynamo, now, last, kWrench);
    check(now == kDynamo, "dpad: Up: the Dynamo");
    now = dpad_item(kTherm, now, last, kWrench);
    check(now == kTherm, "dpad: Left with the Dynamo in hand: the Thermanator");
    now = dpad_item(kTherm, now, last, kWrench);
    check(now == kGun, "dpad: Left again: the gun, not the Dynamo");
    check(dpad_item(kSwing, kSwing, 0, kWrench) == kWrench, "dpad: none held before: the wrench");
    check(dpad_item(kTractor, kSwing, kWrench, kWrench) == kTractor, "dpad: Right with the Swingshot in hand: the Tractor Beam");
    check(dpad_item(kSwing, kSwing, kWrench, kWrench) == kWrench, "dpad: the wrench before: the wrench back");

    DpadPresses presses;
    Report r = report(0, kUp);
    check(presses.step(r.data(), kFullReport) == -1, "dpad: held at load: no press");
    r = report();
    check(presses.step(r.data(), kFullReport) == -1, "dpad: let go: none");
    r = report(0, kUp);
    check(presses.step(r.data(), kFullReport) == 0, "dpad: Up pressed: way 0");
    check(presses.step(r.data(), kFullReport) == -1, "dpad: Up held: once");
    r = report(0, kUp | kLeft);
    check(presses.step(r.data(), kFullReport) == 3, "dpad: Left too: way 3");
    r = report(0, kRight | kDown);
    check(presses.step(r.data(), kFullReport) == 1, "dpad: Right and Down together: Right first");
    check(presses.step(r.data(), kFullReport) == 2, "dpad: then Down");
    check(presses.step(r.data(), kFullReport) == -1, "dpad: both held: no more");
    r = report();
    presses.step(r.data(), kFullReport);
    r = report(0, kDown);
    presses.hold_all(r.data(), kFullReport);
    check(presses.step(r.data(), kFullReport) == -1, "dpad: held through a menu: no press");
    check(presses.step(nullptr, 0) == -1, "dpad: no report: none");

    r = report(kCross, kUp | kLeft | kStart);
    r[kUpPressure] = 200, r[kLeftPressure] = 90, r[kCrossPressure] = 150;
    hide_dpad(r.data(), kFullReport);
    check(!down_low(r, kUp) && !down_low(r, kLeft) && r[kUpPressure] == 0 && r[kLeftPressure] == 0, "dpad hidden: up, pressures none");
    check(down_low(r, kStart) && down(r, kCross) && r[kCrossPressure] == 150, "dpad hidden: the rest kept");
    std::uint8_t digital[2] = {static_cast<std::uint8_t>(~kRight), 0xFF};
    hide_dpad(digital, 2);
    check(digital[kButtonsLow] == 0xFF, "dpad hidden: a digital report");
}

// Strafe Jump: Deadlocked. For a while after Jump comes down, while armed, the left stick the game
// reads is kept under its flip's 0.9, its direction and its zero axes kept; otherwise untouched.
void strafe_jump_tests() {
    const auto read = [](const Report& r) { return game_stick_push(game_stick(r[kLeftStickX]), game_stick(r[kLeftStickY])); };
    check(game_stick(0x80) == 0.0f && game_stick(0xFF) == 1.0f && game_stick(0x00) == -1.0f && game_stick(0x7F + 0x30 + 0x26) > 0.49f,
          "strafe jump: the game's reading of a stick byte");
    for (const auto& [sx, sy] : std::array<std::pair<int, int>, 5>{{{0xFF, 0x80}, {0x00, 0x80}, {0x80, 0xFF}, {0xFF, 0xFF}, {0x10, 0xF0}}}) {
        StrafeJump j;
        Report r = report(kCross);
        r[kLeftStickX] = static_cast<std::uint8_t>(sx), r[kLeftStickY] = static_cast<std::uint8_t>(sy);
        const float x0 = game_stick(r[kLeftStickX]), y0 = game_stick(r[kLeftStickY]);
        check(j.step(r.data(), kFullReport, true), "strafe jump: a full push with Jump down is kept under");
        const float x = game_stick(r[kLeftStickX]), y = game_stick(r[kLeftStickY]);
        check(read(r) <= StrafeJump::kMost && read(r) > 0.8f, "strafe jump: kept just under the flip's 0.9");
        check((x == 0) == (x0 == 0) && (y == 0) == (y0 == 0) && x * x0 >= 0 && y * y0 >= 0, "strafe jump: its direction and zero axes kept");
        check(std::fabs(std::atan2(y, x) - std::atan2(y0, x0)) < 0.05f, "strafe jump: the same way");
    }
    {
        StrafeJump j;
        Report r = report(kCross);
        r[kLeftStickX] = 0xFF;
        check(!j.step(r.data(), kFullReport, false), "strafe jump: not armed (not strafing): untouched");
        check(r[kLeftStickX] == 0xFF, "strafe jump: not armed: the byte as it was");
    }
    {   // Held ready for kWindow reports from the press (Jump still held), then the whole stick again.
        StrafeJump j;
        int kept = 0;
        for (int i = 0; i < 20; ++i) {
            Report r = report(kCross);
            r[kLeftStickX] = 0x00;
            kept += j.step(r.data(), kFullReport, true) ? 1 : 0;
        }
        check(kept == StrafeJump::kWindow, "strafe jump: kept for the press's window only, held or not");
        Report r = report(0);
        r[kLeftStickX] = 0x00;
        check(!j.step(r.data(), kFullReport, true) && r[kLeftStickX] == 0x00, "strafe jump: no new press: the whole stick");
        r = report(kCross);
        r[kLeftStickX] = 0x00;
        check(j.step(r.data(), kFullReport, true), "strafe jump: a new press: kept again");
    }
    {   // A push already under it, or a digital report: untouched.
        StrafeJump j;
        Report r = report(kCross);
        r[kLeftStickX] = 0x7F + 0x30 + 0x30;
        check(!j.step(r.data(), kFullReport, true) && r[kLeftStickX] == 0x7F + 0x30 + 0x30, "strafe jump: a smaller push untouched");
        StrafeJump d;
        std::uint8_t two[2] = {0xFF, static_cast<std::uint8_t>(~kCross)};
        check(!d.step(two, 2, true), "strafe jump: a digital report untouched");
    }
}

// Crouch: Deadlocked. Held back on the run for as long as it is held; Cross or the game's throw take
// it; stopping gives it; a tap is given late; the toss spends it.
void run_crouch_tests() {
    using R = RunCrouch::R1;
    {
        RunCrouch c;
        for (int i = 0; i < 40; ++i) c.step(true, true, false, false);
        check(c.step(true, true, false, false) == R::Hide, "crouch: held on the run, never given");
        check(c.step(false, true, false, false) == R::Pass, "crouch: he stops: given (a crouch)");
        check(c.step(true, false, false, false) == R::Pass, "crouch: let go after it was seen: nothing owed");
    }
    {
        RunCrouch c;
        c.step(true, true, false, false);
        check(c.step(true, true, true, false) == R::Pass, "crouch: Cross on the run: R1 with it (long jump)");
        check(c.step(true, true, false, false) == R::Hide, "crouch: after the jump, held back again (a run on landing)");
        check(c.step(true, false, false, false) == R::Pass, "crouch: let go: nothing owed");
    }
    {
        RunCrouch c;
        c.step(true, true, false, false);
        check(c.step(true, true, false, true) == R::Hide, "crouch: the toss spends it, still held back");
        check(c.step(true, false, false, false) == R::Pass, "crouch: let go after a toss: nothing owed");
    }
    {   // A double tap on the run (the Charge Boots): each tap reaches the game, a little late.
        RunCrouch c;
        c.step(true, true, false, false);
        c.step(true, true, false, false);
        check(c.step(true, false, false, false) == R::Press, "crouch: a tap is given");
        check(c.step(true, false, false, false) == R::Press, "crouch: for two reports");
        check(c.step(true, false, false, false) == R::Pass, "crouch: then let go");
        check(c.step(true, true, false, false) == R::Hide, "crouch: the second tap waits");
        check(c.step(true, false, false, false) == R::Press, "crouch: and is given too");
    }
    {   // A long hold let go on the run gives nothing.
        RunCrouch c;
        for (int i = 0; i <= RunCrouch::kTap; ++i) c.step(true, true, false, false);
        check(c.step(true, false, false, false) == R::Pass, "crouch: a long hold let go: nothing");
    }
}

// The toss: a press waits for the wrench, the launch comes kRelease ticks into the swing.
void toss_tests() {
    toss::Motion m;
    m.request();
    int launch_at = -1;
    for (int t = 0; t < 30; ++t) {
        if (m.step(false, true, 0.0f, false).launch && launch_at < 0) launch_at = t;
    }
    check(launch_at == toss::Motion::kRelease, "toss: the launch at the release tick");
    toss::Motion busy;
    busy.request();
    for (int t = 0; t < 10; ++t) check(!busy.step(false, false, 0.0f, false).launch, "toss: no launch while the wrench is out");
    bool launched = false;
    for (int t = 0; t < 12; ++t) launched = launched || busy.step(false, true, 0.0f, false).launch;
    check(launched, "toss: a press kept until the wrench is back");
    toss::Motion early;
    early.request();
    for (int t = 0; t < 40; ++t) early.step(false, false, 0.0f, false);  // the wrench out a while
    bool late = false;
    for (int t = 0; t < 30; ++t) late = late || early.step(false, true, 0.0f, false).launch;
    check(!late, "toss: a press early in the flight not thrown when the wrench comes back");
    // PAL's game runs 50 ticks a second: the swing counted in its ticks (the release 7, the last 18).
    toss::Motion pal;
    pal.set_tick(1.2f);
    pal.request();
    int pal_launch = -1, pal_end = -1;
    for (int t = 0; t < 30; ++t) {
        if (pal.step(false, true, 0.0f, false).launch && pal_launch < 0) pal_launch = t;
        if (pal_launch >= 0 && pal_end < 0 && !pal.swinging()) pal_end = t;
    }
    check(pal_launch == 7 && pal.release() == 7 && pal.final_tick() == 18, "toss: PAL's swing in its own ticks");
    pal.cancel();
    check(pal.release() == 7, "toss: a cancel keeps the disc's tick");
    check(toss::arm({}).empty() && toss::arm({1, 0, 0, 0}).size() == 3, "toss: the arm posed only while needed");
    check(toss::catch_reach(10.0f) == 0.0f && toss::catch_reach(1.5f) == 1.0f, "toss: the reach from distance");
}

// Steering a thrown bot. Tankbot: Fire and Circle shoot (the game's Square), Crouch, Wrench and
// Square charge (Cross), Aim presses nothing (the camera's zoom), Jump, Cross, Triangle and Wrench
// Throw blow it up (Circle). Spiderbot: Fire, Crouch, Wrench, Square and Jump blow it up, Aim does
// nothing.
void remote_bot_tests() {
    const Config c;  // the defaults: L1 Jump, L2 Aim, R1 Crouch, R2 Fire, L3 Wrench Throw
    const auto run = [&](std::uint8_t high_bits, bool tank, bool l3 = false) {
        Report r = report(high_bits);
        if (l3) r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~kL3);
        remote_bot(r.data(), kFullReport, c, tank);
        return r;
    };
    const auto only = [&](const Report& r, std::uint8_t b) {
        return down(r, b) && down(r, kSquare) == (b == kSquare) && down(r, kCross) == (b == kCross) && down(r, kCircle) == (b == kCircle);
    };
    check(only(run(kR2, true), kSquare), "tankbot: Fire (R2) shoots (Square)");
    check(only(run(kCircle, true), kSquare), "tankbot: Circle shoots too");
    const Report z = run(kL2, true);
    check(!down(z, kCircle) && !down(z, kSquare) && !down(z, kCross), "tankbot: Aim (L2) presses nothing (the camera's zoom)");
    check(only(run(kR1, true), kCross), "tankbot: Crouch (R1) charges (Cross)");
    check(only(run(kL1, true), kCircle), "tankbot: Jump (L1) blows it up (Circle)");
    check(only(run(kCross, true), kCircle), "tankbot: Cross blows it up");
    check(only(run(kSquare, true), kCross), "tankbot: Square charges (Cross), as Crouch does");
    check(only(run(kSquare | kR1, true), kCross), "tankbot: Square and Crouch together charge once");
    check(down(run(kSquare | kCross, true), kCircle), "tankbot: Cross beside Square still blows it up");
    {
        Config wrench_on_r1;  // a shoulder given the Wrench: the same charge
        wrench_on_r1.actions[2] = Action::Wrench;
        Report r = report(kR1);
        remote_bot(r.data(), kFullReport, wrench_on_r1, true);
        check(only(r, kCross), "tankbot: the Wrench button (R1) charges (Cross)");
        Report sp = report(kR1);
        remote_bot(sp.data(), kFullReport, wrench_on_r1, false);
        check(only(sp, kCircle), "spiderbot: the Wrench button blows it up");
        Report st = report(kSquare);
        const std::uint8_t held_before[2] = {kSquare, 0};
        remote_bot(st.data(), kFullReport, wrench_on_r1, true, held_before);
        check(!down(st, kCross) && !down(st, kCircle) && !down(st, kSquare), "tankbot: Square held from the throw charges nothing");
    }
    const Report w = run(kTriangle, true);
    check(only(w, kCircle) && !down(w, kTriangle), "tankbot: Triangle (the weapon swap) blows it up, no wheel");
    const Report t = run(0, true, true);
    check(only(t, kCircle) && (t[kButtonsLow] & kL3) != 0, "tankbot: Wrench Throw (L3) blows it up, the game sees L3 up");
    const Report n = run(0, true);
    check(!down(n, kCircle) && !down(n, kSquare) && !down(n, kCross), "tankbot: nothing held, nothing pressed");
    check(only(run(kR2, false), kCircle), "spiderbot: Fire blows it up");
    check(only(run(kR1, false), kCircle), "spiderbot: Crouch blows it up");
    check(only(run(kSquare, false), kCircle), "spiderbot: Square blows it up");
    check(only(run(kL1, false), kCircle), "spiderbot: Jump blows it up");
    const Report a = run(kL2, false);
    check(!down(a, kCircle) && !down(a, kSquare) && !down(a, kCross), "spiderbot: Aim does nothing");
    // Held since before the steering began.
    Report h = report(kL1 | kL2 | kCross);
    const std::uint8_t stale[2] = {static_cast<std::uint8_t>(kL1 | kL2 | kCross), 0};
    const RemoteHeld held_on = remote_bot(h.data(), kFullReport, c, false, stale);
    check(!down(h, kCircle) && held_on.aim, "spiderbot: Jump held from the throw does not blow it up, Aim held goes on");
    Report h2 = report(kL1 | kR1);
    const std::uint8_t stale2[2] = {kL1, 0};
    remote_bot(h2.data(), kFullReport, c, false, stale2);
    check(down(h2, kCircle), "spiderbot: Crouch pressed afresh beside a held Jump does");
}

// Quick Select on a button, the wheel up (the buttons the game's): Triangle kept down by it alone.
void quick_select_tests() {
    Config c;
    c.actions[kShoulderL1] = Action::QuickSelect;
    Report r = report(kL1 | kR2);
    check(quick_select_only(r.data(), kFullReport, c) && down(r, kTriangle) && !down(r, kL1) && down(r, kR2), "wheel: L1 holds Triangle, the rest as it is");
    Report n = report(kR2);
    check(!quick_select_only(n.data(), kFullReport, c) && !down(n, kTriangle), "wheel: L1 let go, Triangle up");
    c.l3 = Action::QuickSelect;
    Report l = report(0);
    l[kButtonsLow] = static_cast<std::uint8_t>(l[kButtonsLow] & ~kL3);
    check(quick_select_only(l.data(), kFullReport, c) && down(l, kTriangle) && (l[kButtonsLow] & kL3) != 0, "wheel: L3 holds Triangle");
}

// Shoulders another mod takes (Contextual Wrench and Fire's L2 and R2): left as the player presses
// them, pressure and all, and no action of Dead Aim's from them; the rest remapped as ever.
void passed_shoulder_tests() {
    Config c;
    c.passed = static_cast<std::uint8_t>((1u << kShoulderL2) | (1u << kShoulderR2));
    Report r = report(kR2 | kL1);
    r[kShoulderInfo[kShoulderR2].pressure] = 0x80;
    const Outcome o = rewrite(r.data(), kFullReport, c, Gate::Active);
    check(down(r, kR2) && r[kShoulderInfo[kShoulderR2].pressure] == 0x80, "passed: R2 left pressed, its pressure kept");
    check(!o.fire && !down(r, kCircle), "passed: R2 fires nothing of Dead Aim's");
    check(o.jump && down(r, kCross) && !down(r, kL1), "passed: L1 still Dead Aim's (Jump)");
    Report up = report(0);
    rewrite(up.data(), kFullReport, c, Gate::Active);
    check(!down(up, kR2), "passed: R2 up stays up");
    Report f = report(kR2);
    fire_only(f.data(), kFullReport, c);
    check(!down(f, kCircle), "passed: a turret's Fire not from a passed R2");
}

// Wrench Throw: an input of its own, pressing no game button (crouch.ipp throws on its press). And
// the Hypnomatic's robot with the strafe on buttons of their own: Hold to strafe and Toggle strafe
// strafe as on foot (Crouch toggling it too, for a layout with no strafe button).
void throw_and_robot_strafe_tests() {
    {
        Config c;
        c.actions[kShoulderR2] = Action::Throw;
        Report r = report(kR2);
        const Outcome o = rewrite(r.data(), kFullReport, c, Gate::Active);
        check(o.throw_wrench, "throw: the Throw input is seen");
        check(!down(r, kSquare) && !down(r, kCircle) && !down(r, kR1) && !down(r, kR2) && !down(r, kCross),
              "throw: no game button pressed for it");
        Config l3 = Config{};
        l3.l3 = Action::Throw;
        Report q = report(0, kL3);
        const Outcome o3 = rewrite(q.data(), kFullReport, l3, Gate::Active);
        check(o3.throw_wrench && (q[kButtonsLow] & kL3) != 0, "throw: on L3, the game sees L3 up");
    }
    {
        Config robot;
        robot.fire_button = kSquare;
        robot.wrench_button = kCircle;
        robot.crouch_is_wrench = true;
        robot.actions = {Action::Jump, Action::HoldStrafe, Action::ToggleStrafe, Action::Fire};
        Report r = run(0, robot);
        check(down(r, kL2), "robot strafe buttons: strafing with nothing held");
        r = run(kL2, robot);
        check(!down(r, kL2) && !down(r, kL1), "robot strafe buttons: Hold to strafe held lets it go (no aim)");
        Latches latches;
        Report a = report(kR1);
        rewrite(a.data(), kFullReport, robot, Gate::Active, &latches);
        check(!down(a, kL2) && !down(a, kR1), "robot strafe buttons: Toggle strafe pressed switches it off, no R1");
        Report b = report();
        rewrite(b.data(), kFullReport, robot, Gate::Active, &latches);
        check(!down(b, kL2), "robot strafe buttons: off it stays when let go");
        Report c = report(kR1);
        rewrite(c.data(), kFullReport, robot, Gate::Active, &latches);
        Report d = report();
        rewrite(d.data(), kFullReport, robot, Gate::Active, &latches);
        check(down(d, kL2), "robot strafe buttons: the next press switches it back on");
        robot.actions = {Action::Jump, Action::Aim, Action::Crouch, Action::Fire};  // no strafe button
        r = run(kR1, robot);
        check(down(r, kCircle) && down(r, kL2) && !down(r, kR1), "robot, no strafe button: Crouch beams (Circle), strafing on");
    }
}

// The mod's pages: the left stick up and down pressed as the d-pad (the port moves the cursor by the
// d-pad only): once past half way, then after the delay, then repeating; not leaning sideways, nor
// over the d-pad held.
void menu_stick_tests() {
    MenuStick m;
    int presses = 0, first_repeat = -1;
    for (int t = 0; t < 60; ++t) {
        Report r = report();
        r[kLeftStickY] = 0xF0;  // down
        menu_stick(r.data(), kFullReport, m);
        if (down_low(r, kDown)) {
            ++presses;
            if (t > 0 && first_repeat < 0) first_repeat = t;
        }
        if (t == 0) check(down_low(r, kDown) && r[kDownPressure] == 0xFF, "menu stick: a push down presses Down at once");
    }
    check(first_repeat == kMenuStickFirst, "menu stick: the repeat after the delay");
    check(presses == 1 + 1 + (59 - kMenuStickFirst) / kMenuStickNext, "menu stick: then every few reports");
    MenuStick side;
    Report r = report();
    r[kLeftStickY] = 0x20;
    r[kLeftStickX] = 0x00;  // more left than up
    menu_stick(r.data(), kFullReport, side);
    check(down_low(r, kLeft) && !down_low(r, kUp) && !down_low(r, kDown) && r[kLeftPressure] == 0xFF, "menu stick: more left than up presses Left");
    MenuStick right;
    Report q = report();
    q[kLeftStickX] = 0xF0;
    menu_stick(q.data(), kFullReport, right);
    check(down_low(q, kRight) && !down_low(q, kLeft), "menu stick: a push right presses Right");
    MenuStick pad;
    Report d = report(0, kUp);
    d[kLeftStickY] = 0xF0;
    menu_stick(d.data(), kFullReport, pad);
    check(down_low(d, kUp) && !down_low(d, kDown), "menu stick: the d-pad held is left alone");
}

// The game's own layout: no lock strafe, L1 aim, R1 crouch, L2 and R2 strafe.
constexpr Config stock_config() {
    Config c;
    c.lock_strafe = false;
    c.actions = {Action::Aim, Action::HoldStrafe, Action::Crouch, Action::HoldStrafe};
    return c;
}

int main() {
    menu_stick_tests();
    remote_bot_tests();
    quick_select_tests();
    passed_shoulder_tests();
    throw_and_robot_strafe_tests();
    run_crouch_tests();
    strafe_jump_tests();
    dpad_tests();
    toss_tests();
    const Config stock = stock_config();
    const Config defaults{};

    {   // The stock layout gives the game what it would have had (R2's strafe as L2).
        check(!down(run(0, stock), kL2), "stock, nothing held: no strafe");
        Report r = run(kR2, stock);
        check(down(r, kL2) && !down(r, kR2), "stock, R2: strafe as L2");
        r = run(kL1, stock);
        check(down(r, kL1) && r[kL1Pressure] == 210 && !down(r, kL2) && !down(r, kR1), "stock, L1: aim (game L1)");
        r = run(kR1, stock);
        check(down(r, kR1) && r[kR1Pressure] == 190 && !down(r, kL1), "stock, R1: crouch (game R1)");
    }
    {   // The defaults: L1 jump, L2 aim, R1 crouch, R2 fire, lock strafe on.
        Report r = run(0, defaults);
        check(down(r, kL2) && r[kL2Pressure] == 0xFF, "defaults: strafing with nothing held");
        r = run(kL1, defaults);
        check(down(r, kCross) && r[kCrossPressure] == 210 && !down(r, kL1), "L1 jumps");
        r = run(kL2, defaults);
        check(down(r, kL1) && r[kL1Pressure] == 200 && !down(r, kR1) && down(r, kL2),
              "L2 aims (game L1), never crouches, still strafing");
        r = run(kR1, defaults);
        check(down(r, kR1) && r[kR1Pressure] == 190 && !down(r, kL1), "R1 crouches (game R1), never aims");
        r = run(kR2, defaults);
        check(down(r, kCircle) && r[kCirclePressure] == 180 && !down(r, kR2), "R2 fires, never R2");
        r = run(kR1 | kL1, defaults);
        check(down(r, kR1) && down(r, kCross), "crouch and jump together: the high jump");
        r = run(kCross, defaults);
        check(down(r, kCross), "physical Cross untouched");
    }
    {   // L3: Wrench Throw by default (an input of the mod's: the game sees L3 up, nothing pressed);
        // Nothing leaves it to the game (which ignores it); set, its action, and the game sees it up.
        Report r = report();
        r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~kL3);
        const Outcome by_default = rewrite(r.data(), kFullReport, defaults, Gate::Active);
        check(by_default.throw_wrench && (r[kButtonsLow] & kL3) != 0 && !down(r, kCross), "L3 by default: Wrench Throw, nothing pressed");
        Config none_l3 = defaults;
        none_l3.l3 = Action::None;
        Report n = report();
        n[kButtonsLow] = static_cast<std::uint8_t>(n[kButtonsLow] & ~kL3);
        rewrite(n.data(), kFullReport, none_l3, Gate::Active);
        check((n[kButtonsLow] & kL3) == 0 && !down(n, kCross), "L3 Nothing: left as it is, nothing pressed");
        Config jump_l3 = defaults;
        jump_l3.l3 = Action::Jump;
        Report q = report();
        q[kButtonsLow] = static_cast<std::uint8_t>(q[kButtonsLow] & ~kL3);
        rewrite(q.data(), kFullReport, jump_l3, Gate::Active);
        check(down(q, kCross) && (q[kButtonsLow] & kL3) != 0, "L3 set to Jump: Cross pressed, L3 up");
    }
    {   // Aim on/off on L3, Strafe on/off on R2: a press switches it on, the next off; holding is one press.
        Config c = defaults;
        c.l3 = Action::ToggleAim;
        c.actions[kShoulderR2] = Action::ToggleStrafe;
        Latches latches;
        const auto step = [&](std::uint8_t high, bool l3) {
            Report r = report(high);
            if (l3) r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~kL3);
            rewrite(r.data(), kFullReport, c, Gate::Active, &latches);
            return r;
        };
        check(!down(step(0, false), kL1), "aim on/off: off at first");
        check(down(step(0, true), kL1), "aim on/off: pressed, aiming (game L1)");
        check(down(step(0, true), kL1) && down(step(0, false), kL1), "aim on/off: held and let go, still aiming");
        check(!down(step(0, true), kL1), "aim on/off: pressed again, off");
        step(0, false);
        check(down(step(0, false), kL2), "strafe on/off: lock strafe on by default (strafing)");
        check(!down(step(kR2, false), kL2) && !down(step(kR2, false), kL2) && !down(step(0, false), kL2),
              "strafe on/off: pressed, switched off, and stays off when let go");
        check(down(step(kR2, false), kL2), "strafe on/off: pressed again, strafing");
        Report m = report();
        rewrite(m.data(), kFullReport, c, Gate::Off, &latches);
        check(!latches.aim, "aim on/off: let go in a menu");
    }
    {   // The on/off buttons across a menu (Gate::Off): one held through it, or pressed in it and still
        // down when play is back, is no new press; let go and pressed again, it is one.
        Config c = defaults;
        c.l3 = Action::ToggleAim;
        c.actions[kShoulderR2] = Action::ToggleStrafe;
        Latches latches;
        const auto step = [&](std::uint8_t high, bool l3, Gate gate = Gate::Active) {
            Report r = report(high);
            if (l3) r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~kL3);
            rewrite(r.data(), kFullReport, c, gate, &latches);
            return r;
        };
        check(!down(step(kR2, false), kL2), "on/off across a menu: Strafe switched off in play");
        step(kR2, false, Gate::Off);
        check(!down(step(kR2, false), kL2) && latches.strafe, "on/off across a menu: held through it, still off");
        check(!down(step(0, false), kL2), "on/off across a menu: let go, still off");
        check(down(step(kR2, false), kL2), "on/off across a menu: pressed again, back on");
        step(0, false);
        step(0, true, Gate::Off);  // L3 pressed in the menu
        check(!down(step(0, true), kL1) && !latches.aim, "on/off across a menu: a press made in the menu is none in play");
        step(0, false);
        check(down(step(0, true), kL1), "on/off across a menu: pressed in play, aiming");
        step(0, true, Gate::Off);
        check(!down(step(0, true), kL1), "on/off across a menu: the aim let go there, the held button no new press");
    }
    {   // A switch left on when its button is set to something else: off, as nothing could switch it back.
        Config c = defaults;
        c.actions[kShoulderR2] = Action::ToggleStrafe;
        c.l3 = Action::ToggleAim;
        check(c.has(Action::ToggleStrafe) && c.has(Action::ToggleAim) && !c.has(Action::HoldStrafe) && c.has(Action::Jump),
              "has: the inputs set to an action");
        Latches latches;
        Report a = report(kR2);
        a[kButtonsLow] = static_cast<std::uint8_t>(a[kButtonsLow] & ~kL3);
        rewrite(a.data(), kFullReport, c, Gate::Active, &latches);
        check(latches.strafe && latches.aim && !down(a, kL2) && down(a, kL1), "rebinding: both switched on (strafe off, aiming)");
        c.actions[kShoulderR2] = Action::Fire;  // the buttons changed in the launcher, mid-play
        c.l3 = Action::Throw;
        Report b = report();
        rewrite(b.data(), kFullReport, c, Gate::Active, &latches);
        check(!latches.strafe && !latches.aim && down(b, kL2) && !down(b, kL1), "rebinding: no button for them left, both off");
        c.passed = static_cast<std::uint8_t>(1u << kShoulderR2);
        c.actions[kShoulderR2] = Action::ToggleAim;
        check(!c.has(Action::ToggleAim), "has: a shoulder another mod takes is not the mod's");
    }
    {   // A turret: only Fire, on Circle; the rest untouched.
        Report r = report(kR2);
        fire_only(r.data(), kFullReport, defaults);
        check(down(r, kCircle) && r[kCirclePressure] == 180 && down(r, kR2), "turret: R2 Fire pulls Circle, R2 left");
        Report q = report();
        fire_only(q.data(), kFullReport, defaults);
        check(!down(q, kCircle), "turret: nothing held, nothing pressed");
    }
    {   // The Hypnomatic's attack robot: Fire is Square, Wrench and Crouch Circle (its beam),
        // Aim the mod's own (no L1: the game's look would stand it still), strafing on.
        Config robot = defaults;
        robot.fire_button = kSquare;
        robot.wrench_button = kCircle;
        robot.crouch_is_wrench = true;
        robot.aim_to_game = false;
        Report r = run(0, robot);
        check(down(r, kL2), "robot: strafing with nothing held");
        r = run(kR2, robot);
        check(down(r, kSquare) && r[kSquarePressure] != 0 && !down(r, kCircle), "robot: Fire is Square");
        r = run(kR1, robot);
        check(down(r, kCircle) && r[kCirclePressure] != 0 && !down(r, kR1) && down(r, kL2), "robot: Crouch beams (Circle), no R1, strafing on");
        r = run(kL2, robot);
        check(!down(r, kL1) && down(r, kL2), "robot: Aim presses no L1 and keeps strafing");
        r = run(kL1, robot);
        check(down(r, kCross) && down(r, kL2), "robot: Jump still strafing");
        robot.swap_circle_square = true;
        Report f = report(0, 0);
        f[kButtonsHigh] = static_cast<std::uint8_t>(f[kButtonsHigh] & ~kCircle);
        f[kCirclePressure] = 0x90;
        rewrite(f.data(), kFullReport, robot, Gate::Active);
        check(down(f, kSquare) && f[kSquarePressure] == 0x90 && !down(f, kCircle), "robot: Circle shoots (Square)");
        Report q = report(0, 0);
        q[kButtonsHigh] = static_cast<std::uint8_t>(q[kButtonsHigh] & ~kSquare);
        rewrite(q.data(), kFullReport, robot, Gate::Active);
        check(down(q, kCircle) && !down(q, kSquare), "robot: Square beams (Circle)");
    }
    {   // Toggle strafe flips the lock while held.
        Config c = defaults;
        c.actions[kShoulderL2] = Action::HoldStrafe;
        Report r = run(kL2, c);
        check(!down(r, kL2) && r[kL2Pressure] == 0, "lock, toggle held: runs free");
        c.lock_strafe = false;
        r = run(kL2, c);
        check(down(r, kL2), "no lock, toggle held: strafes");
    }
    {   // Off foot (the Swingshot): the mapping holds, nothing strafes.
        Report r = run(kR2, defaults, Gate::Busy);
        check(down(r, kCircle) && !down(r, kL2) && !down(r, kR2), "swinging: R2 still holds Circle");
        r = run(kL1, defaults, Gate::Busy);
        check(down(r, kCross) && !down(r, kL1), "swinging: L1 still jumps, does not crouch");
    }
    {   // Outside play: raw.
        Report r = run(kR2 | kL1, defaults, Gate::Off);
        check(down(r, kR2) && down(r, kL1) && !down(r, kCircle) && !down(r, kCross), "off: raw");
    }
    {   // A shoulder set to Wrench, or to Nothing (the menu offers Nothing for L3 only).
        Config c = defaults;
        c.actions[kShoulderL1] = Action::Wrench;
        c.actions[kShoulderR1] = Action::None;
        Report r = run(kL1 | kR1, c);
        check(down(r, kSquare) && !down(r, kL1) && !down(r, kR1) && !down(r, kCross), "L1 wrench, R1 nothing");
    }
    {   // A digital report: buttons only.
        std::array<std::uint8_t, 2> d{0xFF, static_cast<std::uint8_t>(~kR2)};
        rewrite(d.data(), 2, defaults, Gate::Active);
        check((d[1] & kCircle) == 0 && (d[1] & kL2) == 0 && (d[1] & kR2) != 0, "digital report rewritten");
    }
    {   // Menus.
        Report r = report(0, kStart);
        check(opening_menu(r.data(), kFullReport), "Start opens a menu");
        r = report(kTriangle);
        check(opening_menu(r.data(), kFullReport), "Triangle opens the Quick Select");
    }
    {   // The page's intent.
        Report r = report(kCross);
        check(read_intent(r.data(), kFullReport) == Intent::Choose, "Cross chooses");
        r = report(0, kLeft);
        check(read_intent(r.data(), kFullReport) == Intent::Previous, "Left steps back");
        r = report();
        r[kLeftStickY] = 0xFF;
        r[kLeftStickX] = 0xB0;
        check(read_intent(r.data(), kFullReport) == Intent::Moving, "stick down, a bit right: moving");
        check(!step_choice(Intent::Moving, 1, 5, 2), "moving steps nothing");
        check(step_choice(Intent::Previous, 0, 5, 1) == 4, "back from the first wraps");
        check(step_choice(Intent::Unknown, 0, 5, 1) == 1, "unknown takes the port's");
    }
    {   // The manifest's values.
        bool ok = action_from_value("x") == Action::HoldStrafe;
        for (int i = 0; i < kActionCount; ++i) {
            ok = ok && action_from_value(action_value(static_cast<Action>(i))) == static_cast<Action>(i);
        }
        check(ok, "values round-trip");
    }

    if (failures == 0) {
        std::printf("all controls tests passed\n");
    }
    return failures == 0 ? 0 : 1;
}
