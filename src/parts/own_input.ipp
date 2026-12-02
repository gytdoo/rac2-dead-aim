// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): older OpenRAC: the
// mod's own mouse and gyro, with their tabs on the text pages.

// =============================================================================================
// Older OpenRAC: the mod's own mouse and gyro
// =============================================================================================
//
// For OpenRAC builds without the built-in keyboard-mouse mod (openrac_input() false): the mod's own
// mouse buttons, mouse camera and gyro, with their settings (the manifest's sections
// marked "(older OpenRAC)") and the Mouse and Gyro tabs. Deleting this section, those settings and
// the touch points marked "(older OpenRAC)" elsewhere drops them. The controller reader (gyro_reader.ipp)
// stays: OpenRAC's own gyro settings turn the boom through it.

struct OwnInput {
    // The settings.
    bool mouse_camera = true;
    float mouse_speed = 1.0f;
    bool invert_y = false;
    bool gyro_camera = false;
    float gyro_speed = 1.0f;
    gyro::GyroSpace gyro_space = gyro::GyroSpace::Player;  // which of the controller's turns turn the camera
    bool gyro_invert_x = false, gyro_invert_y = false;
    // The cursor held in play.
    bool captured = false;
    // On the game's cameras, as OpenRAC's built-in works them: the follow camera's tilt held at an
    // elevation, other cameras' right stick.
    bool tilt_held = false;    // the follow camera's tilt held where the mouse and gyro put it
    float tilt_elevation = 0;  // the eye's elevation over him held (radians, > 0 high, looking down)
    bool emulating = false;    // another camera: the mouse and gyro are its right stick
    float emu_x = 0, emu_y = 0, emu_last = 0;  // that stick (-1..1, y down) and last tick's turn
};

OwnInput g_own;

// OpenRAC's gyro spaces (gyro_aim.hpp), in its order.
constexpr const char* kGyroTurnValues[] = {"player", "yaw", "roll", "local"};
constexpr const char* kGyroTurnNames[] = {"Player", "Yaw", "Roll", "Local"};

void own_read_config(const openrac::Mod& mod) {
    for (int i = 0; i < strafe::kMouseButtonCount; ++i) {
        s.config.mouse[i] = strafe::action_from_value(mod.setting<std::string>(strafe::kMouseButtonInfo[i].key));
    }
    g_own.mouse_camera = mod.setting<bool>("mouse_camera");
    g_own.mouse_speed = static_cast<float>(mod.setting<double>("mouse_speed"));
    g_own.invert_y = mod.setting<bool>("invert_y");
    g_own.gyro_camera = mod.setting<bool>("gyro_camera");
    g_own.gyro_speed = static_cast<float>(mod.setting<double>("gyro_speed"));
    g_own.gyro_space = gyro::gyro_space_from(kGyroTurnValues[index_of(kGyroTurnValues, mod.setting<std::string>("gyro_turn"), 0)]);
    g_own.gyro_invert_x = mod.setting<bool>("gyro_invert_x");
    g_own.gyro_invert_y = mod.setting<bool>("gyro_invert_y");
}

void own_restore_defaults() {
    const strafe::Config defaults;
    for (int i = 0; i < strafe::kMouseButtonCount; ++i) {
        save_setting(strafe::kMouseButtonInfo[i].key, std::string(strafe::action_value(defaults.mouse[i])));
    }
    save_setting("mouse_camera", true);
    save_setting("mouse_speed", 1.0);
    save_setting("invert_y", false);
    save_setting("gyro_camera", false);
    save_setting("gyro_speed", 2.0);
    save_setting("gyro_turn", std::string(kGyroTurnValues[0]));
    save_setting("gyro_invert_x", false);
    save_setting("gyro_invert_y", false);
}

// The game's cameras let go: the follow camera's held tilt, the other cameras' stick (a new camera
// style; out of play).
void own_reset() {
    g_own.tilt_held = false;
    g_own.emulating = false;
}

// The cursor held in play, for the mouse camera or a mouse button that does something (OpenRAC's
// built-in holds it itself).
void own_capture(const openrac::Mod& mod, bool playing) {
    const auto input = mod.input();
    bool buttons = false;
    for (const strafe::Action action : s.config.mouse) buttons = buttons || action != strafe::Action::None;
    const bool want = DEAD_AIM_OWN_MOUSE && !openrac_input() && !others().steam_deck && (g_own.mouse_camera || buttons) && playing && input.focused() &&
                      !input.raw().overlay;
    if (want != g_own.captured) {
        mod.capture_mouse(want);
        g_own.captured = want;
    }
}

// The mod's own gyro settings as OpenRAC's filter takes them, the rest at OpenRAC's defaults (no
// dead zone, smoothing under 3 degrees a second, its rest learnt, no gyro button).
gyro::GyroOptions own_gyro_options() {
    gyro::GyroOptions o;
    o.enabled = g_own.gyro_camera;
    o.space = g_own.gyro_space;
    o.sensitivity_x = o.sensitivity_y = g_own.gyro_speed;
    o.invert_x = g_own.gyro_invert_x;
    o.invert_y = g_own.gyro_invert_y;
    o.smoothing = 3.0f * kDeg;
    return o;
}

// The mod's own mouse buttons, while the mouse is the game's (captured), where OpenRAC does not
// bind them itself.
std::uint32_t own_mouse_buttons(const openrac::Mod& mod) {
    const auto input = mod.input();
    return DEAD_AIM_OWN_MOUSE && !openrac_input() && !others().steam_deck && input.raw().captured ? input.raw().mouse_held : 0;
}

// The mod's own mouse and gyro as another camera's right stick (own_game_camera), unless the
// player's own stick is pushed: past the pad's dead zone, so a little motion turns a little.
constexpr float kPadDead = 58.0f / 127.0f;  // the pad's own dead zone on the right stick (measured)

void own_pad_stick(std::uint8_t* report, int size) {
    if (s.stick_owned || s.stick_live || size <= kRightStickY || !g_own.emulating) return;
    const auto byte = [](float v) {
        const float r = v == 0.0f ? 0.0f : std::copysign(kPadDead + (1.0f - kPadDead) * std::fabs(v), v);
        return static_cast<std::uint8_t>(std::clamp(0x80 + static_cast<int>(std::lround(r * 127.0f)), 0, 255));
    };
    report[kRightStickX] = byte(g_own.emu_x);
    report[kRightStickY] = byte(g_own.emu_y);
}

// What the mod's own mouse and gyro ask for this tick, by its own settings. The mouse: about 9
// degrees for 100 pixels at 1x; right turns right, down looks down (Invert Y the other way).
Look own_look(const openrac::Input& input, bool gyro_read, Look gyro) {
    Look look;
    if (DEAD_AIM_OWN_MOUSE && g_own.mouse_camera && input.raw().captured) {
        const float dx = input.mouse_dx(), dy = input.mouse_dy();
        look.yaw -= dx * g_own.mouse_speed * 9.0f * kDeg / 100.0f;
        look.pitch -= (g_own.invert_y ? -dy : dy) * g_own.mouse_speed * 9.0f * kDeg / 100.0f;
    }
    if (gyro_read) {
        look.yaw += gyro.yaw;
        look.pitch += gyro.pitch;
    }
    return look;
}

// Aiming, as the game makes it (rac2-decomp src/levels/shared/L00_004266E8-g8-hazard.c,
// cam_aligned_update_from_input; docs/notes/rac2-aim-camera.md): g_follow_camera_object points at
// the camera in use, the aim camera while aiming (its type, +0x86, 4). Its forward (+0x00) is all
// that holds the aim: the stick turns it each tick, the rest (its side and up rows, the eye, the
// game's yaw and pitch globals, the hero's facing and look) is made from it. Its state's +0x10 is
// the pitch turned so far (> 0 up), which the game clamps at 1.466. So the mouse and gyro turn the
// forward and add to that pitch, and the stick goes on turning it too: nothing to hand back. Not
// while the aim camera blends in (the camera block's phase not 0).
constexpr gaddr kAimPitchSoFar = 0x10;
constexpr float kAimHard = 1.466f;

void aim_camera_tick(const openrac::Mod& mod, const openrac::Memory& memory, float yaw, float pitch) {
    const gaddr slot = camera_slot(mod);
    const gaddr rec = memory.read<gaddr>(slot);
    if (!in_ram(rec)) return;
    const std::int16_t type = memory.read<std::int16_t>(rec + kCamType);
    const std::int16_t phase = memory.read<std::int16_t>(slot + kPhaseAboveSlot);
    if (type != kAimCameraType || phase != 0 || (yaw == 0.0f && pitch == 0.0f)) return;
    const float fx = memory.read<float>(rec), fy = memory.read<float>(rec + 4), fz = memory.read<float>(rec + 8);
    const float lift = std::atan2(fz, std::sqrt(fx * fx + fy * fy));  // > 0 up
    const float lift2 = std::clamp(lift + pitch, -kAimHard, kAimHard);
    const float heading = std::atan2(fy, fx) + yaw;
    memory.write<float>(rec, std::cos(lift2) * std::cos(heading));
    memory.write<float>(rec + 4, std::cos(lift2) * std::sin(heading));
    memory.write<float>(rec + 8, std::sin(lift2));
    const gaddr vars = memory.read<gaddr>(rec + kCamState);
    if (in_ram(vars)) {
        memory.write<float>(vars + kAimPitchSoFar,
                            std::clamp(memory.read<float>(vars + kAimPitchSoFar) + (lift2 - lift), -kAimHard, kAimHard));
    }
}

// The mod's own mouse and gyro on the game's own cameras, as OpenRAC's built-in works them (its
// keyboard_mouse.cpp: follow_mouse, MouseLook; docs/notes/rac2-follow-camera-tilt.md), so a Standard
// camera keeps every limit the game gives it:
// - the follow camera (Standard's, Clank's, the robot's) turns about up at once; its tilt is held at
//   an elevation within the game's own range (its 40 degree setting: the eye up to about 57 degrees
//   over him), which the game is asked for through its own tilt override (as its stick would ask
//   it), and eases to at its own pace, past its floor and walls;
// - any other camera (the Glider's, a vehicle's) has them as its right stick: a tick's turn sets
//   the stick's x, the tilt a held y.
// The player's own right stick, pushed, has it instead.
constexpr float kPixelsFullTurn = 24.0f, kPixelsFullTilt = 160.0f;  // the stick: a full push
constexpr float kTiltLead = 10.0f * kDeg;                            // the held tilt kept this near the eye's

// The held tilt asked of the game for its next tick, through its tilt override (> 0 the eye high).
void follow_hold(const openrac::Memory& memory, gaddr state) {
    if (!g_own.tilt_held) return;
    ask_tilt(memory, state, std::clamp(std::atan(std::sin(g_own.tilt_elevation)) / kFullTilt, -1.0f, 1.0f));
}

float orbit_elevation(V3 v, V3 up) {
    const float l = length(v);
    return l > 1e-4f ? std::asin(std::clamp(vec::dot(v, up) / l, -1.0f, 1.0f)) : 0.0f;
}

void follow_turn(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, float yaw, float pitch) {
    if (yaw != 0.0f) turn_camera(memory, camera, yaw);
    const gaddr state = memory.read<gaddr>(camera + kCamState);
    if (state == 0) return;
    if (pitch == 0.0f) {
        follow_hold(memory, state);
        return;
    }
    const V3 up = camera_up(mod, memory);
    const float limit = std::asin(std::fmin(1.0f, std::tan(kFullTilt)));
    const float now = orbit_elevation(read_v3(memory, state + kStateOrbits[0]), up);
    if (!g_own.tilt_held) g_own.tilt_elevation = now;
    // Kept near where the eye is (the game eases it at its own pace, and stops it at the floor): no
    // dead travel to wind back where the game would not follow.
    g_own.tilt_elevation = std::clamp(g_own.tilt_elevation, now - kTiltLead, now + kTiltLead);
    g_own.tilt_held = true;
    // Looking up takes the eye down. Only asked of the game, which moves the eye there itself, past
    // its floor (tilted by the mod at once, the eye went under the floor for a tick: seen).
    g_own.tilt_elevation = std::clamp(g_own.tilt_elevation - pitch, -limit, limit);
    follow_hold(memory, state);
}

// Another camera: a tick's turn and tilt (radians; yaw > 0 left, pitch > 0 up) as its right stick.
void emulate_stick(const openrac::Mod& mod, const openrac::Memory& memory, float yaw, float pitch) {
    const float dx = -yaw / kRadiansPerPixel, dy = -pitch / kRadiansPerPixel;  // pixels: right, down
    // (the game's Left/Right on Normal, 1, turns the view right for the stick left)
    const float lr = memory.read<std::uint8_t>(boot_global(mod, kCameraLeftRight)) == 0 ? 1.0f : -1.0f;
    g_own.emu_x = std::clamp(lr * 0.5f * (dx + g_own.emu_last) / kPixelsFullTurn, -1.0f, 1.0f);
    g_own.emu_last = dx;
    // Down looks down: the stick that way, whichever way the game's option reads it.
    const bool inverts = memory.read<std::uint8_t>(boot_global(mod, kCameraInvert)) != 0;
    g_own.emu_y = std::clamp(g_own.emu_y + (inverts ? -dy : dy) / kPixelsFullTilt, -1.0f, 1.0f);
    g_own.emulating = true;
}

// The game's own cameras this tick (frame's dispatch, the same cases): the aim camera turned where
// the mouse and gyro turn it; the follow camera of Standard, Clank and the robot turned and its tilt
// held; any other camera (not a turret's) given them as its right stick.
void own_game_camera(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, bool here, bool fp,
                     bool aiming, bool boom_view, bool turret_aim, Look look) {
    // Clank's and the robot's walking camera is the game's follow camera.
    const std::uint8_t form = memory.read<std::uint8_t>(kHeroForm);
    const bool other_body = (form == 1 || form == kRobotForm) && follow_live(mod, memory, camera)
        && !camera_overridden(mod, memory) && memory.read<gaddr>(kHeroVehicle) == 0;
    const bool own_follow = (here || other_body) && !s.in_turret && !fp && !aiming && !boom_view;
    const bool was_emulating = g_own.emulating;
    g_own.emulating = false;
    if (!own_follow) g_own.tilt_held = false;
    const bool moved = look.yaw != 0.0f || look.pitch != 0.0f;
    if (turret_aim || fp || boom_view) return;
    if (aiming) {
        if (moved) aim_camera_tick(mod, memory, look.yaw, look.pitch);
        return;
    }
    if (own_follow) {
        if (s.stick_live) g_own.tilt_held = false;  // the player's own stick has the tilt
        if (moved || g_own.tilt_held) follow_turn(mod, memory, camera, look.yaw, look.pitch);
        return;
    }
    if (s.in_turret) return;
    if (!was_emulating) g_own.emu_x = g_own.emu_y = g_own.emu_last = 0.0f;
    if (moved || was_emulating) emulate_stick(mod, memory, look.yaw, look.pitch);
}

// The Mouse and Gyro tabs. Sensitivities step through these (the setting is any value in range).
constexpr float kSpeeds[] = {0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 4.0f};
constexpr int kSpeedCount = static_cast<int>(std::size(kSpeeds));

int speed_index(float speed) {
    int best = 0;
    for (int i = 1; i < kSpeedCount; ++i) {
        if (std::fabs(kSpeeds[i] - speed) < std::fabs(kSpeeds[best] - speed)) best = i;
    }
    return best;
}

std::vector<std::string> speed_names() {
    std::vector<std::string> names;
    for (float v : kSpeeds) {
        char text[16];
        std::snprintf(text, sizeof text, "%gx", v);
        names.emplace_back(text);
    }
    return names;
}

Row speed_row(const std::string& label, const std::string& help, float* value, const char* key) {
    Row r;
    r.label = label;
    r.help = help;
    r.choices = speed_names;
    r.slider = true;
    r.current = [value] { return speed_index(*value); };
    r.set = [value, key](int i) {
        *value = kSpeeds[i];
        save_setting(key, static_cast<double>(*value));
    };
    return r;
}

std::vector<std::string> off_on() { return {"Off", "On"}; }

Row switch_row(const std::string& label, const std::string& help, bool* value, const char* key) {
    Row r;
    r.label = label;
    r.help = help;
    r.choices = off_on;
    r.current = [value] { return *value ? 1 : 0; };
    r.set = [value, key](int i) {
        *value = i != 0;
        save_setting(key, *value);
    };
    return r;
}

std::vector<Row> mouse_rows() {
    std::vector<Row> rows;
    rows.push_back(switch_row("Mouse Camera", "Turn the camera with the mouse.", &g_own.mouse_camera, "mouse_camera"));
    rows.push_back(speed_row("Sensitivity", "How far the camera turns.", &g_own.mouse_speed, "mouse_speed"));
    rows.push_back(switch_row("Invert Y", "Reverse the vertical axis.", &g_own.invert_y, "invert_y"));
    const char* names[strafe::kMouseButtonCount] = {"Left Click", "Right Click", "Middle Click"};
    for (int i = 0; i < strafe::kMouseButtonCount; ++i) {
        rows.push_back(action_row(names[i], std::string("What ") + names[i] + " does as Ratchet.", &s.config.mouse[i],
                                  strafe::kMouseButtonInfo[i].key, true));
    }
    return rows;
}

std::vector<Row> gyro_rows() {
    std::vector<Row> rows;
    rows.push_back(switch_row("Gyro Camera", "Aim by moving the controller.", &g_own.gyro_camera, "gyro_camera"));
    rows.push_back(speed_row("Sensitivity", "How far the camera turns.", &g_own.gyro_speed, "gyro_speed"));
    Row turn;
    turn.label = "Turn With";
    turn.help = g_own.gyro_space == gyro::GyroSpace::Player ? "Turn the controller, however you hold it."
                : g_own.gyro_space == gyro::GyroSpace::Yaw  ? "Twist the controller, held flat."
                : g_own.gyro_space == gyro::GyroSpace::Roll ? "Lean the controller, like a wheel."
                                                             : "Twist or lean the controller.";
    turn.choices = [] { return menu_names(kGyroTurnNames); };
    turn.current = [] { return static_cast<int>(g_own.gyro_space); };
    turn.set = [](int i) {
        g_own.gyro_space = gyro::gyro_space_from(kGyroTurnValues[i]);
        save_setting("gyro_turn", std::string(kGyroTurnValues[i]));
    };
    rows.push_back(turn);
    rows.push_back(switch_row("Invert X", "Reverse the horizontal axis.", &g_own.gyro_invert_x, "gyro_invert_x"));
    rows.push_back(switch_row("Invert Y", "Reverse the vertical axis.", &g_own.gyro_invert_y, "gyro_invert_y"));
    return rows;
}

std::vector<Tab> own_tabs() {
    std::vector<Tab> tabs;
    if (DEAD_AIM_OWN_MOUSE) tabs.push_back({"Mouse", mouse_rows, nullptr, true});   // not on Android
    if (DEAD_AIM_GYRO_READER) tabs.push_back({"Gyro", gyro_rows, nullptr, true});  // no reader, no tab
    return tabs;
}
