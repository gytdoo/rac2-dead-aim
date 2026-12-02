// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the turn OpenRAC's
// mouse and gyro make, measured off the game's follow camera as OpenRAC turns it.

// OpenRAC's built-in keyboard, mouse and gyro turns the follow camera inside its stick read
// (rac2.camera.follow.read_stick, which the mod wraps): the eye's two offsets (its data +0x160 and
// +0x170) turned about up and tilted alike, by the player's own OpenRAC settings (sensitivity,
// inversion, the gyro's filter, button and when it aims). Modern's boom owns the camera's direction
// and would throw that turn away; here it is read off the offsets instead and the boom turned by it.
// So the mod needs no controller, mouse or setting of its own, on any system OpenRAC runs on.
//
// OpenRAC keeps a tilt of its own and stops it at the game's limit (57 degrees), which the boom goes
// past: each tick it is given level offsets and no locks, and made to let its tilt go after (the
// stick read run again with the camera's tilt lock on, all it wrote put back), so that each tick's
// tilt is measured from level.
struct PortLook {
    float yaw = 0, pitch = 0;  // this tick's turn (> 0 left) and tilt (> 0 up), radians, until taken
    int seen = -10;            // the frame it was last measured
};
PortLook g_port_look;

constexpr gaddr kFollowOffsets = 0x160, kFollowLocks = 0x1D0;
constexpr gaddr kFollowSaved = 0x160, kFollowSavedEnd = 0x1E0;  // the camera's data the stick read writes

template <typename Original>
void port_look_read(Original original, std::uint32_t camera, std::uint32_t turn, std::uint32_t tilt) {
    const auto memory = s.mod->memory();
    const gaddr state = in_ram(camera) ? memory.read<gaddr>(camera + kCamState) : 0;
    if (!openrac_input() || !s.modern || !s.boom_owned || !in_ram(state)) {  // (turn and tilt: the port's own stack, not the game's RAM)
        original(camera, turn, tilt);
        return;
    }
    const V3 up = camera_up(*s.mod, memory);
    const V3 was[2] = {read_v3(memory, state + kFollowOffsets), read_v3(memory, state + kFollowOffsets + 0x10)};
    const V3 across = vec::sub(was[0], vec::mul(up, vec::dot(was[0], up)));
    if (length(across) < 1e-3f) {
        original(camera, turn, tilt);
        return;
    }
    const V3 level = unit(across, {1, 0, 0});
    const std::int32_t locks = memory.read<std::int32_t>(state + kFollowLocks);
    for (gaddr k = 0; k < 2; ++k) write_v3(memory, state + kFollowOffsets + 0x10 * k, vec::mul(level, 4.0f));
    memory.write<std::int32_t>(state + kFollowLocks, locks & ~3);
    original(camera, turn, tilt);
    const V3 now = vec::mul(read_v3(memory, state + kFollowOffsets), 0.25f);
    const V3 flat = vec::sub(now, vec::mul(up, vec::dot(now, up)));
    const V3 side = {up.y * level.z - up.z * level.y, up.z * level.x - up.x * level.z, up.x * level.y - up.y * level.x};
    g_port_look.yaw += std::atan2(vec::dot(flat, side), vec::dot(flat, level));
    g_port_look.pitch -= std::atan2(vec::dot(now, up), length(flat));  // (the eye higher looks down)
    g_port_look.seen = s.frame_no;
    // The offsets as they were (the boom places the eye), and OpenRAC's own tilt let go.
    for (gaddr k = 0; k < 2; ++k) write_v3(memory, state + kFollowOffsets + 0x10 * k, was[k]);
    std::uint32_t saved[(kFollowSavedEnd - kFollowSaved) / 4];
    for (gaddr o = kFollowSaved; o < kFollowSavedEnd; o += 4) saved[(o - kFollowSaved) / 4] = memory.read<std::uint32_t>(state + o);
    const std::uint32_t turn_was = memory.read<std::uint32_t>(turn), tilt_was = memory.read<std::uint32_t>(tilt);
    memory.write<std::int32_t>(state + kFollowLocks, locks | 2);
    original(camera, turn, tilt);
    for (gaddr o = kFollowSaved; o < kFollowSavedEnd; o += 4) memory.write<std::uint32_t>(state + o, saved[(o - kFollowSaved) / 4]);
    memory.write<std::uint32_t>(turn, turn_was);
    memory.write<std::uint32_t>(tilt, tilt_was);
    memory.write<std::int32_t>(state + kFollowLocks, locks);
}
