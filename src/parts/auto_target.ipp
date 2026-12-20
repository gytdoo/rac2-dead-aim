// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): Auto Target.

// ---------------------------------------------------------------------------------------------
// Auto Target
// ---------------------------------------------------------------------------------------------
//
// As the game shipped, some of his weapons choose a target for him: the Lancer and the Chopper lock on
// what is near his aim, a rocket marks it, the Plasma Coil charges at it, a bomb lands on it. Its
// marker takes the crosshair's place, and the shot goes to it, not to where the crosshair was.
//
// All of them ask one search (rac2-decomp SelectBestTargetInCone, by itself or through
// moby_get_or_find_target), in the weapon's own update, which his update runs. It goes through the
// level's list of what can be targeted (g_target_l00_list, made new each tick) and takes a moby that
// is shown (its byte +0x31) and is a creature with health left (its class's kind, the s16 at +0x46,
// is 5) or a crate (classes 500 to 540).
//
// Auto Target: Off, with one of those weapons in his hand: for his update the creatures and crates of
// the list are marked not shown, and marked back after it (the hook about it, rac2.player.update).
// The search finds nothing, so nothing is locked and every shot goes where the crosshair is, as the
// mod aims it. Nothing else of his update reads that byte of them, so the rest is as it was: the
// wrench still turns him to what he swings at, he still looks at what is near, the Clank Zapper and
// the Box Breaker still find theirs (they go through the list without it). Other weapons are not
// touched at all: for some the search is what they do (the Zodiac's pulse, the Sheepinator's beam),
// and what flies by itself (a Seeker's rocket, a Synthenoid) looks for its own targets in its own
// update. The RYNO II marks everything near his aim each tick and points each rocket at one of them
// as it leaves; the rocket itself never looks for anything (its target is cleared as it is made:
// rac2-decomp L00_004096B0-g8.c:285), so with nothing found every rocket leaves along his aim, and
// straight (rockets_straight below takes out the spiral the game gives a rocket with no target, which
// carried it 4 to 10 degrees wide of the crosshair). Left out until 0.4.3: reported on 0.4.2.
//
// Auto Target: Standard is the game as it shipped: nothing here runs.
//
// Auto Target: On keeps the lock in first person too (further down: the game drops the Lancer's and
// the Chopper's there).
constexpr ByDisc kTargetList{0x001FACE0, 0x001FAC60, 0x001FAD20};
constexpr int kTargetsMost = 2048;      // more than a level's mobys in play: a list longer is not one
constexpr std::uint8_t kMobyGoing = 0xFD;  // a moby's state (kMobyState) from this up: it is going
constexpr gaddr kMobyShown = 0x31;      // u8 of a moby: 0 hidden (a search passes it by)
constexpr gaddr kMobyClassAt = 0x24;    // u32 of a moby: its class's data
constexpr gaddr kClassKind = 0x46;      // s16 of a class: 5 a creature
constexpr std::int16_t kCreatureKind = 5, kCrateFirst = 500, kCrateCount = 41;
// The weapons that choose a target to shoot at (docs/notes/rac2-weapon-reticles.md), by the gun's class.
constexpr std::int16_t kTargetingGuns[] = {
    1490, 3077,  // Lancer, Heavy Lancer: the lock near his aim (lancer_update)
    2169, 2806,  // Chopper, Multi-Star: the same lock (weapon_update_target_lock)
    1487, 4100,  // Minirocket Tube, Megarocket Cannon: the rocket's mark
    3146,        // Plasma Coil: its target while it is ready
    192,         // Bomb Glove: where its bomb lands
    3299, 2650,  // Gravity Bomb, Mini-Nuke: the same
    2663,        // RYNO II: what each rocket is pointed at as it leaves (UpdateLockOnWeapon)
};

bool g_target_hook = false;  // his update is hooked (this OpenRAC has the hook point)

// What a weapon's search would take: a creature, or a crate.
bool chosen_by_weapons(const openrac::Memory& memory, gaddr moby) {
    const std::int16_t cls = memory.read<std::int16_t>(moby + kMobyClass);
    if (static_cast<std::uint16_t>(cls - kCrateFirst) < kCrateCount) return true;
    const gaddr data = memory.read<gaddr>(moby + kMobyClassAt);
    return in_ram(data) && memory.read<std::int16_t>(data + kClassKind) == kCreatureKind;
}

// Whether the search finds nothing this tick: Auto Target off, in play on foot as Ratchet on a level
// the mod aims on (Standard is the game's own aim, untouched), one of those weapons in his hand.
bool auto_target_off(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (s.auto_target != kTargetOff || !modern_style()) return false;
    const auto status = mod.play_status();
    if (status.phase != OPENRAC_PLAY_PLAYING || raw_level(status.level)) return false;
    if (memory.read<std::uint8_t>(kHeroForm) != 0 || memory.read<gaddr>(kHeroVehicle) != 0) return false;
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (!in_ram(gun)) return false;
    const std::int16_t cls = memory.read<std::int16_t>(gun + kMobyClass);
    for (const std::int16_t g : kTargetingGuns) {
        if (g == cls) return true;
    }
    return false;
}

// Auto Target: Off, the RYNO II's rockets. One made with no target leaves along his aim, but in a
// spiral: 4 to 10 degrees off it, turning about it (rac2-decomp SpawnAimedProjectile sets its state's
// yaw so; homing_l00_shot_update_3 flies it straight with that at 0, as it does one pointed at a
// target). With nothing found to be pointed at, every rocket went wide of the crosshair. Its spiral is
// taken out as it is made (his update, where the gun fires, is just over; its own first update is
// still to come), and it flies along his aim, which the mod keeps on the crosshair's point.
constexpr std::int16_t kRynoClass = 2663, kRynoRocketClass = 3799;
constexpr gaddr kRocketOwner = 0x0C, kRocketYaw = 0x1C;  // of its state (the moby's vars): the gun; f32 degrees
void rockets_straight(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (!in_ram(gun) || memory.read<std::int16_t>(gun + kMobyClass) != kRynoClass) return;
    for (const gaddr m : moby_table(mod, memory)) {
        if (memory.read<std::uint8_t>(m + kMobyState) >= 0x80 || memory.read<std::int16_t>(m + kMobyClass) != kRynoRocketClass) continue;
        const gaddr state = memory.read<gaddr>(m + kMobyVars);
        if (!in_ram(state) || memory.read<gaddr>(state + kRocketOwner) != gun) continue;
        if (memory.read<float>(state + kRocketYaw) != 0.0f) memory.write<float>(state + kRocketYaw, 0.0f);
    }
}

// The Minirocket Tube's and the Megarocket Cannon's rocket under the game's own gravity (a planetoid, a
// magnet walkway). As it is made, its way is pressed flat to the ground under it (rac2-decomp
// projectile_spawn_targeted, L00_003AB9C0-g8.c: the part of it along the up taken off), so with no
// target it flew level round a planetoid whatever the crosshair's height: 5 units under a point 17 off
// and 6 up. The moby's forward row still has the way it was given, his aim, which the mod keeps on the
// crosshair's point (round the curve), until the rocket's first update, which is still to come: put
// back into its state, with the whole speed the pressing took from it. Only where the mod aimed the
// tick (aim_written): elsewhere the rocket is the game's. One with a target homes, and is left; one
// made on level ground, or flying already, has the two the same.
constexpr std::int16_t kRocketGunClass = 1487, kMegarocketGunClass = 4100, kMinirocketClass = 1498;
constexpr gaddr kMinirocketOwner = 0x0C, kMinirocketTarget = 0x10, kMinirocketWay = 0x30;  // of its state
constexpr gaddr kMobyForwardRow = 0xC0;
void rockets_lifted(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr gun = memory.read<gaddr>(kHeroHand);
    if (!in_ram(gun)) return;
    const std::int16_t gun_class = memory.read<std::int16_t>(gun + kMobyClass);
    if (gun_class != kRocketGunClass && gun_class != kMegarocketGunClass) return;
    for (const gaddr m : moby_table(mod, memory)) {
        if (memory.read<std::uint8_t>(m + kMobyState) >= 0x80 || memory.read<std::int16_t>(m + kMobyClass) != kMinirocketClass) continue;
        const gaddr state = memory.read<gaddr>(m + kMobyVars);
        if (!in_ram(state) || memory.read<gaddr>(state + kMinirocketOwner) != gun || memory.read<gaddr>(state + kMinirocketTarget) != 0) continue;
        const V3 row = read_v3(memory, m + kMobyForwardRow);
        const float l = length(row);
        if (!(l > 0.5f && l < 1.5f)) continue;
        const V3 way = vec::mul(row, 1.0f / l);
        if (length(vec::sub(read_v3(memory, state + kMinirocketWay), way)) < 1e-3f) continue;
        write_v3(memory, state + kMinirocketWay, way);
    }
}

// Strafe Jump: Deadlocked, the landing. Going Commando's walk, entered from a jump with the stick
// more than a quarter turn from his facing, starts from no speed (hero_set_action's walk: the turn
// round of a runner who lands with the stick behind him), strafing or not: a jump back while strafing
// stopped dead where it landed and took 18 ticks to pick up again (reported on 0.4). Deadlocked's
// strafing jump lands at speed: on the update that enters the walk, the speed he had before it is put
// back where the game has just cleared it (the walk's handler first runs the tick after).
constexpr float kWalkEntryMost = 0.116667f;  // the walk entry's own cap, u a 60th of a second (PAL's 0.14 a tick)
constexpr std::int32_t kWalkState = 2, kJumpGroup = 4;
// And the landing after a turn in the air. Going Commando slows a strafer who goes over from one side to the other
// (hero_update_turn_from_anim: for five ticks after the stick crosses, his speed times -0.25, or 0 rising to 0.75), and
// counts those ticks only in the walk: a jump to the left turned to the right in the air, long on its way right by the
// landing, came down into the slowing it had left behind and stood, 20 ticks to pick up again (reported on 0.4.2; ahead
// and back have no such count). Landing on his way where the stick points, the counts are over.
constexpr BootData kHeroVelocity = kHero + 0xF0;     // vec: his velocity, u a tick
constexpr BootData kHeroSideTicks = kHero + 0x146C;  // s16, s16: ticks left of that slowing, one for each side left
constexpr BootData kHeroStickHeading = kHero + 0x1A0;  // f32: the way the stick asks for, radians (the walk's entry reads the stick)
void landing_speed(const openrac::Memory& memory, std::int32_t state_before, float speed_before, V3 velocity_before) {
    if (s.strafe_jump != StrafeJumpMode::Deadlocked || state_before == kWalkState || !(speed_before > 0.0f)) return;
    if (memory.read<std::int32_t>(kHeroState) != kWalkState || memory.read<std::int32_t>(kHeroGroupBefore) != kJumpGroup) return;
    if (memory.read<std::int16_t>(kHeroStrafing) == 0) return;
    const float heading = memory.read<float>(kHeroStickHeading);
    if (velocity_before.x * std::cos(heading) + velocity_before.y * std::sin(heading) > 0.0f) {
        memory.write<std::int16_t>(kHeroSideTicks, 0);
        memory.write<std::int16_t>(kHeroSideTicks + 2, 0);
    }
    if (memory.read<float>(kHeroSpeed) != 0.0f) return;
    memory.write<float>(kHeroSpeed, std::fmin(speed_before, per_tick(kWalkEntryMost)));
}

// A strafing run's stop. Going Commando slows a runner whose stick is let go along a heading it keeps
// for that (his facing; rac2-decomp L00_002BA7D8.c, the walk's handler), strafing or not: stopping a
// strafing run to the side or back he hopped 0.14 the way he faces. Its own camera's springs hide that;
// in a camera that stays with him the whole picture jerked at every such stop. Strafing, the heading it
// keeps is the one he strafes on, so he slides to the stop the way he was going.
constexpr BootData kHeroStopVector = kHero + 0x3F0, kHeroStopHeading = kHero + 0x408;        // vec, f32
constexpr BootData kHeroStrafeVector = kHero + 0x1440, kHeroStrafeHeading = kHero + 0x1458;  // vec, f32
void strafing_stop(const openrac::Memory& memory) {
    if (s.lock == Lock::Off && !s.modern) return;  // (the game's strafing in the game's camera: all its own)
    if (memory.read<std::uint8_t>(kHeroForm) != 0 || memory.read<std::int32_t>(kHeroState) != kWalkState) return;
    if (memory.read<std::int16_t>(kHeroStrafing) == 0) return;
    write_v3(memory, kHeroStopVector, read_v3(memory, kHeroStrafeVector));
    memory.write<float>(kHeroStopHeading, memory.read<float>(kHeroStrafeHeading));
}

// Strafe Jump: Deadlocked, the double jump while he fires. Going Commando's jump takes no second jump
// while his gun fires (kHeroFiring), so aiming and shooting he had only the one; firing on into a
// double jump it does allow. Deadlocked's takes it. On the update that can take the press (the game's
// second jump comes 15 ticks into the first at the soonest, 13 on PAL), the mark is off for it, the
// game's own rules for the second jump as they are.
// After it the mark is back, so a trigger held fires on, but where the jump took the place of the
// firing's animation (a gun that fires with his whole body): that shot is over, and the next marks itself.
//
// The Bomb Glove, the Decoy Glove and the Synthenoids are thrown by his own update too, before it comes
// to the jump (rac2-decomp ProcessHeroEquippedItemInput, L00_002C9448-g8.c:323-347): in a jump that
// lets a glove be thrown (kHeroAirThrow, which nothing else reads), Fire held, it starts the throw and
// puts the mark up again, so those three had no double jump while they fired (reported on 0.4.2). For
// that update the jump lets none be thrown; the glove in his hand throws by its own count as ever
// (its thing leaves 20 ticks into the throw; the throw's animation over his upper body, which the
// glove ends there only where it finds the mark, ends by itself as the glove is ready again, 10
// ticks on: read in the game, runs/glove_jump.py).
constexpr std::int32_t kDoubleJumpState = 0xE;
constexpr int kJumpHeldReady = 30;                 // ticks the game looks back for the press
constexpr std::int32_t kDoubleJumpSoonest = 12;    // (PAL's, before the update: it counts the tick first)
constexpr int kDoubleJumpTries = 5;                // (to USA's from there, and a tick or two)
constexpr BootData kHeroAirThrow = kHero + 0x52C;  // u8: the jump he is in lets a glove be thrown (each state sets its own)
struct FiringHidden {
    std::uint8_t mark = 0, above = 0, animation = 0;  // (mark 0: not hidden)
    std::uint8_t air_throw = 0;                       // kHeroAirThrow as it was
    std::int32_t state = 0;                           // his state then
};
std::uint8_t hero_animation(const openrac::Memory& memory) {
    const gaddr moby = memory.read<gaddr>(kHeroMoby);
    return in_ram(moby) ? memory.read<std::uint8_t>(moby + 0x43) : std::uint8_t{0};
}
FiringHidden hide_firing(const openrac::Memory& memory) {
    if (s.strafe_jump != StrafeJumpMode::Deadlocked || s.jump_since > kJumpHeldReady || s.double_tries >= kDoubleJumpTries) return {};
    const std::uint8_t mark = memory.read<std::uint8_t>(kHeroFiring);
    if (mark == 0 || memory.read<std::uint8_t>(kHeroMayDouble) == 0 || memory.read<std::uint8_t>(kHeroForm) != 0) return {};
    if (memory.read<std::int32_t>(kHeroGroup) != kJumpGroup || memory.read<std::int32_t>(kHeroState) == kDoubleJumpState) return {};
    const std::int32_t ticks = memory.read<std::int32_t>(kHeroStateTicks);
    if (ticks < kDoubleJumpSoonest || s.jump_since >= ticks) return {};  // (the press that began this jump)
    if (!s.aim_held && memory.read<std::int16_t>(kHeroStrafing) == 0) return {};
    ++s.double_tries;
    FiringHidden h{mark, memory.read<std::uint8_t>(kHeroFiringAbove), hero_animation(memory)};
    h.air_throw = memory.read<std::uint8_t>(kHeroAirThrow);
    h.state = memory.read<std::int32_t>(kHeroState);
    memory.write<std::uint8_t>(kHeroFiring, 0);
    memory.write<std::uint8_t>(kHeroAirThrow, 0);
    return h;
}
// Whether the weapon in his hand is there to stay: no other asked for, no change of weapon going on.
bool hand_settled(const openrac::Memory& memory) {
    return memory.read<std::int32_t>(kHeroHandMode) == 2 && memory.read<std::int32_t>(kHeroRequest) == 0 && memory.read<std::int32_t>(kHeroItem) != 0;
}
void show_firing(const openrac::Memory& memory, const FiringHidden& h) {
    if (h.mark == 0) return;
    // (A new state has set its own.)
    if (memory.read<std::int32_t>(kHeroState) == h.state) memory.write<std::uint8_t>(kHeroAirThrow, h.air_throw);
    if (memory.read<std::uint8_t>(kHeroFiring) != 0 || !hand_settled(memory)) return;  // (a change of weapon ends the firing)
    if (h.above != 0 ? memory.read<std::uint8_t>(kHeroFiringAbove) != 0 : hero_animation(memory) == h.animation) {
        memory.write<std::uint8_t>(kHeroFiring, h.mark);
    }
}

// The end of the game, in the shipped one too: a shot in a jump at a wall, the trigger held on till he stands there, is over
// with the mark of his upper body's firing (kHeroFiringAbove) still on, and a change of weapon (its cancel_hero_item_animation)
// takes the two marks off only where the first is on. Let go of the stick, running, in the few ticks a change leaves his hand
// empty, and the pose he stops in was looked up for no weapon at all: animation -1, which the game then reads from far past
// the last one. A change of weapon takes the mark off.
void firing_mark_off(const openrac::Memory& memory) {
    if (memory.read<std::uint8_t>(kHeroFiringAbove) == 0 || memory.read<std::uint8_t>(kHeroFiring) != 0 || hand_settled(memory)) return;
    memory.write<std::uint8_t>(kHeroFiringAbove, 0);
}

// On a Gravity Boots surface or a planetoid, a strafer looking down or up. There Going Commando pushes a strafer
// along the stick's way as the camera's rows turn it, the camera's lift and all (rac2-decomp hero_l00_update_state_machine,
// L00_002BA7D8.c:1943-1953: where his gravity is his own, hero_set_push_direction(hero + 0x1440), the whole of his
// speed along that way; on plain ground it goes by the heading, level), and what of that goes into the surface or
// off it is lost: ahead and back he went at the cosine of the camera's lift, a quarter of his speed looking 70
// degrees down, sideways at all of it (reported on 0.4.2; the game's own camera looks down a little and loses a
// little, Dead Aim's is the player's to lift). The way is leveled to his surface just before the game takes it: its
// speed function is called right there, after the way is made and before it is used. The camera's rows are left
// as they are: the weapons aim by them.
constexpr BootData kHeroOwnGravity = kHero + 0x22C3;  // u8: he moves by a gravity of his own (a Gravity Boots surface, a planetoid)
constexpr BootData kHeroPushWay = kHero + 0x1440;     // vec: the way a strafer is pushed (the stick, turned by the camera's rows)
constexpr std::int32_t kWalkStates[] = {2, 0x2E, 0x70};  // (the one case that takes that way)
void level_strafe_way(const openrac::Memory& memory) {
    if (memory.read<std::uint8_t>(kHeroOwnGravity) == 0 || memory.read<std::int16_t>(kHeroStrafing) == 0) return;
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    if (std::find(std::begin(kWalkStates), std::end(kWalkStates), state) == std::end(kWalkStates)) return;
    const V3 way = read_v3(memory, kHeroPushWay), up = hero_up(memory);
    const V3 level = vec::sub(way, vec::mul(up, vec::dot(way, up)));
    const float whole = length(way), left = length(level);
    // (The stick at rest, or a look straight along his up: no way to level. Nor one level already.)
    if (!(whole > 1e-4f) || !(left > 0.05f * whole) || left > 0.9999f * whole) return;
    write_v3(memory, kHeroPushWay, vec::mul(level, whole / left));
}

// His update, the list's creatures and crates not shown while it runs.
template <typename Original>
void hero_update_hook(Original original) {
    struct Hidden {
        gaddr moby;
        std::int16_t cls;
    };
    static std::array<Hidden, kTargetsMost> hidden;
    openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    int count = 0;
    gaddr table = 0, first = 0, end = 0;
    const bool target_off = auto_target_off(mod, memory);
    if (target_off) {
        const gaddr list = level0_global(mod, kTargetList);
        // (Its entries: mobys of the table, each at a record's start. Anything else: not the list.)
        table = boot_global(mod, kMobyTable);
        first = memory.read<gaddr>(table), end = memory.read<gaddr>(table + 8);
        if (in_ram(list) && in_ram(first) && end > first) {
            for (int i = 0; i < kTargetsMost; ++i) {
                const gaddr m = memory.read<gaddr>(list + 4 * static_cast<gaddr>(i));
                if (m == 0) break;
                if (m < first || m >= end || (m - first) % kMobyRecord != 0) break;
                if (memory.read<std::uint8_t>(m + kMobyShown) != 1 || !chosen_by_weapons(memory, m)) continue;
                memory.write<std::uint8_t>(m + kMobyShown, 0);
                hidden[static_cast<std::size_t>(count++)] = {m, memory.read<std::int16_t>(m + kMobyClass)};
            }
        }
    }
    const std::int32_t state_before = memory.read<std::int32_t>(kHeroState);
    const float speed_before = memory.read<float>(kHeroSpeed);
    const V3 velocity_before = read_v3(memory, kHeroVelocity);
    firing_mark_off(memory);
    const FiringHidden firing = hide_firing(memory);
    const CrouchUpdate crouch = crouch_before(mod, memory);
    strafing_stop(memory);
    camera_object_away(mod, memory);
    const PressesHidden bot = s.bot_pad ? hide_presses(memory) : PressesHidden{};
    original();
    hybrid_take_back(memory);  // (pad.ipp: the boots took him as Hybrid let go)
    if (memory.read<std::int32_t>(kHeroState) == kRemoteState) show_presses(memory, bot);
    crouch_after(memory, crouch);
    show_firing(memory, firing);
    landing_speed(memory, state_before, speed_before, velocity_before);
    if (target_off) rockets_straight(mod, memory);
    if (s.aim_written) rockets_lifted(mod, memory);
    if (count == 0) return;
    // Shown again: but one that went in his update (its state says so, or its record is another's
    // now), or all of them where the level's mobys are not the same any more: as the game left it.
    if (memory.read<gaddr>(table) != first || memory.read<gaddr>(table + 8) != end) return;
    for (int i = 0; i < count; ++i) {
        const Hidden& h = hidden[static_cast<std::size_t>(i)];
        if (memory.read<std::int16_t>(h.moby + kMobyClass) != h.cls || memory.read<std::uint8_t>(h.moby + kMobyState) >= kMobyGoing) continue;
        memory.write<std::uint8_t>(h.moby + kMobyShown, 1);
    }
}

// ---------------------------------------------------------------------------------------------
// Auto Target: On, in first person
// ---------------------------------------------------------------------------------------------
//
// In first person (his +0x1500 set) the Lancer and Heavy Lancer, the Chopper and Multi-Star leave their
// search out and clear their lock each tick (rac2-decomp lancer_update, weapon_update_target_lock), so
// their shots go straight at the crosshair. The other targeting weapons search there as anywhere.
//
// On: the mod runs the same search for those four, from the eye along the view (the game's cone, its
// score and its line of sight: SelectBestTargetInCone), holds what it finds as the game's lock does,
// and hands it to the gun where the gun still reads it:
// - The Lancers take the lock in their vars (+0x00) for the shot at the top of their update, before
//   they clear it: written before his update, the shot goes to it (CreateTargetedMovingEffect,
//   SpawnAimedShot).
// - The Chopper's family clears its lock (+0x14) first, and reads it again as the blade is made, after
//   the round is spent: written from the hook about that (rac2.weapon.take_ammo), the blade homes on
//   it (guided_rocket_create).
// The game's lock marker goes on the target as in third person (the gun's update draws none there:
// the lock is cleared by then), in the center reticle's place.
struct LockRule {
    std::int16_t gun_class;
    gaddr lock_at;                                      // the lock in the gun's vars
    bool at_fire;                                       // handed over as the round is spent, not before his update
    float angle, vertical, range, vertical_near, angle_near;  // the gun's own search (radians, units)
    bool crates;                                        // its search takes crates too
    int settle;                                         // ticks a moby stays the one found before it is locked
};
constexpr LockRule kFirstPersonLocks[] = {
    {1490, 0x00, false, 0.104719766f, 0.104719766f, 20.0f, 0.7853982f, 0.6108653f, true, 4},  // Lancer
    {3077, 0x00, false, 0.104719766f, 0.104719766f, 30.0f, 0.7853982f, 0.6108653f, true, 4},  // Heavy Lancer
    {2169, 0x14, true, 0.17453295f, 0.3490659f, 30.0f, 0.7853982f, 0.6108653f, false, 4},     // Chopper
    {2806, 0x14, true, 0.17453295f, 0.3490659f, 30.0f, 0.7853982f, 0.6108653f, false, 4},     // Multi-Star
};
constexpr BootData kHeroWallArm = kHero + 0x24EC;  // s16: his arm against a wall (no lock then)

bool g_ammo_hook = false;  // the spending of a round is hooked (this OpenRAC has the hook point)

// What a gun's search takes now: a moby that is shown and is a creature with health left, or a crate
// where the gun takes crates; `middle` how far up its middle is (its record's +0x10).
bool lock_takes(const openrac::Memory& memory, gaddr m, bool crates, float& middle) {
    if (memory.read<std::uint8_t>(m + kMobyState) >= kMobyGoing || memory.read<std::uint8_t>(m + kMobyShown) == 0) return false;
    const std::int16_t cls = memory.read<std::int16_t>(m + kMobyClass);
    const bool crate = static_cast<std::uint16_t>(cls - kCrateFirst) < kCrateCount;
    if (crate && !crates) return false;
    if ((memory.read<std::uint16_t>(m + 0x34) & 0x20) == 0) return false;
    const gaddr vars = memory.read<gaddr>(m + kMobyVars);
    if (!in_ram(vars)) return false;
    const gaddr info = memory.read<gaddr>(vars);
    if (!in_ram(info)) return false;
    if (!crate && (!(memory.read<float>(info) > 0.0f) || moby_kind(memory, m) != kCreatureKind)) return false;
    middle = memory.read<float>(info + 0x10);
    return true;
}

// The level's target list's mobys, each checked to be a record of the moby table: for (gaddr m : ...).
template <typename Each>
void each_target(const openrac::Mod& mod, const openrac::Memory& memory, Each each) {
    const gaddr list = level0_global(mod, kTargetList);
    const Mobys table = moby_table(mod, memory);
    if (!in_ram(list) || table.first == 0) return;
    for (int i = 0; i < kTargetsMost; ++i) {
        const gaddr m = memory.read<gaddr>(list + 4 * static_cast<gaddr>(i));
        if (m == 0 || m < table.first || m >= table.last || (m - table.first) % kMobyRecord != 0) return;
        each(m);
    }
}

// The gun's search, the game's (SelectBestTargetInCone): from `gaze`'s eye along its view, a moby
// within the range and within the cone, which is wide near him and narrows to the gun's own angles at
// the range's end (the game's curve, 1 - (1 - d)^3); the one with the lowest score (3 * its turn off
// the view + 0.2 * its tilt off it * its distance + 0.1 * its distance; a crate's times 0.8 * the
// range) that is in sight (the game's line, its mask 18).
gaddr lock_search(const openrac::Mod& mod, const openrac::Memory& memory, const Gaze& gaze, const LockRule& rule, V3& at) {
    struct Found {
        gaddr moby = 0;
        float score = 1e9f, dist = 0;
        V3 at{0, 0, 0};
    };
    Found best[3];
    const bool level = world_up(mod, memory);
    const Frame fr = frame_about(camera_up(mod, memory));
    const V3 eye = gaze.eye, view = fr.to_local(unit(gaze.forward, {1, 0, 0}));
    const float view_turn = std::atan2(view.y, view.x), view_tilt = std::atan2(view.z, std::sqrt(view.x * view.x + view.y * view.y));
    each_target(mod, memory, [&](gaddr m) {
        float middle = 0;
        if (!lock_takes(memory, m, rule.crates, middle)) return;
        const V3 up = level ? V3{0, 0, 1} : unit(read_v3(memory, m + 0xE0), {0, 0, 1});
        const V3 p = vec::add(read_v3(memory, m + 0x10), vec::mul(up, middle));
        const V3 d = vec::sub(p, eye);
        const float dist = length(d);
        if (dist > rule.range || dist < 0.1f) return;
        const float back = 1.0f - dist / rule.range, narrow = 1.0f - back * back * back;
        const V3 l = fr.to_local(d);
        const float turn = std::fabs(wrap_pi(std::atan2(l.y, l.x) - view_turn));
        if (turn >= rule.angle_near + (rule.angle - rule.angle_near) * narrow) return;
        const float tilt = std::fabs(std::atan2(l.z, std::sqrt(l.x * l.x + l.y * l.y)) - view_tilt);
        if (tilt >= rule.vertical_near + (rule.vertical - rule.vertical_near) * narrow) return;
        float score = turn * 3.0f + tilt * 0.2f * dist + dist * 0.1f;
        if (static_cast<std::uint16_t>(memory.read<std::int16_t>(m + kMobyClass) - kCrateFirst) < kCrateCount) score *= 0.8f * rule.range;
        Found f{m, score, dist, p};
        for (Found& b : best) {
            if (f.score < b.score) std::swap(b, f);  // the three best, best first
        }
    });
    for (const Found& f : best) {
        if (f.moby == 0) break;
        const float from[3] = {eye.x, eye.y, eye.z}, to[3] = {f.at.x, f.at.y, f.at.z};
        LineHit hit;
        bool seen = !game_line(mod, memory, from, to, hit, 18) || !hit.hit || hit.moby == f.moby;
        if (!seen) {
            const float dx = hit.point[0] - eye.x, dy = hit.point[1] - eye.y, dz = hit.point[2] - eye.z;
            seen = std::sqrt(dx * dx + dy * dy + dz * dz) > f.dist - 0.5f;  // (the line met the target's own shape)
        }
        if (seen) {
            at = f.at;
            return f.moby;
        }
    }
    return 0;
}

const LockRule* first_person_rule(const openrac::Mod& mod, const openrac::Memory& memory, gaddr& gun) {
    if (s.auto_target != kTargetOn || !modern_aim(mod, memory)) return nullptr;
    const auto status = mod.play_status();
    if (status.phase != OPENRAC_PLAY_PLAYING || raw_level(status.level)) return nullptr;
    if (memory.read<std::int32_t>(kHeroAimMode) == 0 || memory.read<std::uint8_t>(kHeroForm) != 0) return nullptr;
    if (memory.read<gaddr>(kHeroVehicle) != 0 || memory.read<std::int16_t>(kHeroWallArm) != 0) return nullptr;
    gun = memory.read<gaddr>(kHeroHand);
    if (!in_ram(gun) || memory.read<std::uint8_t>(gun + kMobyState) != 1) return nullptr;
    const std::int16_t cls = memory.read<std::int16_t>(gun + kMobyClass);
    for (const LockRule& r : kFirstPersonLocks) {
        if (r.gun_class == cls) return r.at_fire && !g_ammo_hook ? nullptr : &r;
    }
    return nullptr;
}

// The lock held (s.fpl_lock) still a moby in the table, of the class it was locked as, and one the gun
// would take (`middle`: how far up its middle is).
bool lock_still(const openrac::Mod& mod, const openrac::Memory& memory, const LockRule& rule, float& middle) {
    const Mobys table = moby_table(mod, memory);
    return s.fpl_lock >= table.first && s.fpl_lock < table.last && memory.read<std::int16_t>(s.fpl_lock + kMobyClass) == s.fpl_class &&
           lock_takes(memory, s.fpl_lock, rule.crates, middle);
}

// Each tick before the game's (aim_frame): the lock found and held, handed to a Lancer, and its marker
// put on the target with the list filled after it (so the gun's center reticle is refused: aim.ipp,
// first_person_crosshair). True while there is a lock.
bool first_person_lock(const openrac::Mod& mod, const openrac::Memory& memory, gaddr camera) {
    gaddr gun = 0;
    const LockRule* rule = first_person_rule(mod, memory, gun);
    if (rule == nullptr || camera == 0) {
        forget_lock();
        return false;
    }
    const Gaze gaze = gaze_of(mod, memory, camera);
    V3 at{0, 0, 0};
    const gaddr found = lock_search(mod, memory, gaze, *rule, at);
    if (found == 0) {
        s.fpl_lock = 0;
        s.fpl_ticks = 0;
    } else if (found != s.fpl_seen) {
        s.fpl_ticks = 0;
    } else if (++s.fpl_ticks >= rule->settle) {
        s.fpl_lock = found;
        s.fpl_class = memory.read<std::int16_t>(found + kMobyClass);
    }
    s.fpl_seen = found;
    // (A lock kept while another moby settles: still the one locked (its slot not taken by another
    // class since) and one the gun would take.)
    float middle = 0;
    if (s.fpl_lock != 0 && s.fpl_lock != found) {
        if (!lock_still(mod, memory, *rule, middle)) {
            s.fpl_lock = 0;
        } else {
            const V3 up = world_up(mod, memory) ? V3{0, 0, 1} : unit(read_v3(memory, s.fpl_lock + 0xE0), {0, 0, 1});
            at = vec::add(read_v3(memory, s.fpl_lock + 0x10), vec::mul(up, middle));
        }
    }
    if (s.fpl_lock == 0) return false;
    s.fpl_gun = gun;
    const gaddr vars = memory.read<gaddr>(gun + kMobyVars);
    if (!in_ram(vars)) return false;
    if (!rule->at_fire) {
        // As the Lancer's own lock writes it: the target, its class, how far up its middle is.
        lock_takes(memory, s.fpl_lock, true, middle);
        memory.write<gaddr>(vars + rule->lock_at, s.fpl_lock);
        memory.write<std::int16_t>(vars + 4, memory.read<std::int16_t>(s.fpl_lock + kMobyClass));
        memory.write<float>(vars + 8, middle);
    }
    const gaddr list = marker_list(mod, memory);
    if (list == 0 || memory.read<std::int32_t>(list + kMarkerCount) != 0) return true;
    // The game's own lock marker (lancer_update, weapon_update_target_lock): the ring, smaller with distance.
    queue_marker(memory, list, gun, 38, std::fabs(0.9f - length(vec::sub(at, gaze.eye)) * 0.006666667f * 0.65f), kReticleGreen, &at);
    for (std::int32_t n = memory.read<std::int32_t>(list + kMarkerCount); n >= 0 && n < kMarkersMax; ++n) {
        const gaddr e = list + static_cast<gaddr>(n) * kMarkerSize;
        for (gaddr o = 0; o < kMarkerSize; o += 4) memory.write<std::uint32_t>(e + o, 0);  // no moby: skipped
        memory.write<std::int32_t>(list + kMarkerCount, n + 1);
    }
    return true;
}

// As a round is spent (the hook about it): the lock handed to the Chopper's family, whose update
// cleared its own at its start and reads it again for the blade it makes next.
void lock_at_fire(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (s.fpl_lock == 0) return;
    gaddr gun = 0;
    const LockRule* rule = first_person_rule(mod, memory, gun);
    if (rule == nullptr || !rule->at_fire || gun != s.fpl_gun) return;
    float middle = 0;
    if (!lock_still(mod, memory, *rule, middle)) return;
    const gaddr vars = memory.read<gaddr>(gun + kMobyVars);
    if (in_ram(vars)) memory.write<gaddr>(vars + rule->lock_at, s.fpl_lock);
}
