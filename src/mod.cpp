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
//   - on OpenRAC builds without their own keyboard, mouse and gyro, the mod's own (older OpenRAC).
// A page of the pause menu's Options (Dead Aim) sets them all, as the launcher does: drawn in the
// game's own look on development builds (mod interface 1.41 and newer), text pages elsewhere.
//
// The mod is one translation unit: this file and its parts in src/parts, included below in order
// inside its namespace (each part uses what the ones before it define). controls.hpp, gyro_aim.hpp and
// wrench_toss.hpp are its self-contained pieces, with their own tests; gyro_sdl.cpp is the gyro reader.
//
// The on-foot check and the weapon list follow Joebannerlord's Contextual Wrench and Fire
// (GPL-3.0-or-later); the follow camera's turn follows the Keyboard and mouse mod in openrac-mods
// (GPL-3.0), which turns Ratchet & Clank's follow camera the same way. Auto Gadgets is adapted from
// Joebannerlord's Auto Gadgets (GPL-3.0-or-later) and glawks' Auto Swingshot (MIT; see its part).
#include "controls.hpp"

// The mod's version: the one it declares (OPENRAC_MOD_CPP, below) and the one its page's header shows.
#define DEAD_AIM_VERSION "0.3.1"

#include "art_dualsense.hpp"
#include "gyro_aim.hpp"
#include "wrench_toss.hpp"
#include "header_art.hpp"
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
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <array>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <vector>

// The controller gyro reader (gyro_sdl.cpp) is on every desktop. Android's SDL needs the app's own Java
// side, which a mod has not: there the gyro is OpenRAC's, read off its camera (parts/port_look.ipp).
#if defined(__ANDROID__)
#define DEAD_AIM_GYRO_READER 0
#else
#define DEAD_AIM_GYRO_READER 1
#endif

// The mod's own mouse (older OpenRAC builds) is for a desktop's mouse. On Android, OpenRAC gives
// screen touches as the mouse: capturing it would make every touch a click and take touches from
// OpenRAC's touch buttons and camera, so there the mod leaves the mouse alone.
#if defined(__ANDROID__)
#define DEAD_AIM_OWN_MOUSE 0
#else
#define DEAD_AIM_OWN_MOUSE 1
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
#include "parts/openrac_input.ipp"
#include "parts/port_look.ipp"
#include "parts/frame.ipp"
#include "parts/lang.ipp"
#include "parts/menu.ipp"
#include "parts/game_art.ipp"
#include "parts/menu_draw.ipp"
#include "parts/menu_scenes.ipp"
#include "parts/own_input.ipp"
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
    g_v200 = mod.version() == "ntsc2";
    g_pal = mod.version() == "pal";
    g_boot_shift = g_pal ? 0x80 : 0;
    g_tick = g_pal ? 1.2f : 1.0f;
    read_config(mod);
    mod.on_pad(on_pad);
    if (mod.api().api_minor >= 41 && mod.api().size >= offsetof(openrac_api, on_overlay_phases) + sizeof(void*)
        && mod.api().on_overlay_phases != nullptr) {
        const int r = mod.api().on_overlay_phases(mod.handle(), menu_overlay, nullptr, OPENRAC_OVERLAY_MENU);
        g_fancy = r == OPENRAC_HOOK_OK;
        if (r != OPENRAC_HOOK_OK) mod.warn("the menu page's overlay was refused (" + std::to_string(r) + "): the text pages");
    }
    // The view along the boom within the camera's own tick, where this OpenRAC has the hook point
    // (development builds; the 1.1.0 release has not: there align_view's guess stands). Asked only
    // where it is known to be there (hook_entry, interface 1.21): a hook point refused fails the load
    // on the 1.1.0 release, whatever the mod does with the error.
    if (mod.api().api_minor >= 21 && mod.hook_entry<openrac::rac2::FollowCamera_ReadStick>() != nullptr) try {
        mod.hook<openrac::rac2::FollowCamera_ReadStick>([](auto original, std::uint32_t camera, std::uint32_t turn, std::uint32_t tilt) {
            original(camera, turn, tilt);
            view_hook_after(camera);
            port_look_after(camera);
        });
    } catch (const openrac::Error&) {
        // (No hook after all: as on the 1.1.0 release.)
    }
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
    line += std::string(", camera ") + (s.modern ? "Modern" : "Standard");  // whose mouse and gyro: logged once known
    mod.info(line);
}

}  // namespace

OPENRAC_MOD_CPP("rac2-dead-aim", DEAD_AIM_VERSION, load)

// The game ends: the gyro reader's thread with it, before the library goes.
extern "C" OPENRAC_MOD_EXPORT void openrac_mod_unload(void) {
#if DEAD_AIM_GYRO_READER
    g_gyro.stop();
#endif
}
