// xinput1_4.dll for GTA V Enhanced (2026-12-24): the game loads this file from its own folder at start; it brings in
// LocalOnline.asi (and with it ScriptHookV) and hands the controller calls to Windows' own xinput1_4.dll. Enhanced takes
// only ordinals 2 and 3 of it. camera_client.py puts it in the game's folder while the camera runs and takes it out after.
#include <windows.h>
#include <cstdio>
#include <string>

static HMODULE g_real;
static std::wstring g_dir;

static void Log(const char *what, DWORD v) {
    if (FILE *f = _wfopen((g_dir + L"LocalOnline\\loader.log").c_str(), L"a")) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d %s %lu\n", t.wHour, t.wMinute, t.wSecond, what, v);
        fclose(f);
    }
}
static FARPROC Real(int ordinal) {
    if (!g_real) {
        wchar_t p[MAX_PATH];
        GetSystemDirectoryW(p, MAX_PATH);
        g_real = LoadLibraryW((std::wstring(p) + L"\\xinput1_4.dll").c_str());
    }
    return g_real ? GetProcAddress(g_real, (LPCSTR)(uintptr_t)ordinal) : nullptr;
}
#define PASS(ordinal, name, args, call) \
    extern "C" DWORD WINAPI name args { static auto f = (DWORD(WINAPI *) args)Real(ordinal); return f ? f call : ERROR_DEVICE_NOT_CONNECTED; }
PASS(2, P_GetState, (DWORD i, void *s), (i, s))
PASS(3, P_SetState, (DWORD i, void *v), (i, v))
PASS(4, P_GetCapabilities, (DWORD i, DWORD fl, void *c), (i, fl, c))
PASS(7, P_GetBattery, (DWORD i, BYTE t, void *b), (i, t, b))
PASS(8, P_GetKeystroke, (DWORD i, DWORD r, void *k), (i, r, k))
PASS(100, P_GetStateEx, (DWORD i, void *s), (i, s))
extern "C" void WINAPI P_Enable(BOOL on) { static auto f = (void(WINAPI *)(BOOL))Real(5); if (f) f(on); }

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    wchar_t p[MAX_PATH], exe[MAX_PATH];
    GetModuleFileNameW(self, p, MAX_PATH);
    g_dir = p; g_dir.resize(g_dir.find_last_of(L'\\') + 1);
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring e = exe; e = e.substr(e.find_last_of(L'\\') + 1);
    if (_wcsicmp(e.c_str(), L"GTA5_Enhanced.exe")) return TRUE;
    HMODULE m = LoadLibraryW((g_dir + L"LocalOnline.asi").c_str());
    Log(m ? "LocalOnline.asi loaded" : "LocalOnline.asi failed, error", m ? 0 : GetLastError());
    return TRUE;
}
