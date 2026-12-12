// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the settings: the
// State, read from the launcher's and the menu's values and saved.

// ---------------------------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------------------------

// Each choice setting's values and names, as the manifest has them (the menu capitalizes each word
// of a name), in the manifest's order.
enum class Lock { Off = 0, Weapon = 1, Always = 2 };
constexpr const char* kLockValues[] = {"off", "weapon", "always"};
constexpr const char* kLockNames[] = {"Off", "With weapon", "Always"};

// Style: the Dead Aim camera always (Modern), the game's always (Standard), or the Dead Aim camera
// while he strafes or aims and the game's otherwise (Hybrid).
enum class Style { Modern = 0, Standard = 1, Hybrid = 2 };
constexpr const char* kStyleValues[] = {"modern", "classic", "hybrid"};
constexpr const char* kStyleNames[] = {"Modern", "Standard", "Hybrid"};  // ("classic" kept as the value: saved settings)
// Position (Modern): Deadlocked's and Up Your Arsenal's boom, 6 from the eye (hero_camera_set,
// docs/notes/rac4-camera-review.md 1.1; rac3-strafe-camera.md 1), or the game's own follow distance.
constexpr const char* kDistanceValues[] = {"deadlocked", "standard"};
constexpr const char* kDistanceNames[] = {"Deadlocked/UYA", "Going Commando"};
constexpr float kDeadlockedDistance = 6.0f;
constexpr float kStandardLookDown = 0.1104f;  // tan(6.3 degrees): Going Commando's camera's look down

// Turn Speed: the game's own (Options > Camera), or Deadlocked's speeds by name: its own range
// (its option 0..64, x lerp(0.25, 1.25, option / 64); "Normal" its default, 50).
// Vertical Sensitivity: the vertical speed as a share of the horizontal, each game's (its stick's top
// tilt over its top turn: Deadlocked 2 over 3 degrees a tick, Up Your Arsenal 2 over 1.5), or the
// player's own.
constexpr const char* kVerticalValues[] = {"deadlocked", "uya", "custom"};
constexpr float kVerticalShare[] = {0.0349f / 0.05236f, 0.0349f / 0.02618f};
// Tenths, from 0 to 2, for the settings saved as them. Divided out in play they can come a hair short
// (the game's thread rounds toward zero, as the PS2 does), and OpenRAC refuses 0.29999998 for a least of 0.3.
constexpr double kTenths[] = {0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0};
double tenths(double v) { return kTenths[std::clamp(static_cast<int>(std::lround(v * 10)), 0, 20)]; }
constexpr int kVerticalCustomLowest = 3, kVerticalCustomHighest = 20;  // tenths: 30 to 200 percent
// Invert Settings: the game's own Options > Camera rows (Up/Down movement, Left/Right movement; 1 is its
// Normal, 0 Inverted), set from the mod's page and, for a new game, from this setting (Both: up looks
// up and left looks left, as games do now).
constexpr const char* kInvertValues[] = {"off", "vertical", "horizontal", "both"};
constexpr const char* kInvertNames[] = {"Off", "Vertical", "Horizontal", "Both"};
constexpr ByDisc kCameraUpDown{0x001A7BA4, 0x001A7BAC, 0x001A7C2C};     // u8: Up/Down movement (g_invert_aim_option)
constexpr ByDisc kCameraLeftRight{0x001A7BA8, 0x001A7BB0, 0x001A7C30};  // u8: Left/Right movement
// s32: Change camera rotation speed, 0 Slow, 1 Medium (the game's start), 2 Fast: the follow camera's
// turn rate from a table by it (rac2-decomp g_control_mode_option, hero_refresh_linked_object).
constexpr ByDisc kCameraRotationSpeed{0x001A7BAC, 0x001A7BB4, 0x001A7C34};
constexpr const char* kGameSpeedNames[] = {"Slow", "Medium", "Fast"};

// Aim Movement: On (Aim switches view and he keeps moving) or Off (the game's aim).
constexpr const char* kAimValues[] = {"free", "standard"};
// Auto Target, left to right: Off, Standard (the game as it shipped), On (in first person too).
constexpr const char* kTargetValues[] = {"off", "standard", "on"};
constexpr const char* kTargetNames[] = {"Off", "Standard", "On"};
constexpr int kTargetOff = 0, kTargetStandard = 1, kTargetOn = 2;
constexpr const char* kAimNames[] = {"On", "Off"};
// Turn Speed (Modern): Deadlocked's five speeds, their names kept as the saved values (older
// settings stay as they were), and the steps between, 20 to 150 percent of its base speed.
struct TurnStep {
    const char* value;   // the manifest's value
    float scale;         // of Deadlocked's base turn speed
    const char* preset;  // Deadlocked's name for it, or none
};
constexpr TurnStep kTurnSteps[] = {
    {"20", 0.20f, nullptr}, {"slowest", 0.25f, "Slowest"}, {"30", 0.30f, nullptr}, {"35", 0.35f, nullptr},
    {"40", 0.40f, nullptr}, {"45", 0.45f, nullptr}, {"slower", 0.50f, "Slower"}, {"55", 0.55f, nullptr},
    {"60", 0.60f, nullptr}, {"65", 0.65f, nullptr}, {"70", 0.70f, nullptr}, {"slow", 0.75f, "Slow"},
    {"80", 0.80f, nullptr}, {"85", 0.85f, nullptr}, {"90", 0.90f, nullptr}, {"95", 0.95f, nullptr},
    {"100", 1.00f, nullptr}, {"normal", 1.03f, "Normal"}, {"105", 1.05f, nullptr}, {"110", 1.10f, nullptr},
    {"115", 1.15f, nullptr}, {"120", 1.20f, nullptr}, {"fast", 1.25f, "Fast"}, {"130", 1.30f, nullptr},
    {"135", 1.35f, nullptr}, {"140", 1.40f, nullptr}, {"145", 1.45f, nullptr}, {"150", 1.50f, nullptr}};
float turn_scale(int step) { return kTurnSteps[std::clamp(step, 0, static_cast<int>(sizeof kTurnSteps / sizeof kTurnSteps[0]) - 1)].scale; }
constexpr int kTurnSteps_count = static_cast<int>(sizeof kTurnSteps / sizeof kTurnSteps[0]);
constexpr int kTurnNormal = 17;

// Aim Assist: its strength, off, or 30 to 100 percent of Deadlocked's (its own, the most) in fives;
// Up Your Arsenal's (75) and Deadlocked's keep their old saved values, as Off does (older settings
// stay).
struct AssistStep {
    const char* value;  // the manifest's value
    float strength;     // 1 Deadlocked's: its cone and reach (aim.ipp, assist_cone)
};
constexpr AssistStep kAssistSteps[] = {
    {"off", 0.00f}, {"30", 0.30f}, {"35", 0.35f}, {"40", 0.40f}, {"45", 0.45f}, {"50", 0.50f},
    {"55", 0.55f}, {"60", 0.60f}, {"65", 0.65f}, {"70", 0.70f}, {"uya", 0.75f}, {"80", 0.80f},
    {"85", 0.85f}, {"90", 0.90f}, {"95", 0.95f}, {"deadlocked", 1.00f}};
constexpr int kAssistSteps_count = static_cast<int>(sizeof kAssistSteps / sizeof kAssistSteps[0]);
constexpr int kAssistUya = 10, kAssistDeadlocked = 15;

// Gadgets (Auto Gadgets, see its part, further down): which gadgets equip themselves (All Auto, Auto
// Swing: the Swingshot only, Auto No-Swing: all but it), none (Manual), or the d-pad's (D-Pad: each
// direction a gadget, none by itself). In the menu's order; saved by their values.
enum class AutoTier { All, Swingshot, NoSwing, Off, DPad };
// Wrench/Crouch: Going Commando's own (Standard here); Deadlocked's (held on the run it never stops him); Joe Wrench
// (Deadlocked's, and the wrench tossed in the air too, as Joebannerlord's Contextual Wrench throws it).
enum class CrouchMode { Standard = 0, Deadlocked = 1, JoeWrench = 2 };
constexpr const char* kCrouchValues[] = {"game", "deadlocked", "joe"};
constexpr const char* kCrouchNames[] = {"Going Commando", "Deadlocked", "Joe Wrench"};
// Strafe Jump: Going Commando's own (Standard here: a side or back flip while strafing at a full push) or
// Deadlocked's (always the jump, its double jump after it).
enum class StrafeJumpMode { Standard = 0, Deadlocked = 1 };
constexpr const char* kStrafeJumpValues[] = {"game", "deadlocked"};
constexpr const char* kStrafeJumpNames[] = {"Going Commando", "Deadlocked"};
constexpr const char* kAutoValues[] = {"all", "swingshot", "noswing", "off", "dpad"};
constexpr const char* kAutoNames[] = {"All Auto", "Auto Swing", "Auto No-Swing", "Manual", "D-Pad"};

constexpr const char* kPageName = "Dead Aim";

struct V3 { float x, y, z; };
V3 read_v3(const openrac::Memory& m, gaddr a) { return {m.read<float>(a), m.read<float>(a + 4), m.read<float>(a + 8)}; }
void write_v3(const openrac::Memory& m, gaddr a, V3 v) { m.write<float>(a, v.x); m.write<float>(a + 4, v.y); m.write<float>(a + 8, v.z); }

namespace vec {
inline V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
}  // namespace vec
inline float length(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline V3 unit(V3 a, V3 fallback) {
    const float l = length(a);
    return l > 1e-6f ? V3{a.x / l, a.y / l, a.z / l} : fallback;
}

// A frame about an up (the world's, or a planetoid's): forward, side, up. The turn that takes
// straight up to `u` applied to x and y, so on level ground it is the world's own.
struct Frame {
    V3 f, s, u;
    V3 to_local(V3 v) const { return {vec::dot(v, f), vec::dot(v, s), vec::dot(v, u)}; }
    V3 to_world(V3 l) const {
        return {f.x * l.x + s.x * l.y + u.x * l.z, f.y * l.x + s.y * l.y + u.y * l.z, f.z * l.x + s.z * l.y + u.z * l.z};
    }
};
// `v` turned the shortest way that takes the up `from` to `to` (the same when they are one).
V3 carry_turn(V3 v, V3 from, V3 to) {
    const V3 axis = vec::cross(from, to);
    const float sine = length(axis), cosine = vec::dot(from, to);
    if (sine < 1e-5f) return v;
    const V3 k = vec::mul(axis, 1.0f / sine);
    const float angle = std::atan2(sine, cosine), c = std::cos(angle), sn = std::sin(angle);
    return vec::add(vec::add(vec::mul(v, c), vec::mul(vec::cross(k, v), sn)), vec::mul(k, vec::dot(k, v) * (1.0f - c)));
}
Frame frame_about(V3 u) {
    if (u.z < -0.999f) return {{1, 0, 0}, {0, -1, 0}, u};  // upside down: half a turn about x
    const float k = 1.0f / (1.0f + u.z);
    return {{1.0f - u.x * u.x * k, -u.x * u.y * k, -u.x}, {-u.x * u.y * k, 1.0f - u.y * u.y * k, -u.y}, u};
}

enum class Gadget { None, Swingshot, Dynamo, Tractor, Thermanator, Hypnomatic };
enum class AutoPhase { Idle, Equipping, Replay, Active, Capture, Canceling, Restoring };

struct Auto {
    AutoTier tier = AutoTier::Off;
    AutoPhase phase = AutoPhase::Idle;
    Gadget gadget = Gadget::None;  // the gadget the mod put in hand
    gaddr target = 0;              // its target (the Dynamo's, the Tractor Beam's, ...)
    bool frozen = false;           // the Thermanator's target frozen (a change of it ends the freeze)
    bool listed = true;            // the game's own search has the target too (Oozla's boxes wait for it)
    bool used = false;             // the Thermanator fired (its meter shown a while before it goes)
    bool saw_robot = false;        // the Hypnomatic's capture: control went to the robot
    int previous = 0;              // the item in hand before
    std::int32_t menu_choice = 0;  // the menu's choice before (put back for the wrench)
    int ticks = 0;                 // in this phase
    int rest = 0;                  // on foot with Fire up (the Swingshot)
    bool fire_was = true;          // Fire held in the last report (held at load is no press)
    bool swallow = false;          // Fire kept from the game until it is let go
    bool fire_after = false;       // Fire held through the restore: the weapon fires once it is back
    std::uint32_t loads = 0;
    bool others_checked = false;   // the loaded mods looked through once
    bool deferred = false;         // Joebannerlord's Auto Gadgets is loaded: Circle is its
};
Auto g_auto;

struct State {
    openrac::Mod* mod = nullptr;
    strafe::Config config;
    Lock lock = Lock::Weapon;
    CrouchMode crouch = CrouchMode::Deadlocked;  // crouch (strafe::RunCrouch, the toss)
    StrafeJumpMode strafe_jump = StrafeJumpMode::Deadlocked;  // strafe_jump (strafe::StrafeJump)
    strafe::RunCrouch run_crouch;

    bool has_page = false;
    strafe::Intent intent = strafe::Intent::Unknown;
    std::chrono::steady_clock::time_point intent_at{};

    // The camera.
    gaddr camera = 0;
    std::uint32_t camera_loads = 0xFFFFFFFF;
    Style style = Style::Hybrid;  // camera_style (Hybrid the default)
    bool modern = false;       // the boom camera now, for every input (the gun aims where it looks): Modern, or Hybrid strafing
    // The center reticle's size, first and third person (not the target markers); 0 none of the
    // mod's (crosshair_shown).
    float crosshair_size = 0.3f;
    bool crosshair_first_person = true;  // off (size 0): the game's first-person reticle kept, or none at all
    std::vector<gaddr> blades;  // the Multi-Star's blades seen so far
    int blink = 0;  // the Pulse Rifle / Vaporizer overlay's counter (0..20)
    bool stick_owned = false;  // the mod reads the right stick in third person (the game sees it at rest)
    bool stick_x_owned = false;
    V3 hybrid_goal{0, 0, 0};  // the game's goal orbit as hybrid_turn left it last tick
    bool hybrid_goal_set = false;  // Hybrid, the game's camera up: the stick's x is the mod's (the game sees it at rest)
    float stick_x = 0, stick_y = 0;  // the right stick, -1..1 (x right, y down)
    float stick_yaw_rate = 0, stick_pitch_rate = 0;  // radians a tick
    int camera_speed = kTurnNormal;  // Turn Speed: a step of kTurnSteps, Deadlocked's Normal by default
    int vertical = 0;             // Vertical Sensitivity: 0 Deadlocked's, 1 Up Your Arsenal's, 2 Custom
    float vertical_custom = 0.7f; // Custom Sensitivity: the vertical speed as a share of the horizontal
    int quick_ticks = 0;            // ticks the stick has been held right over (Deadlocked's quick turn)
    int assist_style = kAssistDeadlocked;  // Aim Assist: a step of kAssistSteps (0 off), Deadlocked's by default
    int camera_invert = 3;          // Invert Settings for a new game (kInvertValues): Both (up looks up, left looks left)
    bool invert_pending = true;     // at the title (or the start): the next game's first tick of play is looked at
    int distance_style = 0;         // Position: 0 Deadlocked's, 1 the game's own
    std::uint32_t boom_wrote = 0;   // the tick the boom last wrote the camera (hold_springs)
    float close_drop = 0.0f;        // the hang point lowered toward his eyes, coming in close
    bool springs_held = false;      // the game's eye springs stilled (hold_springs)
    float springs_saved[4] = {};
    std::uint32_t springs_loads = 0;
    float assist = 0;               // its weight now (0..1): the stick slowed, the view drawn along
    gaddr assist_target = 0;        // the enemy it has
    V3 assist_rel{0, 0, 0};         // where that enemy was from him last tick
    std::uint32_t assist_loads = 0xFFFFFFFF;  // the level's moby arrays that enemy is of
    bool left_live = false;         // the left stick off center (the assist's tracking runs while a stick moves)
    std::uint32_t frame_no = 0;     // frames of the mod's own (frame()), to tell consecutive ticks
    V3 hero_seen{0, 0, 0};          // where he was last frame (seen every frame, the boom's or not)
    std::uint32_t hero_seen_frame = 0;
    V3 hero_step{0, 0, 0};          // how far he went in the last tick
    int fp_ease = 0;                // Aim Movement's ease in: ticks so far (0 none)
    float fp_ease_from = 0;         // the boom's length when it began
    bool boom_owned = false;
    float boom_lift = 0, boom_length = 0;
    int boom_clear = 0;
    bool aim_held = false;  // the player's Aim button this tick
    bool boom_fresh = false;
    float boom_yaw = 0, boom_turn = 0, boom_yaw_written = 0;  // in the up's frame (the world's on level ground)
    float builtin_turn = 0, builtin_turn_before = 0;  // the turn of OpenRAC's own mouse and gyro, this tick and the last
    // The mouse's part of it, and whether OpenRAC's own mouse turns the follow camera's eye by it too
    // (camera.ipp: the boom written that turn short).
    float mouse_turn = 0, mouse_turn_before = 0;
    bool builtin_mouse = true;
    // The boom's heading and the one last written, as directions in the world: carried along the
    // ground as the up turns (a planetoid's), so the frame's own turning never turns the view.
    V3 boom_heading{1, 0, 0}, boom_heading_written{1, 0, 0};
    V3 boom_up{0, 0, 1};  // the up the headings were last taken in
    // Hybrid's switch to the boom: taken from the picture as it was (take_picture), the game's look down
    // then eased away over take_ease ticks.
    bool take_picture = false;
    int hybrid_off_for = 0;  // reports since Hybrid last wanted the boom (hybrid_pad)
    bool take_yaw_set = false;
    float take_yaw = 0.0f;
    float take_drop = 0.0f;
    int take_ease = 0;
    // The moby the boom turns with (the one he stands on, or jumped from) and its class and heading
    // (its rot.z) last tick.
    gaddr carry_moby = 0;
    std::int16_t carry_class = 0;
    float carry_yaw = 0;
    std::uint8_t page_buttons = 0;
    bool aim_input = false;  // the game's aim button held in the last report
    // Aim with movement (Modern, Aim Movement: On): first person while the aim button is held.
    bool aim_move = true;
    int auto_target = kTargetStandard;  // Auto Target (kTargetOff, kTargetStandard, kTargetOn)
    // Auto Target: On, in first person: the moby its search found last tick and for how many ticks,
    // the one locked, and the gun it is for.
    gaddr fpl_seen = 0, fpl_lock = 0, fpl_gun = 0;
    std::int16_t fpl_class = 0;  // the class fpl_lock was locked as
    int fpl_ticks = 0;
    bool fp_want = false;      // the aim button held, on foot (from the pad)
    bool fp_active = false;    // the mod turned first person on
    bool tp_active = false;    // the mod turned the player's own first person off (Aim held)
    int faded = 0x80;          // the alpha the boom last gave Ratchet (0x80 his own)
    gaddr backpack = 0;        // Clank on his back (faded with him), 0 not found
    std::uint32_t backpack_seek = 0;  // the tick he may be looked for again
    bool in_turret = false;    // manning a turret (frame), for the pad's Fire
    bool turret_snivelak = false;      // that turret is Snivelak's (frame), for the pad's left stick
    bool turret_stick_theirs = false;  // in this turret the right stick is OpenRAC's mouse and gyro (frame)
    bool raw_strafe = false;   // L2 or R2 held on the pad as it came to the mod (OpenRAC's gyro "while aiming")
    float last_want = 1e9f;    // the room behind him the boom found last tick
    V3 fp_up{0, 0, 1};         // the up the game's first person was turned about last tick (first_person_carry)
    bool fp_refused = false;   // the game did not take it: the game's aim this press
    int fp_wait = 0;
    std::int32_t fp_saved = 0;  // the player's own first-person setting, put back after
    int fp_grace = 0;          // ticks after leaving it: the boom keeps the view's direction
    float boom_speed = 0.0f;   // the ease out's speed, u a tick (0: not easing)
    float anchor_room = 1.0f;
    float want_ring[30] = {};  // the boom's want, the last kWantHold ticks
    int want_at = 0;
    // Deadlocked's eye (camera.ipp): its height over his feet, sprung, and the jump hold (the eye
    // kept level through a jump while he is under kJumpHold over where he left the ground).
    bool plat_floor = false;  // the moby he stands on (or jumped from) is the camera's floor past its rim
    float plat_floor_h = 0.0f;
    float eye_h = 2.0f, eye_v = 0.0f;
    bool robot_snap = false;   // the boom just took over the Hypnomatic's robot: to its own length (camera.ipp)
    float robot_zoom = 0.0f;   // the robot aiming: 0 out, 1 in
    int robot_owned = 0;       // ticks the picture has been the Modern camera's on the robot (its crosshair after kRobotRingAfter)
    V3 eye_written{0, 0, 0};   // the camera's eye the boom wrote last tick, and how far the game's was from it after its tick
    bool eye_written_ok = false;
    float picture_off = 0.0f;
    float picture_turn = 0.0f;  // and the angle between the picture's forward and the follow camera's
    std::vector<gaddr> robot_shots;  // the Hypnomatic robot's shots already turned at the crosshair (aim.ipp)
    float eye_held = 2.0f;   // the held eye's height over him last tick, in a jump (camera.ipp)
    bool eye_onto = false;   // a jump up onto something: the hold let go, the eye rising as on landing
    // What align_view gave the game's view, for the stick read's fix-up (camera.ipp view_hook_after).
    V3 view_up{0, 0, 1};
    float view_hang_up = 0.0f;
    gaddr view_state = 0;
    long long view_tick = -10;
    bool eye_jump = false, eye_let_go = false;
    V3 eye_takeoff{0, 0, 0};
    gaddr ground_moby = 0;  // the moby he stands on, or stood on up to 2 s ago (a jump off it)
    int ground_moby_ticks = 0;
    float boom_inside = 0;     // this tick, the nearest level face along the boom, with no margin
    bool stick_live = false;   // the right stick off center in the last report (the game's, when it has it)
};

State s;

// Modern's settings in use: Modern, or Hybrid (Modern's whenever it strafes); the menus show them.
bool modern_style() { return s.style != Style::Standard; }
// Auto Target On's first-person lock let go (out of first person, out of the mod's aim, a new level).
void forget_lock() {
    s.fpl_seen = s.fpl_lock = s.fpl_gun = 0;
    s.fpl_class = 0;
    s.fpl_ticks = 0;
}

// Crosshair not Off: the center crosshairs are the mod's, in third person, and sized in first.
bool crosshair_shown() { return s.crosshair_size >= 0.05f; }

// The menu's page (see "The menu" below): which is shown, and the drawn page's tab, cursor and the
// presses it takes in its next frame.
double g_page_opened = -100.0;  // art_clock() when the drawn page came up: its header's coming in
double art_clock();
int g_shown = -2;       // the page shown (-1 the hub or the drawn page, a tab's text page, -2 none)
bool g_fancy = false;   // the page can be drawn: mod interface 1.41 and newer, its menu overlay taken
bool g_drawn = false;   // this showing of the page is drawn, else the text pages (decided as it opens)
int g_tab = 0;          // the tab shown on it
int g_cursor = 0;       // the row under the game's cursor
int g_tab_step = 0;     // L1 / R1 pressed on the page
bool g_square = false;  // Square pressed on the page
// Restore Defaults asked on the drawn page: its own confirm, drawn over the page (menu_page.ipp),
// answered by Cross (yes, pad.ipp) or Circle (no, pad.ipp) or Triangle (no: the page's Back, on_main).
bool g_confirm = false;
int g_confirm_answer = -1;  // 1 yes, 0 no, -1 none yet
int g_confirm_guard = 0;     // frames after it closes in which the page takes no change (menu.ipp)
constexpr int kConfirmGuardFrames = 12;

// OpenRAC's own mouse and gyro settings (its built-in keyboard-mouse mod): see kbm_refresh.
struct Kbm {
    float sens_x = 1.0f, sens_y = 1.0f;
    bool invert_y = false, capture = true;
    std::string gyro = "off";  // off, always, aiming
    float gyro_x = 2.0f, gyro_y = 2.0f;
    bool gyro_invert_x = false, gyro_invert_y = false;
    std::string gyro_space = "player";
    float gyro_dead_zone = 0.0f, gyro_smoothing = 3.0f;  // degrees a second, as its settings give them
    bool gyro_calibrate = true;
    std::string gyro_button = "none", gyro_button_action = "enable";
    // The play actions' binds the menu shows (kKbmActions'), each as OpenRAC's setting holds it
    // ("KeyF,MouseMiddle": up to two names of openrac/keys.h).
    std::string binds[14] = {"KeyW", "KeyS", "KeyA", "KeyD", "AltLeft", "Space", "MouseLeft", "MouseRight", "KeyF,MouseMiddle",
                             "ControlLeft,KeyC", "ShiftLeft", "KeyV,MouseBack", "", "KeyR,MouseForward"};
};
Kbm g_kbm;
// OpenRAC's play actions the menu's keyboard shows, by their settings' keys (its kbm.hpp kActions,
// in the order of Kbm::binds), and the pad's button each presses in play (its buttons_for; the four
// moves the left stick).
enum KbmAction { kKbmForward, kKbmBack, kKbmLeft, kKbmRight, kKbmWalk, kKbmJump, kKbmFire, kKbmQuickSelect, kKbmWrench, kKbmCrouch,
                 kKbmStrafe, kKbmFirstPerson, kKbmAim, kKbmR2, kKbmCount };
constexpr const char* kKbmKeys[kKbmCount] = {"move_forward", "move_back", "move_left", "move_right", "walk", "jump", "fire",
                                             "quick_select", "wrench", "crouch", "strafe", "first_person", "aim", "r2"};
// An action's binds. (Test builds: DEAD_AIM_TEST_PAD=keys_left or keys_arrows, OpenRAC's Left-handed
// and Arrow keys presets' instead, for pictures of the page as it is drawn for them.)
const std::string& kbm_bind(int action) {
#ifdef DEAD_AIM_TEST_CLOCK
    if (const char* pad = std::getenv("DEAD_AIM_TEST_PAD"); pad != nullptr && pad[0] == 'k') {
        static const std::string left[kKbmCount] = {"KeyI", "KeyK", "KeyJ", "KeyL", "AltRight", "Space", "MouseLeft", "MouseRight",
                                                    "KeyH,MouseMiddle", "ControlRight,KeyN", "ShiftRight", "KeyU,MouseBack", "",
                                                    "KeyY,MouseForward"};
        static const std::string arrows[kKbmCount] = {"ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "AltRight", "Space", "MouseLeft",
                                                      "MouseRight", "KeyF,MouseMiddle", "ControlRight,KeyC", "ShiftRight", "KeyV,MouseBack",
                                                      "", "KeyR,MouseForward"};
        const std::string which = pad;
        if (which == "keys_left") return left[action];
        if (which == "keys_arrows") return arrows[action];
        static const Kbm defaults;
        return defaults.binds[action];
    }
#endif
    return g_kbm.binds[action];
}
constexpr float kRadiansPerPixel = 0.0015f;  // OpenRAC's mouse: a pixel's turn at sensitivity 1 (kbm::DirectLook)
bool kbm_gyro_on() { return g_kbm.gyro == "always" || g_kbm.gyro == "aiming"; }

// OpenRAC's gyro settings as its filter takes them (its keyboard-mouse core.hpp, read_gyro).
gyro::GyroOptions kbm_gyro_options() {
    gyro::GyroOptions o;
    o.enabled = kbm_gyro_on();
    o.space = gyro::gyro_space_from(g_kbm.gyro_space.c_str());
    o.sensitivity_x = g_kbm.gyro_x;
    o.sensitivity_y = g_kbm.gyro_y;
    o.invert_x = g_kbm.gyro_invert_x;
    o.invert_y = g_kbm.gyro_invert_y;
    o.dead_zone = g_kbm.gyro_dead_zone * 0.017453292f;
    o.smoothing = g_kbm.gyro_smoothing * 0.017453292f;
    o.auto_calibrate = g_kbm.gyro_calibrate;
    o.button = gyro::gyro_button_of(g_kbm.gyro_button);
    o.button_action = gyro::gyro_button_action_from(g_kbm.gyro_button_action.c_str());
    return o;
}

// Whether this OpenRAC has the built-in keyboard, mouse and gyro (its mod listed, with a mouse and a
// gyro setting): found once (kbm_refresh).
bool g_builtin_input = false;
bool g_builtin_known = false;

// Whether OpenRAC's built-in keyboard, mouse and gyro are there to turn the camera (every build
// Dead Aim loads on has them; false only while they are not found, or turned off).
bool openrac_input() {
    return g_builtin_input;
}

// What the mouse and gyro ask of the view this tick, in radians: a turn (> 0 left) and a pitch
// (> 0 up).
struct Look {
    float yaw = 0, pitch = 0;
    float mouse_yaw = 0;  // the mouse's part of the turn
};

// A thrown Spiderbot or Tankbot while it is steered (the hero's state 0x1C), Modern: the follow
// camera is kept the game's camera (frame.ipp) and hangs from the bot (body_position), so the boom,
// its stick and its walls are Ratchet's; the bot goes along the view as he does.
struct BotCam {
    gaddr bot = 0;       // the bot steered (0: none)
    bool aim = false;    // Aim held (pad.ipp, remote_bot): the view zooms in
    bool strafe = false; // strafing: it faces the view, walks where the stick says, shoots at the crosshair
    bool toggled = false, toggle_was = false;  // Toggle strafe's latch
};
BotCam g_bot;
constexpr std::int16_t kSpiderBotClass = 0xB58, kTurretSpiderBotClass = 0xE79;

// The game's first person showing (further down, with its view).
bool first_person_on(const openrac::Mod& mod, const openrac::Memory& memory);
void game_font_tick(const openrac::Mod& mod, const openrac::Memory& memory);
void figures_tick(const openrac::Mod& mod, const openrac::Memory& memory);
void set_camera_invert(int i);


// Other mods Dead Aim makes room for, found once the game plays (before then, looked for each time):
// where both want the same thing, the other mod's way is kept and Dead Aim's steps aside.
struct Others {
    bool known = false;
    bool auto_gadgets = false;       // Joebannerlord's Auto Gadgets: Circle at a gadget's target is its
    bool contextual_wrench = false;  // Joebannerlord's Contextual Wrench and Fire: L2 and R2 are its
    bool steam_deck = false;         // Steam Deck Pack: it turns the mouse (Steam Input's gyro and trackpad) into the right stick
};
Others g_others;
const Others& others() {
    if (!g_others.known && s.mod != nullptr) {
        Others o;
        for (const auto& other : s.mod->mods()) {
            if (other.id == "rac2-auto-gadgets") o.auto_gadgets = true;
            if (other.id == "rac2-contextual-wrench") o.contextual_wrench = true;
            if (other.id == "steam-deck-pack") o.steam_deck = true;
        }
        o.known = s.mod->play_status().phase == OPENRAC_PLAY_PLAYING;
        g_others = o;
    }
    return g_others;
}
// The shoulders another mod takes (strafe::Config::passed).
std::uint8_t others_shoulders() {
    return others().contextual_wrench ? static_cast<std::uint8_t>((1u << strafe::kShoulderL2) | (1u << strafe::kShoulderR2)) : 0;
}

// A setting told to the launcher (a change on the page, or the defaults). A value the port refuses
// is logged, once: the page then shows it for this run only.
bool g_told_refused = false;
template <class T>
void save_setting(const char* key, const T& value) {
    if (!s.mod->set_setting(key, value) && !g_told_refused) {
        s.mod->warn(std::string("OpenRAC refused a value of ") + key + ": the page keeps it for this run only");
        g_told_refused = true;
    }
}

// The index of `value` among a setting's values, or `fallback` for none of them.
template <std::size_t N>
int index_of(const char* const (&values)[N], const std::string& value, int fallback) {
    for (std::size_t i = 0; i < N; ++i) {
        if (value == values[i]) return static_cast<int>(i);
    }
    return fallback;
}

void set_modern(bool modern);
void set_style(Style style);

void read_config(const openrac::Mod& mod) {
    s.lock = static_cast<Lock>(index_of(kLockValues, mod.setting<std::string>("lock_mode"), static_cast<int>(Lock::Weapon)));
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        s.config.actions[i] = strafe::action_from_value(mod.setting<std::string>(strafe::kShoulderInfo[i].key));
    }
    {
        const std::string l3 = mod.setting<std::string>("l3");
        s.config.l3 = l3.empty() ? strafe::Config{}.l3 : strafe::action_from_value(l3);
    }
    s.crouch = static_cast<CrouchMode>(index_of(kCrouchValues, mod.setting<std::string>("crouch"), 1));
    s.strafe_jump = static_cast<StrafeJumpMode>(index_of(kStrafeJumpValues, mod.setting<std::string>("strafe_jump"), 1));
    g_auto.tier =
        static_cast<AutoTier>(index_of(kAutoValues, mod.setting<std::string>("auto_gadgets"), static_cast<int>(AutoTier::All)));
    const Style style = static_cast<Style>(index_of(kStyleValues, mod.setting<std::string>("camera_style"), static_cast<int>(Style::Hybrid)));
    if (style != s.style) set_style(style);
    s.crosshair_size = std::clamp(static_cast<float>(mod.setting<double>("crosshair_size")), 0.0f, 1.5f);
    s.crosshair_first_person = mod.setting<bool>("crosshair_first_person");
    s.aim_move = index_of(kAimValues, mod.setting<std::string>("aim_control"), 0) == 0;
    s.auto_target = index_of(kTargetValues, mod.setting<std::string>("auto_target"), kTargetStandard);
    s.camera_speed = kTurnNormal;
    {
        const std::string v = mod.setting<std::string>("camera_speed");
        for (int i = 0; i < kTurnSteps_count; ++i) {
            if (v == kTurnSteps[i].value) s.camera_speed = i;
        }
    }
    s.vertical = index_of(kVerticalValues, mod.setting<std::string>("vertical_sensitivity"), 0);
    s.vertical_custom = std::clamp(static_cast<float>(mod.setting<double>("vertical_sensitivity_custom")), 0.3f, 2.0f);
    s.assist_style = kAssistDeadlocked;
    {
        const std::string v = mod.setting<std::string>("aim_assist");
        for (int i = 0; i < kAssistSteps_count; ++i) {
            if (v == kAssistSteps[i].value) s.assist_style = i;
        }
    }
    s.camera_invert = index_of(kInvertValues, mod.setting<std::string>("camera_invert"), 3);
    s.distance_style = index_of(kDistanceValues, mod.setting<std::string>("camera_distance"), 0);
}
