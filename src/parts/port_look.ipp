// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the turn OpenRAC's
// mouse and gyro make, measured off the game's follow camera as OpenRAC turns it.

// OpenRAC's built-in keyboard, mouse and gyro turns the follow camera right after its stick read
// (rac2.camera.follow.read_stick, which the mod wraps) and before the game moves the eye: the eye's
// two offsets (its data: the one wanted +0x160, the eye's own +0x170) turned about up and tilted
// alike, by the player's own OpenRAC settings (sensitivity, inversion, the gyro's filter, button and
// when it aims). Modern's boom owns the camera's direction and would throw that turn away. Its eye
// springs are stilled while it does (hold_springs), so from the stick read to the mod's next frame
// only OpenRAC turns the eye's offset: what it turned by is read there, and the boom turned by it.
//
// OpenRAC keeps a tilt of its own, from the wanted offset's when it takes hold, and stops it at the
// game's limit (57 degrees), which the boom goes past. So the wanted offset (nothing follows it while
// the springs are still) is given to it level, and well before the limit the camera's tilt lock is on
// for one tick: it lets its tilt go, and takes hold from level again.
//
// The game still moves the eye up or down by a hair a tick (a quarter of a degree a second, all told).
// OpenRAC writes the tilt it holds as the camera's target (+0x1C8) each tick, its speed (+0x1CC) 0;
// the game's own easing, from the 0 and 0 the mod leaves there, ends with the two alike. Only a tick
// with OpenRAC's tilt there, changed, was tilted by the mouse or gyro.
struct PortLook {
    gaddr state = 0;       // the camera's data the reference is of, 0 none
    V3 eye{0, 0, 0};       // the eye's offset as the stick read ended
    V3 up{0, 0, 1};
    int frame = -10;
    std::int32_t locks = 0;
    bool released = false;  // the tilt lock on this tick
    float kept = 0;         // OpenRAC's own tilt, from level (radians)
    float last_pitch = 0;
    float target = 0;       // the tilt target OpenRAC last wrote
};
PortLook g_port_look;

constexpr gaddr kFollowWanted = 0x160, kFollowEye = 0x170, kFollowLocks = 0x1D0;
constexpr float kPortTiltMost = 40.0f * kDeg, kPortTiltIdle = 10.0f * kDeg;

void port_look_after(std::uint32_t camera) {
    const auto memory = s.mod->memory();
    PortLook& l = g_port_look;
    l.state = 0;
    const gaddr state = in_ram(camera) ? memory.read<gaddr>(camera + kCamState) : 0;
    if (!openrac_input() || !s.modern || !s.boom_owned || !in_ram(state)) return;
    l.up = camera_up(*s.mod, memory);
    l.eye = read_v3(memory, state + kFollowEye);
    const V3 flat = vec::sub(l.eye, vec::mul(l.up, vec::dot(l.eye, l.up)));
    if (length(flat) < 1e-3f) return;
    write_v3(memory, state + kFollowWanted, vec::mul(unit(flat, {1, 0, 0}), length(l.eye)));
    l.locks = memory.read<std::int32_t>(state + kFollowLocks);
    l.released = std::fabs(l.kept) > kPortTiltMost || (std::fabs(l.kept) > kPortTiltIdle && l.last_pitch == 0.0f);
    memory.write<std::int32_t>(state + kFollowLocks, l.released ? (l.locks & ~3) | 2 : l.locks & ~3);
    memory.write<float>(state + kStateTilt, 0.0f);
    memory.write<float>(state + kStateTiltSpeed, 0.0f);
    l.state = state;
    l.frame = s.frame_no;
}

// What OpenRAC turned the eye by since (> 0 left, > 0 up); false when there is no reading.
bool port_look_take(const openrac::Memory& memory, float& yaw, float& pitch) {
    PortLook& l = g_port_look;
    yaw = pitch = 0.0f;
    if (l.state == 0 || s.frame_no - l.frame > 1) return false;
    const V3 now = read_v3(memory, l.state + kFollowEye);
    memory.write<std::int32_t>(l.state + kFollowLocks, l.locks);
    const gaddr state = l.state;
    l.state = 0;
    const auto rise = [&](V3 v) {
        const float u = vec::dot(v, l.up);
        return std::atan2(u, length(vec::sub(v, vec::mul(l.up, u))));
    };
    const V3 a = vec::sub(l.eye, vec::mul(l.up, vec::dot(l.eye, l.up))), b = vec::sub(now, vec::mul(l.up, vec::dot(now, l.up)));
    const V3 side = {l.up.y * a.z - l.up.z * a.y, l.up.z * a.x - l.up.x * a.z, l.up.x * a.y - l.up.y * a.x};
    if (length(b) < 1e-3f) return false;
    yaw = std::atan2(vec::dot(b, side), vec::dot(b, a));
    pitch = rise(l.eye) - rise(now);  // (the eye higher looks down)
    if (std::fabs(yaw) < 1e-5f) yaw = 0.0f;
    const float w = memory.read<float>(state + kStateTilt), speed = memory.read<float>(state + kStateTiltSpeed);
    const bool held = !l.released && std::fabs(w) > 1e-7f && std::fabs(speed) < 0.5f * std::fabs(w);
    const float target = held ? w : 0.0f;
    if (!l.released && std::fabs(target - l.target) < 1e-6f) pitch = 0.0f;
    if (!l.released && !held && l.target == 0.0f) pitch = 0.0f, l.kept = 0.0f;
    l.target = target;
    if (l.released) {
        l.kept = 0.0f;
        pitch = l.last_pitch;  // (the tick it let go read none: the one before's)
    } else {
        l.kept += pitch;
    }
    l.last_pitch = l.released ? 0.0f : pitch;
    return true;
}
