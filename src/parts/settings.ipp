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
// up and left looks left, as games do now). A new game starts with the rows the title has; a loaded
// one brings its own.
constexpr const char* kInvertValues[] = {"off", "vertical", "horizontal", "both"};
constexpr const char* kInvertNames[] = {"Off", "Vertical", "Horizontal", "Both"};
constexpr ByDisc kCameraUpDown{0x001A7BA4, 0x001A7BAC, 0x001A7C2C};     // u8: Up/Down movement (g_invert_aim_option)
constexpr ByDisc kCameraLeftRight{0x001A7BA8, 0x001A7BB0, 0x001A7C30};  // u8: Left/Right movement
constexpr ByDisc kPlayTime{0x001A7BC0, 0x001A7BC8, 0x001A7C48};         // s32: the game's play time in 60ths of a second, its save's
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
    bool target_marked = false;  // the gun in his hand put a marker on a target in the tick just run
    bool stick_owned = false;  // the mod reads the right stick in third person (the game sees it at rest)
    bool stick_x_owned = false;  // Hybrid, the game's camera up: the stick's x is the mod's (the game sees it at rest)
    V3 hybrid_goal{0, 0, 0};     // the game's goal orbit as hybrid_turn left it last tick
    float hybrid_yaw = 0;        // the turn hybrid_turn gave it then (what the game may take back of it)
    bool hybrid_goal_set = false;
    float stick_x = 0, stick_y = 0;  // the right stick, -1..1 (x right, y down)
    float stick_yaw_rate = 0, stick_pitch_rate = 0;  // radians a tick
    float zoom = 1.0f;  // the picture's field of view over its usual one: under 1 in the rifles' scope (frame.ipp)
    int camera_speed = kTurnNormal;  // Turn Speed: a step of kTurnSteps, Deadlocked's Normal by default
    int vertical = 0;             // Vertical Sensitivity: 0 Deadlocked's, 1 Up Your Arsenal's, 2 Custom
    float vertical_custom = 0.7f; // Custom Sensitivity: the vertical speed as a share of the horizontal
    int quick_ticks = 0;            // ticks the stick has been held right over (Deadlocked's quick turn)
    int assist_style = kAssistDeadlocked;  // Aim Assist: a step of kAssistSteps (0 off), Deadlocked's by default
    bool pull_seen = false;                // the game's first-person pull seen where the mod looks for it (aim_pull)
    float pull_kept = 0.75f;               // and its value there
    int camera_invert = 3;          // Invert Settings for a new game (kInvertValues): Both (up looks up, left looks left)
    bool at_title = false;          // at the title the tick before: its first tick sets the game's camera rows
    int distance_style = 0;         // Position: 0 Deadlocked's, 1 the game's own
    std::uint32_t boom_wrote = 0;   // the tick the boom last wrote the camera (hold_springs)
    // Since then, with the view another camera's: a place's own had it (not the follow camera, nor the game's aim), and the
    // player looked meanwhile (the right stick, the mouse or the gyro, an aim, first person, Hybrid's own camera).
    bool away_place = false, away_looked = false;
    float close_drop = 0.0f;        // the hang point lowered toward his eyes, coming in close
    bool springs_held = false;      // the game's eye springs stilled (hold_springs)
    float springs_saved[4] = {};
    std::uint32_t springs_loads = 0;
    float assist = 0;               // its weight now (0..1): the stick slowed, the view drawn along
    gaddr assist_target = 0;        // the enemy it has
    V3 assist_rel{0, 0, 0};         // where that enemy was from him last tick
    std::uint32_t assist_loads = 0xFFFFFFFF;  // the level's moby arrays that enemy is of
    bool left_live = false;         // the left stick off center (the assist's tracking runs while a stick moves)
    bool looks_by_hand = false;     // the mouse or the gyro turned the view last, not the right stick
    std::uint32_t frame_no = 0;     // frames of the mod's own (frame()), to tell consecutive ticks
    bool stopped = false;           // a menu has the game stopped this frame (stopped_frame): the mod stands still too
    std::int32_t stopped_state = -1, stopped_ticks = -1;  // his state and its ticks the frame before
    V3 hero_seen{0, 0, 0};          // where he was last frame (seen every frame, the boom's or not)
    std::uint32_t hero_seen_frame = 0;
    V3 hero_step{0, 0, 0};          // how far he went in the last tick
    int fp_ease = 0;                // Aim Movement's ease in: ticks so far (0 none)
    float fp_ease_from = 0;         // the boom's length when it began
    float fp_ease_speed = 0;        // how far it took the boom in the last tick (it comes to rest by that, let go)
    bool boom_owned = false;
    bool aim_written = false;  // the last tick's end left the guns' aim on the crosshair's point (aim_frame)
    float boom_lift = 0, boom_length = 0;
    float lift_before_bot = 0;  // its lift as a bot was taken over: back with Ratchet's own camera after it
    int boom_clear = 0;
    bool aim_held = false;  // the player's Aim button this tick
    bool strafe_asked = false;  // a Strafe button of the player's own, held or switched on
    bool boom_fresh = false;
    float boom_yaw = 0, boom_turn = 0, boom_yaw_written = 0;  // in the up's frame (the world's on level ground)
    float boom_drop = 0;  // how far under the eye's way it looks, of its length (boom_look)
    // The turn of OpenRAC's own mouse and gyro, this tick and the last, and all they turned of late (either way).
    float builtin_turn = 0, builtin_turn_before = 0, builtin_lately = 0;
    // The mouse's and the gyro's parts of it in the boom's view, and whether OpenRAC's own mouse turns the
    // follow camera's eye by it too (camera.ipp: the boom written that turn short).
    float mouse_turn = 0, mouse_turn_before = 0, gyro_turn = 0, gyro_turn_before = 0;
    bool builtin_mouse = true;
    float port_mouse_share = 1.0f;  // the share of the mouse's turn OpenRAC last turned the follow camera by: its own Aim key's, or whole
    // What of them OpenRAC turns the eye by in the tick the boom was last written for (port_turn_to_come), and
    // by how much the boom was written short for it.
    bool port_on = false, mouse_left = false, gyro_left = false;
    float boom_ahead = 0.0f;
    // The eye's offset as the follow camera's stick read left it (view_hook_after), OpenRAC's own turn yet to come:
    // where it is by the next frame tells that turn.
    V3 port_eye{0, 0, 0}, port_eye_up{0, 0, 1};
    gaddr port_eye_state = 0;
    std::uint32_t port_eye_tick = 0;
    float port_own = 0.0f;  // the mod's own turn of it since
    // The gyro as OpenRAC read it against the mod's own reading (take_port_turn): apart by so much of late, the most
    // either read of late, and no turn of OpenRAC's there at all (another controller's gyro).
    float gyro_apart = 0.0f, gyro_most = 0.0f;
    int gyro_seen = 0;
    bool gyro_alone = false;
    int gyro_live = 0;           // ticks the reader still counts as giving motion (its samples do not come in every tick)
    bool gyro_shared = false;    // the boom takes the gyro's turn, by the mod's own reading
    bool gyro_unwanted = false;  // the boom is not to be turned by the gyro now (OpenRAC's "only while aiming")
    int reset_left = 0;          // ticks left of OpenRAC's Reset camera key's swing behind him (on_pad, boom_tick)
    std::uint32_t aligned_at = 0;  // the last tick the game's own aim had the view
    // The boom's heading and the one last written, as directions in the world: carried along the
    // ground as the up turns (a planetoid's), so the frame's own turning never turns the view.
    V3 boom_heading{1, 0, 0}, boom_heading_written{1, 0, 0};
    V3 boom_up{0, 0, 1};  // the up the headings were last taken in
    // Hybrid's switch to the boom: taken from the picture as it was (take_picture), the game's look down
    // then eased away over take_ease ticks, and with it the tilt back to the boom's own (take_lift in all,
    // take_step of it the next tick).
    bool take_picture = false;
    bool boom_was_view = false;  // the boom was the view last tick
    bool boom_placed = false;    // first person has just put the boom behind him (boom_behind_view)
    long long looking_at = -10;  // the last tick the game's own aim was in its first ticks, its camera yet to come
    bool aim_shot_over = false;  // a Visibomb's flight over, shot out of the game's own aim's view (missile_over, for boom_tick)
    int hybrid_off_for = 0;  // ticks since Hybrid last wanted the boom (hybrid_pad)
    int hybrid_lag_from = 0;  // hybrid_off_for when the game's look point last kept the boom for nothing else (pad.ipp)
    int hybrid_out_from = 0;  // hybrid_off_for when the boom was last in close, or wanted (pad.ipp)
    // Hybrid's let-go in a tick's report, as things were before it, for the Gravity Boots to undo in that tick
    // (hybrid_take_back).
    struct HybridGiven {
        long long frame = -10;
        bool owned = false, stick = false, stick_x = false, take = false;
        float assist = 0.0f, shortfall = -1.0f;  // (-1: none written)
    } hybrid_given;
    long long hybrid_taken_back = -10;  // the tick a let-go was undone in: its stick read the boom's (hybrid_turn_after)
    bool camera_here = false;  // plain play for the mod's camera in the last frame (mod_camera_here): else the game's own
    std::uint32_t hybrid_counted = 0;  // the last of them
    bool take_yaw_set = false;
    float take_yaw = 0.0f;
    float take_drop = 0.0f, take_lift = 0.0f, take_step = 0.0f;
    long long taken_tick = -10;  // the tick the boom last took the game's picture (boom_tick's take_hung)
    // The picture's look turned across off his look point (radians; the game's extra yaw among it), eased away with
    // take_drop; and that turn as the boom last wrote it (boom_look).
    float take_extra = 0.0f, boom_extra = 0.0f;
    // The picture's lift past the boom's highest or lowest (an overhead camera's), eased away with take_drop; and the
    // part of it last shown (boom_look).
    float take_over = 0.0f, over_shown = 0.0f;
    int take_ease = 0, take_ticks = 1;  // (the take's ease left, and its whole length)
    // A picture over him (right over him, or passed on over him, its eye in front looking on away): the boom's eye starts
    // from the picture's and goes to where the boom's steepest leaves it, on its side of him, with the take's ease. The
    // picture's eye, its offset from the boom's found in the boom's first tick (eased out by take_left), and whether that
    // is still to be found.
    V3 take_seen{0, 0, 0}, take_shift{0, 0, 0};
    bool take_shift_new = false;
    float shift_eased = 0.0f;  // (how far into Aim's ease into first person take_shift was last brought down: boom_tick)
    // Out of first person looking steeper than the boom stands: how far down (radians), and the ticks left of easing off it.
    float steeper = 0.0f;
    int steeper_ease = 0;
    long long steeper_tick = -10;  // ... the frame it was last so, for the tick after it (view_hook_after)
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
    int fp_back = 0;           // ticks in which it comes back: the rifles' wait lifted (aim_move_tick)
    bool first_person_lent = false;  // and either undone while a menu is up (menu_frame), till play goes on (menu_over)
    int faded = 0x80;          // the alpha the boom last gave Ratchet (0x80 his own)
    gaddr camera_object = 0;   // the game's camera object (camera.ipp), 0 not found
    std::uint32_t camera_object_seek = 0;  // the tick it may be looked for again
    bool camera_close = false;         // the mod's camera is up, or has left the game's close to him
    bool in_turret = false;    // manning a turret (frame), for the pad's Fire
    bool bot_pad = false;     // the pad last a thrown bot's: what was pressed for it is none of his (hide_presses)
    bool turret_right = false;         // the right stick turns that turret (frame): the left one is off
    int jump_since = 1000;             // reports since Jump came down, as the game sees it (pad)
    int double_tries = 0;              // updates that press was tried as a double jump while he fires
    bool turret_snivelak = false;      // that turret is Snivelak's (frame), for the pad's left stick
    bool turret_stick_theirs = false;  // in this turret the right stick is OpenRAC's mouse and gyro (frame)
    bool raw_strafe = false;   // L2 or R2 held on the pad as it came to the mod (OpenRAC's gyro "while aiming")
    bool raw_look = false;     // its right stick past OpenRAC's dead zone there (OpenRAC's mouse and gyro rest)
    float last_want = 1e9f;    // the room behind him the boom found last tick
    V3 fp_up{0, 0, 1};         // the up the game's first person was turned about last tick (first_person_carry)
    bool fp_refused = false;   // the game did not take it: the game's aim this press
    int fp_wait = 0;
    std::int32_t fp_saved = 0;  // the player's own first-person setting, put back after
    int fp_grace = 0;          // ticks after leaving it: the boom keeps the view's direction
    int remote_grace = 0;      // a thrown bot or a missile steered, and ticks after: the same (frame.ipp)
    bool remote_from_boom = false;  // the boom the view as that began, or since: its heading the way he looks
    bool missile = false;      // the Visibomb Gun's missile in flight as of the last frame (missile_over)
    int swing_hung = 0;        // ticks the Swingshot's camera has been hung up behind something (swing_camera_free)
    gaddr swing_node = 0;      // what he hung on as of the last frame, in that camera
    float boom_speed = 0.0f;   // the ease out's speed, u a tick (0: not easing)
    float boom_in_step = 0.0f;  // how far it came in in the last tick (carried on through a tick's wait: boom_tick)
    int boom_out = 0;          // ticks left of its way out after first person: no wait and no slack in them
    float boom_distance = 0.0f;  // the boom's full length the last tick (0: none)
    float anchor_room = 1.0f;
    V3 hang_at{0, 0, 0};       // where that put the point the boom hangs from, and in which tick
    long long hang_tick = -10;
    V3 boom_body{0, 0, 0};     // where he was in the boom's last tick, and which tick that was (put somewhere else: boom_tick)
    long long boom_body_tick = -10;
    long long put_tick = -1000;        // the tick he was last found put somewhere else, whoever had the camera (a return after a death)
    bool boom_put = false;     // put somewhere else with no picture of the game's there: the boom's length that place's at once
    bool boom_put_carried = false;  // (and the picture there the boom's own, carried with him: no take of it)
    bool boom_turned = false;  // turned to the game's way in one step this tick, its picture not taken: in at once (kTurnedIn)
    V3 roof_at[4] = {};        // where a roof let it be in each of the last kInWayTicks ticks (met: one was there)
    bool roof_met[4] = {};
    float want_ring[30] = {};  // how far what is in the way let the boom go, the last kWantHold ticks
    float want_over[30] = {}, want_high[30] = {};  // and the point it hung from then: over him, and how high along up
    int want_at = 0;
    // Deadlocked's eye (camera.ipp): its height over his feet, sprung, and the jump hold (the eye
    // kept level through a jump while he is under kJumpHold over where he left the ground).
    bool plat_floor = false;  // the moby he stands on (or jumped from) is the camera's floor past its rim
    float plat_floor_h = 0.0f;
    float eye_h = 2.0f, eye_v = 0.0f;
    float eye_stand = 2.0f;  // its height over him standing, the last tick: less in close (close_drop)
    float ease_off = 0.0f;   // Free Movement easing in: how far toward his eyes' height it has the eye (camera.ipp)
    float ease_from = 0.0f;  // and how far it had it as this ease began
    bool robot_snap = false;   // the boom just took over the Hypnomatic's robot: to its own length (camera.ipp)
    float robot_zoom = 0.0f;   // the robot aiming: 0 out, 1 in
    int robot_owned = 0;       // ticks the picture has been the Modern camera's on the robot (its crosshair after kRobotRingAfter)
    V3 eye_written{0, 0, 0};   // the camera's eye the boom wrote last tick, and how far the game's was from it after its tick
    bool eye_written_ok = false;
    float picture_off = 0.0f;
    float picture_turn = 0.0f;  // and the angle between the picture's forward and the follow camera's
    std::vector<gaddr> robot_shots;  // the Hypnomatic robot's shots already turned at the crosshair (aim.ipp)
    float eye_held = 2.0f;   // the held eye's height over him last tick, in a jump (camera.ipp)
    float eye_short = 0.0f;  // how far under its standing height the eye was where the jump was taken from
    bool eye_onto = false;   // a jump up onto something: the hold let go, the eye rising as on landing
    // What align_view gave the game's view, for the stick read's fix-up (camera.ipp view_hook_after).
    V3 view_up{0, 0, 1};
    float view_hang_up = 0.0f, view_look = 0.0f;  // (the hang point's height; the look point's over it, as written)
    float view_added = 0.0f;                       // (the height the game adds over the hang point, as written: view_hook_after)
    V3 view_shift{0, 0, 0};  // (across, the hang point and the look point both off where he is: take_shift's share)
    float look_step = 0.0f;  // the game's spring's step of the latter in a tick
    gaddr view_state = 0;
    long long view_tick = -10;
    long long view_anew = -10;  // the frame in whose tick the game set its follow camera anew (he was put somewhere else)
    V3 hook_orbit{};             // the game's own orbit as it set it in the tick of the frame hook_orbit_tick, before the
    long long hook_orbit_tick = -10;  // boom's was put back (view_hook_after)
    V3 orbit_written{};          // the orbit the boom wrote into the game's camera last (boom_tick's put: carried or not)
    // The game's follow camera given the view with the boom in close (camera.ipp give_tick): ticks left (0: none), that
    // camera, the frame it last ran, the boom's last look, the arm's heading then and its turn since, its eased length
    // and speed.
    int give_left = 0;
    gaddr give_camera = 0;
    long long give_frame = -10;
    V3 give_look{};
    float give_heading = 0.0f, give_turn = 0.0f, give_len = 0.0f, give_speed = 0.0f;
    long long fresh_at = -100;  // the frame the boom last started over from the game's camera (boom_tick)
    bool eye_jump = false, eye_let_go = false;
    V3 eye_takeoff{0, 0, 0};
    gaddr ground_moby = 0;  // the moby he stands on, or stood on up to 2 s ago (a jump off it)
    gaddr boom_touched = 0;  // the moby that touched the camera and took the boom in, as of the frame boom_touched_tick
    long long boom_touched_tick = -10;
    float arm_cap = 1e9f;    // the hang point held under this height over his feet: the way out behind his head met higher up
    float arm_over = 0.0f;   // its height over his feet as the boom last hung from it, as of the frame arm_tick
    long long arm_tick = -10;
    float touched_want = 0.0f;  // what that touch asked of the boom: 0.5 short of where the boom's line met the moby
    float touched_len = 0.0f;  // the boom's length as it touched, and where the camera was then, he was, the boom pointed
    V3 touched_eye{0, 0, 0}, touched_hero{0, 0, 0}, touched_dir{0, 0, 0};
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
    float aim_sens = 1.0f;  // the mouse's share of them while aiming (its Aim sensitivity)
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
    int camera_reset[2] = {OPENRAC_BIND_NONE, OPENRAC_BIND_NONE};  // its Reset camera key's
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
// A setting's binds, each by its name.
std::vector<std::string> bind_names(const std::string& binds) {
    std::vector<std::string> out;
    std::string name;
    for (const char c : binds + ",") {
        if (c == ',' || c == ' ') {
            if (!name.empty()) out.push_back(name);
            name.clear();
        } else {
            name += c;
        }
    }
    return out;
}
constexpr int kResetTicks = 30;       // OpenRAC's Reset camera key: its swing behind him
constexpr int kGyroLive = 60;  // ticks without a sample before the mod's reader of the gyro counts as silent (port_look.ipp)
constexpr float kResetOver = 0.005f;  // radians in a tick: the gyro turning more than this, the hand turns the view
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
    bool gyro = false;    // the gyro's turn is in it
};

// A thrown Spiderbot or Tankbot while it is steered (the hero's state 0x1C), Modern: the follow
// camera is kept the game's camera (frame.ipp) and hangs from the bot (body_position), so the boom,
// its stick and its walls are Ratchet's; the bot goes along the view as he does.
struct BotCam {
    gaddr bot = 0;       // the bot steered (0: none)
    bool aim = false;    // Aim held (pad.ipp, remote_bot): the view zooms in
    bool strafe = false; // strafing: it faces the view, walks where the stick says, shoots at the crosshair
    bool hold_strafe = false;                  // Hold to strafe held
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
float give_length_back(const openrac::Mod& mod, const openrac::Memory& memory);  // camera.ipp
void put_shortfall(const openrac::Mod& mod, const openrac::Memory& memory, float shortfall);  // camera.ipp
float game_point_off(const openrac::Mod& mod, const openrac::Memory& memory);   // camera.ipp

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
