// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): aiming: first
// person, shots where the crosshair points, the reticles, the stick and aim assist.

// First person, the mode the menu turns on once it is unlocked (rac2-decomp
// src/levels/shared/L00_002D3798-aim-g8.c, UpdateHeroAimAndTransitions; docs/notes/rac2-aim-camera.md):
// while hero_is_action_allowed() (the menu's toggle on, the hero playing, not in camera type 5),
// the view is the hero's aim (+0x14E0, a unit vector), which each tick the game turns by the
// stick's eased rates and builds again from its own yaw and pitch (clamped at 1.4835). So the mouse
// and gyro turn that vector; in Aim Movement's first person the mod turns it by the stick too (the
// game's stick held at rest there), elsewhere the game's stick goes on turning it.
// The toggle is an s32 word, g_menu_toggle_option (docs/notes/rac2-aim-movement.md).
constexpr ByDisc kFirstPersonToggle{0x001A7908, 0x001A790C, 0x001A798C};
constexpr BootData kHeroFirstPersonAim = kHero + 0x14E0;
constexpr std::int32_t kNoFirstPersonGroup = 0x14;
constexpr std::int16_t kNoFirstPersonCamera = 5;
constexpr float kFirstPersonPitchMax = 1.4835f;

// Aiming: hero state 29, or the aim camera in use (some weapons, the Chopper's and Multi-Star's
// family, aim through +0x1500 rather than state 29; the camera in use tells either way).
bool aiming_now(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(kHeroState) == kAimState) return true;
    const gaddr rec = memory.read<gaddr>(camera_slot(mod));
    return in_ram(rec) && memory.read<std::int16_t>(rec + kCamType) == kAimCameraType;
}

// The mod's aim: Modern's; and in Hybrid the game's own aim too (Aim Control on Standard), its camera
// the game's: its crosshair, its target and its look on a planetoid are as set all the same.
bool modern_aim(const openrac::Mod& mod, const openrac::Memory& memory) {
    return s.modern || (s.style == Style::Hybrid && (s.aim_input || aiming_now(mod, memory)));
}

bool first_person_on(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(boot_global(mod, kFirstPersonToggle)) == 0) return false;
    if (memory.read<std::uint8_t>(kHeroForm) != 0) return false;
    if (memory.read<std::int32_t>(kHeroGroup) == kNoFirstPersonGroup) return false;
    if (memory.read<std::int32_t>(kHeroHealth) == 0) return false;
    // hero_is_action_allowed's own refusals (a vendor or scene, a turret, the Visibomb, 0x8C).
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    if (state == 0x6F || state == 0x31 || state == 0x1C || state == 0x8C) return false;
    const gaddr rec = memory.read<gaddr>(camera_slot(mod));
    return !(in_ram(rec) && memory.read<std::int16_t>(rec + kCamType) == kNoFirstPersonCamera);
}

// The up the game's first person turns about: straight up, or under custom gravity (its z off -1,
// a planetoid's) his own, his matrix's third row (rac2-decomp UpdateHeroAimAndTransitions,
// L00_002D3798-aim-g8.c:72-152; hero_update_camera_block builds the view about the same row).
constexpr BootData kHeroUpRow = kHero + 0x20;
constexpr BootData kHeroGravity = kHero + 0x2C0;  // his gravity, downward: (0, 0, -1) on level ground
V3 hero_up(const openrac::Memory& memory) {
    const V3 u = read_v3(memory, kHeroUpRow);
    const float l = length(u);
    return l > 0.5f && l < 1.5f ? V3{u.x / l, u.y / l, u.z / l} : V3{0, 0, 1};
}
V3 first_person_up(const openrac::Memory& memory) {
    return memory.read<float>(kHeroGravity + 8) > -0.99f ? hero_up(memory) : V3{0, 0, 1};
}

void first_person_tick(const openrac::Memory& memory, float yaw, float pitch) {
    if (yaw == 0.0f && pitch == 0.0f) return;
    const Frame fr = frame_about(first_person_up(memory));
    const V3 l = fr.to_local(read_v3(memory, kHeroFirstPersonAim));
    const float lift = std::clamp(std::atan2(l.z, std::sqrt(l.x * l.x + l.y * l.y)) + pitch, -kFirstPersonPitchMax, kFirstPersonPitchMax);
    const float heading = std::atan2(l.y, l.x) + yaw;
    write_v3(memory, kHeroFirstPersonAim, fr.to_world({std::cos(lift) * std::cos(heading), std::cos(lift) * std::sin(heading), std::sin(lift)}));
}

// Under custom gravity the game keeps its first person's look fixed in the world while his up turns
// as he walks round a planetoid: off the top its view tips toward the ground, then into space. So
// each tick the look is turned as his up turned, as the game turns its shots in flight
// (part_steer_effect_direction): a level look stays level.
// Under any gravity, the world's too (below), not by the game's switch to straight up within 8 degrees
// of it (that would turn the look by those degrees at once). Carried while the first-person option is on
// (through a vendor or a lift too), first person shows or he aims, where the aim is the mod's
// (modern_aim: Modern, and Hybrid while aiming; Standard leaves the game's views as they are). A
// turn of more than kCarryMost in a tick (a respawn, a new level) is taken as it is, not as his
// walking round.
// Turned as the camera's up turns, which follows his (camera_up): the up the boom keeps its tilt by, so
// the look Aim lets go of is the boom's tilt still. Not his own: in a Gravity Boots jump between the
// surfaces of Oozla's walkway it flips between two ways each tick, 5 degrees apart (the camera's eases
// on smoothly), and the first person view, turned with it, shook by as much each tick.
// (Under the world's gravity too, where the camera's up is straight up: off a Gravity Boots surface the game eases it
// back to straight over some 40 ticks. Taken as straight up the moment its gravity went off, the up turned 45 degrees in
// the one tick, past kCarryMost, and was not carried: first person kept the tilt the walkway had given it, and the
// camera behind took that tilt as the player's when Aim was let go, soak18-12241 11/3. In 0.4.2 too.)
constexpr float kCarryMost = 0.985f;  // the cosine of 10 degrees; walking a planetoid turns it ~0.5 a tick
void first_person_carry(const openrac::Mod& mod, const openrac::Memory& memory) {
    const V3 up = camera_up(mod, memory);
    const V3 was = s.fp_up;
    s.fp_up = up;
    const bool option = memory.read<std::int32_t>(boot_global(mod, kFirstPersonToggle)) != 0;
    if (!modern_aim(mod, memory) || !(option || first_person_on(mod, memory) || aiming_now(mod, memory))) return;
    const V3 axis = vec::cross(was, up);
    const float sn = length(axis), c = vec::dot(was, up);
    if (sn < 1e-6f || c < kCarryMost) return;
    const V3 k = vec::mul(axis, 1.0f / sn);
    const V3 v = read_v3(memory, kHeroFirstPersonAim);
    write_v3(memory, kHeroFirstPersonAim,
             vec::add(vec::add(vec::mul(v, c), vec::mul(vec::cross(k, v), sn)), vec::mul(k, vec::dot(k, v) * (1.0f - c))));
}

// The game's own first person pulls the view toward an enemy along it, whatever is in his hand (within 30
// units; rac2-decomp L00_002D3798-aim-g8.c:104-129, UpdateHeroAimAndTransitions, g_aim_correction_scale, its
// only reader). Aim Assist on Off, the view follows no enemy by itself: that pull is off too (in Aim
// Movement's first person it tipped the view 2 degrees down, the wrench in hand, nk-1959/0/14), and as the
// game has it again once the setting is not Off, or with the Standard camera style (the game's own camera and
// aim, where the menu dims Aim Assist: an Off set under Modern took the pull from it too, until 0.4.2's
// review). Only in play, and only where the game's own value is: the game never writes it, so once its value
// has been seen there a 0 is the mod's, also one a save state brought back from a moment the setting was Off
// (a practice mod's snapshot has the level program's memory in it).
constexpr ByDisc kAimPull{0x001A7FB4, 0x001A7FB4, 0x001A8034};  // f32 of level 0's program: 0.75
void aim_pull(const openrac::Mod& mod, const openrac::Memory& memory) {
    const auto status = mod.play_status();
    if (status.phase != OPENRAC_PLAY_PLAYING || raw_level(status.level)) return;
    const gaddr at = level0_global(mod, kAimPull);
    if (!in_ram(at)) return;
    const float now = memory.read<float>(at);
    if (now > 0.5f && now < 1.0f) {
        s.pull_kept = now, s.pull_seen = true;
    } else if (now != 0.0f || !s.pull_seen) {
        return;  // (not the game's word there: left alone)
    }
    if (s.assist_style == 0 && modern_style()) {
        if (now != 0.0f) memory.write<float>(at, 0.0f);
    } else if (now == 0.0f) {
        memory.write<float>(at, s.pull_kept);
    }
}

// A turn the player gave the boom (the stick's, the mouse's, the gyro's): the follow camera turned
// with it, so that the game's orbit, which the boom reads back for the game's own jumps, follows;
// the boom's own direction turns by the player's turns only.
void apply_yaw(const openrac::Memory& memory, gaddr camera, float yaw) {
    turn_camera(memory, camera, yaw);
    s.boom_turn += yaw;
}

// Aiming where the camera looks, in third person (Modern; docs/notes/rac2-weapon-aim.md): the
// weapons read the hero's aim forward (+0x760) and their aid's axis (+0x778 its yaw, +0x774 its
// pitch, < 0 up as the aim camera leaves it) from the tick before, which in third person is his
// facing, flat. Going Commando's own first person aims at the crosshair (a ray from the camera,
// the shot from the muzzle to its hit); Up Your Arsenal's lock-strafe does too. So each tick a ray
// goes out from the camera through the middle of the picture, from as far out as the hero (what
// is between the camera and him does not count) on for kAimReach; the gun aims from its muzzle at
// what it meets (the level or a moby), or at its end; with it past kAimBend off his facing and he not
// strafing (running toward the camera), as the game has it, the way he faces. The aid
// then looks round the crosshair too. Lobbed weapons keep their throw (theirs is the flat forward).
constexpr BootData kHeroAimForward = kHero + 0x760;
constexpr float kAimReach = 30.0f;  // Up Your Arsenal's crosshair ray (fps_aim_pos)
constexpr float kAimBend = 100.0f * kDeg;  // (Up Your Arsenal bends its shots 80: running straight across the view is in here too)
constexpr float kAimPitchLimit = 85.0f * kDeg;  // the lobbed ones solve from points, not from this

// Thrown and lobbed weapons (docs/notes/rac2-lobbed-aim-reticle.md): each throws by
// CalculateAimedLaunchVelocity, every tick, at a target if it has one, else at the hero's place
// plus his look row (+0x730, the tick before's, which in third person is his facing) times its
// reach, on an arc of its speed and gravity. So that row is pointed so the game's arc goes through
// the crosshair's point: the arc from the gun through it, followed out to the reach from the hero.
// Known by the gun's model in his hand.
struct Lob {
    std::int16_t gun_class;
    float speed, gravity, nearest, reach;  // a tick, a tick^2, units
};
constexpr Lob kLobs[] = {
    {0x0A5A, 0.25f, 0.00333f, 1e-5f, 12.0f},       // Mini-Nuke
    {0x0CE3, 0.25f, 0.00333f, 1e-5f, 12.0f},       // Gravity Bomb
    {0x00C0, 1.0f / 6.0f, 0.0030556f, 1.5f, 10.0f},  // Bomb Glove
    {0x0232, 1.0f / 6.0f, 0.0030556f, 1.5f, 5.0f},   // Decoy Glove
    {0x0C5A, 0.25f, 0.0030556f, 1.5f, 4.5f},       // Miniturret Glove
    {0x0A65, 0.25f, 0.0030556f, 1.5f, 4.5f},       // Megaturret Glove
    {0x0907, 0.1333f, 0.0030556f, 1.6f, 4.5f},     // Spiderbot Glove
    {0x0E7A, 0.1333f, 0.0030556f, 1.6f, 4.5f},     // Tankbot Glove
    {0x0E14, 0.25f, 0.0040556f, 1.6f, 10.0f},      // Bouncer
    {0x0E9E, 0.25f, 0.0040556f, 1.6f, 10.0f},      // Heavy Bouncer
    {0x0C59, 0.25f, 0.0030556f, 1.5f, 11.75f},     // Meteor Gun (its reach is random, 8 to 15.5: the middle)
};
// Weapons that fire along the hero's weapon basis (+0x730 forward, +0x740 left, +0x750 up), which in
// third person the game fills with his body's flat facing each tick (update_hero_held_items_and_
// orientation): the Blitz Gun's and Cannon's rays, the Tesla Claw's beam, the Sheepinators'. The
// whole basis is turned to the aim (the Blitz turns its rays about the left row), read by the next
// tick's weapon update before the game rewrites it (docs/notes/rac2-aim-pitch-limits.md).
constexpr std::int16_t kBasisGuns[] = {0x05D1, 0x0AF1, 0x00B1, 0x0A5D, 0x0EAD};
constexpr std::int16_t kMultiStarClass = 0x0AF6, kChopperClass = 0x0879;

const Lob* lob_of(std::int16_t gun_class) {
    for (const Lob& l : kLobs) if (l.gun_class == gun_class) return &l;
    return nullptr;
}

// The look row that makes the game's throw (from `hero` at `lob.reach`) go through `p` from `gun`.
V3 lob_row(const Lob& lob, V3 hero, V3 gun, V3 p) {
    const float hx = p.x - gun.x, hy = p.y - gun.y;
    const float h = std::sqrt(hx * hx + hy * hy);
    const auto toward = [&](V3 to) {
        V3 d{to.x - hero.x, to.y - hero.y, to.z - hero.z};
        const float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        return l > 1e-4f ? V3{d.x / l, d.y / l, d.z / l} : V3{0, 0, 0};
    };
    const float dhero = std::sqrt((p.x - hero.x) * (p.x - hero.x) + (p.y - hero.y) * (p.y - hero.y) + (p.z - hero.z) * (p.z - hero.z));
    if (h < 1e-3f || dhero >= lob.reach) return toward(p);
    const float ux = hx / h, uy = hy / h;
    const float tp = std::fmax(h, lob.nearest) / lob.speed;
    const float vz = (p.z - gun.z) / tp + lob.gravity * tp * 0.5f;
    const auto at = [&](float t) {
        return V3{gun.x + ux * lob.speed * t, gun.y + uy * lob.speed * t, gun.z + vz * t - lob.gravity * t * t * 0.5f};
    };
    const auto off = [&](float t) {
        const V3 x = at(t);
        return std::sqrt((x.x - hero.x) * (x.x - hero.x) + (x.y - hero.y) * (x.y - hero.y) + (x.z - hero.z) * (x.z - hero.z));
    };
    float lo = tp, hi = tp * 1.5f + 1.0f;
    for (int i = 0; i < 40 && off(hi) < lob.reach; ++i) hi *= 1.5f;
    for (int i = 0; i < 32; ++i) {
        const float mid = 0.5f * (lo + hi);
        if (off(mid) < lob.reach) lo = mid; else hi = mid;
    }
    return toward(at(0.5f * (lo + hi)));
}

// The game's own crosshair: each weapon puts a HUD marker with no place (drawn in the middle of
// the picture) in the game's list while it aims, in first person (hud_add_moby_marker); in third
// person the mod puts the same one there (the Lancer's: effect texture 38, scale 1, the game's
// green), at most once for the gun, while there is room (6 entries).
constexpr ByDisc kMarkers{0x1B7600, 0x1B7580, 0x1B7600};  // the executable's (boot_global, not level0_global)
constexpr int kMarkersMax = 6;
constexpr gaddr kMarkerSize = 0x30, kMarkerCount = 0x120;
// g_current_game_mode (s32, the same on the three discs): 2 while a cinematic plays, when the game adds no
// markers (hud_add_moby_marker).
constexpr ByDisc kGameMode{0x1A8BB0, 0x1A8BB0, 0x1A8C60};

// The HUD marker list, or 0 while the game adds no markers.
gaddr marker_list(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(boot_global(mod, kGameMode)) == 2) return 0;
    return boot_global(mod, kMarkers);
}

// The camera's view: its forward row, made a unit one (false when it has none).
bool view_of(const openrac::Memory& memory, gaddr camera, V3& f) {
    const V3 v = read_v3(memory, camera);
    const float l = length(v);
    if (l < 1e-4f) return false;
    f = {v.x / l, v.y / l, v.z / l};
    return true;
}

// What the middle of the picture looks along: the eye, and the view's rows (forward, left, up).
// In third person the follow camera's own record, as the boom wrote it this tick. In first person
// and through the game's aim camera the picture's instead (kDrawnEye, kDrawnForward): the follow
// camera stays behind him there and does not turn with the view (measured in Aim Movement's first
// person: 100 degrees off it after a quarter turn, its eye 7 u from his).
struct Gaze {
    V3 eye, forward, left, up;
};
Gaze gaze_of(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const bool picture = first_person_on(mod, memory) || aiming_now(mod, memory);
    const gaddr rows = picture ? boot_global(mod, kDrawnForward) : camera;
    return {read_v3(memory, picture ? boot_global(mod, kDrawnEye) : camera + kCamEye), read_v3(memory, rows),
            read_v3(memory, rows + 0x10), read_v3(memory, rows + 0x20)};
}

// How far along the view `f` from `eye` the point `p` is (0 when it is behind): a ray through the
// crosshair starts as far out as Ratchet, so that what is between the camera and him does not count.
float depth_along(V3 eye, V3 f, V3 p) { return std::fmax(0.0f, vec::dot(vec::sub(p, eye), f)); }

// The crosshair's point: the camera's ray through the middle of the picture, from as far out as the
// hero (what is between the camera and him does not count) on for kAimReach, at what it meets (the
// level or a moby) or its end. The guns aim at it (aim_frame), and a wrench tossed while strafing
// (crouch.ipp).
bool crosshair_point(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, V3& at, V3* start = nullptr, bool* met = nullptr) {
    const V3 eye = read_v3(memory, camera + kCamEye);
    V3 f;
    if (!view_of(memory, camera, f)) return false;
    const float out = depth_along(eye, f, body_position(memory));  // (from the body the view follows: Ratchet, or a steered bot)
    const float from[3] = {eye.x + f.x * out, eye.y + f.y * out, eye.z + f.z * out};
    const float to[3] = {from[0] + f.x * kAimReach, from[1] + f.y * kAimReach, from[2] + f.z * kAimReach};
    LineHit hit;
    at = {to[0], to[1], to[2]};
    const bool on = game_line(mod, memory, from, to, hit) && hit.hit;
    if (on) at = {hit.point[0], hit.point[1], hit.point[2]};
    if (start) *start = {from[0], from[1], from[2]};
    if (met) *met = on;
    return true;
}

// On a planetoid, the view over the ball's curve meeting nothing: the point the view passes nearest the
// center, its horizon, not 30 units on (`point` moved there; false). Turned with the ground to a point out
// in the air past the ball's edge, a shot climbed away from the ground the whole way: a Tankbot's up to 12
// degrees over the crosshair in the picture ("a little high"), a Meteor Gun's meteors thrown 38 to 48
// degrees up at it ("very high"; the user's playtest of 0.4.3, 2026-12-20; tank_shot_planet.py
// SHOT_SCREEN=1, curve_shots.py). Used for those two (aim_frame: why not Ratchet's shots). To the horizon a shot comes up onto
// the crosshair there, and on past it round the ball under it. Looking up off the ball (the view nearest the
// center where it begins): true, the shot out along the view, `point` kept; the turning keeps it at the angle
// the view leaves at, where to a point up there it rose over the crosshair as far (10 degrees).
bool over_the_curve(V3 start, V3& point, V3 center) {
    const V3 d = vec::sub(point, start);
    const float dd = vec::dot(d, d);
    if (dd <= 1e-6f) return false;
    const float k = vec::dot(vec::sub(center, start), d) / dd;
    if (k > 0.05f && k < 1.0f) {
        point = vec::add(start, vec::mul(d, k));
        return false;
    }
    return true;
}

// The point a tossed wrench flies at (crouch.ipp): the crosshair's; in first person the middle of the
// picture, from his eye. (The follow camera stays behind him there and does not turn with the view, gaze_of:
// by its line the wrench flew level whatever the tilt of his look, 36 degrees off it looking 30 down, and
// off to the side by as much as he had turned since; the game's own first-person throw goes where he looks.
// runs/fp_throw.py.)
bool toss_point(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, V3& at) {
    if (!first_person_on(mod, memory)) return crosshair_point(mod, memory, camera, at);
    const Gaze gaze = gaze_of(mod, memory, camera);
    const float l = length(gaze.forward);
    if (l < 1e-4f) return false;
    const V3 f = vec::mul(gaze.forward, 1.0f / l);
    const float from[3] = {gaze.eye.x, gaze.eye.y, gaze.eye.z};
    const float to[3] = {from[0] + f.x * kAimReach, from[1] + f.y * kAimReach, from[2] + f.z * kAimReach};
    LineHit hit;
    at = {to[0], to[1], to[2]};
    if (game_line(mod, memory, from, to, hit) && hit.hit) at = {hit.point[0], hit.point[1], hit.point[2]};
    return true;
}

// Each weapon's own first-person reticle, ported to third person (docs/notes/rac2-weapon-reticles.md):
// what its update queues on the HUD marker list while he aims (hud_add_moby_marker, no world point:
// drawn at the screen's center, where the shot goes), with its color rule read from the same
// fields the game reads (its cooldowns are kept in third person too). The Pulse Rifle and Vaporizer
// also blink a red overlay while the crosshair rests on a target: that test runs only in the game's
// aim mode, so the mod runs it along its own crosshair line. Weapons whose markers spawn on targets
// (Chopper / Multi-Star, Minirocket / Megarocket) have the center reticle until they lock one, then
// the game's lock marker; the RYNO II's markers are the game's alone, but with Auto Target Off (nothing
// marked, its rockets sent at the crosshair: auto_target.ipp) it has the scope, as the rocket tubes, where
// it had no crosshair at all (the user's playtest of 0.4.3, 2026-12-19). Weapons with no reticle in
// first person get none.
enum class RedWhen { Cooldown, AmmoOut, BombOut };
struct ReticleRule {
    std::int16_t gun_class;
    std::int32_t type;
    float scale;
    gaddr cooldown;          // the f32 in the gun's vars (+0x68) that is > 0 while it recharges
    RedWhen red;
    bool ready_state_only;   // drawn only in gun state 1 (the Plasma Coil and Storm)
    bool blink;              // the Pulse Rifle / Vaporizer target overlay
    std::int32_t lock_at;    // its lock's target in its vars (its own marker shows on it): -1 none
    bool sized = true;       // sized in the game's own aim (else, with markers on targets there, the game's own)
    bool walking = false;    // the game draws it in first person walking too (else in its own aim only)
};
constexpr ReticleRule kReticles[] = {
    {1490, 38, 1.0f, 0x0C, RedWhen::Cooldown, false, false, 0x00, true, true},   // Lancer
    {3077, 38, 1.0f, 0x0C, RedWhen::Cooldown, false, false, 0x00, true, true},   // Heavy Lancer
    {1489, 33, 1.3f, 0x00, RedWhen::Cooldown, false, false, -1},  // Blitz Gun
    {2801, 33, 1.3f, 0x00, RedWhen::Cooldown, false, false, -1},  // Blitz Cannon
    {3146, 38, 1.0f, 0x00, RedWhen::Cooldown, true, false, -1, false},  // Plasma Coil (targets in first person)
    {1482, 38, 1.0f, 0x00, RedWhen::Cooldown, true, false, -1},   // Plasma Storm
    {1486, 39, 2.0f, 0x00, RedWhen::Cooldown, false, false, -1},  // Seeker Gun
    {3310, 39, 2.0f, 0x00, RedWhen::Cooldown, false, false, -1},  // HK-22
    {1483, 39, 2.0f, 0x04, RedWhen::Cooldown, false, true, -1, true, true},   // Pulse Rifle
    {3076, 39, 2.0f, 0x04, RedWhen::Cooldown, false, true, -1, true, true},   // Vaporizer
    {2651, 31, 1.0f, 0x08, RedWhen::BombOut, false, false, -1},   // Hoverbomb Gun
    {3631, 31, 1.0f, 0x00, RedWhen::BombOut, false, false, -1},   // Tetrabomb Gun
    {177, 31, 1.0f, 0x00, RedWhen::AmmoOut, false, false, -1},    // Tesla Claw
    // Locking weapons: the center reticle until they lock a target (their lock marker shows then).
    {2169, 38, 1.0f, 0x0C, RedWhen::Cooldown, false, false, 0x14, true, true},   // Chopper
    {2806, 38, 1.0f, 0x0C, RedWhen::Cooldown, false, false, 0x14, true, true},   // Multi-Star
    {1487, 39, 1.25f, 0x00, RedWhen::Cooldown, false, false, 0x10, false},  // Minirocket (targets in first person)
    {4100, 39, 1.25f, 0x1C, RedWhen::Cooldown, false, false, 0x00, false},  // Megarocket (the same)
    // None of its own: Auto Target Off only (reticle_now). Its cooldown the f32 at its vars +0x00 (UpdateLockOnWeapon).
    {2663, 39, 1.25f, 0x00, RedWhen::Cooldown, false, false, -1},  // RYNO II
};
constexpr std::int16_t kRynoGunClass = 2663;
// The game's colors (0xAABBGGRR), at the alpha it caps every marker to (g_moby_marker_max_alpha).
constexpr std::uint32_t kReticleGreen = 0x400FFF0Fu, kReticleRed = 0x400000FFu;
constexpr BootData kAmmoTable{0x00139688};  // s32 an item (the boot's; PAL's 0x80 on)

const ReticleRule* reticle_rule(std::int16_t gun_class) {
    for (const ReticleRule& r : kReticles) {
        if (r.gun_class == gun_class) return &r;
    }
    return nullptr;
}

// The Pulse Rifle / Vaporizer target test (UpdateScopedWeapon, vaporizer_update): along the line
// from the camera 128 u ahead, the first moby (mask 0x10, not Ratchet) is a target if it is on
// (+0x31) and a crate-like class (500..540) or alive (its health record > 0) and its class record
// says enemy (+0x46 == 5). The blink counts 0..20 while on one; the overlay shows from 11.
bool crosshair_on_target(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    const Gaze gaze = gaze_of(mod, memory, camera);
    const V3 eye = gaze.eye;
    if (length(gaze.forward) < 1e-4f) return false;
    const V3 f = unit(gaze.forward, {1, 0, 0});
    // From Ratchet's depth along the view (first person's line starts at his head; from behind him
    // it would meet him and Clank on his back first), past anything on him.
    const V3 hero = read_v3(memory, kHeroPosition);
    float out = depth_along(eye, f, hero) + 0.5f;
    LineHit hit;
    gaddr m = 0;
    for (int tries = 0; tries < 3; ++tries) {
        const float from[3] = {eye.x + f.x * out, eye.y + f.y * out, eye.z + f.z * out};
        const float to[3] = {eye.x + f.x * (out + 128.0f), eye.y + f.y * (out + 128.0f), eye.z + f.z * (out + 128.0f)};
        if (!game_line(mod, memory, from, to, hit, 0x10) || !hit.hit || !in_ram(hit.moby)) return false;
        const V3 at = read_v3(memory, hit.moby + 0x10);
        const float dx = at.x - hero.x, dy = at.y - hero.y, dz = at.z - hero.z;
        if (dx * dx + dy * dy + dz * dz > kNearMoby * kNearMoby && memory.read<std::int16_t>(hit.moby + kMobyClass) != kCameraObject) {
            m = hit.moby;
            break;
        }
        out += (hit.point[0] - from[0]) * f.x + (hit.point[1] - from[1]) * f.y + (hit.point[2] - from[2]) * f.z + 0.1f;
    }
    if (m == 0) return false;
    if (memory.read<std::uint8_t>(m + 0x31) == 0) return false;
    const std::int16_t cls = memory.read<std::int16_t>(m + kMobyClass);
    if (cls >= 500 && cls <= 540) return true;
    if ((memory.read<std::uint16_t>(m + 0x34) & 0x20) == 0) return false;
    const gaddr vars = memory.read<gaddr>(m + kMobyVars);
    if (!in_ram(vars)) return false;
    const gaddr info = memory.read<gaddr>(vars);
    if (!in_ram(info) || !(memory.read<float>(info) > 0.0f)) return false;
    return moby_kind(memory, m) == 5;
}

// The center reticles' size (Crosshair Size). The game queues and draws its own first-person
// reticle inside its frame, out of every hook's reach, so where it does the mod queues the
// weapon's reticle itself, at the size, and fills the list's other slots with empty entries (no
// moby: never drawn): hud_add_moby_marker refuses a seventh, so the weapon's own full-size one is
// not added. Not in the game's own aim for weapons that also put markers on targets there (the
// Plasma Coil, the Minirocket / Megarocket): those keep the game's own, full size.
//
// The reticles' textures fill their 64 texels differently: the ring (38) small, the scope (39)
// large. Each texture gets the base that makes them look alike, the player's size on top of it
// (the game's own scales differ by weapon: 38 at 1.0, 39 at 1.25 or 2.0, 33 at 1.3).
float reticle_base(std::int32_t type, float game_scale) {
    switch (type) {
        case 38: return 1.67f;  // the ring: Lancer, Chopper, Multi-Star, Plasma Coil and Storm
        case 31: return 1.67f;  // Hoverbomb, Tetrabomb, Tesla Claw
        case 39: return 2.0f;   // the scope: Seeker, HK-22, Pulse Rifle, Vaporizer, Minirocket
        case 33: return 1.3f;   // the spread: Blitz Gun and Cannon
        case 36: return 1.67f;  // the Swingshot's
        case 37: return 1.67f;  // the wrench's
        default: return game_scale;
    }
}

void queue_marker(const openrac::Memory& memory, gaddr list, gaddr gun, std::int32_t type, float scale, std::uint32_t color,
                  const V3* at = nullptr) {
    // (A target's marker keeps its own size; Off in Third Person, first person's is the game's.)
    if (at == nullptr && crosshair_shown()) scale = reticle_base(type, scale) * s.crosshair_size;
    const std::int32_t count = memory.read<std::int32_t>(list + kMarkerCount);
    if (count < 0 || count >= kMarkersMax) return;
    const gaddr e = list + static_cast<gaddr>(count) * kMarkerSize;
    for (gaddr o = 0; o < kMarkerSize; o += 4) memory.write<std::uint32_t>(e + o, 0);
    memory.write<float>(e + 0x10, scale);
    memory.write<std::uint32_t>(e + 0x14, color);
    memory.write<std::int32_t>(e + 0x18, type);
    memory.write<gaddr>(e + 0x20, gun);
    memory.write<float>(e + 0x28, 1.5707964f);
    memory.write<std::int32_t>(e + 0x2C, 2);
    if (at != nullptr) {
        write_v3(memory, e, *at);
        memory.write<std::int16_t>(e + 0x24, 1);
    }
    memory.write<std::int32_t>(list + kMarkerCount, count + 1);
}

// Whether the gun in his hand put a marker on a target in the tick just run: the Plasma Coil keeps the target
// its shot will go to nowhere else. (The game empties the list as it draws it and leaves the entries as they
// were, so each is made nobody's once it is read.)
constexpr std::int16_t kPlasmaCoilClass = 3146;
bool target_marked_now(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr list = marker_list(mod, memory), gun = memory.read<gaddr>(kHeroHand);
    if (list == 0) return false;
    const bool drawn = memory.read<std::int32_t>(list + kMarkerCount) == 0;
    bool marked = false;
    for (gaddr e = list; e != list + kMarkersMax * kMarkerSize; e += kMarkerSize) {
        marked = marked || (in_ram(gun) && memory.read<gaddr>(e + 0x20) == gun && memory.read<std::int16_t>(e + 0x24) != 0);
        if (drawn) memory.write<gaddr>(e + 0x20, 0);
    }
    return marked;
}

// A rocket tube's target is marked in this tick only if its search found it in the last one (the timer after it
// still full) and it has health to lose: the search gives the tubes crates too, which they take every sixth tick
// and let go the tick after, over and over (until 0.4.2 the crosshair blinked with it, a crate ahead).
bool tube_marks(const openrac::Memory& memory, gaddr target, std::int32_t timer) {
    if (timer < (g_pal ? 4 : 5)) return false;
    if ((memory.read<std::uint16_t>(target + 0x34) & 0x20) == 0) return true;  // (no health of its own: kept)
    const gaddr vars = memory.read<gaddr>(target + kMobyVars), info = in_ram(vars) ? memory.read<gaddr>(vars) : 0;
    return !in_ram(info) || memory.read<float>(info) > 0.0f;
}

// Whether the held gun has a reticle to port and nothing of the game's own says where the shot goes
// instead (the L2+R2 lock, the Lancer's lock, the Plasma Coil's target).
const ReticleRule* reticle_now(const openrac::Memory& memory, gaddr gun) {
    if (!in_ram(gun)) return nullptr;
    const ReticleRule* rule = reticle_rule(memory.read<std::int16_t>(gun + kMobyClass));
    if (rule == nullptr) return nullptr;
    if (rule->gun_class == kRynoGunClass && !(s.auto_target == kTargetOff && modern_style())) return nullptr;  // (the game's markers)
    if (memory.read<gaddr>(kHeroLockTarget) != 0) return nullptr;
    const gaddr vars = memory.read<gaddr>(gun + kMobyVars);
    if (rule->lock_at >= 0 && in_ram(vars)) {
        const gaddr at = vars + static_cast<gaddr>(rule->lock_at), target = memory.read<gaddr>(at);
        const bool tube = rule->gun_class == 1487 || rule->gun_class == 4100;
        if (target != 0 && (!tube || tube_marks(memory, target, memory.read<std::int32_t>(at + 4)))) return nullptr;
    }
    if (rule->gun_class == kPlasmaCoilClass && s.target_marked) return nullptr;
    return rule;
}

void game_crosshair(const openrac::Mod& mod, const openrac::Memory& memory, gaddr gun, int item, gaddr camera,
                    const ReticleRule& rule) {
    const gaddr list = marker_list(mod, memory);
    if (list == 0) return;
    const std::int32_t count = memory.read<std::int32_t>(list + kMarkerCount);
    if (count < 0 || count >= kMarkersMax) return;
    for (int i = 0; i < count; ++i) {
        const gaddr e = list + static_cast<gaddr>(i) * kMarkerSize;
        if (memory.read<gaddr>(e + 0x20) == gun && memory.read<std::int16_t>(e + 0x24) == 0) return;  // the game's own
    }
    const std::uint8_t gun_state = memory.read<std::uint8_t>(gun + 0x20);
    if (rule.ready_state_only && gun_state != 1) return;
    if (rule.blink && rule.gun_class == 1483 && gun_state == 0) return;
    const gaddr vars = memory.read<gaddr>(gun + kMobyVars);
    if (!in_ram(vars)) return;
    const bool ammo = item >= 0 && item < 64 && memory.read<std::int32_t>(mod.relocate(kAmmoTable) + static_cast<gaddr>(item) * 4) != 0;
    const bool cooling = memory.read<float>(vars + rule.cooldown) > 0.0f;
    bool red = false;
    switch (rule.red) {
        case RedWhen::Cooldown: red = cooling && ammo; break;
        case RedWhen::AmmoOut: red = !ammo; break;
        case RedWhen::BombOut: red = cooling || !ammo || gun_state != 1; break;
    }
    if (rule.blink) {
        if (crosshair_on_target(mod, memory, camera)) {
            if (++s.blink > 20) s.blink = 0;
        } else {
            s.blink = 0;
        }
        if (!cooling && ammo && s.blink >= 11) queue_marker(memory, list, gun, 32, 1.5f, kReticleRed);
    }
    queue_marker(memory, list, gun, rule.type, rule.scale, red ? kReticleRed : kReticleGreen);
}

// The wrench's and the gadgets' own reticles (rac2-decomp: wrench_update, swingshot_update,
// hypnomatic_update; docs/notes/rac2-weapon-reticles.md): the game adds them only in its aim
// (hero state 1 or 29), which Aim Movement's first person never enters. So there the mod adds them as
// the game would: the wrench's tan one, the Swingshot's red one and a blue one on the node it has
// picked, the Hypnomatic's green ring. (The Dynamo's socket marker shows in every state already; the
// other gadgets have none.)
void gadget_crosshair(const openrac::Mod& mod, const openrac::Memory& memory, gaddr held) {
    if (!first_person_on(mod, memory)) return;
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    if (state == 1 || state == kAimState) return;  // the game's own
    const gaddr list = marker_list(mod, memory);
    if (list == 0) return;
    const std::int32_t count = memory.read<std::int32_t>(list + kMarkerCount);
    if (count < 0 || count >= kMarkersMax) return;
    switch (memory.read<std::int16_t>(held + kMobyClass)) {
        case kWrenchClass:
            if (memory.read<std::uint8_t>(held + 0x20) == 0) queue_marker(memory, list, held, 37, 1.0f, 0x40917267u);
            break;
        case kSwingshotClass: {
            queue_marker(memory, list, held, 36, 1.0f, 0x400000FFu);
            gaddr node = memory.read<std::int32_t>(kSwingNodeReady) != 0 ? memory.read<gaddr>(kSwingNodePick) : 0;
            if (node == 0) node = memory.read<gaddr>(kPullNodePick);
            if (in_ram(node)) {
                const V3 at = read_v3(memory, node + 0x10);
                queue_marker(memory, list, held, 36, 1.4f, 0x40FF0000u, &at);
            }
            break;
        }
        case kHypnomaticClass:
            queue_marker(memory, list, held, 38, 1.0f, kReticleGreen);
            break;
        default:
            break;
    }
}

// First person (aiming, or the first-person mode). Where the game draws the weapon's reticle itself (its
// own aim; a few weapons in any first person): the mod's queued at the size and the list filled, so that
// the game's full-size one is refused. Where it draws none (the other weapons in Aim Movement's first
// person, which is never its aim; until 0.4.2 the Minirocket Tube, the Megarocket and the Plasma Coil had
// no crosshair at all there): the mod's alone, gone while the weapon has a target, whose marker shows
// then. Off in Third Person: as the game has them, at its own size.
void first_person_crosshair(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    // (As Aim is pressed too, the look a tick behind its button; but a first-person player's Aim is third
    // person, the crosshair there aim_frame's and a lock's marker the game's.)
    if (!(aiming_now(mod, memory) || first_person_on(mod, memory) ||
          (crosshair_shown() && s.aim_input && !s.tp_active && is_weapon(memory.read<std::int32_t>(kHeroItem))))) return;
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (!in_ram(gun)) return;
    const ReticleRule* rule = reticle_rule(memory.read<std::int16_t>(gun + kMobyClass));
    if (rule == nullptr) {
        gadget_crosshair(mod, memory, gun);
        return;
    }
    if (rule->gun_class == kRynoGunClass && !(s.auto_target == kTargetOff && modern_style())) return;  // (the game's markers)
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    // (Its own aim: from the report its button is down in, the state a tick behind.)
    const bool games_aim = state == 1 || state == kAimState || (s.aim_input && !(s.fp_want && !s.fp_refused));
    if (!games_aim && !rule->walking) {
        if (reticle_now(memory, gun) != nullptr) game_crosshair(mod, memory, gun, memory.read<std::int32_t>(kHeroItem), camera, *rule);
        return;
    }
    if (!crosshair_shown() || (games_aim && !rule->sized)) return;
    const gaddr list = marker_list(mod, memory);
    if (list == 0 || memory.read<std::int32_t>(list + kMarkerCount) != 0) return;
    game_crosshair(mod, memory, gun, memory.read<std::int32_t>(kHeroItem), camera, *rule);
    for (std::int32_t n = memory.read<std::int32_t>(list + kMarkerCount); n >= 0 && n < kMarkersMax; ++n) {
        const gaddr e = list + static_cast<gaddr>(n) * kMarkerSize;
        for (gaddr o = 0; o < kMarkerSize; o += 4) memory.write<std::uint32_t>(e + o, 0);  // no moby: skipped
        memory.write<std::int32_t>(list + kMarkerCount, n + 1);
    }
}

// Crosshair Off (not only in third person): in first person the game's own reticle refused too
// (the marker list filled before it queues one, as first_person_crosshair does after its own).
void no_first_person_crosshair(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (!(aiming_now(mod, memory) || first_person_on(mod, memory))) return;
    const gaddr list = marker_list(mod, memory);
    if (list == 0 || memory.read<std::int32_t>(list + kMarkerCount) != 0) return;
    for (std::int32_t n = 0; n < kMarkersMax; ++n) {
        const gaddr e = list + static_cast<gaddr>(n) * kMarkerSize;
        for (gaddr o = 0; o < kMarkerSize; o += 4) memory.write<std::uint32_t>(e + o, 0);  // no moby: skipped
        memory.write<std::int32_t>(list + kMarkerCount, n + 1);
    }
}

// The Multi-Star's blade (class 2170; docs/notes/rac2-lobbed-aim-reticle.md, L00_0041CB80-g8.c)
// moves by its velocity (vars +0x00) each tick, no gravity. Thrown in third person it starts flat
// along his body, steering toward an aim point (vars +0x40, his facing * 64) only when not strafing
// (+0x36); strafing it goes straight. A target (+0x14) it homes on. A new blade with no target is
// turned at the crosshair's point, its speed kept, and its aim point put there (`turn`; else left as thrown).
// Under the game's own gravity its flight is turned with the ground like a shot's (guided_rocket_update:
// part_steer_effect_direction), so there it is turned the way that carries it to the point (`curve`,
// curved_aim): turned straight at it, it climbed away and passed 2 to 4 units over a point 12 to 17 off.
constexpr std::int16_t kBladeClass = 2170;
struct Curve {
    bool on = false;  // his own gravity about a center (a planetoid) or a strip's axis
    V3 center{0, 0, 0};
    bool strip = false;
};
V3 curved_aim(V3 muzzle, V3 at, V3 center, bool strip);

void aim_blades(const openrac::Mod& mod, const openrac::Memory& memory, V3 point, bool turn, const Curve& curve = {}) {
    static std::vector<gaddr> now;  // (kept, so its room is: no allocation a tick)
    now.clear();
    for (const gaddr m : moby_table(mod, memory)) {
        if (memory.read<std::uint8_t>(m + 0x20) >= 0x80) continue;
        if (memory.read<std::int16_t>(m + kMobyClass) != kBladeClass) continue;
        now.push_back(m);
        if (!turn || std::find(s.blades.begin(), s.blades.end(), m) != s.blades.end()) continue;
        const gaddr vars = memory.read<gaddr>(m + kMobyVars);
        if (!in_ram(vars) || memory.read<gaddr>(vars + 0x14) != 0) continue;
        const V3 v = read_v3(memory, vars);
        const float speed = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
        const V3 at = read_v3(memory, m + 0x10);
        if (speed < 1e-4f || length(vec::sub(point, at)) < 1.0f) continue;
        const V3 to = curve.on ? curved_aim(at, point, curve.center, curve.strip) : vec::sub(point, at);
        const float far = length(to);
        if (far < 1e-3f) continue;
        write_v3(memory, vars, {to.x / far * speed, to.y / far * speed, to.z / far * speed});
        write_v3(memory, vars + 0x40, point);
    }
    s.blades.swap(now);
}

// Modern, in play: the gun aims where the boom's camera looks (`camera`).
bool aim_follow_now(const openrac::Mod& mod, const openrac::Memory& memory, gaddr& camera) {
    camera = find_camera(mod);
    if (camera == 0 || !mod_camera_here(mod, memory, camera)) return false;
    if (swing_or_grind(memory.read<std::int32_t>(kHeroGroup))) return false;  // the game aims there
    if (aiming_now(mod, memory) || first_person_on(mod, memory)) return false;
    if (memory.read<gaddr>(kHeroMoby) == 0 || memory.read<gaddr>(kHeroVehicle) != 0 || memory.read<std::int32_t>(kHeroHealth) <= 0) return false;
    return is_weapon(memory.read<std::int32_t>(kHeroItem));
}

// Under the game's own gravity (a strip's axis, as Joba's arena drum; a planetoid's center) a
// flying shot is turned each tick as the up under it turns (part_steer_effect_direction, its up from
// cam_compute_view_direction): it keeps its angle to the ground. So a shot sent straight at a point
// round the curve climbs away from it and passes over. The direction that the turning carries to
// `at`: in the plane of the turn the shot's parts along and across the up stay as they set out, so
// it runs on a log spiral (r = r0 + a t, angle = (b / a) ln(r / r0)); along a strip's axis, straight.
// g_origin_vector, a point of a strip's axis: the same address on the three discs (the boot code that
// builds it, vec_compute_flat_direction_from_point, matched instruction for instruction).
constexpr ByDisc kGravityAxis{0x001A8CB0, 0x001A8CB0, 0x001A8D60};
// The center the up turns about (on a strip: its axis at the muzzle's height), checked against his
// own up, which lies along the line to it: false when it does not.
bool gravity_center(const openrac::Mod& mod, const openrac::Memory& memory, int mode, V3& center) {
    const V3 hero = read_v3(memory, kHeroPosition), up = hero_up(memory);
    if (mode == 2) center = read_v3(memory, kHero + 0xB0);
    else if (mode == 1) center = read_v3(memory, boot_global(mod, kGravityAxis));
    else return false;
    V3 h = vec::sub(center, hero);
    if (mode == 1) h.z = 0.0f;
    const float hl = length(h);
    if (!(hl > 1.0f && hl < 2000.0f)) return false;
    return std::fabs(vec::dot(h, up)) / hl > 0.97f;
}
V3 curved_aim(V3 muzzle, V3 at, V3 center, bool strip) {
    V3 m = vec::sub(muzzle, center), a = vec::sub(at, center);
    float along = 0.0f;
    if (strip) {
        along = a.z - m.z;
        m.z = a.z = 0.0f;
    }
    const float r0 = length(m), r1 = length(a);
    if (r0 < 1.0f || r1 < 1.0f) return vec::sub(at, muzzle);
    const V3 er = vec::mul(m, 1.0f / r0);
    const V3 across = vec::sub(a, vec::mul(er, vec::dot(a, er)));
    const float across_l = length(across);
    const float angle = std::atan2(across_l, vec::dot(a, er));
    const V3 et = across_l > 1e-4f ? vec::mul(across, 1.0f / across_l) : V3{0, 0, 0};
    const float mean = std::fabs(r1 - r0) < 1e-3f ? r0 : (r1 - r0) / std::log(r1 / r0);
    V3 d = vec::add(vec::mul(er, r1 - r0), vec::mul(et, angle * mean));
    d.z += along;
    return d;
}

// What does not fly with the ground: the Pulse Rifle's and the Vaporizer's shot (beam_spawn_moving and
// the Vaporizer's own: 6.67 units a tick straight through the world, nothing turns it) and what fires
// along his look rows at once (kBasisGuns: rays and beams). Aimed round the curve they went over the
// point: a Vaporizer's shot 4 units over one 17 off on a planetoid.
bool flies_straight(std::int16_t gun_class) {
    constexpr std::int16_t kPulseRifleClass = 1483, kVaporizerClass = 3076;
    return gun_class == kPulseRifleClass || gun_class == kVaporizerClass
        || std::find(std::begin(kBasisGuns), std::end(kBasisGuns), gun_class) != std::end(kBasisGuns);
}

// A thrown or lobbed weapon under the game's own gravity. The game's throw is worked out flat, in the
// frame of the down under him (CalculateAimedLaunchVelocity: its `normal`), and what is thrown is then
// turned with the ground as it flies, pulled to the ground under it: over the ground it goes as it
// would on a level one. So `p` is laid out flat about him first: as far along the ground from him as
// it is round the curve at his feet, as far over his feet's ground as it is over the ground under
// it. The throw to that point lands on `p`. (Measured at his feet's radius, not at the height a
// throw flies at: with 1.5 units of that allowed for, the Gravity Bomb and the Bouncer came down
// 1.4 to 1.7 short of a point 8 to 11 off inside Joba's drum, and the Bomb Glove's bomb 1.8 from one
// on a planetoid; without, all within 0.9.)
V3 laid_flat(V3 p, V3 hero, V3 up, V3 center, bool strip) {
    V3 h = vec::sub(hero, center), v = vec::sub(p, center);
    float along = 0.0f;
    if (strip) {
        along = v.z - h.z;
        h.z = v.z = 0.0f;
    }
    const float r0 = length(h), r1 = length(v);
    if (r0 < 1.0f || r1 < 1.0f) return p;
    const V3 er = vec::mul(h, 1.0f / r0);
    const V3 across = vec::sub(v, vec::mul(er, vec::dot(v, er)));
    const float across_l = length(across);
    if (across_l < 1e-4f) return p;
    const float angle = std::atan2(across_l, vec::dot(v, er));
    // (His up along the line from the center, or against it: inside a drum the ground is the far side.)
    const float out = vec::dot(er, up) < 0.0f ? -1.0f : 1.0f;
    V3 flat = vec::add(hero, vec::add(vec::mul(across, angle * r0 / across_l), vec::mul(up, out * (r1 - r0))));
    flat.z += along;
    return flat;
}

// The Hypnomatic's robot (a Receiver Bot) aims as Ratchet's guns do, at the crosshair's point, and
// shows the same crosshair. Its gun (shooter_fire_shot, rac2-decomp L18_00427BE0-shot-g8.c, called
// from hero_update_held_grab) fires flat along the bot's facing while the player drives it (its
// +0xBC set: the target's height is not aimed for), each shot a moby of its own
// (receiver_bot_spawn_streak_projectile, L18_0043FFF8-g8.c: vars +0x00 its velocity a tick, +0x10
// the bot; its look +0xF4 pitch, +0xF8 yaw, rows +0xC0 to +0xE0). So each shot fresh from the bot is
// turned at the crosshair's point, its speed kept, its look turned with it (as the Multi-Star's
// blades are, aim_blades). Its crosshair: the Lancer's ring, in the middle of the picture as the
// game draws a gun's (no position given: it does not lag the camera). A steered Tankbot (the Turret
// Spider Bot, under the boom as the robot is) the same while it strafes: its shots (class 3754, two
// barrels by turns, vars +0x00 the velocity a tick, +0x20 the bot) turned at the crosshair's point;
// not strafing, they go the game's way, straight ahead, as the wrench's throw does. The Spiderbot has
// no gun. On a planetoid the game turns its shots with the ground as it does Ratchet's (each holds a
// slot of the ground's turn, moby_spawn_directed, rac2-decomp 0032EB28.c: its angle to the ground
// kept), so one sent straight at the crosshair's point kept the downward angle it set out at and went
// into the ground short of it, 2.8 units short of one 5 off (the user's playtest of 0.4.3, 2026-12-19;
// tank_shot_planet.py): it is sent the way the turning carries to the point (curved_aim), as Ratchet's.
constexpr std::int16_t kRobotShotClass = 0x1263, kTankbotShotClass = 3754;
constexpr int kRobotRingAfter = 6;
constexpr float kRobotPictureTurn = 2.0f * kDeg;  // and turned this near it
constexpr float kRobotPictureNear = 0.6f;  // the picture's eye this near the boom's (a tick's run is under 0.3): the boom's
void robot_aim(const openrac::Mod& mod, const openrac::Memory& memory) {
    const bool tank = g_bot.bot != 0 && memory.read<std::int16_t>(g_bot.bot + kMobyClass) == kTurretSpiderBotClass;
    if (memory.read<std::uint8_t>(kHeroForm) != kRobotForm && !tank) {
        s.robot_shots.clear();
        s.robot_owned = 0;
        return;
    }
    const gaddr camera = find_camera(mod);
    if (camera == 0 || !mod_camera_here(mod, memory, camera) || !s.boom_owned) {
        s.robot_owned = 0;
        return;
    }
    // Counted once the picture is drawn from the boom's camera (the game's ease from its takeover shot
    // over); once shown, kept.
    s.robot_owned = s.robot_owned >= kRobotRingAfter || (s.picture_off < kRobotPictureNear && s.picture_turn < kRobotPictureTurn)
        ? s.robot_owned + 1 : 0;
    const gaddr robot = tank ? g_bot.bot : memory.read<gaddr>(kHeroMoby);
    V3 point, start;
    bool met = false;
    if (!moby_live(memory, robot) || !crosshair_point(mod, memory, camera, point, &start, &met)) return;
    V3 center{0, 0, 0};
    const bool planet = tank && memory.read<std::uint8_t>(kHeroGravityMode) == 2 && [&] {
        center = read_v3(memory, kHero + 0xB0);
        const float l = length(vec::sub(read_v3(memory, robot + 0x10), center));
        return l > 1.0f && l < 2000.0f;
    }();
    const bool along_view = planet && !met && over_the_curve(start, point, center);  // (over the ball's curve)
    static std::vector<gaddr> now;  // (kept, so its room is: no allocation a tick)
    now.clear();
    for (const gaddr m : moby_table(mod, memory)) {
        if (memory.read<std::uint8_t>(m + 0x20) >= 0x80) continue;
        const std::int16_t c = memory.read<std::int16_t>(m + kMobyClass);
        if (c != (tank ? kTankbotShotClass : kRobotShotClass)) continue;
        const gaddr vars = memory.read<gaddr>(m + kMobyVars);
        if (!in_ram(vars) || memory.read<gaddr>(vars + (tank ? 0x20 : 0x10)) != robot) continue;
        now.push_back(m);
        if (std::find(s.robot_shots.begin(), s.robot_shots.end(), m) != s.robot_shots.end()) continue;
        if (tank && !g_bot.strafe) continue;  // (not strafing: the game's straight shot)
        const V3 v = read_v3(memory, vars);
        const float speed = length(v);
        const V3 to = along_view ? vec::sub(point, start)
            : planet ? curved_aim(read_v3(memory, m + 0x10), point, center, false) : vec::sub(point, read_v3(memory, m + 0x10));
        const float far = length(to);
        if (speed < 1e-4f || far < 1.0f) continue;
        const V3 was = vec::mul(v, 1.0f / speed), way = vec::mul(to, 1.0f / far);
        write_v3(memory, vars, vec::mul(way, speed));
        if (tank) {  // (its rows a turn of its look, not its velocity as the robot's shot's first)
            for (const gaddr row : {gaddr{0xC0}, gaddr{0xD0}, gaddr{0xE0}}) write_v3(memory, m + row, carry_turn(read_v3(memory, m + row), was, way));
        } else {
            write_v3(memory, m + 0xC0, vec::mul(way, speed));
            for (const gaddr row : {gaddr{0xD0}, gaddr{0xE0}}) write_v3(memory, m + row, carry_turn(read_v3(memory, m + row), was, way));
        }
        memory.write<float>(m + 0xF8, std::atan2(way.y, way.x));
        memory.write<float>(m + 0xF4, -std::atan2(way.z, std::sqrt(way.x * way.x + way.y * way.y)));
    }
    s.robot_shots.swap(now);
    // Its crosshair once the camera is the mod's (not while the takeover's camera still settles), at
    // the Crosshair setting's size; the list then filled, as in first person, so a full-size one of
    // the game's own is refused.
    if (crosshair_shown() && s.robot_owned >= kRobotRingAfter) {
        const gaddr list = marker_list(mod, memory);
        if (list != 0 && memory.read<std::int32_t>(list + kMarkerCount) == 0) {
            queue_marker(memory, list, robot, 38, 1.0f, kReticleGreen);
            for (std::int32_t n = memory.read<std::int32_t>(list + kMarkerCount); n >= 0 && n < kMarkersMax; ++n) {
                const gaddr e = list + static_cast<gaddr>(n) * kMarkerSize;
                for (gaddr o = 0; o < kMarkerSize; o += 4) memory.write<std::uint32_t>(e + o, 0);  // no moby: skipped
                memory.write<std::int32_t>(list + kMarkerCount, n + 1);
            }
        }
    }
}

bool first_person_lock(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera);  // auto_target.ipp

void aim_frame() {
    openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    s.aim_written = false;
    // Standard: the game's own crosshairs and aim, untouched; and nothing out of play.
    const auto status = mod.play_status();
    if (s.stopped) return;  // (a menu over it: the lock it has goes on)
    if (!modern_aim(mod, memory) || status.phase != OPENRAC_PLAY_PLAYING || raw_level(status.level)) {
        forget_lock();
        return;
    }
    s.target_marked = target_marked_now(mod, memory);
    // Auto Target: On, in first person: its lock's marker in the reticle's place.
    if (first_person_lock(mod, memory, find_camera(mod))) {
    } else if (crosshair_shown() || s.crosshair_first_person) {
        const gaddr cam = find_camera(mod);
        if (cam != 0) first_person_crosshair(mod, memory, cam);
    } else {
        no_first_person_crosshair(mod, memory);
    }
    robot_aim(mod, memory);
    gaddr camera = 0;
    if (!aim_follow_now(mod, memory, camera)) return;
    V3 at, start;
    bool met = false;
    if (!crosshair_point(mod, memory, camera, at, &start, &met)) return;
    const V3 hero = read_v3(memory, kHeroPosition);
    // On a planetoid too the shot goes at the crosshair's point, its height included, as the game's
    // own first person aims it. In flight the game turns a shot with the ground's up, so it keeps its
    // angle to the ground (rac2-decomp part_steer_effect_direction; the Vaporizer's flies straight).
    const bool level = world_up(mod, memory);
    // The muzzle: the gun in his hand, or his chest.
    V3 muzzle{hero.x, hero.y, hero.z + 1.0f};
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (in_ram(gun)) muzzle = read_v3(memory, gun + 0x10);
    V3 d{at.x - muzzle.x, at.y - muzzle.y, at.z - muzzle.z};
    const std::int16_t gun_class = in_ram(gun) ? memory.read<std::int16_t>(gun + kMobyClass) : 0;
    Curve curve;
    const int gravity = memory.read<std::uint8_t>(kHeroGravityMode);  // 0: the world's own
    if (gravity == 1 || gravity == 2) {
        curve.strip = gravity == 1;
        curve.on = gravity_center(mod, memory, gravity, curve.center);
    }
    // Over a planetoid's curve, meeting nothing: a lobbed weapon's throw to the horizon (the Meteor Gun's
    // meteors, thrown 36 degrees up at the point 30 units on, 9 to 12 degrees over the crosshair in the picture;
    // now 2 under at most, curve_shots.py). Not a shot: through that point it bows up to 6 degrees over the
    // crosshair on the way, and sent to the horizon or along the view it went 8 under, once 25 over (0.5).
    const bool curves = curve.on && !flies_straight(gun_class);
    const bool along_view = curves && lob_of(gun_class) != nullptr && gravity == 2 && !met && over_the_curve(start, at, curve.center);
    if (along_view) d = vec::sub(at, start);
    else if (curves) d = curved_aim(muzzle, at, curve.center, curve.strip);
    const float dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (dl < 0.5f) return;
    // In the frame of the camera's up (a planetoid's too): no steeper than kAimPitchLimit.
    const Frame fr = frame_about(camera_up(mod, memory));
    const V3 dl_local = fr.to_local(d);
    const float yaw = std::atan2(dl_local.y, dl_local.x);
    const float lift = std::clamp(std::asin(std::clamp(dl_local.z / dl, -1.0f, 1.0f)), -kAimPitchLimit, kAimPitchLimit);
    const bool blades = gun_class == kMultiStarClass || gun_class == kChopperClass;
    const Lob* lob = lob_of(gun_class);
    // The crosshair behind him (he runs toward the camera, Lock Strafe off or let go): the shot is the
    // game's own, the way he faces, and no crosshair is drawn, which would not be true. (Bent toward it
    // as far as went, 80 degrees, the shot flew out to his side, at nothing.) Strafing, he is turning his
    // back to the camera already; and a throw shows where it lands. (His facing angle on level ground; on
    // a planetoid his look row, which the game fills with his facing each tick.)
    const V3 look = fr.to_local(read_v3(memory, kHeroLookRow));
    const float facing = level ? memory.read<float>(kHeroFacing) : std::atan2(look.y, look.x);
    if (lob == nullptr && memory.read<std::int16_t>(kHeroStrafing) == 0 && std::fabs(wrap_pi(yaw - facing)) > kAimBend) {
        if (blades) aim_blades(mod, memory, at, false);
        return;
    }
    // Written as the game has them: a forward in the world, and its yaw and pitch (< 0 up) as world
    // angles (the aid's axis is spherical(yaw, pitch)).
    const V3 fwd = fr.to_world({std::cos(lift) * std::cos(yaw), std::cos(lift) * std::sin(yaw), std::sin(lift)});
    write_v3(memory, kHeroAimForward, fwd);
    memory.write<float>(kHeroAimYaw, std::atan2(fwd.y, fwd.x));
    memory.write<float>(kHeroAimPitch, -std::asin(std::clamp(fwd.z, -1.0f, 1.0f)));
    s.aim_written = true;
    // A thrown or lobbed weapon: its throw through the same point.
    bool lobbing = false;
    if (in_ram(gun)) {
        if (blades) aim_blades(mod, memory, at, true, along_view ? Curve{} : curve);
        if (std::find(std::begin(kBasisGuns), std::end(kBasisGuns), gun_class) != std::end(kBasisGuns)) {
            const V3 left = unit(vec::cross(fr.u, fwd), fr.s);
            const V3 up = vec::cross(fwd, left);
            write_v3(memory, kHeroLookRow, fwd);
            memory.write<float>(kHeroLookRow + 12, 0.0f);
            write_v3(memory, kHeroLookRow + 0x10, left);
            memory.write<float>(kHeroLookRow + 0x1C, 0.0f);
            write_v3(memory, kHeroLookRow + 0x20, up);
            memory.write<float>(kHeroLookRow + 0x2C, 0.0f);
        }
        if (lob != nullptr && in_ram(memory.read<gaddr>(kHeroMoby))) {
            const gaddr hero_moby = memory.read<gaddr>(kHeroMoby);
            const V3 from = read_v3(memory, hero_moby + 0x10);
            // Under the game's own gravity, where his up is not the world's (a planetoid, a magnet
            // walkway's wall), the throw is worked out in his own frame, as the game works its own out,
            // the point laid out flat about him round a curve: worked out with the world's up, a bomb
            // fell 2 units from a point 7 off on a planetoid, 1 from one 5 off on Oozla's walkway wall.
            const V3 up = hero_up(memory);
            V3 row;
            if (gravity == 0 || up.z > 0.9999f) {
                row = lob_row(*lob, from, muzzle, at);
            } else {
                const Frame own = frame_about(up);
                const V3 p = curve.on && !along_view ? laid_flat(at, from, up, curve.center, curve.strip) : at;
                row = own.to_world(lob_row(*lob, own.to_local(from), own.to_local(muzzle), own.to_local(p)));
            }
            write_v3(memory, kHeroLookRow, row);
            memory.write<float>(kHeroLookRow + 12, 0.0f);
            lobbing = true;
        }
    }
    // The crosshair, only where it is true: not for a thrown or lobbed weapon (it shows its own
    // landing marker), not while the game's aid has a target or a lock (its reticle shows where the
    // shot goes then).
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem);
    const ReticleRule* rule = lobbing ? nullptr : reticle_now(memory, gun);
    if (crosshair_shown() && rule != nullptr) game_crosshair(mod, memory, gun, item, camera, *rule);
}

// The right stick, Modern: Deadlocked's (below), each turn's speed ramping up toward the stick's and
// dropping to it at once (so a turn stops when the stick does). Up and down go as Going Commando's
// stick goes with its camera option as set (kCameraUpDown; a new game's: down looks up).

void stick_rate(float& rate, float target, float accel) {
    if (std::fabs(target) < std::fabs(rate) || rate * target < 0.0f) {
        rate = target;
    } else {
        const float d = target - rate;
        rate += std::copysign(std::fmin(std::fabs(d), accel), d);
    }
}

// Deadlocked's stick (docs/notes/rac4-camera-review.md, 1.2), its named camera speeds: linear past a
// 48/127 dead zone (full at 124/127), turning up to 3 degrees a tick (180 a second) and tilting 2
// (120) at its scale 1, ramped as Up Your Arsenal's (0.001939 and 0.001454 radians a tick^2); held
// right over (past 0.97) for two ticks, a quick turn on to twice that. Its scale (Turn Speed: kTurnSteps)
// multiplies them all.
constexpr float kDlDead = 48.0f / 127.0f, kDlSpan = 76.0f / 127.0f;
constexpr float kDlYaw = 0.05236f, kDlYawAccel = 0.001939f, kDlPitch = 0.0349f, kDlPitchAccel = 0.001454f;
constexpr float kDlQuick = 0.10472f, kDlQuickAccel = 0.00349f, kDlQuickFrom = 0.97f;

float deadlocked_shape(float u) {
    const float r = std::fabs(u);
    return r <= kDlDead ? 0.0f : std::copysign(std::fmin((r - kDlDead) / kDlSpan, 1.0f), u);
}

// Aim assist, Up Your Arsenal's and Deadlocked's (docs/notes/rac3-camera-review.md 1.10,
// rac4-camera-review.md 1.8): with a weapon in hand, the enemy nearest the crosshair within a cone
// (15 degrees and 30 u; Deadlocked 20 and 45), in sight, weighs w = (cos off - cos cone) /
// (1 - cos cone). The stick's top speeds are cut by 0.5 w (turn) and 0.6 w (tilt), and while either
// stick moves the view follows the enemy's motion past him (turn 0.666 w, at most 1.5 degrees a tick;
// tilt 0.85 w, faded in from 4 u to 12 u). The mod holds the tilt to 1.5 degrees a tick too, and
// a move of more than kTrackJump in a tick is not the enemy's own (another moby in its slot, a
// respawn): not followed.
constexpr float kAssistYaw = 0.5f, kAssistPitch = 0.6f;
constexpr float kTrackYaw = 0.666f, kTrackYawMost = 0.02618f, kTrackPitch = 0.85f, kTrackPitchMost = kTrackYawMost;
constexpr float kTrackJump = 2.0f;

struct AssistTarget {
    gaddr moby = 0;
    float w = 0;
    V3 at{0, 0, 0};
    float dist = 0;
};

bool enemy_alive(const openrac::Memory& memory, gaddr m) {
    if (memory.read<std::uint8_t>(m + 0x20) >= 0x80 || memory.read<std::uint8_t>(m + 0x31) == 0) return false;
    if ((memory.read<std::uint16_t>(m + 0x34) & 0x20) == 0 || moby_kind(memory, m) != 5) return false;
    const gaddr vars = memory.read<gaddr>(m + kMobyVars);
    if (!in_ram(vars)) return false;
    const gaddr info = memory.read<gaddr>(vars);
    return in_ram(info) && memory.read<float>(info) > 0.0f;
}

// Aim Assist's strength (1 Deadlocked's) as its cone (degrees) and reach (units): straight lines
// from nothing at 0 through Up Your Arsenal's (0.75: 15, 30) and on to Deadlocked's (1: 20, 45); the
// stick's friction and the view's follow are the same for both, and kept.
void assist_cone(float strength, float& cone_deg, float& reach) {
    if (strength <= 0.75f) {
        cone_deg = 20.0f * strength;
        reach = 40.0f * strength;
    } else {
        cone_deg = 15.0f + 20.0f * (strength - 0.75f);
        reach = 30.0f + 60.0f * (strength - 0.75f);
    }
}

AssistTarget assist_target(const openrac::Mod& mod, const openrac::Memory& memory, const Gaze& gaze) {
    float cone_deg = 0, range = 0;
    assist_cone(kAssistSteps[std::clamp(s.assist_style, 0, kAssistSteps_count - 1)].strength, cone_deg, range);
    const float cone = std::cos(cone_deg * s.zoom * kDeg);  // (narrower in the rifles' scope, as both games have it)
    const V3 eye = gaze.eye, view = unit(gaze.forward, {1, 0, 0});
    const V3 hero = read_v3(memory, kHeroPosition), up = camera_up(mod, memory);
    AssistTarget best[3];
    for (const gaddr m : moby_table(mod, memory)) {
        if (!enemy_alive(memory, m)) continue;
        const V3 at = vec::add(read_v3(memory, m + 0x10), vec::mul(up, 0.8f));  // about its middle
        if (length(vec::sub(at, hero)) < kNearMoby) continue;
        const V3 d = vec::sub(at, eye);
        const float dist = length(d);
        if (dist > range || dist < 1.0f) continue;
        const float c = vec::dot(d, view) / dist;
        if (c <= cone) continue;
        AssistTarget t{m, (c - cone) / (1.0f - cone), at, dist};
        for (AssistTarget& b : best) {
            if (t.w > b.w) std::swap(b, t);  // the three nearest the crosshair, nearest first
        }
    }
    for (const AssistTarget& t : best) {
        if (t.moby == 0) break;
        const float from[3] = {eye.x, eye.y, eye.z}, to[3] = {t.at.x, t.at.y, t.at.z};
        LineHit hit;
        // (Past what is on him, and past the game's camera object: it is at the camera's eye wherever that is 2.5
        // over him, so from a view down on them every enemy was behind it, and the assist did nothing.)
        if (!level_line(mod, memory, from, to, hit, true) || !hit.hit || hit.moby == t.moby) return t;
        const float to_hit = std::sqrt((hit.point[0] - eye.x) * (hit.point[0] - eye.x) + (hit.point[1] - eye.y) * (hit.point[1] - eye.y)
                                       + (hit.point[2] - eye.z) * (hit.point[2] - eye.z));
        if (to_hit > t.dist - 0.5f) return t;
    }
    return {};
}

// The assist this tick: its weight eased in s.assist (the stick's friction), and the view's turn and
// tilt that follow the enemy (> 0 left, > 0 up), while either stick moves.
void assist_tick(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, bool here, float& yaw, float& pitch) {
    yaw = pitch = 0.0f;
    if (const auto loads = mod.play_status().loads; loads != s.assist_loads) {
        s.assist_loads = loads;  // a new level's mobys: the enemy before is none of them
        s.assist_target = 0;
    }
    const bool on = here && kAssistSteps[std::clamp(s.assist_style, 0, kAssistSteps_count - 1)].strength > 0.0f
        && is_weapon(memory.read<std::int32_t>(kHeroItem));
    const Gaze gaze = on ? gaze_of(mod, memory, camera) : Gaze{};
    const AssistTarget t = on ? assist_target(mod, memory, gaze) : AssistTarget{};
    s.assist += (t.w - s.assist) * ease_tick(0.3f);
    const V3 rel = t.moby != 0 ? vec::sub(t.at, read_v3(memory, kHeroPosition)) : V3{0, 0, 0};
    // (The follow is the stick's: not for a player who looks with the mouse or the gyro, and only walks. The right
    // stick counts from a touch too light to turn the view, Deadlocked's tracking "while a stick is off center"
    // (assist.py); the left only once it moves him, past the game's dead zone (pad.ipp, left_live).)
    const bool by_stick = std::fabs(s.stick_x) > 0.15f || std::fabs(s.stick_y) > 0.15f;
    if (by_stick) s.looks_by_hand = false;
    const bool moving = by_stick || (s.left_live && !s.looks_by_hand);
    const V3 delta = vec::sub(rel, s.assist_rel);
    if (t.moby != 0 && t.moby == s.assist_target && moving && vec::dot(delta, delta) < per_tick(kTrackJump) * per_tick(kTrackJump)) {
        yaw = std::clamp(vec::dot(delta, gaze.left) / t.dist * kTrackYaw * t.w, -per_tick(kTrackYawMost), per_tick(kTrackYawMost));
        pitch = std::clamp(vec::dot(delta, gaze.up) / t.dist * kTrackPitch * t.w * std::clamp((t.dist - 4.0f) / 8.0f, 0.0f, 1.0f),
                           -per_tick(kTrackPitchMost), per_tick(kTrackPitchMost));
    }
    s.assist_target = t.moby;
    s.assist_rel = rel;
}

// This tick's turn and tilt from the right stick (radians; turn > 0 left, tilt > 0 up).
void modern_stick(const openrac::Mod& mod, const openrac::Memory& memory, float& yaw, float& pitch) {
    // (Slower in a narrower picture, as Deadlocked and Up Your Arsenal turn theirs, and as the game's own look in
    // the rifles' scope: at one speed, zoomed all the way in, the least push swept the picture by.)
    const float scale = turn_scale(s.camera_speed) * s.zoom;
    // The game's Left/Right movement, read as the game's own camera reads it: on Normal (1, as the
    // game comes) the stick left looks right; on Inverted (0) left looks left. So both cameras agree.
    const float lr = memory.read<std::uint8_t>(boot_global(mod, kCameraLeftRight)) == 0 ? 1.0f : -1.0f;
    const float sx = deadlocked_shape(s.stick_x) * lr;
    const float sy = deadlocked_shape(s.stick_y);
    // (Deadlocked's speeds a 60th of a second: per_tick, and their ramps per_tick2, on PAL's 50.)
    float top = per_tick(kDlYaw * scale);
    const float share = s.vertical == 2 ? s.vertical_custom : kVerticalShare[s.vertical == 1 ? 1 : 0];
    float top_pitch = per_tick(kDlYaw * scale * share);
    // The aim assist's friction.
    top *= 1.0f - kAssistYaw * s.assist;
    top_pitch *= 1.0f - kAssistPitch * s.assist;
    s.quick_ticks = std::fabs(s.stick_x) > kDlQuickFrom ? s.quick_ticks + 1 : 0;
    if (s.quick_ticks >= 2) {
        stick_rate(s.stick_yaw_rate, -std::copysign(per_tick(kDlQuick * scale), sx), per_tick2(kDlQuickAccel * scale));
    } else {
        stick_rate(s.stick_yaw_rate, -top * sx, per_tick(kDlYawAccel / kDlYaw) * top * std::fabs(sx));
    }
    // The game's option byte set (as a new game has it) is its usual way, the stick down looking
    // up; clear, down looks down (tested: the game's own camera and this one agree).
    const bool down_up = memory.read<std::uint8_t>(boot_global(mod, kCameraUpDown)) != 0;
    stick_rate(s.stick_pitch_rate, (down_up ? 1.0f : -1.0f) * top_pitch * sy,
               per_tick(kDlPitchAccel / kDlPitch) * top_pitch * std::fabs(sy));
    yaw = s.stick_yaw_rate;
    pitch = s.stick_pitch_rate;
}
