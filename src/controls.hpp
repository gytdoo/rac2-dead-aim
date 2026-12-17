// SPDX-License-Identifier: GPL-3.0-or-later
// The controller side of Dead Aim, free of the game so it can be tested on its own.
//
// Each shoulder (L1, L2, R1, R2) and L3 is given an action, which the mod reports as the game's own
// button for it: Jump as Cross, Fire as Circle, Wrench as Square, Aim as L1, Crouch as R1, Quick
// Select as Triangle, and strafing as L2 (Wrench Throw presses none: the caller throws).
//
// Going Commando strafes while L2 or R2 is held: the hero's update tests the pad's held word
// against 3 (L2 | R2) and keeps his strafe timer (hero +0x1454) up while it is (rac2-decomp
// src/levels/shared/L18_002C4000.c, UpdateHeroInputAndHistory). So the mod drives strafing by
// what it reports for L2, and the game's own code does the rest (the strafe flips included). It
// never reports R2, so never L2 and R2 together: the few things that want both shoulders at once
// (a wrench target lock, a wrench equip chord) stay out of the way.
//
// In play L1 aims and R1 crouches (from idle the decider, src/levels/shared/L00_002CB3A8-decider.c,
// takes L1 held to state 1, left when L1 comes up, and R1 to state 4; checked by playing).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace strafe {

// The pad report as the console's pad library gives it: two button bytes (a bit clear while its
// button is held), the right stick's x and y, the left stick's x and y (0x80 at rest), then the
// buttons' pressures (0 to 255) in the order Right, Left, Up, Down, Triangle, Circle, Cross,
// Square, L1, R1, L2, R2. A digital pad's report stops after the buttons.
constexpr int kButtonsLow = 0;   // Select, L3, R3, Start, Up, Right, Down, Left
constexpr int kButtonsHigh = 1;  // L2, R2, L1, R1, Triangle, Circle, Cross, Square
constexpr int kLeftStickX = 4;
constexpr int kLeftStickY = 5;
constexpr int kFullReport = 18;

// Bits of kButtonsLow.
constexpr std::uint8_t kL3 = 0x02;  // the left stick pressed in (Going Commando does nothing with it)
constexpr std::uint8_t kStart = 0x08;
constexpr std::uint8_t kUp = 0x10;
constexpr std::uint8_t kRight = 0x20;
constexpr std::uint8_t kDown = 0x40;
constexpr std::uint8_t kLeft = 0x80;
constexpr int kRightPressure = 6, kLeftPressure = 7, kUpPressure = 8, kDownPressure = 9;

// Bits of kButtonsHigh.
constexpr std::uint8_t kL2 = 0x01;
constexpr std::uint8_t kR2 = 0x02;
constexpr std::uint8_t kL1 = 0x04;
constexpr std::uint8_t kR1 = 0x08;
constexpr std::uint8_t kTriangle = 0x10;
constexpr std::uint8_t kCircle = 0x20;
constexpr std::uint8_t kCross = 0x40;
constexpr std::uint8_t kSquare = 0x80;

// Pressure bytes.
constexpr int kTrianglePressure = 10;
constexpr int kCirclePressure = 11;
constexpr int kCrossPressure = 12;
constexpr int kSquarePressure = 13;
constexpr int kL1Pressure = 14;
constexpr int kR1Pressure = 15;
constexpr int kL2Pressure = 16;
constexpr int kR2Pressure = 17;

// What a shoulder does. The values are the manifest's choices, in this order. None is L3's only: a
// shoulder always does something.
// Hold: while the button is held (Hold to Strafe turns Lock Strafe the other way, Hold to Aim aims). Toggle: a
// press switches it on, the next off. Each Hold beside its Toggle, the menu's order.
// Throw: the wrench thrown, as Crouch + Square would (the mod's toss, or with Wrench/Crouch on Going
// Commando the game's own throw: the caller's, crouch.ipp); it presses no game button itself.
enum class Action : std::uint8_t { HoldStrafe = 0, ToggleStrafe, Jump, Fire, Crouch, Aim, ToggleAim, Wrench, Throw, QuickSelect, None };
constexpr int kActionCount = 11;

struct ActionInfo {
    const char* value;  // the manifest's value
    const char* name;   // the manifest's name (the menu capitalizes each word)
};

// Each action is the game's own button (Jump Cross, Fire Circle, Crouch R1, Aim L1), named for what
// it does most of the time: what it does anywhere else (swimming, ...) is the game's, as for that
// button.
constexpr std::array<ActionInfo, kActionCount> kActions{{
    {"strafe", "Hold to strafe"},
    {"strafe_latch", "Toggle strafe"},
    {"jump", "Jump"},
    {"fire", "Fire"},
    {"crouch", "Crouch"},
    {"aim", "Hold to aim"},
    {"aim_latch", "Toggle aim"},
    {"wrench", "Wrench"},
    {"throw", "Wrench throw"},
    {"quick_select", "Quick select"},
    {"none", "Nothing"},
}};

constexpr const char* action_value(Action a) { return kActions[static_cast<int>(a)].value; }
constexpr const char* action_name(Action a) { return kActions[static_cast<int>(a)].name; }

inline Action action_from_value(std::string_view value) {
    for (int i = 0; i < kActionCount; ++i) {
        if (value == kActions[i].value) {
            return static_cast<Action>(i);
        }
    }
    return Action::HoldStrafe;
}

// The four shoulders, in the menu's order.
enum Shoulder { kShoulderL1 = 0, kShoulderL2, kShoulderR1, kShoulderR2, kShoulderCount };

struct ShoulderInfo {
    const char* key;  // the manifest's setting
    const char* name;
    std::uint8_t bit;
    int pressure;
};

constexpr std::array<ShoulderInfo, kShoulderCount> kShoulderInfo{{
    {"l1", "L1", kL1, kL1Pressure},
    {"l2", "L2", kL2, kL2Pressure},
    {"r1", "R1", kR1, kR1Pressure},
    {"r2", "R2", kR2, kR2Pressure},
}};

struct Config {
    // Strafe on foot without holding anything; a Toggle strafe shoulder held then runs free.
    bool lock_strafe = true;
    std::array<Action, kShoulderCount> actions{Action::Jump, Action::Aim, Action::Crouch, Action::Fire};
    // Shoulders another mod takes (1 << Shoulder each): left as the player presses them, no action.
    std::uint8_t passed = 0;
    // L3 (the left stick pressed in), free in the game: an action of its own, Wrench Throw by default.
    Action l3 = Action::Throw;
    // The game's buttons the actions press, for a body other than Ratchet's (the Hypnomatic's
    // robot): Fire and Wrench may swap, and Crouch may press the wrench's button (the robot's
    // Hypnomatic beam).
    std::uint8_t fire_button = kCircle;
    std::uint8_t wrench_button = kSquare;
    bool crouch_is_wrench = false;
    // Aim presses the game's L1 (its look). The Hypnomatic's robot's does not: the game's look stands
    // it still and takes the camera, so its Aim is the mod's own (camera.ipp zooms in).
    bool aim_to_game = true;
    // The face buttons Circle and Square swapped (the robot: its shot on Circle and its beam on
    // Square, as Ratchet's fire and wrench sit).
    bool swap_circle_square = false;

    // Whether any of the mod's inputs is set to `action` (a shoulder another mod takes is not the mod's).
    bool has(Action action) const {
        for (int i = 0; i < kShoulderCount; ++i) {
            if ((passed & (1u << i)) == 0 && actions[i] == action) return true;
        }
        return l3 == action;
    }
};

// The pressure byte of a face button.
constexpr int pressure_of(std::uint8_t button) {
    return button == kCircle ? kCirclePressure : button == kCross ? kCrossPressure : button == kTriangle ? kTrianglePressure : kSquarePressure;
}

// Where the shoulders stand this report.
enum class Gate {
    // Not the hero's to play (menus, scenes, vehicles, the ship, Clank): the pad goes raw.
    Off,
    // The hero in play in a state off foot (the Swingshot's swing, ...): the shoulders do what
    // they are set to, but nothing strafes for him (a Strafe button held with no lock on is still held).
    Busy,
    // On foot: the shoulders do what they are set to, and the strafe is the mod's.
    Active,
};

// The on/off actions' state, kept by the caller between reports: each switch, and which of its
// inputs were held last time (a press is caught once).
struct Latches {
    static constexpr std::uint32_t kAllHeld = 0xFFFFFFFFu;
    bool strafe = false;
    bool aim = false;
    // The inputs (bits: the shoulders, L3) held last report, one that was not the hero's (Gate::Off) too: one
    // held through a menu, or pressed in it and still down when play is back, is no new press.
    std::uint32_t held = 0;
    // Let go of the aim (a scene, the ship): it is not held across them, but for a menu over play and the
    // weapon wheel (`keeps_aim`, the caller's: the reports they have), where an aim held down goes on as well.
    bool keeps_aim = false;
    void release_aim() { aim = aim && keeps_aim; }
};

// What the mod made of one report: the strafe and the aim for the caller, all of it for the tests.
struct Outcome {
    bool strafe = false;
    bool jump = false;
    bool fire = false;
    bool crouch = false;
    bool aim = false;
    bool wrench = false;
    bool throw_wrench = false;  // a Throw input held (crouch.ipp throws on its press)
    bool quick_select = false;  // a Quick select input held (the game's Triangle)
    bool strafe_asked = false;  // a Strafe input of the player's own held, or Toggle strafe switched on
};

inline bool held(std::uint8_t byte, std::uint8_t bit) { return (byte & bit) == 0; }

// The inputs of a report that are down (Latches::held).
inline std::uint32_t inputs_held(const std::uint8_t* report, int size) {
    if (report == nullptr || size < 2) return Latches::kAllHeld;  // (no telling: none is a press)
    std::uint32_t down = held(report[kButtonsLow], kL3) ? 1u << kShoulderCount : 0u;
    for (int i = 0; i < kShoulderCount; ++i) {
        if (held(report[kButtonsHigh], kShoulderInfo[i].bit)) down |= 1u << i;
    }
    return down;
}

// Rewrites the shoulders of one report for `gate` (OpenRAC's keyboard and mouse bind their keys and
// buttons to the pad's buttons, so they come in the report).
inline Outcome rewrite(std::uint8_t* report, int size, const Config& config, Gate gate, Latches* latches = nullptr) {
    Outcome out;
    if (report == nullptr || size < 2 || gate == Gate::Off) {
        if (latches != nullptr) {
            latches->release_aim();
            latches->held = inputs_held(report, size);
        }
        return out;
    }
    if (config.swap_circle_square) {
        const std::uint8_t b = report[kButtonsHigh];
        const bool circle = (b & kCircle) == 0, square = (b & kSquare) == 0;
        report[kButtonsHigh] = static_cast<std::uint8_t>((b | kCircle | kSquare) & ~((circle ? kSquare : 0) | (square ? kCircle : 0)));
        if (size >= kFullReport) std::swap(report[kCirclePressure], report[kSquarePressure]);
    }
    const std::uint8_t high = report[kButtonsHigh];
    const bool full = size >= kFullReport;

    // Each held shoulder's action, with the strongest pressure behind each output button.
    bool toggle = false;
    std::uint8_t jump = 0, fire = 0, crouch = 0, aim = 0, wrench = 0;
    std::uint32_t held_now = 0;
    // `input` the held input's bit (for the on/off actions' presses).
    const auto take = [&](Action action, std::uint8_t pressure, std::uint32_t input = 0) {
        held_now |= input;
        const bool pressed = latches != nullptr && input != 0 && (latches->held & input) == 0;
        switch (action) {
            case Action::ToggleStrafe:
                if (pressed) latches->strafe = !latches->strafe;
                break;
            case Action::ToggleAim:
                if (pressed) latches->aim = !latches->aim;
                break;
            case Action::HoldStrafe: toggle = true; break;
            case Action::Jump: out.jump = true; jump = std::max(jump, pressure); break;
            case Action::Fire: out.fire = true; fire = std::max(fire, pressure); break;
            case Action::Crouch:
                if (config.crouch_is_wrench) {
                    out.wrench = true;
                    wrench = std::max(wrench, pressure);
                } else {
                    out.crouch = true;
                    crouch = std::max(crouch, pressure);
                }
                break;
            case Action::Aim: out.aim = true; aim = std::max(aim, pressure); break;
            case Action::Wrench: out.wrench = true; wrench = std::max(wrench, pressure); break;
            case Action::Throw: out.throw_wrench = true; break;
            case Action::QuickSelect: out.quick_select = true; break;
            case Action::None: break;
        }
    };
    for (int i = 0; i < kShoulderCount; ++i) {
        const ShoulderInfo& s = kShoulderInfo[i];
        if ((config.passed & (1u << i)) == 0 && held(high, s.bit)) {
            take(config.actions[i], full ? std::max<std::uint8_t>(report[s.pressure], 1) : 0xFF, 1u << i);
        }
    }
    if (config.l3 != Action::None && held(report[kButtonsLow], kL3)) {
        take(config.l3, 0xFF, 1u << kShoulderCount);
        report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kL3);  // the mod's: the game sees it up
    }
    if (latches != nullptr) {
        latches->held = held_now;
        // A switch with no input set to it any longer (the buttons changed while it was on) is off:
        // nothing could switch it back.
        if (!config.has(Action::ToggleStrafe)) latches->strafe = false;
        if (!config.has(Action::ToggleAim)) latches->aim = false;
        if (latches->strafe) toggle = !toggle;  // switched on: as Toggle strafe held
        if (latches->aim) {
            out.aim = true;
            aim = 0xFF;
        }
    }
    out.strafe_asked = toggle;
    out.strafe = gate == Gate::Active && config.lock_strafe != toggle;
    // Off foot nothing strafes for him; but with no lock on, a Strafe button the player holds is the
    // game's own, which a swing, a glide or the boots' dash has as well (the camera follows him by it).
    const bool own_strafe = gate == Gate::Busy && !config.lock_strafe && toggle;

    // The shoulders are the mod's now (but those another mod takes, left as they are): all up, then
    // the ones its actions press.
    std::uint8_t mine = 0;
    for (int i = 0; i < kShoulderCount; ++i) {
        if ((config.passed & (1u << i)) == 0) mine = static_cast<std::uint8_t>(mine | kShoulderInfo[i].bit);
    }
    std::uint8_t buttons = static_cast<std::uint8_t>(high | mine);
    if (full) {
        for (int i = 0; i < kShoulderCount; ++i) {
            if ((config.passed & (1u << i)) == 0) report[kShoulderInfo[i].pressure] = 0;
        }
    }
    const auto press = [&](bool on, std::uint8_t bit, int pressure_at, std::uint8_t pressure) {
        if (!on) return;
        buttons = static_cast<std::uint8_t>(buttons & ~bit);
        if (full) {
            report[pressure_at] = std::max(report[pressure_at], pressure);
        }
    };
    press(out.strafe || own_strafe, kL2, kL2Pressure, 0xFF);
    press(out.jump, kCross, kCrossPressure, jump);
    press(out.fire, config.fire_button, pressure_of(config.fire_button), fire);
    press(out.crouch, kR1, kR1Pressure, crouch);
    press(out.aim && config.aim_to_game, kL1, kL1Pressure, aim);
    press(out.wrench, config.wrench_button, pressure_of(config.wrench_button), wrench);
    press(out.quick_select, kTriangle, kTrianglePressure, 0xFF);
    report[kButtonsHigh] = buttons;
    return out;
}

// Quick Select kept open: the game shuts its wheel once Triangle is let go, and the buttons are its own
// meanwhile (Gate::Off). The held inputs set to Quick Select press Triangle alone; whether any is held.
inline bool quick_select_only(std::uint8_t* report, int size, const Config& config) {
    if (report == nullptr || size < 2) return false;
    const bool full = size >= kFullReport;
    bool any = false;
    for (int i = 0; i < kShoulderCount; ++i) {
        const ShoulderInfo& s = kShoulderInfo[i];
        if ((config.passed & (1u << i)) != 0 || config.actions[i] != Action::QuickSelect || !held(report[kButtonsHigh], s.bit)) continue;
        any = true;
        report[kButtonsHigh] = static_cast<std::uint8_t>(report[kButtonsHigh] | s.bit);
        if (full) report[s.pressure] = 0;
    }
    if (config.l3 == Action::QuickSelect && held(report[kButtonsLow], kL3)) {
        any = true;
        report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kL3);
    }
    if (!any) return false;
    report[kButtonsHigh] = static_cast<std::uint8_t>(report[kButtonsHigh] & ~kTriangle);
    if (full) report[kTrianglePressure] = 0xFF;
    return true;
}

// A turret's buttons, or the Visibomb Gun's missile's (`missile`): the Fire action on Circle (its trigger; sets the
// missile off), and Jump on Cross, which speeds the missile up. The mod's other inputs are up for the game, which
// reads none of them there: left down, one was the game's own in the tick he had his own body back (Fire on R1: he
// crouched as his missile went off; Jump on L1: its aim). The rest of the report as it is.
inline void fire_only(std::uint8_t* report, int size, const Config& config, bool missile = false) {
    if (report == nullptr || size < 2) return;
    const bool full = size >= kFullReport;
    std::uint8_t fire = 0, jump = 0;  // how far down
    const auto take = [&](Action action, std::uint8_t pressure) {
        if (action == Action::Fire) fire = std::max(fire, pressure);
        else if (action == Action::Jump && missile) jump = std::max(jump, pressure);
    };
    for (int i = 0; i < kShoulderCount; ++i) {
        const ShoulderInfo& s = kShoulderInfo[i];
        if ((config.passed & (1u << i)) != 0) continue;
        if (held(report[kButtonsHigh], s.bit)) take(config.actions[i], full ? std::max<std::uint8_t>(report[s.pressure], 1) : 0xFF);
        report[kButtonsHigh] = static_cast<std::uint8_t>(report[kButtonsHigh] | s.bit);
        if (full) report[s.pressure] = 0;
    }
    if (config.l3 != Action::None && held(report[kButtonsLow], kL3)) {
        take(config.l3, 0xFF);
        report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kL3);
    }
    const auto press = [&](std::uint8_t bit, std::uint8_t pressure) {
        if (pressure == 0) return;
        report[kButtonsHigh] = static_cast<std::uint8_t>(report[kButtonsHigh] & ~bit);
        if (full) report[pressure_of(bit)] = std::max(report[pressure_of(bit)], pressure);
    };
    press(kCircle, fire);
    press(kCross, jump);
}

// Steering a thrown Spiderbot or Tankbot (docs/notes/rac2-robot-and-turret-controls.md): the game's
// Circle blows the bot up (the remote's own button); the Tankbot's handler fires its gun on Square
// and a charged shot on Cross. The player's buttons, for the Tankbot: Fire (and Circle, Fire's own)
// shoots; Crouch, Wrench and Square (the wrench's own) charge the shot (each body's own move on
// them: the robot's beam, the Tankbot's charge); Jump (and Cross), Wrench Throw, Quick Select and
// Triangle (the weapon swap) blow it up. The Spiderbot has nothing else: Fire, Crouch, Wrench and
// those blow it up. Aim presses nothing (it is the mod camera's zoom), nor do the strafe buttons
// (the mod turns the bot itself): returned, held or not.
// Shoulders another mod takes are left alone; the player's own are up for the game, which reads none of
// them for a bot: one held on as the bot blew up was the game's own for a tick (Jump on L1: its aim, the
// camera swung round behind him). The rest of the report as it is. `stale`: the buttons held
// since before the steering began (a jump-throw's Jump), their bits set in the report's two bytes
// (kButtonsHigh, kButtonsLow): they neither shoot nor blow the bot up until pressed again.
struct RemoteHeld {
    bool aim = false;           // Aim (the mod camera's zoom)
    bool hold_strafe = false;   // Hold to strafe held
    bool toggle_strafe = false; // Toggle strafe held (the caller takes its presses)
};
inline RemoteHeld remote_bot(std::uint8_t* report, int size, const Config& config, bool tank,
                             const std::uint8_t (&stale)[2] = {0, 0}) {
    RemoteHeld out;
    if (report == nullptr || size < 2) return out;
    const bool full = size >= kFullReport;
    std::uint8_t high = report[kButtonsHigh];
    const std::uint8_t fresh = static_cast<std::uint8_t>(high | stale[0]);  // (those held before, as if up)
    bool shoot = held(fresh, kCircle), aim = false;
    bool heavy = held(fresh, kSquare);  // Crouch, Wrench and Square: the Tankbot's charged shot
    bool boom = held(fresh, kCross) || held(fresh, kTriangle);  // (Triangle: the weapon swap)
    const auto act = [&](Action a, bool old = false) {
        if (old && a != Action::Aim && a != Action::ToggleAim && a != Action::HoldStrafe && a != Action::ToggleStrafe) return;
        switch (a) {
            case Action::Fire: shoot = true; break;
            case Action::Aim:
            case Action::ToggleAim: aim = true; break;
            case Action::Crouch:
            case Action::Wrench: heavy = true; break;
            case Action::HoldStrafe: out.hold_strafe = true; break;
            case Action::ToggleStrafe: out.toggle_strafe = true; break;
            case Action::Jump:
            case Action::Throw:
            case Action::QuickSelect: boom = true; break;
            default: break;
        }
    };
    for (int i = 0; i < kShoulderCount; ++i) {
        if ((config.passed & (1u << i)) == 0 && held(high, kShoulderInfo[i].bit)) act(config.actions[i], (stale[0] & kShoulderInfo[i].bit) != 0);
    }
    if (config.l3 != Action::None && held(report[kButtonsLow], kL3)) {
        act(config.l3, (stale[1] & kL3) != 0);
        report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kL3);  // the mod's: the game sees it up
    }
    const bool charge = tank && heavy;  // (Aim: the mod camera's zoom, not a button of the bot's)
    if (!tank) {  // no gun: what would shoot blows it up
        boom = boom || shoot || heavy;
        shoot = false;
    }
    // Circle, Square, Cross and Triangle are the mod's now: up (Triangle's weapon wheel shut), then
    // pressed as asked.
    high = static_cast<std::uint8_t>(high | kCircle | kSquare | kCross | kTriangle);
    for (int i = 0; i < kShoulderCount; ++i) {
        if ((config.passed & (1u << i)) != 0) continue;
        high = static_cast<std::uint8_t>(high | kShoulderInfo[i].bit);
        if (full) report[kShoulderInfo[i].pressure] = 0;
    }
    if (shoot) high = static_cast<std::uint8_t>(high & ~kSquare);
    if (charge) high = static_cast<std::uint8_t>(high & ~kCross);
    if (boom) high = static_cast<std::uint8_t>(high & ~kCircle);
    report[kButtonsHigh] = high;
    if (full) {
        report[pressure_of(kSquare)] = shoot ? 0xFF : 0;
        report[pressure_of(kCross)] = charge ? 0xFF : 0;
        report[pressure_of(kCircle)] = boom ? 0xFF : 0;
    }
    out.aim = aim;
    return out;
}

// What the player means on a row of the mod's menu page. The port steps a choice on Cross, Left
// and Right alike, always forward, and the left stick turns into Left and Right past a third of
// the way; so a stick pushed down a little off straight would step the row it lands on. (The
// same trouble the Cheats mod in openrac-mods works around.)
enum class Intent { Unknown, Choose, Next, Previous, Moving };

inline Intent read_intent(const std::uint8_t* report, int size) {
    if (report == nullptr || size < 2) return Intent::Unknown;
    if (held(report[kButtonsHigh], kCross)) return Intent::Choose;
    if (held(report[kButtonsLow], kRight)) return Intent::Next;
    if (held(report[kButtonsLow], kLeft)) return Intent::Previous;
    if (size >= 6) {
        const int x = static_cast<int>(report[kLeftStickX]) - 0x80;
        const int y = static_cast<int>(report[kLeftStickY]) - 0x80;
        const int dead = 0x80 / 3;
        if (std::abs(y) >= std::abs(x) && std::abs(y) > dead) return Intent::Moving;
        if (x > dead) return Intent::Next;
        if (x < -dead) return Intent::Previous;
    }
    return Intent::Unknown;
}

// The left stick as the d-pad on the mod's pages, which the port moves through and changes by the
// d-pad only (in play its stick past a third turns into Left and Right; on these pages it does
// not): up and down move the cursor, left and right step the choice. A press as the stick goes past
// half way (along its stronger axis), then again after kMenuStickFirst reports and every
// kMenuStickNext while it is held, as the game's own menus repeat. The d-pad held, left to itself.
struct MenuStick {
    std::uint8_t dir = 0;  // the d-pad button it presses (kUp, kDown, kLeft, kRight), 0 none
    int held = 0;          // reports it has been
};
constexpr int kMenuStickFirst = 24, kMenuStickNext = 6;
inline void menu_stick(std::uint8_t* report, int size, MenuStick& m) {
    if (report == nullptr || size < 6) {
        m = MenuStick{};
        return;
    }
    const int x = static_cast<int>(report[kLeftStickX]) - 0x80, y = static_cast<int>(report[kLeftStickY]) - 0x80;
    std::uint8_t dir = 0;
    if (std::abs(y) > 0x40 && std::abs(y) > std::abs(x)) dir = y < 0 ? kUp : kDown;
    else if (std::abs(x) > 0x40 && std::abs(x) >= std::abs(y)) dir = x < 0 ? kLeft : kRight;
    if (dir != m.dir) {
        m.dir = dir;
        m.held = 0;
    } else if (dir != 0) {
        ++m.held;
    }
    const std::uint8_t pad = kUp | kDown | kLeft | kRight;
    if (dir == 0 || (static_cast<std::uint8_t>(~report[kButtonsLow]) & pad) != 0) return;
    if (m.held != 0 && (m.held < kMenuStickFirst || (m.held - kMenuStickFirst) % kMenuStickNext != 0)) return;
    report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] & ~dir);
    if (size >= kFullReport) {
        report[dir == kUp ? kUpPressure : dir == kDown ? kDownPressure : dir == kLeft ? kLeftPressure : kRightPressure] = 0xFF;
    }
}

// A choice's new index for a change the port reports (`said`), the choice now at `current` of
// `count`: the way the player steps it, the port's when the pad does not say, none for the cursor
// moving.
inline std::optional<int> step_choice(Intent intent, int current, int count, int said) {
    if (count <= 0) return std::nullopt;
    switch (intent) {
        case Intent::Moving: return std::nullopt;
        case Intent::Next: return (current + 1) % count;
        case Intent::Previous: return (current + count - 1) % count;
        default: return std::clamp(said, 0, count - 1);
    }
}

// One press of a button, one thing done for it. Pressed while he is busy it waits for him a moment: kWait
// reports (a third of a second) held, kTap let go, as the game keeps its own buttons' presses (Square 15
// polls for its throw). Held on after, it is no new press (a Wrench Throw button held threw again and
// again), nor is one held through a scene.
class OnePress {
public:
    static constexpr int kWait = 20, kTap = 12;

    // `down` the button this report; `seen` false where the report is not his (a scene, a vehicle). True while
    // a press waits to be taken.
    bool step(bool down, bool seen) {
        if (!seen) {
            taken_ = was_ = true;
            return false;
        }
        if (down && !was_) {
            taken_ = false;
            for_ = 0;
        } else if (for_ < kWait) {
            ++for_;
        }
        was_ = down;
        return !taken_ && for_ < (down ? kWait : kTap);
    }
    void take() { taken_ = true; }
    // Another button's press that asks the same: it waits as a tap does.
    void ask() {
        taken_ = false;
        for_ = 0;
    }
    // A report of a menu over play, the game stopped: a press waiting waits on, none of its time gone, and
    // one made there is none.
    void wait(bool down) { was_ = down; }

private:
    bool taken_ = true, was_ = true;
    int for_ = 0;  // reports since it came down
};

// Wrench/Crouch: Deadlocked. Going Commando crouches a running hero the moment R1 comes, and the run
// is lost; Deadlocked never crouches him on the run, so Crouch held there is a modifier: with Jump it
// long jumps from the run, with Square it throws the wrench (here the mod's toss: wrench_toss.hpp), and
// nothing stops him. So while he runs the game's R1 (Crouch) is held back, tapped or held, but for two
// things of the game's that take a press of it:
// - The long jump, which it makes of a running jump when R1 comes down in the jump's first ticks
//   (`leap`). With Crouch held, or tapped a moment before, R1 is pressed for it there, every other
//   report until the jump is a long one or the ticks are past: so every jump off the run is, however
//   Jump is timed (held, mashed, pressed ahead of the landing).
// - The Charge Boots, which start on a second tap (`boots`: the first is counted, BootsTap): that press
//   goes to the game as it is, so they start on the run as they do standing. But for the tick he lands
//   out of a jump (`landing`): there the game takes R1 for the boots only while he stays on the ground
//   that tick, and for the landing's crouch where the ground falls away under him (its item code asks it
//   of the jumps, its decider not: rac2-decomp L00_002C9448-g8.c:372-375, L00_002CB3A8-decider.c), and
//   the run was lost, cls-3835 17/3 on Maktar. That press is held back and given the next report, as a
//   press of its own while Crouch is still down: the boots a tick later, on foot.
// Stopped, R1 is his from then on (a crouch, the high jump, the game's throw).
class RunCrouch {
public:
    static constexpr int kWith = 15;  // reports after Crouch comes down that a jump is still with it

    enum class R1 { Pass, Hide, Press };  // the game's R1 this report: as it is, held back, or pressed

    struct Now {
        bool moving = false;   // running on foot, or in the air with the stick pushed
        bool crouch = false;   // the game's R1 as the player's buttons make it
        bool cross = false;    // the game's Cross
        bool leap = false;     // a jump's first ticks, where a press of R1 makes it the long jump
        bool rising = false;   // a jump still on the ground, whichever it is: Crouch then is the jump's
        bool boots = false;    // a tap of Crouch is counted: another starts the Charge Boots
        bool landing = false;  // ... and he lands out of a jump this tick: another waits a report for them
        bool used = false;     // a throw took Crouch, this report
    };

    R1 step(const Now& n) {
        const bool jump = n.cross && !cross_was_;
        press(n.crouch, n.cross);
        if (later_ && n.crouch) fresh_ = true;  // (the tap held back as he landed, a press now)
        later_ = false;
        if (fresh_) since_ = 0;
        else if (since_ < kWith) ++since_;
        const bool with = n.crouch || since_ < kWith;
        spent_ = (with && (n.used || jump)) || (fresh_ && (n.leap || n.rising));
        if (n.used) since_ = kWith;
        R1 r1 = R1::Pass;
        if (n.leap && with) r1 = shown_ ? R1::Hide : R1::Press;
        else if (n.moving && n.crouch && !(fresh_ && n.boots && !spent_ && !n.cross)) r1 = R1::Hide;
        later_ = r1 == R1::Hide && fresh_ && n.landing && !spent_ && !n.cross;
        shown_ = r1 == R1::Press || (r1 == R1::Pass && n.crouch);
        return r1;
    }

    // A report where R1 is the game's as it is (a scene, a move of its own, the setting off). `his`: the buttons
    // are Ratchet's (a swing, a bump into a wall, the boots): a Crouch that comes down in it is with a Jump just
    // after it as ever. `waits`: a Jump in it is for when it ends, and takes the press there and then.
    void pass(bool crouch, bool cross, bool his = false, bool waits = false) {
        const bool jump = cross && !cross_was_;
        press(crouch, cross);
        later_ = false;
        if (!his) since_ = kWith;
        else if (fresh_) since_ = 0;
        else if (since_ < kWith) ++since_;
        spent_ = waits && jump && (crouch || since_ < kWith);
        shown_ = crouch;
    }

    // A report of a menu over play, the game stopped: a Crouch that came down a moment before it is as fresh
    // after it. `crouch` and `cross` his buttons, `shown` the R1 the menu has.
    void wait(bool crouch, bool cross, bool shown) {
        press(crouch, cross);
        fresh_ = spent_ = false;
        shown_ = shown;
    }

    // Before a step: Crouch or Jump down again after a menu, or a body not his, held all along: no press.
    void held_on(bool crouch, bool cross) {
        if (crouch) {
            if (!crouch_was_) since_ = kWith;
            crouch_was_ = shown_ = true;
        }
        if (cross) cross_was_ = true;
    }

    bool fresh() const { return fresh_; }  // the player's Crouch came down this report
    bool spent() const { return spent_; }  // a throw or a jump took its press: no tap for the boots
    bool later() const { return later_; }  // ... and is held back for the next: no tap counted now

private:
    void press(bool crouch, bool cross) {
        fresh_ = crouch && !crouch_was_;
        crouch_was_ = crouch;
        cross_was_ = cross;
    }
    bool crouch_was_ = false, cross_was_ = false, fresh_ = false, spent_ = false;
    bool later_ = false;  // a second tap held back as he landed, for the next report
    bool shown_ = false;  // R1 down in the last report, as the game saw it
    int since_ = kWith;   // reports since Crouch came down
};

// The game's count of the ticks left for a second tap of Crouch, which starts the Charge Boots: any
// press of R1 it sees sets it, so it is put right about the update that reads it wherever R1 is not the
// player's own Crouch. Only his presses are taps: one the mod makes finds no count and leaves it as it
// was, one held back on the run is counted all the same, one a throw or a jump took is none.
struct BootsTap {
    bool shown = false;   // R1 came down for the game this tick
    bool fresh = false;   // the player's Crouch did
    bool hidden = false;  // ... and was held back
    bool spent = false;   // a throw or a jump took it
    bool leap = false;    // R1 was pressed for the long jump

    // The count as the update is to find it (`left` what it is), and to leave it (`now` what it left).
    int before(int left) const { return shown && (!fresh || spent) ? 0 : left; }
    int after(int left, int now, int window) const {
        if (spent) return 0;
        if (shown && !fresh) return std::max(left - 1, 0);
        return hidden ? window : now;
    }
};

// A stick byte as the game reads it (rac2-decomp game/002B7E28-pad.c:63-79): nothing within 0x30 of
// the middle (0x7F), then a full push 0x4C further; < 0 left or up.
inline float game_stick(std::uint8_t b) {
    const int d = static_cast<int>(b) - 0x7F, a = std::abs(d);
    if (a < 0x30) return 0.0f;
    const float f = std::min(1.0f, static_cast<float>(a - 0x30) / 0x4C);
    return d < 0 ? -f : f;
}
// The byte the game reads as `f` (not 0), or a hair under it; never back in the dead zone.
inline std::uint8_t game_stick_byte(float f) {
    const int a = 0x30 + std::max(1, static_cast<int>(std::floor(std::fabs(f) * 0x4C)));
    return static_cast<std::uint8_t>(f < 0 ? 0x7F - a : 0x7F + a);
}
// How far the stick is pushed, as the hero's code takes it (hero_get_stick_magnitude, rac2-decomp
// L00_002AFBC0.c:783): the larger axis and the length, halved, at most 1.
inline float game_stick_push(float x, float y) {
    return std::min(1.0f, (std::max(std::fabs(x), std::fabs(y)) + std::hypot(x, y)) / 2.0f);
}

// And the left stick's push of a report, the d-pad's with it at rest (a full one: it moves him too).
inline float left_push(const std::uint8_t* report, int size) {
    if (report == nullptr || size <= kLeftStickY) return 0.0f;
    const float push = game_stick_push(game_stick(report[kLeftStickX]), game_stick(report[kLeftStickY]));
    const std::uint8_t pad = kUp | kDown | kLeft | kRight;
    return push == 0.0f && (report[kButtonsLow] & pad) != pad ? 1.0f : push;
}

// Strafe Jump: Deadlocked. Going Commando's jump while strafing, with the stick pushed past 0.9
// sideways or back, is a side flip or back flip (state 0xB: no double jump, no Heli-Pack; rac2-decomp
// L00_002C2DE8.c:290-318, hero_try_start_move_from_buffer); Deadlocked's is always the jump (state 7)
// with its double jump. The game decides on the tick it takes the press, from a Jump held ready a few
// ticks (6 to 9 by state and disc): for that long after Jump comes down, while he strafes on the ground,
// the left stick it reads is kept to kMost, its direction and the axes it pushes kept (the game's
// direction bits, which the crouch flip reads, are as they were). From the next state on (the jump's)
// the whole stick is his again: the jump's drift, the long jump and the double jump read it all.
class StrafeJump {
public:
    static constexpr int kWindow = 9;      // reports a Jump press is held ready for (the longest: walking, USA)
    static constexpr float kMost = 0.85f;  // under the game's 0.9 (its running jump's 0.85 is not strafing's)

    // One report, as it goes to the game (`armed`: the setting on, he strafes, in a state a jump starts
    // from; `carried`: a Jump down again after a menu is one held on, no press). True if the stick was
    // kept under.
    bool step(std::uint8_t* report, int size, bool armed, bool carried = false) {
        const bool cross = size > kButtonsHigh && held(report[kButtonsHigh], kCross);
        if (cross && !cross_was_ && !carried) since_ = 0;
        else if (since_ < kWindow) ++since_;
        cross_was_ = cross;
        if (!armed || since_ >= kWindow || size <= kLeftStickY) return false;
        float x = game_stick(report[kLeftStickX]), y = game_stick(report[kLeftStickY]);
        // The d-pad moves him too, as a full push (the game's direction buttons; it flipped whatever
        // the setting said: reported on 0.4). With the stick at rest, for these reports it is made
        // the stick's push the same way, its buttons let go, and kept under like any other.
        const std::uint8_t pad = kUp | kDown | kLeft | kRight;
        const bool dpad = x == 0.0f && y == 0.0f && (report[kButtonsLow] & pad) != pad;
        if (dpad) {
            x = (held(report[kButtonsLow], kRight) ? 1.0f : 0.0f) - (held(report[kButtonsLow], kLeft) ? 1.0f : 0.0f);
            y = (held(report[kButtonsLow], kDown) ? 1.0f : 0.0f) - (held(report[kButtonsLow], kUp) ? 1.0f : 0.0f);
        }
        if (game_stick_push(x, y) <= kMost) return false;
        if (dpad) {
            report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | pad);
            if (size >= kFullReport) report[kUpPressure] = report[kDownPressure] = report[kLeftPressure] = report[kRightPressure] = 0;
        }
        // (By its length before the game's cap at 1: a diagonal's is past it.)
        const float k = kMost / ((std::max(std::fabs(x), std::fabs(y)) + std::hypot(x, y)) / 2.0f);
        if (x != 0.0f) report[kLeftStickX] = game_stick_byte(x * k);
        if (y != 0.0f) report[kLeftStickY] = game_stick_byte(y * k);
        return true;
    }

    void reset() { *this = StrafeJump{}; }

private:
    int since_ = kWindow;
    bool cross_was_ = false;
};

// Gadgets on the d-pad (the Gadgets setting's D-Pad): each direction a gadget, pressed for it; pressed
// again with that gadget in hand, the weapon or wrench held last comes back (not a gadget before it).
// The directions as kButtonsLow bits, in the order of their gadgets.
constexpr std::uint8_t kDpadWays[4] = {kUp, kRight, kDown, kLeft};
constexpr std::uint8_t kDpadAll = kUp | kRight | kDown | kLeft;

// The item a fresh press asks for: `gadget` (its direction's), or with it in hand or asked for already
// (`now`) the weapon or wrench held last (`last`; `wrench` with none).
inline int dpad_item(int gadget, int now, int last, int wrench) {
    return now == gadget ? (last != 0 ? last : wrench) : gadget;
}

// The d-pad kept from the game: its buttons up, their pressures none.
inline void hide_dpad(std::uint8_t* report, int size) {
    if (report == nullptr || size <= kButtonsLow) return;
    report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kDpadAll);
    if (size >= kFullReport) report[kRightPressure] = report[kLeftPressure] = report[kUpPressure] = report[kDownPressure] = 0;
}

// The d-pad's presses, a report at a time: the directions newly down (one a report: the first of
// kDpadWays, the others kept for the reports after while still held).
class DpadPresses {
public:
    // The index into kDpadWays of a fresh press, or -1. `taken`: the ways something else uses (scope_zoom):
    // no press of theirs, nor later while still held.
    int step(const std::uint8_t* report, int size, std::uint8_t taken = 0) {
        const std::uint8_t down = report != nullptr && size > kButtonsLow ? static_cast<std::uint8_t>(~report[kButtonsLow] & kDpadAll) : 0;
        const std::uint8_t fresh = static_cast<std::uint8_t>(down & ~seen_ & ~taken);
        seen_ = static_cast<std::uint8_t>(down & (seen_ | taken));  // (let go: free to press again)
        for (int i = 0; i < 4; ++i) {
            if (fresh & kDpadWays[i]) {
                seen_ = static_cast<std::uint8_t>(seen_ | kDpadWays[i]);
                return i;
            }
        }
        return -1;
    }
    // Held through what came before (a load, a menu): no press until let go.
    void hold_all(const std::uint8_t* report, int size) {
        seen_ = report != nullptr && size > kButtonsLow ? static_cast<std::uint8_t>(~report[kButtonsLow] & kDpadAll) : 0;
    }

private:
    std::uint8_t seen_ = kDpadAll;  // (held at load is no press)
};

// The rifles' scope, which the game zooms in on R1 and out on R2. Here R2 is no button of the game's (it fires,
// or strafes, as L2), and what had zoomed in stayed in. The d-pad zooms it: Up in, Down out, kept from his walk
// (`dpad`: the two are the scope's); so does R2 where it strafes (`r2_out`), as the game shipped. With R1 down
// (Crouch) the game zooms in itself. `low` the report's first byte as the pad gave it. -1 in, 1 out, 0 neither.
constexpr std::uint8_t kScopeWays = kUp | kDown;
inline int scope_zoom(std::uint8_t* report, int size, std::uint8_t low, bool dpad, bool r2_out) {
    if (report == nullptr || size < 2) return 0;
    const bool up = dpad && held(low, kUp), down = dpad && held(low, kDown);
    if (dpad) {
        report[kButtonsLow] = static_cast<std::uint8_t>(report[kButtonsLow] | kScopeWays);
        if (size >= kFullReport) report[kUpPressure] = report[kDownPressure] = 0;
    }
    if (held(report[kButtonsHigh], kR1)) return 0;
    if (up != down) return up ? -1 : 1;
    return r2_out ? 1 : 0;
}

}  // namespace strafe
