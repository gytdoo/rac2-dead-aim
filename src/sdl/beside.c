// SPDX-License-Identifier: GPL-3.0-or-later
// The stand-ins beside.h and CMakeLists.txt give the mod's SDL.
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>

// The Sony drivers' output reports (lights, rumble): never sent. OpenRAC's SDL has the controller,
// its lights and its rumble; the mod listens. (Turning the motion sensors on still reads a Sony
// controller's calibration, which over Bluetooth is also what puts it in its full reports' mode,
// where OpenRAC's SDL has not already. Other makers' drivers send their own setup as SDL wrote them.)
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

// SDL's assertion prompt (SDL_assert.c, the only caller renamed in CMakeLists.txt): no message box.
// Its real one reaches SDL's whole video side (windows, surfaces, pictures), a quarter of the
// library, which nothing else here uses; no SDL assertion is compiled into a release build.
bool SDLCALL DeadAim_NoMessageBox(const SDL_MessageBoxData* data, int* button) {
    (void)data;
    (void)button;
    return false;
}

#if defined(_WIN32)
#undef GetModuleHandleA
#undef GetModuleHandleW
#undef GetDC
#undef ReleaseDC
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
extern IMAGE_DOS_HEADER __ImageBase;
HMODULE WINAPI DeadAim_GetModuleHandleA(LPCSTR name) { return name ? GetModuleHandleA(name) : (HMODULE)&__ImageBase; }
HMODULE WINAPI DeadAim_GetModuleHandleW(LPCWSTR name) { return name ? GetModuleHandleW(name) : (HMODULE)&__ImageBase; }
// (beside.h: no device context for the tray icons' function, which nothing calls.)
HDC WINAPI DeadAim_GetDC(HWND window) {
    (void)window;
    return NULL;
}
int WINAPI DeadAim_ReleaseDC(HWND window, HDC context) {
    (void)window;
    (void)context;
    return 0;
}
#endif
