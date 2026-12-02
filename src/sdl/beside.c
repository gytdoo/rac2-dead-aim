// SPDX-License-Identifier: GPL-3.0-or-later
// The stand-ins beside.h and CMakeLists.txt give the mod's SDL.
#include <SDL3/SDL_stdinc.h>

// The Sony drivers' commands (lights, rumble, the full reports' mode): never sent. OpenRAC's SDL
// has the controller, its lights and its rumble, and has turned its motion on; the mod only listens.
struct SDL_HIDAPI_Device;
extern void SDL_HIDAPI_UnlockRumble(void);
int DeadAim_QuietSend(struct SDL_HIDAPI_Device* device, const Uint8* data, int size) {
    (void)device;
    (void)data;
    SDL_HIDAPI_UnlockRumble();
    return size;
}
// (The DualShock 4's effects go this other way, whose sender takes the lock itself.)
int DeadAim_QuietRumble(struct SDL_HIDAPI_Device* device, const Uint8* data, int size) {
    (void)device;
    (void)data;
    return size;
}

#if defined(_WIN32)
#undef GetModuleHandleA
#undef GetModuleHandleW
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
extern IMAGE_DOS_HEADER __ImageBase;
HMODULE WINAPI DeadAim_GetModuleHandleA(LPCSTR name) { return name ? GetModuleHandleA(name) : (HMODULE)&__ImageBase; }
HMODULE WINAPI DeadAim_GetModuleHandleW(LPCWSTR name) { return name ? GetModuleHandleW(name) : (HMODULE)&__ImageBase; }
#endif
