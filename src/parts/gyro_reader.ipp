// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the controller's
// gyro, read by the mod beside the game (gyro_sdl.cpp).

// ---------------------------------------------------------------------------------------------
// The gyro (a controller's, read beside the game)
// ---------------------------------------------------------------------------------------------
//
// OpenRAC gives mods no gyro, and drops its own while the right stick is pushed. The mod reads the
// controller itself, with the same SDL and the same filter as OpenRAC: it serves OpenRAC's gyro
// settings on the boom (which throws OpenRAC's own turn away), and the mod's own gyro on older
// OpenRAC builds. Not on Android, where an app's SDL needs its Java side: port_look.ipp there.

#if DEAD_AIM_GYRO_READER
gyro::SdlReader g_gyro;
#endif

// The turn since the last tick (yaw > 0 left, pitch > 0 up, radians, the sensitivity in it); false
// while no controller sends motion, or none is wanted.
// The right stick of the controller the reader has open (in use; one with a gyro), -1..1 (x right,
// y down), as the thumb holds it, whatever is on the report: false with none.
bool reader_right_stick(float& x, float& y) {
    x = y = 0.0f;
#if DEAD_AIM_GYRO_READER && !defined(DEAD_AIM_TEST_NO_READER)
    return g_gyro.right_stick(x, y);
#else
    return false;
#endif
}

bool gyro_poll(const openrac::Mod& mod, const gyro::GyroOptions& options, float& yaw, float& pitch) {
    yaw = pitch = 0.0f;
#if DEAD_AIM_GYRO_READER && !defined(DEAD_AIM_TEST_NO_READER)
    if (!options.enabled) {
        g_gyro.rest();
        return false;
    }
    const bool motion = g_gyro.poll(options, yaw, pitch);
    for (const std::string& line : g_gyro.news()) mod.info(line);
    return motion;
#else
    (void)mod, (void)options;
    return false;
#endif
}
