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

    // Ways the scope has: no press of theirs, and none when the scope goes with one still held.
    DpadPresses scoped;
    r = report();
    scoped.step(r.data(), kFullReport);
    r = report(0, kDown);
    check(scoped.step(r.data(), kFullReport, kScopeWays) == -1, "dpad: Down is the scope's: no press");
    r = report(0, kDown | kLeft);
    check(scoped.step(r.data(), kFullReport, kScopeWays) == 3, "dpad: Left in the scope: way 3");
    check(scoped.step(r.data(), kFullReport) == -1, "dpad: Down held on past the scope: no press");
    r = report();
    scoped.step(r.data(), kFullReport);
    r = report(0, kDown);
    check(scoped.step(r.data(), kFullReport) == 2, "dpad: Down again after it: way 2");
}

// The rifles' scope: the d-pad's Up and Down, kept from his walk; R2 where it strafes; the game's own with R1.
void scope_tests() {
    const auto low = [](std::uint8_t held) { return static_cast<std::uint8_t>(~held); };
    Report r = report(0, kUp | kLeft);
    r[kUpPressure] = 200, r[kLeftPressure] = 90;
    check(scope_zoom(r.data(), kFullReport, low(kUp | kLeft), true, false) == -1, "scope: Up zooms in");
    check(!down_low(r, kUp) && r[kUpPressure] == 0 && down_low(r, kLeft) && r[kLeftPressure] == 90, "scope: Up kept from his walk, Left his");
    r = report(0, kDown);
    check(scope_zoom(r.data(), kFullReport, low(kDown), true, false) == 1 && !down_low(r, kDown), "scope: Down zooms out");
    r = report(0, kUp | kDown);
    check(scope_zoom(r.data(), kFullReport, low(kUp | kDown), true, false) == 0, "scope: both: neither");
    r = report();
    check(scope_zoom(r.data(), kFullReport, low(0), true, false) == 0, "scope: none: neither");
    check(scope_zoom(r.data(), kFullReport, low(0), true, true) == 1, "scope: R2 that strafes zooms out");
    r = report(0, kUp);
    check(scope_zoom(r.data(), kFullReport, low(kUp), true, true) == -1, "scope: Up over R2");
    r = report(kR1, kDown);
    check(scope_zoom(r.data(), kFullReport, low(kDown), true, true) == 0 && !down_low(r, kDown), "scope: with R1 the game's own zoom");
    r = report(0, kDown);
    check(scope_zoom(r.data(), kFullReport, low(kDown), false, false) == 0 && down_low(r, kDown), "scope: none up: the d-pad his");
    // (A D-Pad gadget setting has taken the d-pad out of the report: the pad's own byte tells.)
    r = report();
    check(scope_zoom(r.data(), kFullReport, low(kDown), true, false) == 1, "scope: by the pad's own byte");
    check(scope_zoom(nullptr, 0, 0xFF, true, true) == 0, "scope: no report");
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
    {   // Down again after a menu, held all along: no press.
        StrafeJump j;
        Report r = report(kCross);
        r[kLeftStickX] = 0x00;
        check(!j.step(r.data(), kFullReport, true, true) && r[kLeftStickX] == 0x00, "strafe jump: Jump held through a menu: the whole stick");
        check(!j.step(r.data(), kFullReport, true) && r[kLeftStickX] == 0x00, "strafe jump: ... and held on after it");
    }
    {   // A push already under it, or a digital report: untouched.
        StrafeJump j;
        Report r = report(kCross);
        r[kLeftStickX] = 0x7F + 0x30 + 0x30;
        check(!j.step(r.data(), kFullReport, true) && r[kLeftStickX] == 0x7F + 0x30 + 0x30, "strafe jump: a smaller push untouched");
        StrafeJump d;
        std::uint8_t two[2] = {0xFF, static_cast<std::uint8_t>(~kCross)};
        check(!d.step(two, 2, true), "strafe jump: a digital report untouched");
        // The d-pad, the stick at rest: made the stick's push, kept under, its buttons let go.
        for (const std::uint8_t way : {kDown, kLeft, static_cast<std::uint8_t>(kDown | kRight)}) {
            StrafeJump p;
            Report r = report(kCross);
            r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~way);
            check(p.step(r.data(), kFullReport, true), "strafe jump: the d-pad's push kept under too");
            const float x = game_stick(r[kLeftStickX]), y = game_stick(r[kLeftStickY]);
            check(game_stick_push(x, y) <= StrafeJump::kMost && game_stick_push(x, y) > 0.8f, "strafe jump: the d-pad's push just under the flip's 0.9");
            check((r[kButtonsLow] & (kUp | kDown | kLeft | kRight)) == (kUp | kDown | kLeft | kRight), "strafe jump: the d-pad's buttons let go for it");
            check(((way & kDown) != 0) == (y > 0) && ((way & kLeft) != 0) == (x < 0) && ((way & kRight) != 0) == (x > 0), "strafe jump: the d-pad's way kept");
        }
        {
            StrafeJump p;
            Report r = report(kCross);
            r[kButtonsLow] = static_cast<std::uint8_t>(r[kButtonsLow] & ~kDown);
            check(!p.step(r.data(), kFullReport, false) && !held(r[kButtonsLow], kUp) && held(r[kButtonsLow], kDown), "strafe jump: the d-pad untouched when not armed");
        }
    }
}

// Crouch: Deadlocked. Held back on the run for as long as it is held, tapped or not; pressed for the long
// jump in a jump's first ticks; given where he stops; a second tap given as it is for the Charge Boots.
using Now = RunCrouch::Now;
Now crouching(bool moving, bool crouch, bool cross = false) {
    Now n;
    n.moving = moving;
    n.crouch = crouch;
    n.cross = cross;
    return n;
}
void one_press_tests() {
    using strafe::OnePress;
    {   // One held press is one thing done, however long he is busy with it.
        OnePress b;
        check(!b.step(false, true), "press: nothing pressed");
        check(b.step(true, true), "press: pressed, it waits to be taken");
        b.take();
        int more = 0;
        for (int i = 0; i < 300; ++i) more += b.step(true, true) ? 1 : 0;
        check(more == 0, "press: taken, held on is no new press");
        b.step(false, true);
        check(b.step(true, true), "press: let go and pressed again, it is");
    }
    {   // Not taken (he is busy), it waits a third of a second, then is forgotten.
        OnePress b;
        b.step(false, true);
        int waits = 0;
        for (int i = 0; i < 100; ++i) waits += b.step(true, true) ? 1 : 0;
        check(waits == OnePress::kWait, "press: waits kWait reports, then no more");
    }
    {   // A tap waits too, not as long; taken, it is gone.
        OnePress b;
        b.step(false, true);
        int waits = 0;
        for (int i = 0; i < 100; ++i) waits += b.step(i < 4, true) ? 1 : 0;
        check(waits == OnePress::kTap, "press: a tap waits kTap reports, then no more");
        check(b.step(true, true) && b.step(false, true), "press: tapped, it still waits let go");
        b.take();
        check(!b.step(false, true) && !b.step(false, true), "press: taken, it waits no more");
        check(b.step(true, true), "press: the next tap is one again");
        check(!b.step(false, false) && !b.step(false, true), "press: a scene forgets it");
    }
    {   // Another button's press that asks the same waits as a tap does.
        OnePress b;
        b.step(false, true);
        b.ask();
        int waits = 0;
        for (int i = 0; i < 100; ++i) waits += b.step(false, true) ? 1 : 0;
        check(waits == OnePress::kTap - 1, "press: another button's waits as a tap");
    }
    {   // A menu over play, the game stopped: one waiting waits on after it, one made in it is none.
        OnePress b;
        b.step(false, true);
        b.step(true, true);
        for (int i = 0; i < 100; ++i) b.wait(i < 50);
        check(b.step(false, true), "press: one waiting waits through a menu");
        int waits = 0;
        for (int i = 0; i < 100; ++i) waits += b.step(false, true) ? 1 : 0;
        check(waits == OnePress::kTap - 2, "press: ... none of its time gone there");
        b.wait(false);
        b.wait(true);
        check(!b.step(true, true), "press: pressed in a menu over play and held out of it is none");
        b.step(false, true);
        b.wait(false);
        check(b.step(true, true), "press: the next one is");
        b.take();
        for (int i = 0; i < 20; ++i) b.wait(true);
        check(!b.step(true, true), "press: one done, held on through a menu, is not done again");
    }
    {   // Held through a scene, or from the start: no press.
        OnePress b;
        check(!b.step(true, true), "press: down since before the first report is none");
        b.step(false, true);
        check(!b.step(true, false) && !b.step(true, true) && !b.step(true, true), "press: pressed in a scene and held out of it is none");
        b.step(false, true);
        check(b.step(true, true), "press: the next one is");
        check(!b.step(false, false) && !b.step(true, true), "press: let go in a scene and down again as it ends is none");
    }
}
void run_crouch_tests() {
    using R = RunCrouch::R1;
    {
        RunCrouch c;
        for (int i = 0; i < 40; ++i) c.step(crouching(true, true));
        check(c.step(crouching(true, true)) == R::Hide, "crouch: held on the run, never given");
        check(c.step(crouching(false, true)) == R::Pass, "crouch: he stops: given (a crouch)");
        check(c.step(crouching(true, false)) == R::Pass, "crouch: let go: nothing owed");
    }
    {   // A tap on the run: the game never sees it (it stopped him), it is counted for the boots.
        RunCrouch c;
        check(c.step(crouching(true, true)) == R::Hide && c.fresh() && !c.spent(), "crouch: a tap on the run is held back, fresh, not spent");
        check(c.step(crouching(true, true)) == R::Hide && !c.fresh(), "crouch: and fresh for one report");
        for (int i = 0; i < 5; ++i) check(c.step(crouching(true, false)) == R::Pass, "crouch: and nothing after it");
        Now n = crouching(true, true);
        n.boots = true;
        check(c.step(n) == R::Pass, "crouch: the second tap goes to the game as it is (the Charge Boots)");
        n.boots = true;
        check(c.step(n) == R::Hide, "crouch: held back again after it, if they did not start");
    }
    {   // Jump with Crouch held: not at the press (a flip for a direction just pressed), but in the jump's
        // first ticks, every other report until the game has taken it.
        RunCrouch c;
        c.step(crouching(true, true));
        check(c.step(crouching(true, true, true)) == R::Hide && c.spent(), "crouch: held back as Jump is pressed, its press spent");
        Now n = crouching(true, true, true);
        n.leap = true;
        check(c.step(n) == R::Press && c.step(n) == R::Hide && c.step(n) == R::Press, "crouch: R1 pressed for the long jump, again and again");
        check(c.step(crouching(true, true, true)) == R::Hide, "crouch: then held back (he runs on landing)");
    }
    {   // Crouch tapped just before Jump, or pressed just after it: the long jump too.
        RunCrouch c;
        c.step(crouching(true, true));
        for (int i = 0; i < 6; ++i) c.step(crouching(true, false));
        c.step(crouching(true, false, true));
        Now n = crouching(true, false, true);
        n.leap = true;
        check(c.step(n) == R::Press, "crouch: tapped a moment before Jump: the long jump");
        RunCrouch d;
        d.step(crouching(true, false, true));
        check(d.step(n) == R::Pass, "crouch: a jump without it is the game's");
        n.crouch = true;
        check(d.step(n) == R::Press && d.spent(), "crouch: pressed in the jump's first ticks: the long jump, the press spent");
        RunCrouch e;
        e.step(crouching(true, true));
        for (int i = 0; i < RunCrouch::kWith; ++i) e.step(crouching(true, false));
        n.crouch = false;
        check(e.step(n) == R::Pass, "crouch: tapped long before: an ordinary jump");
    }
    {   // A throw takes the press: no long jump once let go, no tap for the boots.
        RunCrouch c;
        c.step(crouching(true, true));
        Now n = crouching(true, true);
        n.used = true;
        check(c.step(n) == R::Hide && c.spent(), "crouch: the toss spends it, still held back");
        c.step(crouching(true, false, true));
        Now j = crouching(true, false, true);
        j.leap = true;
        check(c.step(j) == R::Pass, "crouch: let go after a toss: a jump is a jump");
        RunCrouch d;
        n.crouch = false;
        d.step(n);
        check(!d.spent(), "crouch: a throw without Crouch spends nothing");
    }
    {   // Through a report that is the game's (a menu, a ledge) Crouch held on is no new press.
        RunCrouch c;
        c.step(crouching(true, true));
        c.pass(true, false);
        check(c.step(crouching(true, true)) == R::Hide && !c.fresh(), "crouch: held through a move of its own: no new press");
    }
    {   // Crouch and Jump down again after a menu they were held through (their own inputs, up for the game in it).
        RunCrouch c;
        c.step(crouching(true, true, true));
        c.pass(false, false);
        c.held_on(true, true);
        check(c.step(crouching(true, true, true)) == R::Hide && !c.fresh() && !c.spent(), "crouch: held through a menu with Jump: neither is a press");
        RunCrouch d;
        d.step(crouching(true, true, true));
        d.pass(false, true);  // (Crouch on a shoulder, Jump on its own Cross)
        d.held_on(true, false);
        check(d.step(crouching(true, true, true)) == R::Hide && !d.fresh() && !d.spent(), "crouch: nor is a Jump the menu saw held");
        RunCrouch e;
        e.pass(false, false);
        e.held_on(false, false);
        check(e.step(crouching(true, true)) == R::Hide && e.fresh(), "crouch: pressed as the menu closes: a press");
    }
    {   // A menu over play: Crouch tapped a moment before it is as fresh after it, and one held through it no press.
        for (const int menu : {0, 1, 200}) {
            RunCrouch c;
            c.step(crouching(true, true));
            for (int i = 0; i < 5; ++i) c.step(crouching(true, false));
            for (int i = 0; i < menu; ++i) c.wait(false, false, false);
            Now n = crouching(true, false, true);
            n.leap = true;
            check(c.step(n) == R::Press && c.spent(), "crouch: tapped, then a menu, then Jump: the long jump");
        }
        RunCrouch c;
        for (int i = 0; i < RunCrouch::kWith; ++i) c.step(crouching(true, false));
        c.wait(true, false, true);
        check(c.step(crouching(true, true)) == R::Hide && !c.fresh(), "crouch: held through a menu: no press");
        c.wait(false, false, false);
        check(c.step(crouching(true, true)) == R::Hide && c.fresh(), "crouch: let go in one and down again after it: a press");
        RunCrouch d;  // (Crouch on another shoulder: the menu's R1 is not his Crouch.)
        d.step(crouching(true, true));
        for (int i = 0; i < 40; ++i) d.wait(true, false, false);
        d.held_on(true, false);
        Now n = crouching(true, false, true);
        n.leap = true;
        check(d.step(n) == R::Hide && d.step(n) == R::Press, "crouch: let go as the menu closes, Jump then is still with it");
    }
    {   // In a swing R1 is the game's, but a Jump with Crouch takes the press all the same.
        RunCrouch c;
        c.pass(true, true, true, true);
        check(c.fresh() && c.spent(), "crouch: Crouch and Jump together in a swing: no tap for the boots");
        c.pass(false, false, true, true);
        c.pass(false, true, true, true);
        check(!c.fresh() && c.spent(), "crouch: Jump a moment after Crouch in a swing: none either");
        for (int i = 0; i < RunCrouch::kWith; ++i) c.pass(false, false, true, true);
        c.pass(false, true, true, true);
        check(!c.spent(), "crouch: Jump long after it takes nothing");
        c.pass(true, true);
        check(!c.spent(), "crouch: nor does one in a scene");
    }
    {   // In a move of his that is no jump's to wait out (the boots, a ledge) a Jump takes nothing, but the Crouch is
        // remembered for one just after it; a scene forgets it.
        RunCrouch c;
        c.pass(true, false, true);
        c.pass(false, true, true);
        check(!c.spent(), "crouch: a Jump on the boots takes no Crouch");
        c.pass(false, false, true);
        c.step(crouching(false, false, true));
        check(c.spent(), "crouch: one just after them does");
        RunCrouch d;
        d.pass(true, false);
        d.pass(false, false);
        d.step(crouching(false, false, true));
        check(!d.spent(), "crouch: not after a scene");
    }
    {   // The count of the taps.
        BootsTap t;
        t.shown = true;
        check(t.before(12) == 0 && t.after(12, 30, 30) == 11 && t.after(0, 30, 30) == 0, "boots: a press of the mod's finds no count and leaves it as it was");
        t.fresh = true;
        check(t.before(12) == 12 && t.after(12, 30, 30) == 30, "boots: the player's own press is the game's");
        t.spent = true;
        check(t.before(12) == 0, "boots: a press a jump took starts no boots");
        t = {};
        t.fresh = t.hidden = true;
        check(t.before(12) == 12 && t.after(12, 11, 25) == 25, "boots: a press held back is counted");
        t.spent = true;
        check(t.after(12, 11, 25) == 0, "boots: one a jump or a throw took is not");
    }
}

// His moves as the game decides them from R1, Jump and the stick (the parts of rac2-decomp's decider and
// hero_process_equipped_item_input that read R1), with RunCrouch and BootsTap between the fingers and the
// game as crouch.ipp has them.
struct Model {
    enum State { Stand, Run, Crouch, Jump, Long, High, Boots, Bump };
    State state = Stand, from = Stand;
    int ticks = 0, count = 0, r1_ago = 100, x_ago = 100;
    bool r1_was = false, x_was = false;
    bool aside = false;  // strafing to a side: no long jump comes of it
    bool flat = true;    // the ground where he lands holds him that tick: R1 pressed there starts the boots (not: the crouch)
    RunCrouch run;

    void go(State s) { from = state, state = s, ticks = -1; }
    // A jump's first ticks, he still on the ground for the game (measured on the bench).
    bool low() const { return ticks < (state == Jump ? 6 : state == Long ? 9 : state == High ? 10 : 0); }
    // The tick his update lands him out of it (`ticks` counted on), with R1 down a crouch as he lands (measured).
    bool lands(int at) const { return at > (state == Jump ? 40 : state == Long || state == High ? 48 : 1000); }
    void tick(bool crouch, bool cross, bool stick) {
        // (crouch_pad)
        const bool own = state != Boots && state != Bump, jumping = state == Jump || state == Long || state == High;
        Now n = crouching(state == Run || (stick && state != Crouch), crouch, cross);
        n.rising = low();
        n.leap = state == Jump && from != Boots && ticks < 6 && (!aside || ticks == 0);
        n.boots = count > 1 && (!jumping || low());
        n.landing = count > 1 && jumping && lands(ticks + 1);
        RunCrouch::R1 r1 = RunCrouch::R1::Pass;
        if (own) r1 = run.step(n);
        else run.pass(crouch, cross, true, state == Bump);
        BootsTap t;
        t.fresh = run.fresh(), t.spent = run.spent(), t.hidden = t.fresh && r1 == RunCrouch::R1::Hide, t.leap = r1 == RunCrouch::R1::Press;
        const bool down = r1 == RunCrouch::R1::Press || (r1 == RunCrouch::R1::Pass && crouch);
        const bool pressed = down && !r1_was, x_pressed = cross && !x_was;
        t.shown = pressed;
        r1_was = down, x_was = cross;
        r1_ago = pressed ? 0 : r1_ago + 1, x_ago = x_pressed ? 0 : x_ago + 1;
        ++ticks;
        const bool ground = state == Stand || state == Run || state == Crouch || low() || (flat && lands(ticks));
        // (his update: the boots, then the decider)
        const int left = count;
        count = t.before(count);
        if (count > 0) --count;
        if (state != Boots && count > 0 && pressed && ground) go(Boots);
        else switch (state) {
            case Stand: case Run:
                if (x_ago < 9) go(Jump), x_ago = 100;
                else if (down) go(Crouch);
                else if (stick != (state == Run)) go(stick ? Run : Stand);
                break;
            case Crouch:
                if (x_ago < 9) go(High), x_ago = 100;
                else if (ticks >= 12 && !down) go(Stand);
                break;
            case Jump:
                if (ticks < 7 && r1_ago < 2 && stick && !aside) go(Long);
                else if (lands(ticks)) go(down ? Crouch : stick ? Run : Stand);
                break;
            case Long: case High:
                if (lands(ticks)) go(down ? Crouch : stick ? Run : Stand);
                break;
            case Boots:
                if (x_ago < 9) go(Jump), x_ago = 100;
                else if (!down && ticks >= 0x3D) go(Stand);
                break;
            case Bump:
                if (ticks > 36) go(Stand);
                break;
        }
        if (pressed) count = 30;
        count = t.after(left, count, 30);
        if (ticks < 0) ticks = 0;
    }
};

void crouch_model_tests() {
    // Crouch held and Jump mashed on the run, at every cadence: a long jump every time, never the boots.
    // (Strafing to a side every jump stays the strafing jump, and it is still never the boots.)
    for (int way = 0; way < 2; ++way)
    for (int on = 1; on <= 12; ++on) {
        for (int off = 1; off <= 40; ++off) {
            Model m;
            m.aside = way == 1;
            for (int i = 0; i < 20; ++i) m.tick(false, false, true);
            for (int i = 0; i < 8; ++i) m.tick(true, false, true);
            int jumps = 0, longs = 0;
            for (int i = 0; i < 400; ++i) {
                const Model::State was = m.state;
                m.tick(true, i % (on + off) < on, true);
                if (m.state == was) continue;
                jumps += m.state == Model::Jump, longs += m.state == Model::Long;
                check(m.state != Model::Boots, "crouch held, Jump mashed: never the Charge Boots");
                check(m.state != Model::Crouch, "crouch held, Jump mashed on the run: never a crouch");
            }
            check(jumps > 0 && (way == 1 ? longs == 0 : longs >= jumps - 1), "crouch held, Jump mashed on the run: every jump a long one, a strafing one to a side");
        }
    }
    // Two taps on the run or standing, the second held: the boots at every gap the game takes.
    for (const bool stick : {false, true}) {
        for (int first = 1; first <= 10; ++first) {
            for (int gap = 1; gap <= 40; ++gap) {
                Model m;
                for (int i = 0; i < 20; ++i) m.tick(false, false, stick);
                for (int i = 0; i < first; ++i) m.tick(true, false, stick);
                check(!stick || m.state == Model::Run, "one tap on the run: he runs on");
                for (int i = 0; i < gap; ++i) m.tick(false, false, stick);
                m.tick(true, false, stick);
                check((m.state == Model::Boots) == (first + gap < 30), "two taps: the Charge Boots within the game's own time, not past it");
            }
        }
    }
    // Two taps on the run, the first in a jump, the second on any tick about its landing: never crouched with the stick
    // pushed, where the ground holds him and where it falls away (cls-3835 17/3); the boots for one in the landing's own
    // tick, a tick later; none for one before it, held back in the air as he lands.
    for (const bool flat : {true, false}) {
        for (int first = 6; first <= 20; ++first) {
            for (int second = -6; second <= 6; ++second) {
                Model m;
                m.flat = flat;
                for (int i = 0; i < 20; ++i) m.tick(false, false, true);
                m.tick(false, true, true);  // (the jump: it lands 41 ticks on)
                int at = 1, boots = -1;
                bool crouched = false;
                for (; at <= 70; ++at) {
                    const int t = at - 41;  // (the landing's tick 0)
                    const bool crouch = (t >= -first && t < -first + 2) || (t >= second && t < second + 3);
                    const Model::State was = m.state;
                    m.tick(crouch, false, true);
                    crouched = crouched || m.state == Model::Crouch;
                    if (m.state == Model::Boots && was != Model::Boots && boots < 0) boots = t;
                }
                check(!crouched, "a tap as he lands, the stick pushed: never a crouch");
                if (second >= 0 && first + second < 29) check(boots == std::max(second, 1), "a tap as he lands: the boots, a tick later for the landing's own");
                if (second < 0 && second + 3 <= 0) check(boots < 0, "a tap before he lands, let go: no boots");
            }
        }
    }
    // Crouch, Jump and Crouch about the end of a bump into a wall: never the boots; without the Jump they start.
    for (int at = 20; at <= 45; ++at) {
        for (int held = 1; held <= 8; ++held) {
            for (int jump = held; jump <= 14; ++jump) {
                for (int again = 1; again <= 14; ++again) {
                    for (const bool with : {true, false}) {
                        Model m;
                        for (int i = 0; i < 20; ++i) m.tick(false, false, false);
                        m.go(Model::Bump);
                        int jumps = 0, boots = 0;
                        for (int i = 0; i < 90; ++i) {
                            const Model::State was = m.state;
                            const int t = i - at;
                            m.tick((t >= 0 && t < held) || (t >= jump + again && t < jump + again + 3), with && t >= jump && t < jump + 3, false);
                            if (m.state == was) continue;
                            jumps += m.state == Model::Jump || m.state == Model::High, boots += m.state == Model::Boots;
                        }
                        if (with) check(jumps == 0 || boots == 0, "a bump: Crouch, Jump and Crouch at its end jump, and start no boots");
                        else if (at + jump + again > 40) check(boots == (jump + again < 30 ? 1 : 0), "a bump: two taps of Crouch past its end start them");
                    }
                }
            }
        }
    }
    // Fingers at random: the boots only ever start of two presses of Crouch within the game's time, the
    // first with no jump; never a crouch on the run; without Crouch no long jump.
    std::uint32_t seed = 1;
    const auto roll = [&](int n) {
        seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
        return static_cast<int>(seed % static_cast<std::uint32_t>(n));
    };
    int boots = 0, longs = 0;
    for (int run = 0; run < 2000; ++run) {
        Model m;
        m.aside = roll(3) == 0;
        bool crouch = false, cross = false, stick = roll(2) != 0;
        int crouch_for = roll(40), cross_for = roll(40), stick_for = 30 + roll(200);
        int press = -100, press_before = -100;
        bool jumped = false, jumped_before = false;  // a jump came with that press (while held, or a moment after)
        for (int i = 0; i < 600; ++i) {
            const bool crouch_was = crouch, cross_was = cross;
            if (--crouch_for <= 0) crouch = !crouch, crouch_for = 1 + roll(roll(3) == 0 ? 80 : 12);
            if (--cross_for <= 0) cross = !cross, cross_for = 1 + roll(roll(3) == 0 ? 60 : 12);
            if (--stick_for <= 0) stick = !stick, stick_for = 10 + roll(200);
            if (crouch && !crouch_was) press_before = press, jumped_before = jumped, press = i, jumped = false;
            if (cross && !cross_was && (crouch || i - press < RunCrouch::kWith)) jumped = true;
            if ((m.state == Model::Boots || m.state == Model::Run) && roll(m.state == Model::Boots ? 25 : 400) == 0) m.go(Model::Bump);
            const Model::State was = m.state;
            const bool landing = m.lands(m.ticks + 1);  // (on flat ground the game's boots out of the landing's own tick)
            m.tick(crouch, cross, stick);
            if (m.state == was) continue;
            if (m.state == Model::Boots) {
                ++boots;
                check((was != Model::Jump && was != Model::High && was != Model::Long) || landing, "random fingers: Crouch pressed as he jumps is the jump's, never the boots'");
                check((press == i || (press == i - 1 && crouch)) && i - press_before < 30, "random fingers: the boots start on a second press of Crouch, in time");
                check(!jumped_before && (!jumped || was != Model::Run), "random fingers: and neither of them with a jump");
            } else if (m.state == Model::Long) {
                ++longs;
                check(crouch || i - press <= RunCrouch::kWith + 1, "random fingers: no long jump without Crouch");
            } else if (m.state == Model::Crouch) {
                check(was != Model::Run || !stick, "random fingers: never crouched on the run");
                check((was != Model::Jump && was != Model::Long && was != Model::High) || !stick, "random fingers: nor as he lands with the stick pushed");
            }
        }
    }
    check(boots > 100 && longs > 100, "random fingers: both came of it");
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
    // The player's shoulders are up for the game, whatever is held (one held on as the bot blows up is no
    // aim of the game's); a shoulder another mod takes is left as it is.
    for (const bool tank : {false, true}) {
        Report all = report(kL1 | kL2 | kR1 | kR2);
        remote_bot(all.data(), kFullReport, c, tank);
        check(!down(all, kL1) && !down(all, kL2) && !down(all, kR1) && !down(all, kR2), "bot: the game sees no shoulder held");
        check(all[kL1Pressure] == 0 && all[kL2Pressure] == 0 && all[kR1Pressure] == 0 && all[kR2Pressure] == 0, "bot: nor its pressure");
        Config taken;
        taken.passed = 1u << kShoulderL1;
        Report theirs = report(kL1);
        remote_bot(theirs.data(), kFullReport, taken, tank);
        check(down(theirs, kL1) && !down(theirs, kCircle), "bot: another mod's shoulder left alone");
    }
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
    one_press_tests();
    run_crouch_tests();
    crouch_model_tests();
    strafe_jump_tests();
    dpad_tests();
    scope_tests();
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
    {   // A turret: only Fire, on Circle; the mod's shoulders up, the face buttons untouched.
        Report r = report(kR2);
        fire_only(r.data(), kFullReport, defaults);
        check(down(r, kCircle) && r[kCirclePressure] == 180 && !down(r, kR2) && r[kR2Pressure] == 0, "turret: R2 Fire pulls Circle, R2 up");
        Report j = report(kL1 | kSquare);
        fire_only(j.data(), kFullReport, defaults);
        check(!down(j, kCross) && !down(j, kL1) && down(j, kSquare), "turret: Jump presses nothing, Square is the game's");
        Report q = report();
        fire_only(q.data(), kFullReport, defaults);
        check(!down(q, kCircle), "turret: nothing held, nothing pressed");
    }
    {   // The Visibomb Gun's missile: Fire sets it off (Circle), Jump speeds it up (Cross), no shoulder the game's.
        Config c = defaults;
        c.actions[kShoulderR1] = Action::Fire;
        c.actions[kShoulderR2] = Action::Crouch;
        Report r = report(kR1 | kL1);
        fire_only(r.data(), kFullReport, c, true);
        check(down(r, kCircle) && down(r, kCross) && r[kCrossPressure] != 0 && !down(r, kR1) && !down(r, kL1), "missile: Fire on R1 and Jump on L1 are Circle and Cross alone");
        Report q = report(kR2);
        fire_only(q.data(), kFullReport, c, true);
        check(!down(q, kR2) && !down(q, kR1) && !down(q, kCircle) && !down(q, kCross), "missile: Crouch presses nothing");
        c.passed = 1u << kShoulderR2;
        Report p = report(kR2);
        fire_only(p.data(), kFullReport, c, true);
        check(down(p, kR2), "missile: a shoulder another mod takes is left");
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
        // With no lock on, the player's own Strafe button is held there as the game has it.
        Config c = defaults;
        c.actions[kShoulderR2] = Action::HoldStrafe;
        r = run(kR2, c, Gate::Busy);
        check(!down(r, kL2) && !down(r, kR2), "swinging, lock on: Strafe held (runs free) strafes nothing");
        c.lock_strafe = false;
        r = run(kR2, c, Gate::Busy);
        check(down(r, kL2) && r[kL2Pressure] == 0xFF && !down(r, kR2) && r[kR2Pressure] == 0, "swinging, no lock: Strafe held is the game's");
        r = run(0, c, Gate::Busy);
        check(!down(r, kL2), "swinging, no lock: nothing held, nothing strafes");
        c.actions[kShoulderR2] = Action::ToggleStrafe;
        Latches latches;
        Report on = report(kR2), off = report();
        check(rewrite(on.data(), kFullReport, c, Gate::Active, &latches).strafe, "no lock, Toggle Strafe pressed: on");
        check(!rewrite(off.data(), kFullReport, c, Gate::Busy, &latches).strafe && down(off, kL2), "... and stays the game's into a swing");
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
    {   // A menu's own buttons in play: the others go on.
        Report r = report(kTriangle | kL1 | kL2);
        const Outcome o = rewrite(r.data(), kFullReport, defaults, Gate::Active);
        check(down(r, kTriangle) && down(r, kCross) && down(r, kL1) && o.jump && o.aim, "a weapon swap with Jump and Aim held: all three");
        r = report(kL1 | kR2, kStart);
        rewrite(r.data(), kFullReport, defaults, Gate::Active);
        check(down(r, kCross) && down(r, kCircle) && !down(r, kL1) && !down(r, kR2), "Start with Jump and Fire held: both");
    }
    {   // Toggle Aim: off across a scene, on across a menu over play.
        Config c = defaults;
        c.actions[kShoulderL2] = Action::ToggleAim;
        for (const bool menu : {false, true}) {
            Latches latches;
            const auto step = [&](std::uint8_t high, Gate gate) {
                Report r = report(high);
                rewrite(r.data(), kFullReport, c, gate, &latches);
                return r;
            };
            step(0, Gate::Active);
            step(kL2, Gate::Active);
            check(down(step(0, Gate::Active), kL1), "Toggle Aim: on");
            latches.keeps_aim = menu;
            step(kTriangle, Gate::Off);
            latches.keeps_aim = false;
            check(down(step(0, Gate::Active), kL1) == menu, menu ? "Toggle Aim: on past a menu" : "Toggle Aim: off past a scene");
        }
        {   // Its button in a menu: held through or pressed in it no press, pressed as play goes on one.
            Latches latches;
            const auto step = [&](std::uint8_t high, Gate gate) {
                Report r = report(high);
                rewrite(r.data(), kFullReport, c, gate, &latches);
                return down(r, kL1);
            };
            step(0, Gate::Active);
            step(kL2, Gate::Off);
            check(!step(kL2, Gate::Active) && !step(kL2, Gate::Active), "Toggle Aim: pressed in a menu and held out of it: no press");
            step(0, Gate::Active);
            step(0, Gate::Off);
            check(step(kL2, Gate::Active), "Toggle Aim: pressed on the first report after a menu: a press");
            latches.keeps_aim = true;
            step(kL2, Gate::Off);
            check(step(kL2, Gate::Active) && step(0, Gate::Active), "Toggle Aim: held on through a menu: the same press");
            step(0, Gate::Off);
            check(step(0, Gate::Active) && !step(kL2, Gate::Active), "Toggle Aim: the next one is off");
        }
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
