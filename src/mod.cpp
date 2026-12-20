// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim for Going Commando:
//   - lock-strafe (off, with a weapon in hand, always), and L1, L2, R1, R2 and L3 each set to jump,
//     fire, crouch, swing or throw the wrench, open Quick Select, or hold or toggle the strafe or the aim;
//   - the Modern camera: a free camera for the stick, the mouse and the gyro, kept out of walls by a
//     sphere swept along its arm, at Deadlocked's position or Going Commando's; the weapons aim
//     where it looks, and Aim switches to first person on the move;
//   - each weapon's own crosshair in third person at one size, Up Your Arsenal's and Deadlocked's
//     camera speeds and aim assist for the right stick, and the game's own camera inversion;
//   - Deadlocked's crouch (the long jump and the wrench tossed without stopping);
//   - Auto Gadgets: Fire at a gadget's target uses the gadget, then the weapon is back;
//   - OpenRAC's own mouse and gyro (its keyboard, mouse and gyro settings) on the Modern camera.
// A page of the pause menu's Options (Dead Aim) sets them all, as the launcher does: drawn in the
// game's own look (from the running game's art), else as text pages. OpenRAC 1.2.0 (mod interface
// 1.42) and newer.
//
// The mod is one translation unit: this file and its parts in src/parts, included below in order
// inside its namespace (each part uses what the ones before it define). controls.hpp, gyro_aim.hpp,
// wrench_toss.hpp, texture_pack.hpp and sharp_font.hpp are its self-contained pieces, with their own
// tests; gyro_sdl.cpp is the gyro reader.
//
// The on-foot check and the weapon list follow Joebannerlord's Contextual Wrench and Fire
// (GPL-3.0-or-later); the follow camera's turn follows the Keyboard and mouse mod in openrac-mods
// (GPL-3.0), which turns Ratchet & Clank's follow camera the same way. Auto Gadgets is adapted from
// Joebannerlord's Auto Gadgets (GPL-3.0-or-later) and glawks' Auto Swingshot (MIT; see its part).
#include "controls.hpp"

// The mod's version: the one it declares (OPENRAC_MOD_CPP, below) and the one its page's header shows.
#define DEAD_AIM_VERSION "0.4.3"

#include "pad_models.hpp"
#include "hero_model.hpp"
#include "gyro_aim.hpp"
#include "wrench_toss.hpp"
#include "header_art.hpp"
#include "sharp_font.hpp"
#include "texture_pack.hpp"
#include "third_party/stb_image.h"

#include "openrac/mod.hpp"
#include "openrac/games/rac2.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <initializer_list>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <array>
#include <atomic>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// The controller gyro reader (gyro_sdl.cpp) is on every desktop. Android's SDL needs the app's own Java
// side, which a mod has not: there the gyro is OpenRAC's, read off its camera (parts/port_look.ipp).
#if defined(__ANDROID__)
#define DEAD_AIM_GYRO_READER 0
#else
#define DEAD_AIM_GYRO_READER 1
#endif

#if DEAD_AIM_GYRO_READER
#include "gyro_sdl.hpp"
#endif

namespace {

using openrac::gaddr;

#include "parts/game.ipp"
#include "parts/settings.ipp"
#include "parts/game_calls.ipp"
#include "parts/auto_gadgets.ipp"
#include "parts/crouch.ipp"
#include "parts/pad.ipp"
#include "parts/gyro_reader.ipp"
#include "parts/camera.ipp"
#include "parts/aim.ipp"
#include "parts/auto_target.ipp"
#include "parts/openrac_input.ipp"
#include "parts/port_look.ipp"
#include "parts/frame.ipp"
#include "parts/lang.ipp"
#include "parts/menu.ipp"
#include "parts/texture_pack.ipp"
#include "parts/game_art.ipp"
#include "parts/menu_draw.ipp"
#include "parts/menu_figure.ipp"
#include "parts/menu_scenes.ipp"
#include "parts/menu_pad.ipp"
#include "parts/menu_keys.ipp"
#include "parts/menu_page.ipp"

void load(openrac::Mod& mod) {
    if (mod.game() != "rac2") {
        throw openrac::Error("Dead Aim is for Going Commando");
    }
    if (mod.version() != "ntsc" && mod.version() != "ntsc2" && mod.version() != "pal") {
        throw openrac::Error("Dead Aim knows the USA discs (v1.01 and v2.00) and the PAL disc, not "
                             + std::string(mod.version()));
    }
    s.mod = &mod;
#if DEAD_AIM_GYRO_READER
    g_gyro.start_again();
#endif
    g_pack.quit = false;  // (loaded again: its reader may go out again)
    g_v200 = mod.version() == "ntsc2";
    g_pal = mod.version() == "pal";
    g_boot_shift = g_pal ? 0x80 : 0;
    g_tick = g_pal ? 1.2f : 1.0f;
    read_config(mod);
    mod.on_pad(on_pad);
    if (mod.api().on_overlay_phases != nullptr) {
        const int r = mod.api().on_overlay_phases(mod.handle(), menu_overlay, nullptr, OPENRAC_OVERLAY_MENU);
        g_fancy = r == OPENRAC_HOOK_OK;
        if (r != OPENRAC_HOOK_OK) mod.warn("the menu page's overlay was refused (" + std::to_string(r) + "): the text pages");
    }
    // The view along the boom within the camera's own tick (without the hook point, align_view's
    // guess stands). Asked only where it is known to be there (hook_entry).
    if (mod.hook_entry<openrac::rac2::FollowCamera_ReadStick>() != nullptr) try {
        mod.hook<openrac::rac2::FollowCamera_ReadStick>([](auto original, std::uint32_t camera, std::uint32_t turn, std::uint32_t tilt) {
            original(camera, turn, tilt);
            hybrid_turn_after(turn, tilt);
            missile_over(camera, turn, tilt);
            record_swapped(camera, turn, tilt);
            first_person_out(camera);
            view_hook_after(camera);
            port_look_after(camera);
        });
    } catch (const openrac::Error&) {
        // (No hook after all: align_view's guess.)
    }
    // Auto Target: Off works in his own update, where this OpenRAC has the hook point about it (asked as
    // the camera's is, above).
    if (mod.hook_entry<openrac::rac2::Hero_Update>() != nullptr) try {
        mod.hook<openrac::rac2::Hero_Update>([](auto original) { hero_update_hook(original); });
        g_target_hook = true;
    } catch (const openrac::Error&) {
        // (No hook after all: Auto Target stays the game's.)
    }
    // A strafer on a Gravity Boots surface: his way leveled where the game is about to take it (level_strafe_way).
    if (mod.hook_entry<openrac::rac2::Hero_ApproachSpeed>() != nullptr) try {
        mod.hook<openrac::rac2::Hero_ApproachSpeed>([](auto original, float up, float down) {
            original(up, down);
            level_strafe_way(s.mod->memory());
        });
    } catch (const openrac::Error&) {
        // (No hook after all: the game's own way there.)
    }
    // Auto Target: On hands the Chopper's family its first-person lock as the round is spent.
    if (mod.hook_entry<openrac::rac2::Weapon_TakeAmmo>() != nullptr) try {
        mod.hook<openrac::rac2::Weapon_TakeAmmo>([](auto original, std::int32_t item, std::int32_t rounds) {
            lock_at_fire(*s.mod, s.mod->memory());
            return original(item, rounds);
        });
        g_ammo_hook = true;
    } catch (const openrac::Error&) {
        // (No hook after all: the Chopper's family keeps the game's first person.)
    }
    mod.on_frame(stopped_frame);
    mod.on_frame(auto_frame);
    mod.on_frame(frame);
    mod.on_frame(aim_frame);  // after the camera is placed

    mod.on_settings([] {
        read_config(*s.mod);
        if (g_shown != -2) show_page();
    });
    add_page(mod);
    std::string line = std::string("loaded: lock strafe ") + kLockNames[static_cast<int>(s.lock)];
    for (int i = 0; i < strafe::kShoulderCount; ++i) {
        line += std::string(", ") + strafe::kShoulderInfo[i].name + " " + strafe::action_name(s.config.actions[i]);
    }
    line += std::string(", crouch ") + kCrouchNames[static_cast<int>(s.crouch)];
    line += std::string(", camera ") + kStyleNames[static_cast<int>(s.style)];  // whose mouse and gyro: logged once known
    mod.info(line);
}

}  // namespace

OPENRAC_MOD_CPP("rac2-dead-aim", DEAD_AIM_VERSION, load)

// The game ends: the mod's threads with it (the gyro reader's, the texture pack reader's), before
// the library goes.
extern "C" OPENRAC_MOD_EXPORT void openrac_mod_unload(void) {
#if DEAD_AIM_GYRO_READER
    g_gyro.stop();
#endif
    pack_stop();
}
