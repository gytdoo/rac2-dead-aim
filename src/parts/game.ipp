// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the game's addresses
// on each disc, and the small helpers the parts below share.

// ---------------------------------------------------------------------------------------------
// The game
// ---------------------------------------------------------------------------------------------

// The three discs: USA v1.01 (OpenRAC's "ntsc"), USA v2.00 ("ntsc2") and PAL ("pal"). Set at load.
// The PAL addresses are carried from v1.01's by the code that uses them (each use in v1.01's code
// read in the same instruction of the same function on PAL, a mapping that gives v2.00's known ones
// back exactly).
bool g_v200 = false, g_pal = false;

// A global at its address on each disc.
struct ByDisc {
    gaddr v101, v200, pal;
};

gaddr on_disc(ByDisc a) { return g_pal ? a.pal : g_v200 ? a.v200 : a.v101; }

// The executable's data from the pad's record up to Ratchet's, 0x80 further on PAL than on either
// USA disc (every use of it in the code moves by 0x80, his record's 1381 included): an address as on
// the USA discs, read as this disc's.
gaddr g_boot_shift = 0;
struct BootData {
    gaddr usa;
    constexpr BootData operator+(gaddr off) const { return {usa + off}; }
    constexpr BootData operator+(int off) const { return {usa + static_cast<gaddr>(off)}; }
    operator gaddr() const { return usa + g_boot_shift; }
};

// The game's tick: 60 a second on the USA discs, 50 on PAL (OpenRAC runs each disc's game at its own
// rate: 900 ticks take 15 s on NTSC and 18 on PAL; PAL's own code is retuned for it, its speeds a
// fifth more a tick). The mod's own speeds, ramps, eases and waits are written a 60th of a second at
// a time; on PAL each is taken to the same per second. (Waits on the game, and the game's own
// counters, stay in its ticks: PAL's game counts its own.)
float g_tick = 1.0f;  // a tick in 60ths of a second: 1, or 1.2 on PAL
inline float per_tick(float v) { return v * g_tick; }            // a speed
inline float per_tick2(float v) { return v * g_tick * g_tick; }  // an acceleration (a speed's change a tick)
inline float ease_tick(float k) { return 1.0f - std::pow(1.0f - k, g_tick); }  // a share of a gap closed a tick
inline int ticks_for(int n) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(n) / g_tick))); }  // a wait

// A global of the executable (relocate) or of level 0's program (relocate_level), for the code
// loaded now.
gaddr boot_global(const openrac::Mod& mod, ByDisc a) { return mod.relocate(on_disc(a)); }
gaddr level0_global(const openrac::Mod& mod, ByDisc a) { return mod.relocate_level(0, on_disc(a)); }

// A function of each level's program, by level (0 to 30; 0 where a level has none): the v1.01 list,
// the v2.00 one, then PAL's.
constexpr int kLevels = 31;
struct PerLevel {
    gaddr v101[kLevels], v200[kLevels], pal[kLevels];
};

// The hero record (D_00189E20 on both USA discs; PAL's 0x80 on) and the fields read of it.
constexpr BootData kHero{0x00189E20};
constexpr BootData kHeroAimMode = kHero + 0x1500;  // s32: first person, the aim some weapons take instead of state 29
constexpr BootData kHeroPosition = kHero + 0x80;    // f32[3]
constexpr BootData kHeroFacing = kHero + 0x98;      // f32: the way he faces, radians (rot.z)
constexpr BootData kHeroAimPitch = kHero + 0x774;   // f32: aiming, how far he looks down, radians (< 0 up)
constexpr BootData kHeroAimYaw = kHero + 0x778;     // f32: aiming, the way he looks, radians
// Aiming (the Aim button held, state 29): the right stick turns his facing and moves the aim
// pitch at a rate (seen by holding them in play); the follow camera stands still.
constexpr std::int32_t kAimState = 29;
// The follow camera's tilt (its state +0x1C8, -1..1; +0x1CC how fast it moves): what the right
// stick's y drives toward (seen by holding the stick).
constexpr gaddr kStateTilt = 0x1C8, kStateTiltSpeed = 0x1CC;
constexpr BootData kHeroItem = kHero + 0x1248;      // s32: the item in hand
constexpr BootData kHeroVehicle = kHero + 0x1830;   // u32: the vehicle he rides, 0 on foot
constexpr BootData kHeroMoby = kHero + 0x2290;      // u32: his moby
constexpr BootData kHeroState = kHero + 0x2294;     // s32: his state
// s16: strafing as the game counts it: set each tick L2 or R2 is held, then counted down (rac2-decomp
// L18_002C4000.c:101-104); its jump tests it for the flip (strafe::StrafeJump).
constexpr BootData kHeroStrafing = kHero + 0x1454;
constexpr BootData kHeroHand = kHero + 0x1220;            // u32: the moby in his hand
constexpr std::int16_t kSpiderbotGloveClass = 0x0907, kTankbotGloveClass = 0x0E7A;  // the glove in his hand
constexpr std::int32_t kRemoteState = 0x1C;      // his state steering a thrown Spiderbot or Visibomb (Circle ends it)
constexpr BootData kHeroGroup = kHero + 0x229C;     // s32: his state's group
constexpr BootData kHeroNoUpdate = kHero + 0x22BD;  // u8: his update stopped
constexpr BootData kHeroHealth = kHero + 0x24CC;    // s32
constexpr BootData kHeroForm = kHero + 0x22B4;      // u8: his form: 0 Ratchet, 1 Clank, 2 Giant Clank, 4 the Hypnomatic's robot
// The resident pad 0 (g_pad_state, D_00138180 on both USA discs; PAL's 0x80 on): its mode,
// non-zero while a scene or a menu masks the pad.
constexpr BootData kPadMode = BootData{0x00138180} + 0x1CC;
constexpr BootData kPadHeld = BootData{0x00138180} + 0x1A0;  // u32: the buttons the game saw held last poll
// The moby table's first and end pointers (+0, +8), the executable's; its records, 0x100 bytes each.
constexpr ByDisc kMobyTable{0x001B1B5C, 0x001B1ADC, 0x001B1B5C};
constexpr gaddr kMobyRecord = 0x100;
constexpr gaddr kMobyClass = 0xAA;  // s16 of a moby
constexpr gaddr kMobyVars = 0x68;   // u32 of a moby: its own vars
constexpr int kClankClass = 87;     // the hero's moby while the player is Clank
// The Hypnomatic's robot (form 4; docs/notes/rac2-robot-and-turret-controls.md): its body is the hero
// moby; every robot fires its gun with Square (the Receiver Bot too, in play) and its Circle is the
// Hypnomatic's beam.
constexpr std::uint8_t kRobotForm = 4;

// The groups of the hero's states (hero +0x229C; docs/notes/rac2-special-situations.md). On foot:
// standing, moving, jumping, crouching, landing; the player's buttons are the mod's.
bool foot_group(std::int32_t group) {
    return group == 0 || group == 1 || group == 2 || group == 4 || group == 0xC;
}

// A move of his own begun on foot (ledges 3, the hover 5, melee and throws 6, 7, 8, 10, the
// swingshot 13, 14, 33, grinding 15, 16, deadly liquid 25, 26, charge boots 28, the Levitator 30):
// the buttons still the player's mapping (a held Jump keeps hovering), no strafe.
bool move_group(std::int32_t group) {
    switch (group) {
        case 3: case 5: case 6: case 7: case 8: case 10: case 13: case 14: case 15: case 16:
        case 25: case 26: case 28: case 30: case 33: return true;
        default: return false;
    }
}

// The swingshot and grinding: the game steers there, and aims for him.
bool swing_or_grind(std::int32_t group) {
    return group == 13 || group == 14 || group == 33 || group == 15 || group == 16;
}

// Scripted walks (to a vendor, a door): on foot by group, but the game's.
bool scripted_state(std::int32_t state) {
    return state == 0x62 || state == 0x63 || state == 0x64;
}

// Levels whose controls are their own: space combat (Feltzin 5, Hrugis 10, Gorn 15, Wupash 25)
// and Giant Clank's fights in orbit (Dobbo 22, Damosel 23).
bool raw_level(int level) {
    return level == 5 || level == 10 || level == 15 || level == 25 || level == 22 || level == 23;
}

// The weapons by item number (Contextual Wrench and Fire's is_weapon): not the wrench (10) or a
// gadget.
constexpr bool is_weapon(int item) {
    return (item >= 22 && item <= 32) || (item >= 41 && item <= 45) || item == 12 || item == 14
        || item == 16 || item == 17 || item == 18 || item == 37 || item == 53 || item == 9;
}

// The follow camera (rac2-decomp src/levels/shared/L00_004224D0*.c). g_follow_camera_object, a
// level 0 program global, points at it: its rows (+0x00 forward, +0x10 right, +0x20 up), its eye
// (+0x30), its state (+0x70). USA v1.01 has the pointer at D_L00_001B8E10; USA v2.00 0x80 below
// (found by its shape, checked in play). The state (CameraVars; its reset writes these): +0x00 and
// +0x210 copies of the eye, +0xB0 the pivot behind the hero the orbit is measured from, +0x160 the
// orbit (eye - pivot) and +0x170 its smoothed copy.
constexpr ByDisc kFollowCamera{0x001B8E10, 0x001B8E10 - 0x80, 0x001B8E50};
constexpr gaddr kCamEye = 0x30;
constexpr gaddr kCamState = 0x70;
constexpr gaddr kCamType = 0x86;  // s16: 0 the follow camera, 4 the aim camera
constexpr std::int16_t kAimCameraType = 4;
// The camera block's phase, an s16 0x100 above the slot: not 0 while another camera blends in or out.
constexpr gaddr kPhaseAboveSlot = 0x100;
constexpr gaddr kStatePivot = 0xB0;
constexpr gaddr kStateOrbits[] = {0x160, 0x170};
constexpr gaddr kStateEyes[] = {0x00, 0x210};

constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;
constexpr int kRightStickX = 2, kRightStickY = 3;

// An angle brought into -pi..pi (0 for one that is no number).
float wrap_pi(float a) { return std::isfinite(a) ? std::remainder(a, 2 * kPi) : 0.0f; }
