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
// The Windows drivers that give no gyro left out (the reader had them off already): raw input (Xbox
// pads), and Windows Gaming Input and GameInput where the build machine has their headers. XInput
// and the sensor subsystem are off in CMakeLists.txt. What is left is HIDAPI, where the gyros are.
#include "SDL_build_config.h"
#undef SDL_JOYSTICK_RAWINPUT
#undef SDL_JOYSTICK_WGI
#undef SDL_JOYSTICK_GAMEINPUT

// SDL's tray icons draw through the screen's device context (SDL_windows.c), in a function nothing
// here calls: a linker that keeps it would have the library import GetDC, which the mod index reads
// as watching the screen. It gets none (beside.c).
#define GetDC DeadAim_GetDC
#define ReleaseDC DeadAim_ReleaseDC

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
