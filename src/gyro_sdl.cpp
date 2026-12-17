// SPDX-License-Identifier: GPL-3.0-or-later
// The gyro reader: an SDL of the mod's own (sdl.lock: the version OpenRAC is built with, so what
// OpenRAC knows this knows), on a thread of its own, its controllers' motion through OpenRAC's filter.
//
// OpenRAC gives mods no gyro, and drops its own while the right stick is pushed. Two SDLs can have
// one controller open: every reader gets every report. src/sdl/beside.h keeps the two apart.
#include "gyro_sdl.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <utility>

#define DEAD_AIM_TEXT_(x) #x
#define DEAD_AIM_TEXT(x) DEAD_AIM_TEXT_(x)

namespace gyro {

namespace {

constexpr Uint64 kLeftAlone = 2000;  // ms
// No tick for this long: the game held (OpenRAC's menu, a load), not a slow tick. (At 0.1 s a hitch of the game lost the
// tilt the hand made in it, while the turn, OpenRAC's own, kept it: runs/gyro_hitch.py.)
constexpr std::chrono::milliseconds kTickGap{500};

SDL_GamepadButton sdl_button(Button b) {
    switch (b) {
        case Button::LeftStick: return SDL_GAMEPAD_BUTTON_LEFT_STICK;
        case Button::RightStick: return SDL_GAMEPAD_BUTTON_RIGHT_STICK;
        case Button::LeftShoulder: return SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
        case Button::RightShoulder: return SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
        case Button::Misc1: return SDL_GAMEPAD_BUTTON_MISC1;
        case Button::Paddle1: return SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1;
        case Button::Paddle2: return SDL_GAMEPAD_BUTTON_LEFT_PADDLE1;
        case Button::Paddle3: return SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2;
        case Button::Paddle4: return SDL_GAMEPAD_BUTTON_LEFT_PADDLE2;
        case Button::Touchpad: return SDL_GAMEPAD_BUTTON_TOUCHPAD;
        case Button::None: break;
    }
    return SDL_GAMEPAD_BUTTON_INVALID;
}

// What a controller found is, as the menu draws it (by SDL's type for it; Microsoft's own for the
// Xbox 360's, a lettered pad of another maker's as the generic one; the Steam Deck's and the 2026
// Steam Controller's by their product numbers).
PadKind kind_of(SDL_JoystickID id) {
    const Uint16 vendor = SDL_GetGamepadVendorForID(id), product = SDL_GetGamepadProductForID(id);
    switch (SDL_GetRealGamepadTypeForID(id)) {
        case SDL_GAMEPAD_TYPE_PS5: return PadKind::DualSense;
        case SDL_GAMEPAD_TYPE_PS4: return PadKind::DualShock4;
        case SDL_GAMEPAD_TYPE_PS3: return PadKind::DualShock3;
        case SDL_GAMEPAD_TYPE_XBOX360: return vendor == 0x045E ? PadKind::Xbox360 : PadKind::XboxSeries;
        case SDL_GAMEPAD_TYPE_XBOXONE: return PadKind::XboxSeries;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return PadKind::SwitchPro;
        case SDL_GAMEPAD_TYPE_STEAM:
            if (vendor == 0x28DE && product == 0x1205) return PadKind::SteamDeck;
            if (vendor == 0x28DE && product >= 0x1302 && product <= 0x1305) return PadKind::SteamController;
            return PadKind::Other;
        default: return PadKind::Other;
    }
}

struct Pad {
    SDL_Gamepad* pad = nullptr;
    SDL_JoystickID id = 0;
    SDL_SensorType gyro = SDL_SENSOR_INVALID, accel = SDL_SENSOR_INVALID;
};

}  // namespace

struct SdlReader::Inside {
    std::thread thread;
    std::atomic<bool> quit{false};

    mutable std::mutex lock;  // all below
    GyroAim aim;
    bool wanted = false, motion = false;
    std::chrono::steady_clock::time_point polled;
    std::vector<std::string> news;
    std::vector<std::pair<SDL_JoystickID, PadKind>> found;  // the latest last
    SDL_JoystickID in_use = 0;
    bool stick = false;  // the one in use's right stick, as stick_x and stick_y
    float stick_x = 0.0f, stick_y = 0.0f;

    // The thread's own.
    std::vector<Pad> pads;
    std::string name;  // the active one's
    SDL_JoystickID active = 0;
    Uint64 used = 0;  // SDL_GetTicks() when the active one was last pressed or taken up
    bool told_motion = false, told_settled = false;

    void tell(std::string text) {
        const std::lock_guard<std::mutex> hold(lock);
        news.push_back(std::move(text));
    }

    Pad* find(SDL_JoystickID id) {
        for (Pad& p : pads) {
            if (p.id == id) return &p;
        }
        return nullptr;
    }

    // OpenRAC's choice (gamepad_sensors): the gyro in the controller's middle, else the right half's
    // (a pair of Joy-Cons), else the left's. Only a controller with one is kept open.
    void open(SDL_JoystickID id) {
        if (find(id) != nullptr) return;
        SDL_Gamepad* g = SDL_OpenGamepad(id);
        if (g == nullptr) {
            tell(std::string("gyro: a controller could not be opened (") + SDL_GetError() + ")");
            return;
        }
        Pad p;
        p.pad = g;
        p.id = id;
        constexpr SDL_SensorType kSensors[][2] = {{SDL_SENSOR_GYRO, SDL_SENSOR_ACCEL},
                                                  {SDL_SENSOR_GYRO_R, SDL_SENSOR_ACCEL_R},
                                                  {SDL_SENSOR_GYRO_L, SDL_SENSOR_ACCEL_L}};
        for (const auto& s : kSensors) {
            if (!SDL_GamepadHasSensor(g, s[0])) continue;
            p.gyro = s[0];
            SDL_SetGamepadSensorEnabled(g, s[0], true);
            if (SDL_GamepadHasSensor(g, s[1])) {
                p.accel = s[1];
                SDL_SetGamepadSensorEnabled(g, s[1], true);
            }
            break;
        }
        const char* n = SDL_GetGamepadName(g);
        if (p.gyro == SDL_SENSOR_INVALID) {
            SDL_CloseGamepad(g);
            return;
        }
        tell(std::string("gyro: ") + (n != nullptr ? n : "a controller") + " (SDL " DEAD_AIM_TEXT(SDL_MAJOR_VERSION) "."
             DEAD_AIM_TEXT(SDL_MINOR_VERSION) "." DEAD_AIM_TEXT(SDL_MICRO_VERSION) ")");
        pads.push_back(p);
    }

    // Another controller in use: the filter starts over, as OpenRAC's does for a new one.
    void use(SDL_JoystickID id) {
        if (id == active) return;
        active = id;
        used = SDL_GetTicks();
        told_motion = told_settled = false;
        const Pad* p = id != 0 ? find(id) : nullptr;
        const char* n = p != nullptr ? SDL_GetGamepadName(p->pad) : nullptr;
        name = p == nullptr ? "" : n != nullptr ? n : "a controller";
        const std::lock_guard<std::mutex> hold(lock);
        in_use = id;
        aim.reset();
    }

    // A controller pressed: the one in use, or it takes over from one left alone for a while (as
    // OpenRAC's player 1 changes hands), not from one being played on.
    void pressed(SDL_JoystickID id) {
        if (find(id) == nullptr) return;
        const Pad* p = find(active);
        if (id == active) {
            used = SDL_GetTicks();
        } else if (p == nullptr || (SDL_GetTicks() - used > kLeftAlone && !held(p->pad))) {
            use(id);
        }
    }
    static bool held(SDL_Gamepad* g) {
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a) {
            if (std::abs(static_cast<int>(SDL_GetGamepadAxis(g, static_cast<SDL_GamepadAxis>(a)))) > 8000) return true;
        }
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
            if (SDL_GetGamepadButton(g, static_cast<SDL_GamepadButton>(b))) return true;
        }
        return false;
    }

    void drop(SDL_JoystickID id) {
        for (std::size_t i = 0; i < pads.size(); ++i) {
            if (pads[i].id != id) continue;
            const char* n = SDL_GetGamepadName(pads[i].pad);
            tell(std::string("gyro: the ") + (n != nullptr ? n : "controller") + " went");
            SDL_CloseGamepad(pads[i].pad);
            pads.erase(pads.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
        if (id == active) use(0);
    }

    void sensor(const SDL_GamepadSensorEvent& e) {
        const Pad* p = find(e.which);
        if (p == nullptr) return;
        if (active == 0) use(p->id);
        if (p->id != active) return;
        const Vec3f v{e.data[0], e.data[1], e.data[2]};
        bool first = false, settled = false;
        {
            const std::lock_guard<std::mutex> hold(lock);
            if (!wanted) return;
            if (e.sensor == p->gyro) {
                const SDL_GamepadButton b = sdl_button(aim.options().button);
                aim.button(b != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(p->pad, b));
                aim.gyro(v, e.sensor_timestamp);
                motion = true;
                first = !told_motion;
                settled = !told_settled && aim.calibrated();
            } else if (e.sensor == p->accel) {
                aim.accel(v);
            }
        }
        if (first) {
            told_motion = true;
            tell("gyro: motion from the " + name);
        }
        if (settled) {
            told_settled = true;
            tell("gyro: calibrated (it keeps learning its rest whenever the controller is held steady)");
        }
    }

    void run() {
        // Set over the environment's (a hint is otherwise an environment variable's to overrule, and
        // these keep this SDL off what is OpenRAC's).
        SDL_SetHintWithPriority(SDL_HINT_NO_SIGNAL_HANDLERS, "1", SDL_HINT_OVERRIDE);
        // The ways to a controller that give no gyro, and the controllers with none, left to OpenRAC
        // (some of their drivers write to a controller just to find or open it). Windows' other ways
        // are not in the library at all (src/sdl/beside.h, CMakeLists.txt).
        for (const char* off : {SDL_HINT_JOYSTICK_MFI, SDL_HINT_JOYSTICK_IOKIT, SDL_HINT_JOYSTICK_HIDAPI_XBOX,
                                SDL_HINT_JOYSTICK_HIDAPI_GIP, SDL_HINT_JOYSTICK_HIDAPI_PS3, SDL_HINT_JOYSTICK_HIDAPI_GAMECUBE,
                                SDL_HINT_JOYSTICK_HIDAPI_LG4FF, SDL_HINT_JOYSTICK_HIDAPI_STADIA, SDL_HINT_JOYSTICK_HIDAPI_SHIELD,
                                SDL_HINT_JOYSTICK_HIDAPI_LUNA, SDL_HINT_JOYSTICK_HIDAPI_NINTENDO_CLASSIC}) {
            SDL_SetHintWithPriority(off, "0", SDL_HINT_OVERRIDE);
        }
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            tell(std::string("gyro: SDL did not start (") + SDL_GetError() + ")");
            SDL_Quit();  // (what did start let go: on Windows its request for a 1 ms timer)
            return;
        }
        while (!quit) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                switch (e.type) {
                    case SDL_EVENT_GAMEPAD_ADDED: {
                        const PadKind k = kind_of(e.gdevice.which);
                        {
                            const std::lock_guard<std::mutex> hold(lock);
                            found.emplace_back(e.gdevice.which, k);
                        }
                        open(e.gdevice.which);
                        break;
                    }
                    case SDL_EVENT_GAMEPAD_REMOVED: {
                        {
                            const std::lock_guard<std::mutex> hold(lock);
                            for (std::size_t i = 0; i < found.size(); ++i) {
                                if (found[i].first == e.gdevice.which) found.erase(found.begin() + static_cast<std::ptrdiff_t>(i--));
                            }
                        }
                        drop(e.gdevice.which);
                        break;
                    }
                    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: pressed(e.gbutton.which); break;
                    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                        if (e.gaxis.which == active && std::abs(static_cast<int>(e.gaxis.value)) > 8000) used = SDL_GetTicks();
                        break;
                    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: sensor(e.gsensor); break;
                    default: break;
                }
            }
            // Often while a gyro is wanted (its samples are 4 ms apart or less); with none wanted, or
            // no controller, only enough to see one come and go and who is playing.
            bool listening;
            {
                const Pad* p = find(active);
                const float sx = p != nullptr ? SDL_GetGamepadAxis(p->pad, SDL_GAMEPAD_AXIS_RIGHTX) / 32767.0f : 0.0f;
                const float sy = p != nullptr ? SDL_GetGamepadAxis(p->pad, SDL_GAMEPAD_AXIS_RIGHTY) / 32767.0f : 0.0f;
                const std::lock_guard<std::mutex> hold(lock);
                listening = wanted;
                stick = p != nullptr, stick_x = std::clamp(sx, -1.0f, 1.0f), stick_y = std::clamp(sy, -1.0f, 1.0f);
            }
            SDL_Delay(pads.empty() || !listening ? 50 : 2);
        }
        for (const Pad& p : pads) SDL_CloseGamepad(p.pad);
        pads.clear();
        {
            const std::lock_guard<std::mutex> hold(lock);
            found.clear();
        }
        use(0);
        {
            const std::lock_guard<std::mutex> hold(lock);
            stick = false;
        }
        SDL_Quit();
    }
};

SdlReader::SdlReader() : in_(new Inside) {}

bool SdlReader::poll(const GyroOptions& options, float& yaw, float& pitch) {
    yaw = pitch = 0.0f;
    if (stopped_) return false;
    if (!in_->thread.joinable()) in_->thread = std::thread([in = in_] { in->run(); });
    const std::lock_guard<std::mutex> hold(in_->lock);
    in_->wanted = true;
    in_->aim.set_options(options);
    in_->aim.take(yaw, pitch);
    // After a while without a tick (OpenRAC's menu up, the game held up), what gathered meanwhile is
    // no turn of the view.
    const auto now = std::chrono::steady_clock::now();
    if (now - in_->polled > kTickGap) yaw = pitch = 0.0f;
    in_->polled = now;
    const bool motion = in_->motion;
    in_->motion = false;
    return motion;
}

void SdlReader::rest() {
    if (stopped_) return;
    const std::lock_guard<std::mutex> hold(in_->lock);
    if (!in_->wanted) return;
    in_->wanted = in_->motion = false;
    in_->aim.reset();  // (as OpenRAC's begins anew when its gyro is turned on again)
}

void SdlReader::stop() {
    stopped_ = true;
    in_->quit = true;
    if (in_->thread.joinable()) in_->thread.join();
    in_->quit = false;
}

void SdlReader::start_again() { stopped_ = false; }

std::vector<std::string> SdlReader::news() {
    if (stopped_) return {};
    const std::lock_guard<std::mutex> hold(in_->lock);
    return std::exchange(in_->news, {});
}

std::vector<PadKind> SdlReader::pads_found() {
    if (stopped_) return {};
    const std::lock_guard<std::mutex> hold(in_->lock);
    std::vector<PadKind> out;
    for (const auto& f : in_->found) {
        if (f.first == in_->in_use) out.push_back(f.second);
    }
    for (auto it = in_->found.rbegin(); it != in_->found.rend(); ++it) {
        if (it->first != in_->in_use) out.push_back(it->second);
    }
    return out;
}

bool SdlReader::right_stick(float& x, float& y) {
    x = y = 0.0f;
    if (stopped_) return false;
    const std::lock_guard<std::mutex> hold(in_->lock);
    if (!in_->stick) return false;
    x = in_->stick_x, y = in_->stick_y;
    return true;
}

}  // namespace gyro
