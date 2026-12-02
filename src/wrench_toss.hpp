// SPDX-License-Identifier: GPL-3.0-or-later
// The wrench tossed on the run (Crouch: Deadlocked), free of the game so it can be tested.
//
// Adapted from Joebannerlord's Contextual Wrench and Fire
// (https://github.com/Joebannerlord/openRAC-RC2-contextual-wrench-throw, GPL-3.0-or-later), whose
// throw timing and arm pose came from Christian's wrench-throw mod for Ratchet & Clank
// (https://github.com/chistianh/wrench-throw, GPL-3.0-or-later): a press asks for a throw, kept a
// moment while the wrench is busy; the arm winds up over a few ticks, the game's own launch runs at
// the release, the arm follows through, and reaches out and closes as the wrench comes back.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace toss {

// How far each part of the throw is along, 0 to 1: the arm raised (Crouch held on the run), the
// release, the reach for the returning wrench, and the hand closing on it.
struct ArmPose {
    float aim = 0.0f;
    float release = 0.0f;
    float reach = 0.0f;
    float close = 0.0f;

    bool any() const { return aim + release + reach + close > 0.0f; }
};

struct Step {
    ArmPose pose;
    bool launch = false;  // the game's launch is due this tick
};

// One tick at a time, while the same wrench is in play.
class Motion {
public:
    static constexpr int kRelease = 8;   // the swing's tick the wrench leaves
    // Ticks a press is kept: kWait for the wrench to be back in hand, then through the wind-up to the
    // release. (A press a moment before the catch still throws; one early in the flight is let go:
    // kept 1.5 s, as Joebannerlord's queues one, it threw by itself when the wrench came back.)
    static constexpr int kWait = 12;
    static constexpr int kBuffer = kWait + kRelease + 1;
    static constexpr int kFinal = 21;    // the swing's last tick

    // The game's tick in 60ths of a second (PAL's game runs 50 a second: 1.2): the swing and its
    // waits counted in this many ticks (21 its last, as PAL's game has 18), its arm as quick.
    void set_tick(float tick) { tick_ = tick; }
    int release() const { return std::max(1, static_cast<int>(std::lround(kRelease / tick_))); }
    int final_tick() const { return std::max(1, static_cast<int>(std::lround(kFinal / tick_))); }
    int buffer() const { return static_cast<int>(std::lround(kWait / tick_)) + release() + 1; }

    // A press: a throw is wanted (kept kBuffer ticks while the wrench is out).
    void request() {
        if (pending_ == 0) pending_ = buffer();
    }

    bool pending() const { return pending_ > 0; }

    // `aim` the arm raised, `ready` the wrench in hand, `returning` how near the returning wrench
    // is (0 to 1), `caught` it came back this tick.
    Step step(bool aim, bool ready, float returning, bool caught) {
        if (pending_ > 0) --pending_;
        if (swing_ >= 0 && ++swing_ == final_tick()) swing_ = -1;
        if (swing_ >= 0 && swing_ <= release() && (!ready || pending_ == 0)) swing_ = -1;
        if (swing_ < 0 && pending_ > 0 && ready) swing_ = 0;
        const bool launch = swing_ == release();
        if (launch) pending_ = 0;

        aim_ = std::clamp(aim_ + (aim && ready && swing_ < 0 ? 0.125f : -0.125f) * tick_, 0.0f, 1.0f);
        reach_ += std::clamp(returning - reach_, -0.18f * tick_, 0.25f * tick_);
        close_ = caught ? 1.0f : std::max(0.0f, close_ - 0.125f * tick_);

        float wind = 0.0f, let_go = 0.0f;
        if (swing_ >= 0) {
            const float at = static_cast<float>(swing_) * tick_;  // the swing so far, in 60ths of a second
            const float load = std::min(1.0f, at / 4.0f);
            const float snap = std::clamp((at - 4.0f) / 3.0f, 0.0f, 1.0f);
            const float follow = std::max(0.0f, (static_cast<float>(swing_ - release()) * tick_) / 12.0f);
            wind = ease(load) * (1.0f - ease(snap));
            let_go = ease(snap) * (1.0f - ease(follow));
        }
        return {{std::max(ease(aim_), wind), let_go, ease(reach_), ease(close_)}, launch};
    }

    bool swinging() const { return swing_ >= 0; }
    void cancel() {
        const float tick = tick_;
        *this = Motion{};
        tick_ = tick;
    }

private:
    static float ease(float t) { return t * t * (3.0f - 2.0f * t); }

    int pending_ = 0;
    int swing_ = -1;
    float tick_ = 1.0f;
    float aim_ = 0.0f, reach_ = 0.0f, close_ = 0.0f;
};

// One joint turned by x, y, z (radians, about its own axes), as a unit quaternion (x, y, z, w).
struct JointTurn {
    std::uint32_t joint;
    float rotation[4];
};

inline JointTurn turn(std::uint32_t joint, float x, float y, float z) {
    const float cx = std::cos(x * 0.5f), sx = std::sin(x * 0.5f);
    const float cy = std::cos(y * 0.5f), sy = std::sin(y * 0.5f);
    const float cz = std::cos(z * 0.5f), sz = std::sin(z * 0.5f);
    return {joint,
            {sx * cy * cz + cx * sy * sz, cx * sy * cz - sx * cy * sz, cx * cy * sz + sx * sy * cz,
             cx * cy * cz - sx * sy * sz}};
}

// The right arm's pose: small turns over his own run. Ratchet's skeleton (the same on both USA
// discs): right shoulder 53, elbow 54, forearm 55, wrist 56. None when the pose is all zero.
inline std::vector<JointTurn> arm(const ArmPose& p) {
    if (!p.any()) return {};
    return {
        turn(53, 0.55f * p.aim - 0.25f * p.release - 0.30f * p.reach, 0.18f * p.aim,
             -0.45f * p.aim + 0.82f * p.release + 0.55f * p.reach + 0.20f * p.close),
        turn(54, 0.10f * p.close, 0.0f, -1.12f * p.aim + 0.19f * p.release - 0.30f * p.reach - 0.68f * p.close),
        turn(56, 0.65f * p.aim - 0.18f * p.release, 0.0f, -0.14f * p.reach + 0.35f * p.close),
    };
}

// How near the returning wrench is, 0 to 1: from 4.5 units off the hand to 1.5.
inline float catch_reach(float distance) { return std::clamp((4.5f - distance) / 3.0f, 0.0f, 1.0f); }

}  // namespace toss
