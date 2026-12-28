// window SECONDS [PICTURE.bmp]: starts the phone that IOSRUN_SYSTEM and IOSRUN_DEVICE name and shows its display in a window of Windows; the mouse is a finger, Home the home key. For development, until the app (app/) runs here.
// Closing it, or SECONDS (0: none), ends the phone. PICTURE: what the display shows is written there every two seconds.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include <string>
#include "../../src/os.h"
#include "../../src/screen.h"
using S = std::string; static uint64_t g_shared, g_off_screen, g_off_input; static bool g_joined; static HANDLE g_phone; static uint64_t g_seen, g_frames; static S g_picture; static HWND g_w; static ULONGLONG g_t0;
static S env(const char *n) { char b[4096]; const DWORD k = GetEnvironmentVariableA(n, b, sizeof b); return S(b, k < sizeof b ? k : 0); }
static S native(S p) { if (p.size() > 2 && p[0] == '/' && p[2] == '/') p = S(1, p[1]) + ":" + p.substr(2); return p; }
static void join() {
    const S dir = native(env("IOSRUN_DEVICE")); FILE *f = fopen((dir + "/boot").c_str(), "r"); if (!f) return; char name[300]; unsigned long long a, s, i, n; const bool ok = fscanf(f, "%299s %llu %llu %llu %llu", name, &a, &s, &i, &n) == 5; fclose(f);
    if (ok && os_region_open(name, a, 16ull << 30, true)) { g_shared = a; g_off_screen = s; g_off_input = i; g_joined = true; }
}
static Screen *screen() { if (!g_joined) return nullptr; Screen *s = *(Screen **)(g_shared + g_off_screen); return s && s->magic == kScreenMagic && s->seq ? s : nullptr; }
static void put(uint32_t kind, uint32_t a, uint32_t b, uint32_t fl, float x, float y) {
    Input *in = g_joined ? *(Input **)(g_shared + g_off_input) : nullptr; if (!in) return; timespec t; clock_gettime(CLOCK_MONOTONIC, &t); const uint32_t w = in->wr; in->ev[w % Input::N] = {(uint64_t)t.tv_sec * 24000000ull + t.tv_nsec * 24ull / 1000, kind, a, b, fl, x, y}; __atomic_store_n(&in->wr, w + 1, 5); os_wake(&in->wr);
}
static void save(const Screen *s) {
    const uint32_t n = s->stride * s->h; BITMAPFILEHEADER h{0x4d42, 54 + n, 0, 0, 54}; BITMAPINFOHEADER i{sizeof i, (LONG)s->stride / 4, -(LONG)s->h, 1, 32, BI_RGB, n, 0, 0, 0, 0}; const S t = g_picture + ".new"; FILE *f = fopen(t.c_str(), "wb"); if (!f) return;
    fwrite(&h, 1, 14, f); fwrite(&i, 1, 40, f); fwrite((void *)s->px[s->slot], 1, n, f); fclose(f); MoveFileExA(t.c_str(), g_picture.c_str(), MOVEFILE_REPLACE_EXISTING);
}
static void paint(HWND w) {
    PAINTSTRUCT p; const HDC d = BeginPaint(w, &p); RECT r; GetClientRect(w, &r); const Screen *s = screen();
    if (s) { BITMAPINFO i{}; i.bmiHeader = {sizeof(BITMAPINFOHEADER), (LONG)s->stride / 4, -(LONG)s->h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; SetStretchBltMode(d, HALFTONE); SetBrushOrgEx(d, 0, 0, nullptr); StretchDIBits(d, 0, 0, r.right, r.bottom, 0, 0, s->w, s->h, (void *)s->px[s->slot], &i, DIB_RGB_COLORS, SRCCOPY); }
    else { FillRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); SetTextColor(d, 0xc0c0c0); SetBkMode(d, TRANSPARENT); DrawTextA(d, "iOS is starting", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); } EndPaint(w, &p);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    static bool down; static int edge; auto finger = [&](uint32_t phase) { RECT r; GetClientRect(w, &r); auto unit = [](float v) { return v < 0 ? 0 : v > 0.9999f ? 0.9999f : v; }; const float x = unit((float)GET_X_LPARAM(b) / r.right), y = unit((float)GET_Y_LPARAM(b) / r.bottom); if (!phase) edge = y > 0.965 ? 2 : y < 0.02 ? 1 : x < 0.02 ? 8 : x > 0.98 ? 4 : 0; put(1, phase, 0, edge, x, y); };
    switch (m) { case WM_PAINT: paint(w); return 0; case WM_ERASEBKGND: return 1; case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_LBUTTONDOWN: SetCapture(w); down = true; finger(0); return 0; case WM_MOUSEMOVE: if (down) finger(1); return 0; case WM_LBUTTONUP: if (down) { down = false; finger(2); ReleaseCapture(); } return 0;
    case WM_KEYDOWN: if (a == VK_HOME && !(b >> 30 & 1)) put(2, 12 << 16 | 0x40, 1, 0, 0, 0); return 0; case WM_KEYUP: if (a == VK_HOME) put(2, 12 << 16 | 0x40, 0, 0, 0, 0); return 0;
    case WM_TIMER: { if (!g_joined) join(); const Screen *s = screen(); if (s && s->seq != g_seen) { g_seen = s->seq; g_frames++; InvalidateRect(w, nullptr, FALSE); } static ULONGLONG at; const ULONGLONG t = GetTickCount64(); if (t - at > 2000) { at = t; char c[120]; snprintf(c, sizeof c, "iPhone - %llu s, %llu pictures", (t - g_t0) / 1000, (unsigned long long)g_seen); SetWindowTextA(w, c); if (s && !g_picture.empty()) save(s); } return 0; } }
    return DefWindowProcA(w, m, a, b);
}
int main(int c, char **v) {
    const int seconds = c > 1 ? atoi(v[1]) : 0; if (c > 2) g_picture = v[2]; g_t0 = GetTickCount64(); SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); DeleteFileA((native(env("IOSRUN_DEVICE")) + "/boot").c_str());
    char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, sizeof me); *strrchr(me, '\\') = 0; S line = "\"" + S(me) + "\\iosrun.exe\" /sbin/launchd"; STARTUPINFOA si{sizeof si}; PROCESS_INFORMATION pi;
    const HANDLE job = CreateJobObjectA(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION x{}; x.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &x, sizeof x);
    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) { fprintf(stderr, "window: iosrun.exe does not start: Windows error %lu\n", GetLastError()); return 1; } AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); g_phone = pi.hProcess;
    WNDCLASSA k{}; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleA(nullptr); k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.lpszClassName = "ios-native"; RegisterClassA(&k); const int h = GetSystemMetrics(SM_CYSCREEN) * 4 / 5, wd = h * 1179 / 2556; RECT r{0, 0, wd, h}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    g_w = CreateWindowA("ios-native", "iPhone", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 20, r.right - r.left, r.bottom - r.top, nullptr, nullptr, k.hInstance, nullptr); ShowWindow(g_w, SW_SHOWNOACTIVATE); SetTimer(g_w, 1, 15, nullptr);
    for (MSG m; GetMessageA(&m, nullptr, 0, 0) > 0;) { TranslateMessage(&m); DispatchMessageA(&m); if (seconds && GetTickCount64() - g_t0 > seconds * 1000ull) break; if (WaitForSingleObject(g_phone, 0) == WAIT_OBJECT_0) { DWORD e = 0; GetExitCodeProcess(g_phone, &e); fprintf(stderr, "window: the phone ended by itself, %lu\n", e); break; } }
    printf("%llu pictures\n", (unsigned long long)g_seen); TerminateJobObject(job, 0); return 0;
}
