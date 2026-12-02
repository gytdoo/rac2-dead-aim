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
// OpenRAC keeps a tilt of its own and stops it at 57 degrees, which the boom goes past: the game's
// tilt range (40 degrees, level 0's data) taken through asin(tan). While it reads it the range is
// wider, so that its stop is past the boom's, and put back after. The stick tilts the boom and not
// that tilt: once the mouse and gyro have rested a while and the two are far apart, the camera's
// tilt lock is on for a tick, which makes OpenRAC let its tilt go and take the eye's next time.
//
// The game still moves the eye up or down by a hair a tick (a quarter of a degree a second, all told).
// OpenRAC writes the tilt it holds as the camera's target (+0x1C8) each tick, its speed (+0x1CC) 0;
// the game's own easing, from the 0 and 0 the mod leaves there, ends with the two alike. Only a tick
// with OpenRAC's tilt there, changed, was tilted by the mouse or gyro.
//
// The fallback where the mod's own reader (gyro_reader.ipp) gives no motion, as on Android: OpenRAC
// drops the mouse and gyro while the right stick is past 30 percent (it reads the pad before any
// mod), where the reader has the gyro and the stick at once.
// The mouse is always the mod's own reading; a tick it moved in has both in one turn, so the gyro
// rests while the mouse moves.
struct PortLook {
    bool wanted = false;   // the reader has given no motion for a while
    int unread = 0;        // ticks since it last did
    gaddr state = 0;       // the camera's data the reference is of, 0 none
    V3 eye{0, 0, 0};       // the eye's offset as the stick read ended
    V3 up{0, 0, 1};
    int frame = -10;
    std::int32_t locks = 0;
    bool released = false;  // the tilt lock on this tick
    float kept = 0;         // the eye's rise OpenRAC's own tilt stands for (radians), while it holds one
    int mouse_still = 0;    // ticks since the mouse last moved
    int still = 0;          // ticks with no tilt of its
    gaddr range = 0;        // the tilt range, widened now
    float range_was = 0;
    float target = 0;       // the tilt target OpenRAC last wrote
};
PortLook g_port_look;

constexpr gaddr kFollowWanted = 0x160, kFollowEye = 0x170, kFollowLocks = 0x1D0;
constexpr ByDisc kFollowTiltRange{0x001B14C4, 0x001B14C4 - 0x60, 0x001B14C4 + 0x10};  // f32, radians: 40 degrees
constexpr float kPortRange = 1.4f, kPortApart = 15.0f * kDeg;
constexpr int kPortStill = 15;

void port_look_after(std::uint32_t camera) {
    const auto memory = s.mod->memory();
    PortLook& l = g_port_look;
    l.state = 0;
    const gaddr state = in_ram(camera) ? memory.read<gaddr>(camera + kCamState) : 0;
    if (!l.wanted || !openrac_input() || !s.modern || s.boom_wrote != s.frame_no || !in_ram(state)) return;
    l.up = camera_up(*s.mod, memory);
    l.eye = read_v3(memory, state + kFollowEye);
    const V3 flat = vec::sub(l.eye, vec::mul(l.up, vec::dot(l.eye, l.up)));
    if (length(flat) < 1e-3f) return;
    write_v3(memory, state + kFollowWanted, l.eye);
    l.locks = memory.read<std::int32_t>(state + kFollowLocks);
    const float rise = std::atan2(vec::dot(l.eye, l.up), length(flat));
    l.released = l.target != 0.0f && l.still >= kPortStill && std::fabs(l.kept - rise) > kPortApart;
    l.range = level0_global(*s.mod, kFollowTiltRange);
    l.range_was = memory.read<float>(l.range);
    if (l.range_was > 0.6f && l.range_was < 0.8f) memory.write<float>(l.range, kPortRange);
    else l.range = 0;  // (not it: left alone)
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
    if (l.state == 0 || s.frame_no - l.frame > 1) {
        if (l.range != 0) memory.write<float>(l.range, l.range_was);
        l.range = 0;
        return false;
    }
    const V3 now = read_v3(memory, l.state + kFollowEye);
    memory.write<std::int32_t>(l.state + kFollowLocks, l.locks);
    if (l.range != 0) memory.write<float>(l.range, l.range_was);
    l.range = 0;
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
    const bool first = l.target == 0.0f;
    l.target = target;
    if (l.released) pitch = 0.0f;
    l.still = pitch == 0.0f ? l.still + 1 : 0;
    if (pitch != 0.0f) l.kept = (first ? rise(l.eye) : l.kept) - pitch;
    return true;
}
