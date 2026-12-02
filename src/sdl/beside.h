// SPDX-License-Identifier: GPL-3.0-or-later
// Put before every file of the mod's SDL (CMakeLists.txt), which lives in one program with
// OpenRAC's own: what the two would share by name is made the mod's. SDL's source is as released.
#pragma once

#if defined(_WIN32)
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
