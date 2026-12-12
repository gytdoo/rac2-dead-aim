// SPDX-License-Identifier: GPL-3.0-or-later
// The controller's gyro, read by an SDL of the mod's own beside OpenRAC's (gyro_sdl.cpp): the same
// controllers on Windows, macOS and Linux, through OpenRAC's own filter (gyro_aim.hpp).
#pragma once

#include "gyro_aim.hpp"

#include <string>
#include <vector>

namespace gyro {

// A controller as the menu's models tell them apart.
enum class PadKind { Other, DualSense, DualShock4, DualShock3, XboxSeries, Xbox360, SwitchPro, SteamController, SteamDeck };

// All of it from the game's thread.
class SdlReader {
public:
    SdlReader();
    // (No destructor: what it holds is never freed. OpenRAC may call a mod while the program ends,
    // after the library's statics would have gone; a thread never stopped ends with the program.)

    // The turn since the last call (yaw > 0 left, pitch > 0 up, radians, the sensitivity in it);
    // false while no controller sends motion. The first call starts the reader's thread.
    bool poll(const GyroOptions& options, float& yaw, float& pitch);
    // No gyro wanted: the controllers stay open (closing one sends it commands), unheeded.
    void rest();
    // The game ends: the thread ended, and nothing starts it again (a call that comes after reads
    // nothing) until start_again.
    void stop();
    // The library loaded (again, were it never taken out of the program between).
    void start_again();

    // What there is to log since the last call.
    std::vector<std::string> news();
    // The controllers this SDL has found (opened or not: by what SDL knows of each from its maker's
    // and product's numbers, Steam Input's pad as the controller behind it), the one in use first,
    // then the latest found. None while the reader has not started (no gyro wanted yet).
    std::vector<PadKind> pads_found();
    // The right stick of the controller in use (-1..1, x right, y down), as its thumb holds it: false
    // with none open (it opens only controllers with a gyro) or the reader not started.
    bool right_stick(float& x, float& y);

private:
    struct Inside;
    Inside* const in_;
    bool stopped_ = false;
};

}  // namespace gyro
