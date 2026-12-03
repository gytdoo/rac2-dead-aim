// SPDX-License-Identifier: GPL-3.0-or-later
// Put before every file of the mod's SDL (CMakeLists.txt), which lives in one program with
// OpenRAC's own: what the two would share by name is made the mod's, and what the mod has no use for is left out.
// SDL's source is as released.
#pragma once

// Only what the gyro reader uses is wanted. SDL's "dynamic API" is a table of every function it has,
// which kept all of them in the library (starting programs, opening web pages), and lets an
// environment variable put another SDL in this one's place. Off, by standing in for its header.
#define SDL_dynapi_h_
#define SDL_DYNAMIC_API 0

#if defined(_WIN32)
// The raw input driver left out (Xbox pads, which have no gyro; the reader had it off already).
#include "SDL_build_config.h"
#undef SDL_JOYSTICK_RAWINPUT

// SDL registers its message windows' classes under the program's handle: the second SDL's would be
// refused, or be the first's. Under the mod's library they are its own (beside.c).
#define GetModuleHandleA DeadAim_GetModuleHandleA
#define GetModuleHandleW DeadAim_GetModuleHandleW
#endif
#if defined(__APPLE__)
// Objective-C's classes are one list for the whole program.
#define SDL3_RumbleMotor DeadAim_SDL3_RumbleMotor
#define SDL3_RumbleContext DeadAim_SDL3_RumbleContext
#endif
