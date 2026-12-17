// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the game's memory
// and functions the parts below call, and where the player's buttons apply (on foot, off foot, or
// the game's own).

// ---------------------------------------------------------------------------------------------
// Game calls: the game's memory and functions the parts below share
// ---------------------------------------------------------------------------------------------

// The game's RAM: 32 MiB, the executable's from 0x00100000 (the kernel's below it).
constexpr gaddr kRamStart = 0x00100000, kRamEnd = 0x02000000;
bool in_ram(gaddr a) { return a >= kRamStart && a < kRamEnd; }

// A moby that is there: in RAM, on a record's alignment, and not being taken out (its state, +0x20,
// below 0x80).
bool moby_live(const openrac::Memory& memory, gaddr m) {
    return in_ram(m) && (m & 0xF) == 0 && memory.read<std::uint8_t>(m + 0x20) < 0x80;
}

// A moby's kind, from its class's row (+0x24; the row's +0x46): 5 an enemy, 18 a freezable pool's
// grid, 21 a Tractor Beam target.
int moby_kind(const openrac::Memory& memory, gaddr m) {
    const gaddr row = memory.read<gaddr>(m + 0x24);
    return in_ram(row) ? memory.read<std::int16_t>(row + 0x46) : -1;
}

// The moby table's records, from its first pointer to its end pointer (+0, +8), one a kMobyRecord;
// none while it is not set up: for (const gaddr m : moby_table(mod, memory)).
struct Mobys {
    struct At {
        gaddr m;
        gaddr operator*() const { return m; }
        At& operator++() {
            m += kMobyRecord;
            return *this;
        }
        bool operator!=(const At& other) const { return m != other.m; }
    };
    gaddr first = 0, last = 0;  // the first record, and the one past the last whole one
    At begin() const { return {first}; }
    At end() const { return {last}; }
};
constexpr gaddr kMobysMost = 8192;  // a table of more records than this is not set up

Mobys moby_table(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr table = boot_global(mod, kMobyTable);
    const gaddr first = memory.read<gaddr>(table), end = memory.read<gaddr>(table + 8);
    if (!in_ram(first) || end <= first || end >= kRamEnd || (end - first) / kMobyRecord > kMobysMost) return {};
    return {first, first + (end - first) / kMobyRecord * kMobyRecord};
}

// The game's own collision line (CollLine: from, to, the mask, a moby to pass over, a hit event),
// as the follow camera asks it (docs/notes/rac2-spring-arm.md): each level's program has its copy,
// at these addresses (0 none); it reads its two points as 16-byte vectors (so they go on the
// game's stack) and leaves the nearest hit in that program's collision block (+0x20 the point,
// +0x40 the face's normal), whose address its own first words build (lui / addiu at +0x14, +0x18).
// The SDK's collision_line answers nothing on Going Commando.
using CollLineFn = int (*)(gaddr, gaddr, std::uint32_t, gaddr, gaddr);
constexpr PerLevel kCollLine{
    {0x2DE4B0, 0x2D3C80, 0x2E19C8, 0x2DF038, 0x2FED10, 0x2F6C50, 0x31DB98, 0x2D4510, 0x2EA300, 0x2DA5C0,
     0x2F9150, 0x2F0318, 0x2E1BC8, 0x2E8FA0, 0x2E5DB0, 0x2F7250, 0x2D7790, 0x2DF570, 0x2F8D60, 0x2DBF58,
     0x2F24B8, 0, 0x2E4708, 0x2E8DE8, 0x2DD4D0, 0x2F15D0, 0x2DEB50, 0, 0, 0,
     0x2E5368},
    {0x2DE878, 0x2D3FE8, 0x2E1E10, 0x2DF4F8, 0x2FF080, 0x2F7018, 0x31E060, 0x2D4778, 0x2EA670, 0x2DA8A8,
     0x2F9518, 0x2F0678, 0x2E1E20, 0x2E93E0, 0x2E61F8, 0x2F7618, 0x2D7B50, 0x2DF9B0, 0x2F9110, 0x2DC1B8,
     0x2F2878, 0, 0x2E4AD0, 0x2E91B0, 0x2DD898, 0x2F1998, 0x2DEF98, 0, 0, 0,
     0x2E5630},
    {0x2DEC90, 0x2D41A8, 0x2E21A8, 0x2DF778, 0x2FF3E8, 0x2F73B0, 0x31E3F8, 0x2D4B48, 0x2EA9E0, 0x2DAC88,
     0x2F98B0, 0x2F0940, 0x2E2198, 0x2E9780, 0x2E6590, 0x2F7A30, 0x2D7E50, 0x2DFD50, 0x2F94D8, 0x2DC578,
     0x2F2CE0, 0, 0x2E4E50, 0x2E9530, 0x2DDC30, 0x2F1D30, 0x2DF3B0, 0, 0, 0,
     0x2E5B48}};
constexpr ByDisc kCamLineMask{0x1B184C, 0x1B17CC, 0x1B184C};  // the camera's line mask (level 0's program)
// The mask the game's own camera sweeps its arm with (its "point" mask; the line mask above skips
// some faces, which let the boom through a wall: docs/notes/rac2-camera-situations-2.md).
constexpr ByDisc kCamPointMask{0x1B1850, 0x1B17D0, 0x1B1850};

// This level's copy of one of the game's functions, or 0 (none in this level, or its program not in).
gaddr level_function(const openrac::Mod& mod, const PerLevel& table) {
    const int level = mod.play_status().level;
    if (level < 0 || level >= kLevels || mod.loaded_level() != level) return 0;
    return (g_pal ? table.pal : g_v200 ? table.v200 : table.v101)[level];
}

// The level program's CollLine, or 0.
gaddr coll_line_function(const openrac::Mod& mod) { return level_function(mod, kCollLine); }

// The level program's collision block, from CollLine's own first words (lui / addiu at +0x14, +0x18:
// there in every level of all three discs), or 0.
gaddr collision_block(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr at = coll_line_function(mod);
    if (at == 0) return 0;
    const std::uint32_t hi = memory.read<std::uint32_t>(at + 0x14), lo = memory.read<std::uint32_t>(at + 0x18);
    if ((hi >> 26) != 0x0F || (lo >> 26) != 0x09) return 0;
    return ((hi & 0xFFFFu) << 16) + static_cast<gaddr>(static_cast<std::int32_t>(static_cast<std::int16_t>(lo & 0xFFFFu)));
}

// The level program's collision result (+0x18..+0x7F), kept round a call of the game's that runs
// collision of its own, for the game's code that reads the last result after (Joe's
// PreserveCollision).
class KeepCollision {
public:
    KeepCollision(const openrac::Mod& mod, const openrac::Memory& memory) : memory_(memory), block_(collision_block(mod, memory)) {
        for (int i = 0; block_ != 0 && i < kWords; ++i) saved_[i] = memory_.read<std::uint32_t>(block_ + 0x18 + 4 * i);
    }
    ~KeepCollision() {
        for (int i = 0; block_ != 0 && i < kWords; ++i) memory_.write<std::uint32_t>(block_ + 0x18 + 4 * i, saved_[i]);
    }
    KeepCollision(const KeepCollision&) = delete;
    KeepCollision& operator=(const KeepCollision&) = delete;
    bool ok() const { return block_ != 0; }

private:
    static constexpr int kWords = 0x68 / 4;
    openrac::Memory memory_;
    gaddr block_;
    std::uint32_t saved_[kWords] = {};
};

struct LineHit {
    bool hit = false;
    gaddr moby = 0;
    float point[3] = {0, 0, 0}, normal[3] = {0, 0, 0};
};

// The game's collision line from `from` to `to`, by the camera's line mask (or `mask_override`),
// passing over the hero's moby: false when it could not be asked.
bool game_line(const openrac::Mod& mod, const openrac::Memory& memory, const float from[3], const float to[3], LineHit& out,
               std::uint32_t mask_override = 0) {
    out = LineHit{};
    const gaddr at = coll_line_function(mod);
    const auto line = at != 0 ? mod.function_at<CollLineFn>(at) : nullptr;
    if (line == nullptr) return false;
    const gaddr block = collision_block(mod, memory);
    if (block == 0) return false;
    const std::uint32_t mask = mask_override != 0 ? mask_override : memory.read<std::uint32_t>(level0_global(mod, kCamLineMask));
    openrac::StackFrame frame(mod, 0x20);
    const gaddr a = frame.address();
    for (int k = 0; k < 3; ++k) {
        memory.write<float>(a + 4 * k, from[k]);
        memory.write<float>(a + 0x10 + 4 * k, to[k]);
    }
    memory.write<float>(a + 12, 1.0f);
    memory.write<float>(a + 0x1C, 1.0f);
    out.hit = line(a, a + 0x10, mask, memory.read<gaddr>(kHeroMoby), 0) != 0;
    if (out.hit) {
        out.moby = memory.read<gaddr>(block + 0x18);
        for (int k = 0; k < 3; ++k) {
            out.point[k] = memory.read<float>(block + 0x20 + 4 * k);
            out.normal[k] = memory.read<float>(block + 0x40 + 4 * k);
        }
        // The face's normal comes unscaled: made a unit one (none if it is not finite).
        const float n = std::sqrt(out.normal[0] * out.normal[0] + out.normal[1] * out.normal[1] + out.normal[2] * out.normal[2]);
        for (int k = 0; k < 3; ++k) out.normal[k] = (n > 0 && std::isfinite(n)) ? out.normal[k] / n : 0.0f;
    }
    return true;
}

// The camera in use: g_follow_camera_object's slot in level 0's program (see kFollowCamera).
gaddr camera_slot(const openrac::Mod& mod) { return level0_global(mod, kFollowCamera); }

// The steered Spiderbot or Tankbot: the one followed, while it is still there, else the first in the
// level's list.
gaddr bot_now(const openrac::Mod& mod, const openrac::Memory& memory) {
    const auto is_bot = [&](gaddr m) {
        if (!moby_live(memory, m)) return false;  // (one blown up keeps its class until its place is used again)
        const std::int16_t c = memory.read<std::int16_t>(m + kMobyClass);
        return c == kSpiderBotClass || c == kTurretSpiderBotClass;
    };
    if (g_bot.bot != 0 && is_bot(g_bot.bot)) return g_bot.bot;
    for (const gaddr m : moby_table(mod, memory)) {
        if (is_bot(m)) return m;
    }
    return 0;
}

// In state 0x1C, the glove the steered bot came from (its class; 0: it is the Visibomb's missile). The game
// goes to a bot the moment it lands, whatever he holds by then: thrown in a jump, with the wrench out before
// it was down, it was taken for a missile (the game's own camera, the missile's buttons). So the glove in his
// hand, or, with neither glove nor the Visibomb Gun there, the live bot's own.
std::int16_t bot_glove(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr in_hand = memory.read<gaddr>(kHeroHand);
    const std::int16_t c = in_ram(in_hand) ? memory.read<std::int16_t>(in_hand + kMobyClass) : 0;
    if (c == kSpiderbotGloveClass || c == kTankbotGloveClass) return c;
    const gaddr bot = c == kVisibombGunClass ? 0 : bot_now(mod, memory);
    if (bot == 0) return 0;
    return memory.read<std::int16_t>(bot + kMobyClass) == kSpiderBotClass ? kSpiderbotGloveClass : kTankbotGloveClass;
}

// The presses made for a bot, out of the game's list of the last 30 polls' (rac2-decomp game/002B7E28-pad.c), which
// his update takes a jump, a swing of the wrench and a throw from: the Tankbot's charge is the game's Cross and its
// shot Square, and one pressed as the bot ended was a jump or the wrench once he had the pad again. Hidden about his
// update (hero_update_hook; the bot, whose own update ends it, reads the pad before that), shown again where he
// steers on; for good in the report after it.
constexpr BootData kPadPresses = BootData{0x00138180} + 0x1E0;  // u32s, the buttons each poll saw come down
constexpr std::uint32_t kBotPresses = strafe::kCross | strafe::kSquare | strafe::kCircle;
struct PressesHidden {
    bool any = false;
    std::array<std::uint32_t, 30> polls{};
    std::uint32_t now = 0;
};
PressesHidden hide_presses(const openrac::Memory& memory) {
    PressesHidden h;
    h.any = true;
    for (std::size_t i = 0; i < h.polls.size(); ++i) {
        const gaddr at = kPadPresses + 4 * static_cast<gaddr>(i);
        h.polls[i] = memory.read<std::uint32_t>(at);
        if ((h.polls[i] & kBotPresses) != 0) memory.write<std::uint32_t>(at, h.polls[i] & ~kBotPresses);
    }
    h.now = memory.read<std::uint32_t>(kPadPressed);
    if ((h.now & kBotPresses) != 0) memory.write<std::uint32_t>(kPadPressed, h.now & ~kBotPresses);
    return h;
}
void show_presses(const openrac::Memory& memory, const PressesHidden& h) {
    if (!h.any) return;
    for (std::size_t i = 0; i < h.polls.size(); ++i) {
        if ((h.polls[i] & kBotPresses) != 0) memory.write<std::uint32_t>(kPadPresses + 4 * static_cast<gaddr>(i), h.polls[i]);
    }
    if ((h.now & kBotPresses) != 0) memory.write<std::uint32_t>(kPadPressed, h.now);
}

// A bot turned to face along the world direction (fx, fy), about its own up (its rows: +0xC0 forward,
// +0xD0 left, +0xE0 up; the game turns those, not its angles at +0xF0).
void bot_face(const openrac::Memory& memory, gaddr bot, float fx, float fy) {
    if (!in_ram(bot)) return;
    const V3 up = read_v3(memory, bot + 0xE0);
    V3 f{fx, fy, 0.0f};
    f = vec::sub(f, vec::mul(up, vec::dot(f, up)));
    const float l = length(f);
    if (l < 1e-3f) return;
    f = vec::mul(f, 1.0f / l);
    write_v3(memory, bot + 0xC0, f);
    write_v3(memory, bot + 0xD0, vec::cross(up, f));
}

// Where the boom hangs from: Ratchet's place, or the steered bot's.
V3 body_position(const openrac::Memory& memory) {
    return g_bot.bot != 0 ? read_v3(memory, g_bot.bot + 0x10) : read_v3(memory, kHeroPosition);
}

float row_dot(const openrac::Memory& memory, gaddr a, gaddr b) {
    float d = 0;
    for (int k = 0; k < 3; ++k) d += memory.read<float>(a + 4 * k) * memory.read<float>(b + 4 * k);
    return d;
}

// Whether `camera` looks like a camera near the hero: in RAM, its three rows unit length and at
// right angles, its eye within 30 units of him, a state pointer.
bool camera_shaped(const openrac::Memory& memory, gaddr camera) {
    if (!in_ram(camera) || (camera & 0xF) != 0) return false;
    const float f = row_dot(memory, camera, camera), r = row_dot(memory, camera + 0x10, camera + 0x10);
    const float u = row_dot(memory, camera + 0x20, camera + 0x20);
    const float fr = row_dot(memory, camera, camera + 0x10), fu = row_dot(memory, camera, camera + 0x20);
    if (!(std::fabs(f - 1) < 0.05f && std::fabs(r - 1) < 0.05f && std::fabs(u - 1) < 0.05f
          && std::fabs(fr) < 0.05f && std::fabs(fu) < 0.05f)) {
        return false;
    }
    float d2 = 0;
    for (int k = 0; k < 3; ++k) {
        const float e = memory.read<float>(camera + kCamEye + 4 * k) - memory.read<float>(kHeroPosition + 4 * k);
        d2 += e * e;
    }
    return d2 < 30.0f * 30.0f && in_ram(memory.read<gaddr>(camera + kCamState));
}

// The game's camera records (g_camera_slot_table, D_L00_001B91D0 on v1.01; 0x80 lower on v2.00 as
// the slot is, 0x40 higher on PAL as the slot is; rac2-decomp src/levels/shared/L00_002D7940-setup-g8.c): 48 of 0xA0 bytes, each with
// its camera id at +0x86 (0 the follow camera).
constexpr ByDisc kCameraTable{0x001B91D0, 0x001B91D0 - 0x80, 0x001B91D0 + 0x40};  // (PAL's: its live slot is record 5 of it)
constexpr int kCameraRecords = 48;
constexpr gaddr kCameraRecordSize = 0xA0;

// The follow camera of this level, 0 while there is none to be seen (a load, a scene).
gaddr find_camera(const openrac::Mod& mod) {
    const auto status = mod.play_status();
    if (status.loads == s.camera_loads && s.camera != 0) return s.camera;
    const auto memory = mod.memory();
    gaddr camera = memory.read<gaddr>(camera_slot(mod));
    // The slot is the camera in use (the game switches it: cam_switch_active). Another camera there
    // (a level that starts in first person, a scene): the follow camera from the game's records.
    if (camera_shaped(memory, camera) && memory.read<std::int16_t>(camera + kCamType) != 0) {
        camera = 0;
        const gaddr table = level0_global(mod, kCameraTable);
        for (int i = 0; i < kCameraRecords && camera == 0; ++i) {
            const gaddr rec = table + static_cast<gaddr>(i) * kCameraRecordSize;
            if (camera_shaped(memory, rec) && memory.read<std::int16_t>(rec + kCamType) == 0) camera = rec;
        }
    }
    if (!camera_shaped(memory, camera)) return 0;
    s.camera = camera;
    s.camera_loads = status.loads;
    s.hybrid_off_for = 0;
    forget_lock();
    return camera;
}

// ---------------------------------------------------------------------------------------------
// The buttons
// ---------------------------------------------------------------------------------------------

// Where the buttons stand: Off outside the hero's play (menus, scenes, the ship and Giant Clank's
// levels, a vehicle, Clank, the pad masked, the hero dead or stopped); Busy in play but in a state
// off foot (the Swingshot's swing, ...); Active on foot.
strafe::Gate gate_now(const openrac::Mod& mod) {
    const auto status = mod.play_status();
    if (status.phase != OPENRAC_PLAY_PLAYING || raw_level(status.level)) {
        return strafe::Gate::Off;
    }
    const auto memory = mod.memory();
    const auto moby = memory.read<gaddr>(kHeroMoby);
    const auto group = memory.read<std::int32_t>(kHeroGroup);
    const auto state = memory.read<std::int32_t>(kHeroState);
    const std::int16_t oclass = in_ram(moby) ? memory.read<std::int16_t>(moby + kMobyClass) : -1;
    // Not Ratchet (Clank, Giant Clank; the Hypnomatic's robot is let through, its buttons mapped in
    // on_pad), riding, dead, held by the game, or in a state of the game's own (swimming and diving,
    // turrets, cranks, vendors, scenes): the game's buttons, as it means them there.
    const std::uint8_t form = memory.read<std::uint8_t>(kHeroForm);
    const bool hard_off = moby == 0 || oclass == kClankClass || (form != 0 && form != kRobotForm)
        || memory.read<std::int32_t>(kHeroHealth) <= 0 || memory.read<gaddr>(kHeroVehicle) != 0
        || memory.read<std::uint8_t>(kHeroNoUpdate) != 0 || memory.read<std::int32_t>(kPadMode) != 0
        || scripted_state(state) || state == 0x61 || !(foot_group(group) || move_group(group));
    const strafe::Gate gate = hard_off ? strafe::Gate::Off : foot_group(group) ? strafe::Gate::Active : strafe::Gate::Busy;
    return gate;
}
