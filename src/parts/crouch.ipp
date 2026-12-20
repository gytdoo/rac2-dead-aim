// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): Wrench/Crouch:
// Deadlocked's crouch, and the wrench tossed without stopping.

// ---------------------------------------------------------------------------------------------
// Crouch: Deadlocked's, and the wrench tossed on the run (wrench_toss.hpp)
// ---------------------------------------------------------------------------------------------
//
// Deadlocked never crouches a running hero: Crouch held on the run is a modifier (strafe::RunCrouch
// holds the game's R1 back). With it, Jump long jumps, and Square and the wrench in hand toss the wrench without
// stopping him: the game's own launch (rac2-decomp func_L00_002BA508,
// hero_setup_attached_object_transform, which sends the wrench in hand off along his facing and
// back to him), his right arm posed over his run through OpenRAC's joint offsets. Adapted from
// Joebannerlord's Contextual Wrench and Fire (GPL-3.0-or-later), which launches it the same way,
// from Christian's RC1 wrench-throw mod. Started standing, crouched or on the run (Joe Wrench: in the
// air too; throw_place).

// The launch, by level (rac2-decomp config/levels/functions.tsv and config/us2/levels/functions.tsv:
// the same code, fingerprint 4c09cfa931c9e530, on both USA discs; PAL's
// differs by addresses and a 50 Hz constant).
constexpr PerLevel kWrenchLaunch{
    {0x2BA508, 0x2B9EF0, 0x2BD988, 0x2BF620, 0x2E01D8, 0x2D2D88, 0x2F9C88, 0x2B8348,
     0x2CB418, 0x2BC1C0, 0x2D5288, 0x2D1FF8, 0x2BFD38, 0x2C5490, 0x2C1E08, 0x2D3388,
     0x2B9D20, 0x2BBA10, 0x2D7380, 0x2BC780, 0x2CD658, 0, 0x2BEEE0, 0x2C35E0,
     0x2B9608, 0x2CD708, 0x2BAC88, 0, 0, 0, 0x2C1308},
    {0x2BA610, 0x2BA0F8, 0x2BDB10, 0x2BF828, 0x2E03E0, 0x2D2E90, 0x2F9E90, 0x2B8450,
     0x2CB620, 0x2BC348, 0x2D5390, 0x2D2200, 0x2BFE40, 0x2C5618, 0x2C1F90, 0x2D3490,
     0x2B9E28, 0x2BBB98, 0x2D7488, 0x2BC888, 0x2CD760, 0, 0x2BEFE8, 0x2C36E8,
     0x2B9710, 0x2CD810, 0x2BAE10, 0, 0, 0, 0x2C1310},
    {0x2BA480, 0x2B9E60, 0x2BD900, 0x2BF590, 0x2E01D0, 0x2D2C80, 0x2F9C80, 0x2B8338, 0x2CB410, 0x2BC1B0,
     0x2D5180, 0x2D1FE8, 0x2BFC30, 0x2C5408, 0x2C1D80, 0x2D3300, 0x2B9C10, 0x2BB988, 0x2D72C8, 0x2BC6C0,
     0x2CD620, 0, 0x2BEDD8, 0x2C34D8, 0x2B9500, 0x2CD600, 0x2BAC80, 0, 0, 0,
     0x2C1280}};
constexpr BootData kHeroCatch = kHero + 0x1200;      // vec: his hand's catch point (attachment 0's place)
constexpr BootData kHeroWallWalk = kHero + 0x348;    // u8: walking a magnetic wall (Gravity Boots)
constexpr gaddr kMobyPosition = 0x10;             // vec of a moby
constexpr gaddr kMobyState = 0x20;                // u8 of a moby: the thrown wrench's 0 in hand, 11 coming back

// A throw asked (a Throw button, or Square with Crouch held where Wrench/Crouch tosses), in steps,
// each tick (throw_steps): another item in hand, the wrench brought out first; the toss; after the
// catch, that item given back (the game's own throw, Crouch and Square, leaves the wrench in his hand).
// The game's own throw, pressed for one on a Gravity Boots surface with a weapon out: GameThrow, then GivingBack.
enum class ThrowStep : std::uint8_t { None, Swapping, Thrown, GivingBack, GameThrow };

struct Toss {
    toss::Motion motion;
    gaddr hand = 0;  // the wrench thrown, and the load and level it was in
    std::uint32_t loads = 0;
    int level = -1;
    bool aim = false;          // Crouch held on the run with the wrench: the arm raised
    bool sampled = false;      // a pad report since the last tick
    bool in_flight = false;    // the mod's toss away
    bool posed = false;        // the arm turned
    bool square_was = true;    // Square last report (a press is its going down)
    bool square_eaten = false; // the press a throw took, kept from the game until let go
    bool square_new = false;   // a Square press gone to the game since the last tick
    int square_ago = 1000;     // ticks since one went (throw_steps)
    bool circle_was = true;    // Fire's Circle last report
    strafe::OnePress throw_button;  // the Throw action's presses
    bool throw_down = false;   // a Throw input down last report
    bool swung_held = false;   // a swing asked with it down since its press: the Throw waiting is dropped as it is let go
    int game_throw = 0;        // the game's own throw being pressed for it: reports into it (0 none)
    bool game_threw = false;   // ... its throw seen begun (game_throw_buttons)
    bool game_own = false;     // ... pressed for a press made on a Gravity Boots surface (crouch_pad)
    bool game_first = false;   // ... pressed in first person: Square alone, as the game throws there
    int game_keeps = 0;        // ... its reports so far with Fire kept from the game: till the wrench has left his hand
    bool cross_was = false;    // Jump last report
    bool jump_held = false;    // Jump held on since before that throw, which keeps it from the game
    ThrowStep step = ThrowStep::None;
    int step_ticks = 0;            // ticks in this step
    std::int32_t before = 0;       // the item in hand before the wrench came out for the throw (0 none)
    std::uint32_t before_loads = 0;
    std::int32_t chosen = 0;       // the game's choice for his hand, last tick (throw_pick)
    std::int32_t menu_before = 0;  // the menu's choice then: Fire's item after the wrench
    bool at_aim = false;           // asked while strafing: thrown at the crosshair's point
    bool game_thrown = false;      // GameThrow: the game's wrench seen away
    bool game_in = false;          // ... the game seen in its throw (kGameThrowState) at all
    bool game_away = false;        // the game's own throw going on (kGameThrowState): its wrench seen away in it
    bool game_caught = false;      // ... and caught, the throw not yet over (throw_steps)
};

Toss g_toss;

// The item a throw under way brought the wrench out from (0 none): lock-strafe keeps to it, as it
// keeps to an Auto Gadget's weapon, so he strafes on through the throw.
std::int32_t throw_item_before() { return g_toss.step != ThrowStep::None ? g_toss.before : 0; }

constexpr std::int32_t kGlideGroup = 5;  // his group in a glide
constexpr std::int32_t kGameThrowState = 0x15;  // the game's own wrench throw: from its crouch to some 29 ticks past the catch

// Buttons (of the report's high byte) that come down for the game this report as held, not pressed: its
// pad record's words of the buttons held last time (on_pad, crouch_pad).
void as_held(const openrac::Memory& memory, std::uint8_t buttons) {
    memory.write<std::uint32_t>(kPadHeldBefore, memory.read<std::uint32_t>(kPadHeldBefore) | buttons);
    memory.write<std::uint32_t>(kPadHeldLatched, memory.read<std::uint32_t>(kPadHeldLatched) | buttons);
}

// The game's own throw for a Throw press where the mod tosses nothing (Wrench/Crouch on Going
// Commando, or a Gravity Boots surface without Joe Wrench): Crouch held, then Square pressed while it
// is (the game throws from its crouch; a Wrench button held on is let up first, for the press). The throw
// was pressed first: a Jump meanwhile is kept from the game, whose crouch would make a high jump or a flip
// of it and no throw; one held on to its end, since before it or not, is given back as held, not pressed (he
// jumped by himself after the throw). Off the ground (Jump a report before it) that Crouch would make the jump a long one: it
// is let go; and where a Jump still waits to be taken (he crouches: the game takes one up to
// 9 polls old, and with the stick aside or back up to 17) the throw waits for it, its Crouch would make a
// flip of that jump. The buttons given back so, 0 none.
// In first person the game's throw is Square alone, from whatever state he is in (rac2-decomp
// L00_002C42E0-state-g8.c:876; a weapon in hand, the wrench comes out for it first): no Crouch is held for it
// there, and his Jump stays his. (Crouched for it, the view ducked to half his height with every Throw press;
// and looking down, the wrench back off the ground and thrown again by a Square still fresh, that crouch
// went on, and a Jump a second after the press was its high jump: the random player on the Jamming Array's
// planetoids, mk26 seed 10 5/23; runs/fp_throw.py.)
bool first_person_on(const openrac::Mod& mod, const openrac::Memory& memory);  // aim.ipp
constexpr int kGameThrowReports = 12, kGameThrowSquareFrom = 3, kGameThrowSquareTo = 7, kJumpWaits = 10, kFlipWaits = 18;
constexpr int kGameThrowKeeps = 45;  // (the wrench leaves his hand some 25 ticks after the press, a gun in hand before)
// Whether no Jump waits to be taken. (Strafing, the game reads the way from his strafe's (hero_classify_input_direction),
// which stays as the stick last had it: pulled back in a slam and let go, it still said back as he landed, the longer
// wait was the game's, and the throw's Crouch made a flip of a Jump 12 polls old, cls-1709/25/11.)
bool jump_taken(const openrac::Memory& memory, const std::uint8_t* report, int size) {
    const bool aside = strafe::left_push(report, size) > 0.0f
        || (memory.read<std::int16_t>(kHeroStrafing) != 0 && memory.read<std::uint8_t>(kHeroStrafeWay) != 2);
    return s.jump_since >= (aside ? kFlipWaits : kJumpWaits);
}
bool wall_without_toss(const openrac::Memory& memory);  // below
std::uint8_t game_throw_buttons(const openrac::Memory& memory, std::uint8_t* report, int size, std::int32_t group) {
    if (size < 2) return 0;
    const bool cross = strafe::held(report[strafe::kButtonsHigh], strafe::kCross);
    g_toss.cross_was = cross;
    if (!cross) g_toss.jump_held = false;
    if (group == 2 || group == 4 || group == kGlideGroup) g_toss.game_throw = 0;
    // (Nor on once he is off the Gravity Boots surface it was pressed for, its Square not yet given: the press made there
    // is asked again, a toss of the mod's on the ground he has come to. Begun the tick he ran off the lip of Oozla's
    // walkway, its Crouch held on through the short drop below (a run still, for the game: no air group), the game's throw
    // crouched him as he landed and he threw from there, stopped where the mod's toss runs on: a Throw pressed as a weapon
    // came out, hunt-air-14029 9/6, 14017 0/3, 14018 8/6, in 0.4.2 too.)
    if (g_toss.game_own && g_toss.game_throw > 1 && g_toss.game_throw - 1 < kGameThrowSquareFrom && !g_toss.game_threw
        && memory.read<std::int32_t>(kHeroState) != kGameThrowState && !wall_without_toss(memory)) {
        g_toss.game_throw = 0;
        if (g_toss.step == ThrowStep::GameThrow && !g_toss.game_thrown) {
            g_toss.step = ThrowStep::None;
            g_toss.before = 0;
        }
        g_toss.throw_button.ask();
    }
    if (g_toss.game_throw <= 0) g_toss.game_own = false;
    // (Nor on once the throw it pressed for is over: cut short, the Crouch held for it to the end crouched him again for
    // nothing. Fire pressed as the wrench came out on Oozla's walkway, the throw lasted a tick, and he stood and crouched
    // again with no Crouch held, hyb-5007 11/7.)
    const bool in_throw = memory.read<std::int32_t>(kHeroState) == kGameThrowState;
    if (g_toss.game_throw == 1) {
        g_toss.game_threw = false;  // (begun now: the throw seen is none of one before's)
        g_toss.game_first = s.mod != nullptr && first_person_on(*s.mod, memory);
        g_toss.game_keeps = 1;
    }
    if (g_toss.game_throw > 0 && in_throw) g_toss.game_threw = true;
    else if (g_toss.game_threw) g_toss.game_throw = 0;
    // (A throw pressed is thrown, here as in the mod's own toss (throw_keeps): Fire is kept from the game from the press
    // until the wrench has left his hand. With a gun in hand the game's throw begins as the wrench comes out, and a Circle
    // then takes the wrench back and ends it: Fire 5 to 8 ticks after Throw on Oozla's walkway, and he crouched and threw
    // nothing, a Fire tapped lost with it; runs/wall_fire.py.)
    if (g_toss.game_keeps > 0) {
        const bool away = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
        if (away || (g_toss.game_throw <= 0 && !in_throw) || ++g_toss.game_keeps > kGameThrowKeeps) {
            g_toss.game_keeps = 0;
        } else {
            report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kCircle);
            if (size >= strafe::kFullReport) report[strafe::kCirclePressure] = 0;
        }
    }
    if (g_toss.game_throw <= 0) {
        g_toss.game_throw = 0;
        g_toss.game_threw = false;
        if (!g_toss.jump_held) return 0;
        g_toss.jump_held = false;
        as_held(memory, strafe::kCross);
        return strafe::kCross;
    }
    // (A Jump held as it ends is given back as held, not pressed: held since before it, or pressed in it and held on.
    // Let up as a press after it, the game still had him in the throw's crouch, and made a high jump of it, Crouch never
    // pressed, hyb-1933/14/7.)
    const int at = g_toss.game_throw - 1;
    std::uint8_t b = report[strafe::kButtonsHigh];
    if (!g_toss.game_first) {
        g_toss.jump_held = cross;
        b = static_cast<std::uint8_t>((b & ~strafe::kR1) | strafe::kCross);
        if (size >= strafe::kFullReport) {
            report[strafe::kR1Pressure] = 0xFF;
            report[strafe::kCrossPressure] = 0;
        }
    }
    if (at < kGameThrowSquareTo) {
        const bool press = at >= kGameThrowSquareFrom;
        b = static_cast<std::uint8_t>(press ? b & ~strafe::kSquare : b | strafe::kSquare);
        if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = press ? 0xFF : 0;
    }
    report[strafe::kButtonsHigh] = b;
    if (++g_toss.game_throw > kGameThrowReports) g_toss.game_throw = 0;
    return 0;
}

// The player's Crouch and the R1 the game is given for it, this report (crouch_pad): what his update is to
// make of them (crouch_before, crouch_after). Set every report.
strafe::BootsTap g_taps;

// The first ticks of a jump off the ground on foot, where a press of R1 makes it the long jump: the game
// takes one no more than a poll old until tick 6 (5 on PAL), of a hero already going forward with a pack
// on (rac2-decomp L00_002CB3A8-decider.c:1807-1812). Off the Charge Boots or a ledge the jump is its own;
// off a long jump just landed it is one like any. Strafing, the long jump still goes off ahead of him:
// true with the stick ahead; to the side it is asked for once, as the jump starts, and the game makes it
// only of a diagonal that goes forward enough. Otherwise it is the strafing jump, straight to that side.
constexpr std::int32_t kJumpState = 7, kRunJumpState = 9, kHeliLongState = 0xA, kThrusterLongState = 0x10;
constexpr std::int32_t kFlipState = 0xB, kThrusterHighState = 0xD, kHeliHighState = 0xF;
constexpr std::uint8_t kStrafeAhead = 2;
bool rising(const openrac::Memory& memory) {
    const std::int32_t state = memory.read<std::int32_t>(kHeroState), from = memory.read<std::int32_t>(kHeroGroupBefore);
    if (state != kJumpState && state != kRunJumpState) return false;
    // (Out of a swing or a throw too, 6 to 8: left out, Crouch with that jump made no long jump of it, and
    // a Crouch a moment before it and one with it were two taps: the Charge Boots.)
    if (!foot_group(from) && !(from >= 6 && from <= 8)) return false;
    // (Off the ground or a few ticks from its edge. In the game's first person a swing in the air is the jump
    // begun anew, where he is: Crouch made a long jump of that, out of thin air.)
    const std::int32_t ticks = memory.read<std::int32_t>(kHeroStateTicks);
    if (memory.read<std::int16_t>(kHero + 0x34E) > ticks + 5) return false;
    return ticks < (g_pal ? 5 : 6);  // (the update counts one more first)
}
bool leap_ticks(const openrac::Memory& memory) {
    if (!rising(memory)) return false;
    const bool aside = memory.read<std::int16_t>(kHeroStrafing) != 0 && memory.read<std::uint8_t>(kHeroStrafeWay) != kStrafeAhead;
    return !aside || memory.read<std::int32_t>(kHeroStateTicks) == 0;
}

// A jump that has not left the ground, for the game, whichever it is: its first 6 ticks, a long one's up to 9, a high
// one's 10 (PAL 5, 7 and 8). The Charge Boots still start there, so a Crouch in them is the jump's, no tap. (Crouch,
// Jump and Crouch pressed as a bump into a wall ended: the boots out of the high jump.)
bool jump_begun(const openrac::Memory& memory) {
    switch (memory.read<std::int32_t>(kHeroState)) {
        case kJumpState: case kRunJumpState: case kHeliLongState: case kThrusterLongState:
        case kFlipState: case kThrusterHighState: case kHeliHighState:
            return memory.read<std::int32_t>(kHeroOnGround) != 0;
        default: return false;
    }
}

// Whether he runs, as Crouch takes it: running, or with the stick pushed (past the 0.22 the game starts to
// walk at) in the air, in a glide, or standing for the tick a landing or a move leaves him so. (In the air
// with the stick at rest Crouch is the game's: he lands in a crouch, ready for the high jump.)
bool runs(const openrac::Memory& memory, const std::uint8_t* report, int size) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    if (group == 1) return true;
    if (group != 2 && group != 4 && group != kGlideGroup && memory.read<std::int32_t>(kHeroState) != 0) return false;
    return strafe::left_push(report, size) > 0.22f;
}

// The Charge Boots' double tap. The game starts them when R1 comes down while its count of the last press
// still runs (30 ticks, 25 on PAL; rac2-decomp L00_002C9448-g8.c:366-378, the boots owned and worn, on the
// ground on foot), and every press it sees sets the count.
constexpr ByDisc kBootsTaps{0x001A7CC4, 0x001A7CC4, 0x001A7D44};  // s32 of level 0's program: the count
constexpr int kChargeBoots = 54;
int taps_window() { return g_pal ? 25 : 30; }
// The count's address, the boots worn (0 otherwise: the game leaves the count alone then).
gaddr boots_count(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<std::int32_t>(kMenuChoice + 4) != kChargeBoots) return 0;
    if (memory.read<std::uint8_t>(boot_global(mod, kOwned) + kChargeBoots) == 0) return 0;
    const gaddr at = level0_global(mod, kBootsTaps);
    if (!in_ram(at)) return 0;
    const std::int32_t left = memory.read<std::int32_t>(at);
    return left >= 0 && left <= taps_window() ? at : 0;
}
// The hand's button as the game sees it: reports since it came down, and whether it is (`carried`: held
// on, no press; on_pad).
struct HandButton {
    bool down = false;
    int since = 1000;
    void step(bool now, bool carried) {
        since = now && !down && !carried ? 0 : std::min(since + 1, 1000);
        down = now;
    }
};
HandButton g_square_seen, g_circle_seen;  // (stepped with the report as it goes to the game, on_pad)
// Whether his item code gets as far as the boots this tick (rac2-decomp ProcessHeroEquippedItemInput,
// L00_002C9448-g8.c): the item in his hand live and home (a wrench thrown is neither), and nothing begun by
// the item's own button: the wrench's swing, for Square up to 10 reports old; the throw of the gloves and the
// other weapons thrown or set down, while Circle is held or as fresh.
constexpr BootData kHeroHandFree = kHero + 0x214;      // s32: not 0 while something else has his hands
constexpr int kHandPress = 10;
bool boots_reached(const openrac::Memory& memory) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem), state = memory.read<std::int32_t>(kHeroState);
    if (memory.read<std::uint8_t>(kHeroBlocked) != 0 && (item != kWrenchItem || memory.read<std::uint8_t>(kHeroWallWalk) == 0)) return false;
    if (memory.read<gaddr>(kHeroHand) == 0 || memory.read<std::uint8_t>(kHeroMelee + 1) != 0 || memory.read<std::int32_t>(kHeroHandMode) != 2) return false;
    if (state == 1 || state == 0x1D || memory.read<std::int32_t>(kHeroHandFree) != 0) return false;
    switch (item) {
        case kWrenchItem: return g_square_seen.since >= kHandPress;
        case 12: case 15: case 17: case 22: case 31: case 53: case 65: return !g_circle_seen.down && g_circle_seen.since >= kHandPress;
        default: return true;
    }
}
// Whether a tap of Crouch now is a second one: the count of the last still runs, and his item code gets to the boots.
bool boots_second(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (!boots_reached(memory)) return false;
    const gaddr at = boots_count(mod, memory);
    return at != 0 && memory.read<std::int32_t>(at) > 1;  // (it counts one down, then looks)
}
// Whether a tap of Crouch now starts them: on foot or crouched (the game's groups 0, 1 and 12, where it asks nothing
// else of him), or in a jump still on the ground (2 and 4, he on the ground for it; there Crouch is the jump's, rising).
bool boots_tap(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    if (group != 0 && group != 1 && group != 12 && !((group == 2 || group == 4) && jump_begun(memory))) return false;
    return boots_second(mod, memory);
}
// ... or the tick he lands out of a jump (2 and 4, on the ground for the game, a jump not just begun): the game starts
// them only if he is still on the ground as its item code looks (strafe::RunCrouch: the press waits a report).
bool boots_landing(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    if ((group != 2 && group != 4) || memory.read<std::int32_t>(kHeroOnGround) == 0 || jump_begun(memory)) return false;
    return boots_second(mod, memory);
}

// About his update (hero_update_hook), where the R1 it reads is not the player's Crouch: the count of the
// taps put right (strafe::BootsTap: Crouch held through a mashed Jump came down for the game at each of
// them, and started the boots), and a jump or a long jump with Crouch held kept from turning into the flip
// R1 held makes of a jump whose direction was just pressed (its first 12 ticks): Crouch on the run and in
// the air asks for no flip, only the crouch's own jump is one.
struct CrouchUpdate {
    gaddr taps = 0;          // the count's address, 0 left alone
    std::int32_t left = 0;   // it, before
    std::int32_t state = 0;  // his state, before
    std::uint8_t flip = 0;   // the flip's mark, before (0: not touched)
};
CrouchUpdate crouch_before(const openrac::Mod& mod, const openrac::Memory& memory) {
    CrouchUpdate u;
    g_taps.shown = (memory.read<std::uint32_t>(kPadPressed) & kPadR1) != 0;
    if (g_taps.spent || g_taps.hidden || (g_taps.shown && !g_taps.fresh)) {
        u.taps = boots_count(mod, memory);
        if (u.taps != 0) {
            u.left = memory.read<std::int32_t>(u.taps);
            memory.write<std::int32_t>(u.taps, g_taps.before(u.left));
        }
    }
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    const bool deadlocked = s.crouch != CrouchMode::Standard && memory.read<std::uint8_t>(kHeroForm) == 0;
    if (g_taps.leap || (deadlocked && (state == kJumpState || state == kRunJumpState) && (memory.read<std::uint32_t>(kPadHeld) & kPadR1) != 0)) {
        u.state = state;
        u.flip = memory.read<std::uint8_t>(kHeroMayFlip);
        if (u.flip != 0) memory.write<std::uint8_t>(kHeroMayFlip, 0);
    } else if (deadlocked && (state == kHeliLongState || state == kThrusterLongState) && memory.read<std::uint8_t>(kHeroMayFlip) != 0) {
        memory.write<std::uint8_t>(kHeroMayFlip, 0);
    }
    return u;
}
void crouch_after(const openrac::Memory& memory, const CrouchUpdate& u) {
    if (u.taps != 0) memory.write<std::int32_t>(u.taps, g_taps.after(u.left, memory.read<std::int32_t>(u.taps), taps_window()));
    // (Become another move in it, the mark is that move's.)
    if (u.flip != 0 && memory.read<std::int32_t>(kHeroState) == u.state) memory.write<std::uint8_t>(kHeroMayFlip, u.flip);
}

// Where a throw of the mod's starts: on foot as Ratchet standing, crouched or on the run, and with
// Joe Wrench in the air too (Joebannerlord's throws in any jump, high and long ones included).
bool throw_place(const openrac::Memory& memory) {
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    return group == 0 || group == 1 || group == 12 || ((group == 2 || group == 4) && s.crouch == CrouchMode::JoeWrench);
}

// A Gravity Boots surface where the mod tosses nothing (Wrench/Crouch on Deadlocked; toss_ok).
bool wall_without_toss(const openrac::Memory& memory) {
    return memory.read<std::uint8_t>(kHeroWallWalk) != 0 && s.crouch != CrouchMode::JoeWrench;
}

// Whether the wrench in hand can be tossed now, or (`start` false) a toss already going can go on:
// on foot as Ratchet, nothing stopping his hand, the wrench in it and ready, no item being switched
// to; to start, where a throw of the mod's starts (throw_place).
bool toss_ok(const openrac::Mod& mod, const openrac::Memory& memory, bool start) {
    if (mod.play_status().phase != OPENRAC_PLAY_PLAYING || level_function(mod, kWrenchLaunch) == 0) return false;
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup), state = memory.read<std::int32_t>(kHeroState);
    const bool air = group == 2 || group == 4;
    if (start ? !throw_place(memory) : !(group == 0 || group == 1 || air || group == 12)) return false;
    if (state == 1 || state == 0x1D || state == 0x31 || state == 0x61) return false;  // aiming, mounted
    if (!in_ram(memory.read<gaddr>(kHeroMoby)) || memory.read<std::int32_t>(kHeroHealth) <= 0
        || memory.read<gaddr>(kHeroVehicle) != 0 || memory.read<std::uint8_t>(kHeroForm) != 0) {
        return false;
    }
    if (memory.read<std::uint8_t>(kHeroWrenchForced) != 0 || memory.read<std::uint8_t>(kHeroBlocked) != 0
        || memory.read<std::uint8_t>(kHeroNoUpdate) != 0 || memory.read<std::uint8_t>(kHeroTucked) != 0
        || memory.read<std::int32_t>(kPadMode) != 0) {
        return false;
    }
    // On a Gravity Boots surface (Joba's arena drum walls too) the game's own throw still starts and
    // its wrench flies by his own up there (rac2-decomp L00_002CB3A8-decider.c:1088-1090,
    // L00_0038BF18-g8.c:285-291): Joe Wrench tosses there as well. Deadlocked's stays off it (whether
    // Deadlocked threw on its gravity walls isn't known): the game's own throw is pressed there
    // instead (crouch_pad).
    if (wall_without_toss(memory)) return false;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    if (!moby_live(memory, hand) || memory.read<std::int32_t>(kHeroHandMode) != 2
        || memory.read<std::int32_t>(kHeroItem) != kWrenchItem || memory.read<std::uint32_t>(kHeroHandButton) != strafe::kSquare
        || memory.read<std::int16_t>(hand + kMobyClass) != kWrenchClass) {
        return false;
    }
    if (start && memory.read<std::uint8_t>(kHeroMelee) != 0) return false;
    // (Not the item chosen for after the wrench, kHeroChosen: the game keeps the weapon there while
    // the wrench is out, and asking it to be the wrench refused every throw after a swap.)
    // (A weapon asked for with the wrench away comes after it: throw_pick.)
    const std::int32_t request = memory.read<std::int32_t>(kHeroRequest);
    return request == 0 || request == kWrenchItem || (!start && memory.read<std::uint8_t>(kHeroMelee + 1) != 0);
}

constexpr int kSwapTicks = 45;      // the longest the wrench may take to come out for a throw
constexpr int kGiveBackTicks = 60;  // and the item before it to come back
constexpr int kSquareKept = 15;     // the longest the game keeps a Square press for a swing or a slam
                                    // (PadPressedWithin(0x80, 0xF), L00_002CB3A8-decider.c:1088)
constexpr int kGameThrowWait = 40;  // the game's own throw: the longest its wrench may take to leave his hand
constexpr int kGameThrowMost = 600; // and to be back

void toss_pose(const openrac::Mod& mod, const toss::ArmPose& pose) {
    std::vector<openrac_joint_offset> joints;
    for (const toss::JointTurn& j : toss::arm(pose)) {
        joints.push_back({j.joint, {j.rotation[0], j.rotation[1], j.rotation[2], j.rotation[3]}, {0.0f, 0.0f, 0.0f}});
    }
    if ((!joints.empty() || g_toss.posed) && mod.hero_set_joints(joints)) g_toss.posed = !joints.empty();
}

void toss_cancel(const openrac::Mod& mod) {
    g_toss.motion.cancel();
    g_toss.in_flight = false;
    g_toss.hand = 0;
    if (g_toss.posed) toss_pose(mod, {});
}

bool toss_point(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera, V3& at);  // aim.ipp

// The wrench sent off: the game's launch, which sends it along his facing; its flight goes along
// the wrench's vars +0x40 at the speed at +0x60 and back (rac2-decomp L00_0038BF18-g8.c
// wrench_update, states 10 and 11). A throw asked while strafing, Modern: that way turned to the
// crosshair's point, as the guns aim (strafing, his facing is held, not where the shot should go). In
// first person, any style, strafing or not: at the middle of the picture, as the game's own throw there
// goes where he looks (toss_point).
void toss_launch(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr at = level_function(mod, kWrenchLaunch);
    const auto launch = at != 0 ? mod.function_at<void (*)()>(at) : nullptr;
    if (launch == nullptr) return;
    launch();
    g_toss.in_flight = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
    if (!g_toss.in_flight || !((g_toss.at_aim && s.modern) || first_person_on(mod, memory))) return;
    const gaddr wrench = memory.read<gaddr>(kHeroHand);
    const gaddr camera = find_camera(mod);
    V3 point;
    if (!moby_live(memory, wrench) || camera == 0 || !toss_point(mod, memory, camera, point)) return;
    const gaddr vars = memory.read<gaddr>(wrench + 0x68);
    if (!in_ram(vars)) return;
    const V3 d = vec::sub(point, read_v3(memory, wrench + kMobyPosition));
    const float len = std::sqrt(vec::dot(d, d));
    if (len < 1.0f) return;  // the point at his hand: the game's way
    write_v3(memory, vars + 0x40, vec::mul(d, 1.0f / len));
}

// A throw that brought the wrench out given up before the toss: the wrench no longer asked for (were
// the game yet to take the request, it would bring it out after all), the item before given back.
void throw_give_up(const openrac::Memory& memory) {
    if (g_toss.step == ThrowStep::Swapping && memory.read<std::int32_t>(kHeroRequest) == kWrenchItem) {
        memory.write<std::int32_t>(kHeroRequest, 0);
    }
    g_toss.step = ThrowStep::GivingBack;
    g_toss.step_ticks = 0;
}

// A weapon asked for in the middle of a throw (the Quick Select, OpenRAC's weapon keys) is the one that comes
// back after it. The game drops an item asked for with the wrench away, only noting it for Fire (rac2-decomp
// levels/shared/L00_002AFBC0-equip.c).
void throw_pick(const openrac::Memory& memory, std::int32_t item, std::int32_t request) {
    const std::int32_t chosen = memory.read<std::int32_t>(kHeroChosen);
    const auto picked = [&](std::int32_t i) { return i != 0 && i != kWrenchItem && i != item && i != g_toss.before && !used_as_chosen(i); };
    const std::int32_t pick = picked(request) ? request : chosen != g_toss.chosen && picked(chosen) ? chosen : 0;
    g_toss.chosen = chosen;
    if (pick != 0) g_toss.before = g_toss.menu_before = pick;
}

// The wrench in his hand, live and still: the game's own throw can be pressed with it.
bool wrench_ready(const openrac::Memory& memory) {
    return memory.read<std::int32_t>(kHeroItem) == kWrenchItem && memory.read<std::int32_t>(kHeroHandMode) == 2
        && memory.read<std::uint8_t>(kHeroMelee) == 0 && memory.read<std::uint8_t>(kHeroMelee + 1) == 0;
}

// A throw winding up: the wrench on its way out for it, or in his hand and not yet let go (let go, the wrench is
// away for the game only once it has had a tick of its own).
bool throw_winding(const openrac::Memory& memory) {
    return g_toss.step == ThrowStep::Swapping
        || (g_toss.in_flight ? memory.read<std::uint8_t>(kHeroHandBusy) != 2 : g_toss.motion.pending());
}

// A throw pressed is thrown, as the game's own is (neither Circle nor Square stops that one once it has begun):
// until the wrench has left his hand, Fire, the Wrench button and the game's own aim are kept from the game, which
// put the wrench away for them, swung it or took his arm. Fire with the wrench his own choice brings the weapon
// after the throw. `fire` pressed this report.
void throw_keeps(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size, bool fire) {
    const bool winding = throw_winding(memory);
    if (!winding || size < 2) return;
    if (fire && g_toss.step == ThrowStep::Thrown && g_toss.before == 0) {
        const std::int32_t choice = memory.read<std::int32_t>(kMenuChoice);
        if (choice != 0 && choice != kWrenchItem && !used_as_chosen(choice) && item_owned(mod, memory, choice)) {
            g_toss.before = g_toss.menu_before = choice;
        }
    }
    if ((report[strafe::kButtonsHigh] & strafe::kSquare) == 0) g_toss.square_eaten = true;
    report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kCircle | strafe::kSquare | strafe::kL1);
    if (size >= strafe::kFullReport) {
        report[strafe::kCirclePressure] = report[strafe::kSquarePressure] = report[strafe::kL1Pressure] = 0;
    }
}

// A throw's steps, each tick, whatever the pad does meanwhile.
void throw_steps(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem), request = memory.read<std::int32_t>(kHeroRequest);
    const ThrowStep was = g_toss.step;
    g_toss.square_ago = g_toss.square_new ? 0 : std::min(g_toss.square_ago + 1, kSquareKept + 1);
    g_toss.square_new = false;
    const bool wrench_away = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
    g_toss.game_away = memory.read<std::int32_t>(kHeroState) == kGameThrowState && (g_toss.game_away || wrench_away);
    g_toss.game_caught = g_toss.game_away && !wrench_away;
    if (was != ThrowStep::None) throw_pick(memory, item, request);
    switch (g_toss.step) {
        case ThrowStep::None:
            break;
        case ThrowStep::Swapping: {
            // (Asked on the ground, it goes through a jump begun while the wrench came out, as a swing already
            // going does. The game's own aim ends it: the weapon back at once, for the aim.)
            const std::int32_t state = memory.read<std::int32_t>(kHeroState), group = memory.read<std::int32_t>(kHeroGroup);
            // (On a Gravity Boots surface the throw is the game's own, pressed on foot only (crouch_pad): off his feet there
            // with the wrench out for it, the throw is given up and the weapon given back at once. Left waiting, the wrench
            // stayed in his hand the swap's 45 ticks, through a whole jump: Throw pressed in a glide, the wrench out as he ran
            // onto Oozla's walkway, Jump 3 ticks later, before the game's throw could be pressed, cls-4934 11/14.)
            const bool wall_off = item == kWrenchItem && wall_without_toss(memory) && group != 0 && group != 1 && group != 12;
            if (item == kWrenchItem && toss_ok(mod, memory, false) && memory.read<std::uint8_t>(kHeroMelee) == 0) {
                g_toss.motion.request();
                g_toss.step = ThrowStep::Thrown;
                // Fire's item after the wrench: the one before, as the game's own Square leaves it.
                if (memory.read<std::int32_t>(kMenuChoice) == kWrenchItem && g_toss.menu_before != 0) {
                    memory.write<std::int32_t>(kMenuChoice, g_toss.menu_before);
                }
            } else if (++g_toss.step_ticks > kSwapTicks || state == 1 || state == 0x1D || !foot_group(group) || wall_off) {
                throw_give_up(memory);  // no toss came of it
            }
            break;
        }
        case ThrowStep::Thrown:
            if (!g_toss.in_flight && !g_toss.motion.swinging() && !g_toss.motion.pending()) {
                g_toss.step = g_toss.before != 0 ? ThrowStep::GivingBack : ThrowStep::None;  // caught (or never thrown)
            }
            break;
        case ThrowStep::GameThrow: {
            // (Once its wrench has been away and is back, or none left his hand in time: the weapon given back.)
            const bool away = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
            g_toss.game_thrown = g_toss.game_thrown || away;
            g_toss.game_in = g_toss.game_in || memory.read<std::int32_t>(kHeroState) == kGameThrowState;
            ++g_toss.step_ticks;
            // (Nor waited for once its buttons have all been given and the game never began it: it takes no throw where he
            // is. It begins its throw 3 to 8 ticks into the buttons, which end at 11: 178 throws of runs/wall_throw.py, as
            // it is, onto and twice. A Throw pressed in a Charge Boots dash that ended on Oozla's walkway was pressed for
            // the game in the boots' stop there, which takes none for 73 ticks: the wrench stayed out unthrown 43 ticks,
            // the gun back only then, hunt-air2-14218 7/0, in 0.4.2 too. In third person only, where that was measured: in
            // first person the game's throw is Square alone.)
            const bool refused = !g_toss.game_thrown && !g_toss.game_in && g_toss.game_throw == 0 && g_toss.step_ticks > 1
                                 && !g_toss.game_first;
            if (g_toss.game_thrown ? !away : (refused || g_toss.step_ticks > ticks_for(kGameThrowWait))) {
                g_toss.step = ThrowStep::GivingBack;
            } else if (g_toss.step_ticks > ticks_for(kGameThrowMost) || mod.play_status().loads != g_toss.before_loads) {
                g_toss.step = ThrowStep::None;
            }
            break;
        }
        case ThrowStep::GivingBack:
            if (g_toss.before == 0 || item == g_toss.before) {
                if (g_toss.before != 0 && memory.read<std::int32_t>(kMenuChoice) == kWrenchItem && g_toss.menu_before != 0) {
                    memory.write<std::int32_t>(kMenuChoice, g_toss.menu_before);
                }
                g_toss.step = ThrowStep::None;
            } else if (!item_owned(mod, memory, g_toss.before) || mod.play_status().loads != g_toss.before_loads
                       || (item != 0 && item != kWrenchItem)) {
                g_toss.step = ThrowStep::None;  // gone, or something else chosen meanwhile
            } else if (item != 0 && request == 0 && can_equip(mod, memory) && g_toss.square_ago > kSquareKept) {
                // (Not while a Square press the game keeps may yet start a swing or a slam: the weapon after it. Asked
                // in the tick a slam began from a glide, the wrench just back and the press 11 ticks old, the weapon came
                // into his hand in the slam; the game took the wrench again for a second press there and left that
                // choice standing, the wrench coming out by itself 117 ticks on with the weapon gone, nk-2751 2/1.)
                // (However long the wrench was away. Noted as chosen already, by a Fire or a pick the game dropped,
                // it would be dropped once more: the choice is the wrench in his hand again first.)
                if (++g_toss.step_ticks > kGiveBackTicks) {
                    g_toss.step = ThrowStep::None;  // the game would not
                } else {
                    memory.write<std::int32_t>(kHeroChosen, item);
                    memory.write<std::int32_t>(kHeroRequest, g_toss.before);
                }
            }
            break;
    }
    if (g_toss.step != was) {
        g_toss.step_ticks = 0;
        if (g_toss.step == ThrowStep::None) g_toss.before = 0;
    }
}

// The item a throw brings the wrench out from, given back after the catch (`before`, 0 none): the game's choice for his
// hand, else the item in it. An Auto Gadget in hand is on loan: what comes back is the item it took the hand from (none,
// were that the wrench), as its own use would have given back.
void note_before(const openrac::Mod& mod, const openrac::Memory& memory, std::int32_t item, std::int32_t chosen) {
    g_toss.before = chosen != 0 && chosen != kWrenchItem ? chosen : item;
    g_toss.before_loads = mod.play_status().loads;
    g_toss.chosen = chosen;
    g_toss.menu_before = memory.read<std::int32_t>(kMenuChoice);
    if (g_auto.phase != AutoPhase::Idle && g_auto.gadget != Gadget::None && g_toss.before == gadget_info(g_auto.gadget).item
        && g_auto.previous != 0) {
        const bool wrench = g_auto.previous == kWrenchItem;
        g_toss.before = wrench ? 0 : g_auto.previous;
        g_toss.menu_before = wrench ? g_auto.menu_choice : g_auto.previous;
    }
}

// The game's own throw pressed for a throw on a Gravity Boots surface (Wrench/Crouch on Deadlocked): with a weapon out
// it brings the wrench out and keeps it in hand after the catch, there as on open ground (runs/wall_throw.py none). The
// weapon is given back after it, as after the mod's own toss (up-d26e-1312: the wrench kept, in 0.4.1 too).
void game_throw_from(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem);
    if (g_toss.step != ThrowStep::None || item == kWrenchItem || item == 0) return;
    note_before(mod, memory, item, memory.read<std::int32_t>(kHeroChosen));
    if (g_toss.before == 0 || g_toss.before == kWrenchItem) {
        g_toss.before = 0;
        return;
    }
    g_toss.game_thrown = g_toss.game_in = false;
    g_toss.step = ThrowStep::GameThrow;
    g_toss.step_ticks = 0;
}

// A throw asked, where the mod's throw starts (throw_place). False where none can be yet (the weapon of the
// throw before on its way back to his hand, a swing of the wrench): the press waits.
bool throw_ask(const openrac::Mod& mod, const openrac::Memory& memory, bool strafing) {
    const std::int32_t item = memory.read<std::int32_t>(kHeroItem), chosen = memory.read<std::int32_t>(kHeroChosen);
    if (g_toss.step == ThrowStep::Swapping) return true;  // on its way
    if (g_toss.step == ThrowStep::GivingBack) return false;
    if (g_toss.in_flight || g_toss.motion.swinging()) {
        g_toss.motion.request();  // the wrench out: thrown again if back within a moment (wrench_toss.hpp kWait)
        return true;
    }
    if (item == kWrenchItem) {
        // (Nor with the wrench away in a throw of the game's own, the mod's toss in flight above: the press waits as a tap
        // does, as for the game's throw (crouch_pad), and goes if the wrench is not back by then. Taken for a toss as that
        // throw ended, its wrench still in flight, and carried onto Oozla's walkway, the game's throw was pressed for it as
        // the wrench came back, 54 ticks after the press, nothing held, soak20-14738 12/0; in 0.4.2 too.)
        if (memory.read<std::uint8_t>(kHeroMelee + 1) != 0) return false;
        if (!toss_ok(mod, memory, true)) return false;
        g_toss.motion.request();
        g_toss.at_aim = strafing;
        if (g_toss.step == ThrowStep::None) g_toss.before = 0;
        g_toss.before_loads = mod.play_status().loads;
        g_toss.chosen = chosen;
        g_toss.step = ThrowStep::Thrown;
        g_toss.step_ticks = 0;
        return true;
    }
    // Another item in hand: the wrench asked for, tossed once ready, the item given back after. An
    // Auto Gadget in hand is on loan: what comes back is the item it took the hand from (none, were
    // that the wrench), as its own use would have given back. In the middle of a swap, the one on its way.
    // (In the game's own aim no throw starts, toss_ok: the wrench came out for nothing and went back.)
    // (Nothing in hand and nothing chosen: the game's hand as it puts him back after a fall or a death, before it gives
    // him back the item he held, later in the same tick unless another is asked for. The press waits for it: taken then,
    // the wrench came out in its place, nothing was noted to give back, and the weapon was gone after the throw (a press
    // in the three ticks before he was put back, wide-1917/5/10).)
    if (item == 0 && chosen == 0) return false;
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    if (memory.read<std::int32_t>(kHeroRequest) != 0 || state == 1 || state == 0x1D || !can_equip(mod, memory)) return false;
    note_before(mod, memory, item, chosen);
    g_toss.at_aim = strafing;
    memory.write<std::int32_t>(kHeroRequest, kWrenchItem);
    g_toss.step = ThrowStep::Swapping;
    g_toss.step_ticks = 0;
    return true;
}

// Each tick, after the pad: the throw's steps; the swing stepped, the game's launch at its release,
// the arm posed.
void toss_tick(const openrac::Mod& mod) {
    const auto memory = mod.memory();
    if (s.crouch == CrouchMode::Standard && (g_toss.step == ThrowStep::Swapping || g_toss.step == ThrowStep::Thrown
                                             || g_toss.step == ThrowStep::GameThrow)) {
        // The setting changed in the middle of a throw: the throw dropped, the weapon given back.
        toss_cancel(mod);
        throw_give_up(memory);
    }
    if (mod.play_status().phase == OPENRAC_PLAY_PLAYING) throw_steps(mod, memory);
    if (s.crouch == CrouchMode::Standard || !toss_ok(mod, memory, false)) {
        g_toss.sampled = false;
        // (A toss asked and not yet let go as he comes onto a Gravity Boots surface: back to the wrench out for it, where
        // it is the game's own throw there (crouch_pad), or the toss again off it. Dropped, the wrench went back unthrown.
        // Pending is the wind-up alone: the arm's follow-through after the release swings on with the wrench away.)
        if (s.crouch != CrouchMode::Standard && g_toss.step == ThrowStep::Thrown && !g_toss.in_flight
            && g_toss.motion.pending() && wall_without_toss(memory)) {
            g_toss.step = ThrowStep::Swapping;
            g_toss.step_ticks = 0;
        }
        // (A throw asked a moment before too: left waiting, it went off whenever he next could.)
        if (g_toss.hand != 0 || g_toss.posed || g_toss.motion.pending()) toss_cancel(mod);
        return;
    }
    if (!g_toss.sampled) return;
    g_toss.sampled = false;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    const auto status = mod.play_status();
    if (hand != g_toss.hand || status.loads != g_toss.loads || status.level != g_toss.level) {
        // A new wrench in hand (each swap brings one) starts afresh, but a throw asked for it stands:
        // dropping it here lost every throw that brought the wrench out.
        const bool wanted = g_toss.motion.pending();  // (asked a moment ago: it lasts a third of a second)
        toss_cancel(mod);
        if (wanted) g_toss.motion.request();
        g_toss.hand = hand;
        g_toss.loads = status.loads;
        g_toss.level = status.level;
    }
    const std::uint8_t wrench = memory.read<std::uint8_t>(hand + kMobyState);
    const bool ready = wrench == 0 && memory.read<std::uint8_t>(kHeroMelee + 1) == 0;
    const bool caught = g_toss.in_flight && ready;
    if (caught) g_toss.in_flight = false;
    float reach = 0.0f;
    if (g_toss.in_flight && wrench == 11) {
        const V3 off = vec::sub(read_v3(memory, hand + kMobyPosition), read_v3(memory, kHeroCatch));
        reach = toss::catch_reach(std::sqrt(vec::dot(off, off)));
    }
    g_toss.motion.set_tick(g_tick);
    const toss::Step step = g_toss.motion.step(g_toss.aim, ready, reach, caught);
    if (step.launch) toss_launch(mod, memory);
    toss_pose(mod, step.pose);
}

// A Throw press still waiting, dropped for a swing or slam asked after it (crouch_pad): the newer press is the one done.
// With a Throw input still down it waits on while that is held, and is dropped as it is let go. (Kept on regardless, a
// throw pressed in the game's throw on Oozla's walkway and held through three swings asked after it went off as the gun
// came back, 24 ticks after the Throw was let go and nothing held, hunt-air2-14251 19/10; a Throw pressed with a swing,
// 61 ticks after it was let go, 14141 7/13. In 0.4.2 too.)
void throw_dropped(bool throwing) {
    if (throwing) {
        g_toss.swung_held = true;
        return;
    }
    g_toss.swung_held = false;
    g_toss.throw_button.take();
}

// The pad's part of a report with a menu over play, the game stopped: the buttons are the menu's, and a throw
// asked, the Square one took, and a Crouch just tapped wait for the next report in play. `high` what his
// buttons would be in play, `throwing` a Throw button among them, `r1` the menu's.
void crouch_wait(std::uint8_t high, bool throwing, bool r1) {
    g_taps = {};
    g_toss.square_was = strafe::held(high, strafe::kSquare);
    g_toss.square_eaten = g_toss.square_eaten && g_toss.square_was;
    g_toss.circle_was = strafe::held(high, strafe::kCircle);
    g_toss.cross_was = strafe::held(high, strafe::kCross);
    g_toss.jump_held = g_toss.jump_held && g_toss.cross_was;
    g_toss.throw_button.wait(throwing);
    g_toss.throw_down = throwing;
    s.run_crouch.wait(strafe::held(high, strafe::kR1), g_toss.cross_was, r1);
}

// The pad's part, in on_pad after the player's buttons are the game's: Crouch held back on the run
// (strafe::RunCrouch), and the throws: a Throw button (`throwing` held; `seen` false where the report is
// not his, `on_foot` where a press is taken) and Square with Crouch held ask one (throw_ask) where the mod's
// throw starts, the Square kept from the game (its Comet Strike crouches him and holds him a second; in the
// air its Square is the Hyper Strike).
// Wrench/Crouch on Going Commando, the game's own throw is pressed for a Throw button, on the ground.
// The buttons it brought down for the game as held, not pressed (game_throw_buttons).
std::uint8_t crouch_pad(const openrac::Mod& mod, const openrac::Memory& memory, std::uint8_t* report, int size, bool deadlocked,
                bool throwing, bool seen, bool on_foot, bool strafing) {
    const auto down = [&](std::uint8_t bit) { return size >= 2 && (report[strafe::kButtonsHigh] & bit) == 0; };
    const bool crouch = down(strafe::kR1), square = down(strafe::kSquare), cross = down(strafe::kCross);
    g_taps = {};
    const bool press = square && !g_toss.square_was, circle = down(strafe::kCircle), fire = circle && !g_toss.circle_was;
    g_toss.square_was = square;
    g_toss.circle_was = circle;
    const bool throw_waits = g_toss.throw_button.step(throwing, seen);
    if (throwing && !g_toss.throw_down) g_toss.swung_held = false;  // (a new press, newer than any swing: below)
    g_toss.throw_down = throwing;
    // (On a Gravity Boots surface, the game's throw before over and its wrench back, a Throw press waits on as long as that
    // throw takes to end and the weapon to come back (29 ticks and more after the catch, him not on foot meanwhile): a
    // tap's own wait ran out first, and a press 4 to 22 ticks after the catch was lost, runs/wall_throw.py twice.)
    // (So too after the catch of the game's own throw with nothing to give back, the wrench his item: the throw goes on
    // some 29 ticks after it, him not on foot, and a press from 3 ticks before the catch to 18 after was lost,
    // wall_throw.py 10 twice, cls-3734 11/3.) (But not past a swing asked meanwhile: below.)
    // (Not in the air, though: a jump is a move of his own after that throw, and a press made in it waits a tap's time
    // there, as on open ground. Kept on through a whole jump on Oozla's walkway, the weapon given back only in it, a Throw
    // pressed high in the jump was pressed for the game's throw as he landed some 40 ticks on, and he crouched with no
    // Crouch held, soak13-11213 11/14, in 0.4.2 too.)
    // (Nor with the wrench away: a press made before the catch waits a tap's time as anywhere, and is kept from the catch
    // on only if it still waits then. The give-back lasts a whole run of throws: kept through the flight of the next, a
    // Throw pressed in its wind-up and let go was thrown 88 ticks on, after that flight, the rest of that throw and the gun
    // back, nothing held, soak19-14452 12/4, in 0.4.2 too.)
    // (And in the game's throw itself, only from its catch on (game_caught). The give-back can be under way as that throw
    // begins: the wrench away and back for 3 ticks in its crouch, as it came out for the throw, ended the step there
    // (throw_steps). A Throw pressed in that crouch was kept on through the whole throw and the gun back, and the game's
    // throw pressed again 65 ticks after it, nothing held, soak20-14724 6/4; in 0.4.2 too.)
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool air = group == 2 || group == 4 || group == kGlideGroup;
    const bool away = memory.read<std::uint8_t>(kHeroMelee + 1) != 0;
    const bool in_game_throw = memory.read<std::int32_t>(kHeroState) == kGameThrowState;
    if (throw_waits && !air && !away
        && ((wall_without_toss(memory) && g_toss.step == ThrowStep::GivingBack && !in_game_throw) || g_toss.game_caught)) {
        g_toss.throw_button.ask();
    }
    bool throw_press = throw_waits && on_foot;
    if (!deadlocked) {
        // (A swing, a throw, a hit, a bump into a wall: a Jump waits for its end.)
        const bool his = s.crouch != CrouchMode::Standard && seen;
        s.run_crouch.pass(crouch, cross, his, his && ((group >= 6 && group <= 8) || group == 10));
        g_taps.fresh = s.run_crouch.fresh();
        g_taps.spent = s.run_crouch.spent();
        g_toss.aim = false;
        // (A Wrench kept from the game for a throw stays kept till it is let go, here too. Let through in a move of his own
        // (a blow, the boots' dash), the press held since the throw was a new one for the game, which brings the wrench out
        // for any: it stayed, the weapon gone. Hit in the air with the Zodiac back in hand, nk-3723 23/0; runs/held_square.py.)
        if (!square || s.crouch == CrouchMode::Standard) g_toss.square_eaten = false;
        if (g_toss.square_eaten) {
            report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kSquare);
            if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = 0;
        }
        if (press) g_toss.square_new = true;  // (the game's, never kept here: a swing it may start, throw_steps)
        if (press) throw_dropped(throwing);  // (and a Throw waiting dropped for it, Crouch held or not: below)
        if (!throwing && g_toss.swung_held) throw_dropped(false);
        // (Not with the wrench away: the game throws from its crouch only with the wrench in hand (rac2-decomp
        // L01_002C37C8.c:861), and the press was a crouch for nothing. It waits as a tap does.)
        if (throw_press && g_toss.game_throw == 0 && (group == 0 || group == 1 || group == 12) && jump_taken(memory, report, size)
            && memory.read<std::uint8_t>(kHeroMelee + 1) == 0) {
            g_toss.throw_button.take();
            g_toss.game_throw = 1;
        }
        return game_throw_buttons(memory, report, size, group);
    }
    const bool moving = runs(memory, report, size);
    g_toss.aim = crouch && group != 0 && group != 12 && memory.read<std::int32_t>(kHeroItem) == kWrenchItem
        && toss_ok(mod, memory, true);
    bool used = false;
    if ((throw_press || (press && crouch)) && throw_place(memory) && !(wall_without_toss(memory) && !jump_taken(memory, report, size))) {
        if (press && crouch) {
            g_toss.square_eaten = used = true;
            g_toss.throw_button.ask();
            g_toss.swung_held = false;  // (newer than a swing before it)
            throw_press = true;
        }
    } else {
        throw_press = false;
    }
    if (throw_press) {
        const bool own = wall_without_toss(memory);  // (the game's own throw, pressed for it)
        // (Not while the weapon of the throw before is on its way back to his hand: the press waits for it, as throw_ask's
        // does. Pressed then, the game's throw and the weapon asked back fought: the wrench and the gun swapped in and out
        // twice, and the throw's Crouch, still held for it after, crouched him again as he ran on, wide-2537 11/8.)
        // (Nor in the game's throw before, its wrench away: pressed for it then, the game took no throw and the press was
        // lost. There it waits as a tap does, as on open ground, and on once the wrench is back: above. So too with the wrench
        // his item, no step of the mod's: the game lets him run off once the wrench is away, and pressed then its Crouch
        // crouched him from the run for no throw, cls-3734 11/3.)
        const bool waits = own && (g_toss.step == ThrowStep::GivingBack || g_toss.step == ThrowStep::GameThrow
                                   || memory.read<std::uint8_t>(kHeroMelee + 1) != 0);
        if (own && !waits && g_toss.game_throw == 0) {
            g_toss.game_throw = 1;
            g_toss.game_own = true;
            game_throw_from(mod, memory);
        }
        if ((own && !waits) || (!own && throw_ask(mod, memory, strafing))) g_toss.throw_button.take(), used = true;
    }
    // (A throw of the mod's not yet let go as he comes onto a Gravity Boots surface, where it tosses nothing: once the wrench
    // is in his hand, the game's own throw pressed for it, as for a press made there. Left waiting for a toss, the wrench
    // stayed out the swap's 45 ticks and the weapon came back, never thrown: a Throw a tick before he ran up onto Oozla's
    // walkway, cls-2534 11/9.)
    if (g_toss.step == ThrowStep::Swapping && wall_without_toss(memory) && g_toss.game_throw == 0
        && (group == 0 || group == 1 || group == 12) && wrench_ready(memory) && jump_taken(memory, report, size)) {
        g_toss.game_throw = 1;
        g_toss.game_thrown = g_toss.game_in = false;
        g_toss.step = g_toss.before != 0 ? ThrowStep::GameThrow : ThrowStep::None;
        g_toss.step_ticks = 0;
        if (g_toss.step == ThrowStep::None) g_toss.before = 0;
    }
    if (g_toss.step == ThrowStep::Swapping && crouch) used = true;  // Crouch held back while the wrench comes out
    if (!square) g_toss.square_eaten = false;
    if (g_toss.square_eaten && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kSquare);
        if (size >= strafe::kFullReport) report[strafe::kSquarePressure] = 0;
    }
    throw_keeps(mod, memory, report, size, fire);
    // (A Square press the game gets: a swing or a slam it may start, and the give-back waits for it (throw_steps). Not one
    // kept from it for a throw, or in a throw's wind-up: that starts neither, and a second throw asked with Crouch and
    // Square as the weapon came back waited the whole while for nothing.)
    if (press && !g_toss.square_eaten) g_toss.square_new = true;
    // (And a Throw press still waiting is dropped for that swing or slam: the newer press is the one done, as the game keeps
    // only its last Square. Kept on through the give-back on a Gravity Boots surface, which waits out his swings, the throw
    // came after them all: three swings, the gun back, and the wrench thrown 98 ticks after its press, wide-4536 11/1. Not
    // for a Square that asked a throw itself (Crouch held, kept from the game); with a Throw input down, only as that is let
    // go (throw_dropped). With Crouch held and the Square the game's (in its own throw, or in the air), it is the game's throw
    // or slam, the newer press: three of the game's throws pressed so on Oozla's walkway, and the mod's after them all, 101
    // ticks after its press, wide-4814 11/13.)
    if (press && !g_toss.square_eaten) throw_dropped(throwing);
    if (!throwing && g_toss.swung_held) throw_dropped(false);
    g_toss.sampled = true;
    using R1 = strafe::RunCrouch::R1;
    const R1 r1 = s.run_crouch.step({moving, crouch, cross, leap_ticks(memory), rising(memory) || jump_begun(memory), boots_tap(mod, memory),
                                     boots_landing(mod, memory), used});
    g_taps.fresh = s.run_crouch.fresh();
    g_taps.spent = s.run_crouch.spent();
    g_taps.hidden = g_taps.fresh && r1 == R1::Hide && !s.run_crouch.later();  // (one held back for the next report: no tap yet)
    g_taps.leap = r1 == R1::Press;
    if (r1 == R1::Hide && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] | strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0;
    } else if (r1 == R1::Press && size >= 2) {
        report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(report[strafe::kButtonsHigh] & ~strafe::kR1);
        if (size >= strafe::kFullReport) report[strafe::kR1Pressure] = 0xFF;
    }
    return game_throw_buttons(memory, report, size, group);  // (one begun before a change of setting finishes)
}
