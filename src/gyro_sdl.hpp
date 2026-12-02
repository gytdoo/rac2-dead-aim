// SPDX-License-Identifier: GPL-3.0-or-later
// The controller's gyro, read by an SDL of the mod's own beside OpenRAC's (gyro_sdl.cpp): the same
// controllers on Windows, macOS and Linux, through OpenRAC's own filter (gyro_aim.hpp).
#pragma once

#include "gyro_aim.hpp"

#include <memory>
#include <string>
#include <vector>

namespace gyro {

class SdlReader {
public:
    SdlReader();
    ~SdlReader();

    // The turn since the last call (yaw > 0 left, pitch > 0 up, radians, the sensitivity in it);
    // false while no controller sends motion. The first call starts the reader's thread.
    bool poll(const GyroOptions& options, float& yaw, float& pitch);
    // No gyro wanted: the controllers stay open (closing one sends it commands), unheeded.
    void rest();
    // The game ends.
    void stop();

    // What there is to log since the last call.
    std::vector<std::string> news();

private:
    struct Inside;
    std::unique_ptr<Inside> in_;
};

}  // namespace gyro
