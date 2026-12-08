// Menucentering - GTA IV 1.2.0.59 ultrawide pause menu fixes:
//  - centres the tab row (pause and pre-game menus), including mouse hover/click areas;
//  - un-stretches the pause map, with its blips and cursor position.
#include "plugin.h"
#include "CMenuManager.h"
#include "safetyhook.hpp"
#include <intrin.h>
#include <cstdio>
#include <cstdarg>
#include <string>

namespace {

FILE* g_log;
uintptr_t g_base;

void Log(const char* fmt, ...) {
    if (!g_log) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(g_log, fmt, args);
    va_end(args);
    fputc('\n', g_log);
    fflush(g_log);
}

// Addresses below are as in the exe with image base 0x400000.
void* At(uintptr_t address) { return (void*)(g_base + address - 0x400000); }

template <size_t N>
bool Matches(uintptr_t address, const uint8_t (&bytes)[N]) { return !memcmp(At(address), bytes, N); }

// ---- Tabs ------------------------------------------------------------------
// The draw and mouse functions each build every tab position from one start X, so
// shifting that moves labels and click areas together. The number of tabs differs
// between menus, so the shift is worked out from the labels drawn last frame.
float g_tabOffset = 0.084f;
float g_left, g_right;
int g_labels;
SafetyHookMid hkDrawStart, hkMouseStart, hkPreDrawStart, hkPreMouseStart, hkOptMouseStart;
SafetyHookInline hkText;

void DrawStart(SafetyHookContext& ctx) {
    // A single label is a header sharing the same call site, not a tab row.
    if (g_labels >= 2) g_tabOffset += 0.5f - (g_left + g_right) / 2.0f;
    g_labels = 0;
    *(float*)(ctx.esp + 0x20) += g_tabOffset;
}

void MouseStart(SafetyHookContext& ctx) { *(float*)(ctx.esp + 0x24) += g_tabOffset; }

void __cdecl Text(float x, float y, const wchar_t* str, int a, int b) {
    uintptr_t from = (uintptr_t)_ReturnAddress() - g_base + 0x400000;
    // Label draws return here: 005ACFCF onwards pre-game, 005AD2D9 onwards in game.
    if (from >= 0x5ACFCF && from <= 0x5ADAF6) {
        float width = ((float(__cdecl*)(const wchar_t*, int))At(0x91C980))(str, 0);
        if (!g_labels || x < g_left) g_left = x;
        if (!g_labels || x + width > g_right) g_right = x + width;
        g_labels++;
    }
    hkText.ccall<void>(x, y, str, a, b);
}

void HookTabs() {
    static const uint8_t draw[] = { 0xF3, 0x0F, 0x10, 0x44, 0x24, 0x20 };
    static const uint8_t mouse[] = { 0x6A, 0x00, 0x68, 0xD8, 0x33, 0x9D, 0x01 };
    // Checked from +6: another mod patches the start of this function.
    // The pre-game menu (five tabs) has its own branch in both functions.
    static const uint8_t preMouse[] = { 0x6A, 0x00, 0x68, 0x90, 0x39, 0x9D, 0x01 };
    // The Options menu from the title screen has a third mouse layout.
    static const uint8_t optMouse[] = { 0x6A, 0x01, 0x68, 0x18, 0x39, 0x9D, 0x01 };
    static const uint8_t text[] = { 0x83, 0xEC, 0x58, 0xA1 };
    if (!Matches(0x5AC85A, draw) || !Matches(0x5AAF4B, mouse) || !Matches(0x921DA6, text) ||
        !Matches(0x5AD7E2, draw) || !Matches(0x5AB595, preMouse) ||
        !Matches(0x5ABD80, optMouse)) {
        Log("tabs: unexpected code, not patched");
        return;
    }
    hkText = safetyhook::create_inline(At(0x921DA0), Text);
    hkDrawStart = safetyhook::create_mid(At(0x5AC85A), DrawStart);
    hkMouseStart = safetyhook::create_mid(At(0x5AAF4B), MouseStart);
    hkPreDrawStart = safetyhook::create_mid(At(0x5AD7E2), DrawStart);
    hkPreMouseStart = safetyhook::create_mid(At(0x5AB595), MouseStart);
    hkOptMouseStart = safetyhook::create_mid(At(0x5ABD80), MouseStart);
    Log("tabs: options mouse %s", hkOptMouseStart ? "ok" : "FAILED");
    Log("tabs: text %s, draw %s, mouse %s", hkText ? "ok" : "FAILED",
        hkDrawStart ? "ok" : "FAILED", hkMouseStart ? "ok" : "FAILED");
    Log("tabs: pre-game draw %s, mouse %s", hkPreDrawStart ? "ok" : "FAILED", hkPreMouseStart ? "ok" : "FAILED");
}

// ---- Map -------------------------------------------------------------------
// Everything on the pause map is placed by one projection that never divides x by
// the aspect ratio, so it is stretched on screens wider than 16:9.
SafetyHookInline hkProject, hkUnproject;

// The game's own aspect ratio (width / height): follows the render size, windowed or
// not, and the Aspect Ratio display setting.
float MapScaleX() {
    float aspect = ((float(__thiscall*)(void*, int))At(0x8F7940))(At(0x118D7F0), 1);
    float scale = aspect > 16.0f / 9.0f ? (16.0f / 9.0f) / aspect : 1.0f;
    static float logged;
    if (aspect != logged) {
        logged = aspect;
        Log("map: aspect %.4f, scaling x by %.4f", aspect, scale);
    }
    return scale;
}

// The minimap shares the projection, so only act while the big map flag is set.
bool BigMap() { return *(uint8_t*)At(0x11609F6) != 0; }

uintptr_t __cdecl Project(const float* world, float* screen, const void* matrix, int noClamp) {
    uintptr_t result = hkProject.ccall<uintptr_t>(world, screen, matrix, noClamp);
    if (BigMap()) screen[0] = 0.5f + (screen[0] - 0.5f) * MapScaleX();
    return result;
}

// Cursor to world position (zone name): the opposite correction.
uintptr_t __cdecl Unproject(const float* screen, float* world, const void* matrix) {
    if (!BigMap() && !CMenuManager::m_MenuActive)
        return hkUnproject.ccall<uintptr_t>(screen, world, matrix);
    float fixed[2] = { 0.5f + (screen[0] - 0.5f) / MapScaleX(), screen[1] };
    return hkUnproject.ccall<uintptr_t>(fixed, world, matrix);
}

// Area circles (wanted level, mission areas): their radius is already narrowed by the
// projection above, and on the big map the game then makes height = radius * 16/9. Raise
// the height back to match the screen. xmm0 is the height, about to be stored.
SafetyHookMid hkCircle;
void CircleSize(SafetyHookContext& ctx) { ctx.xmm0.f32[0] /= MapScaleX(); }

void HookMap() {
    static const uint8_t aspect[] = { 0xA1, 0x88, 0x0E, 0x16, 0x01, 0x83, 0xEC, 0x14 };
    static const uint8_t circle[] = { 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x1C };
    static const uint8_t project[] = { 0x8B, 0x44, 0x24, 0x04, 0x0F, 0x57, 0xD2 };
    static const uint8_t unproject[] = { 0x83, 0xEC, 0x2C, 0xA1, 0xB4, 0x7F, 0x05, 0x01 };
    if (!Matches(0x901520, project) || !Matches(0x9011E0, unproject) || !Matches(0x8F7940, aspect) || !Matches(0x907C4B, circle)) {
        Log("map: unexpected code, not patched");
        return;
    }
    hkProject = safetyhook::create_inline(At(0x901520), Project);
    hkUnproject = safetyhook::create_inline(At(0x9011E0), Unproject);
    hkCircle = safetyhook::create_mid(At(0x907C4B), CircleSize);
    Log("map: circle %s", hkCircle ? "ok" : "FAILED");
    Log("map: projection %s, inverse %s", hkProject ? "ok" : "FAILED", hkUnproject ? "ok" : "FAILED");
}

struct Menucentering {
    Menucentering() {
        char path[MAX_PATH];
        HMODULE self;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCSTR)&Log, &self);
        GetModuleFileNameA(self, path, MAX_PATH);
        std::string stem = path;
        stem.erase(stem.rfind('.'));
        g_log = _fsopen((stem + ".log").c_str(), "w", _SH_DENYWR);

        g_base = (uintptr_t)GetModuleHandleA(nullptr);
        HookTabs();
        HookMap();
    }
} g_plugin;

}
