#include <stdatomic.h>
#include <windows.h>

#pragma comment(linker, "/subsystem:windows /entry:mainCRTStartup")

static _Atomic DWORD window_thread;

static BOOL CALLBACK note_open_window(HWND window, LPARAM found) {
    if (!IsWindowVisible(window) || IsIconic(window)) return TRUE;
    *(int *)found = 1;
    return FALSE;
}

static BOOL CALLBACK note_open_main_window(HWND window, LPARAM found) {
    int floats = (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP) != 0;
    return floats ? TRUE : note_open_window(window, found);
}

static int finds(WNDENUMPROC note) {
    DWORD thread = atomic_load(&window_thread);
    int found = !thread;
    if (thread) EnumThreadWindows(thread, note, (LPARAM)&found);
    return found;
}

void bym_glass_settle(void) { atomic_store(&window_thread, GetCurrentThreadId()); }

void bym_glass_keep_title_bar(void) {}

int bym_glass_seen(void) { return finds(note_open_window); }

int bym_glass_main_seen(void) { return finds(note_open_main_window); }

int bym_glass_calm(void) {
    BOOL animates = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animates, 0) && !animates;
}

#include <stdint.h>
#include <math.h>
#include <string.h>

typedef struct { float x, y, w, h; } Frame;
typedef struct { float px, py; uint32_t held; Frame frame, area; } FloatFacts;

typedef struct { HWND main, panel; } Panes;

static BOOL CALLBACK collect(HWND w, LPARAM data) {
    Panes *p = (Panes *)data;
    WCHAR title[64];
    if (!GetWindowTextW(w, title, 64)) return TRUE;
    if (!lstrcmpW(title, L"BloodyTube")) p->main = w;
    if (!lstrcmpW(title, L"Picture in picture")) p->panel = w;
    return TRUE;
}

static Panes windows(void) {
    Panes p = {0};
    EnumThreadWindows(GetCurrentThreadId(), collect, (LPARAM)&p);
    return p;
}

void bym_glass_look_again(void) {}

// From the UI toolkit, which draws the caption buttons and answers the hit tests.
uint32_t blood_win_set_titlebar(void *window, float height, uint32_t flags, const float *patches, uint32_t count);

enum { PATCHES = 8 };
typedef struct { float deep; uint32_t count; float patches[PATCHES][4]; } TitleBar;
static TitleBar wanted, set;

void bym_glass_title_patch(float x, float y, float w, float h) {
    if (wanted.count == PATCHES) return;
    float *p = wanted.patches[wanted.count++];
    p[0] = x, p[1] = y, p[2] = w, p[3] = h;
}

void bym_glass_title_bar(float deep) {
    wanted.deep = deep;
    HWND window = memcmp(&wanted, &set, sizeof set) ? windows().main : NULL;
    if (window && blood_win_set_titlebar(window, deep, 0, wanted.patches[0], wanted.count)) set = wanted;
    memset(&wanted, 0, sizeof wanted);
}

void bym_glass_float_dress(void) {
    HWND panel = windows().panel;
    if (panel) SetWindowPos(panel, HWND_TOPMOST, 0,0,0,0, SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
}

static Frame frame(RECT r, float scale) {
    return (Frame){r.left/scale, r.top/scale, (r.right-r.left)/scale, (r.bottom-r.top)/scale};
}

int bym_glass_float_look(FloatFacts *out) {
    HWND panel = windows().panel;
    RECT rect;
    POINT point;
    MONITORINFO m = { .cbSize = sizeof m };
    if (!panel || !out || !GetWindowRect(panel,&rect) || !GetCursorPos(&point) ||
        !GetMonitorInfoW(MonitorFromWindow(panel,MONITOR_DEFAULTTONEAREST),&m)) return 0;
    float scale = GetDpiForWindow(panel) / 96.f;
    if (!scale) return 0;
    *out = (FloatFacts){point.x/scale,point.y/scale,!!(GetAsyncKeyState(VK_LBUTTON)&0x8000),
                        frame(rect,scale),frame(m.rcWork,scale)};
    return 1;
}

void bym_glass_float_place(float x, float y, float w, float h) {
    HWND panel = windows().panel;
    if (!panel) return;
    float scale = GetDpiForWindow(panel) / 96.f;
    if (scale) SetWindowPos(panel, HWND_TOPMOST, lroundf(x*scale), lroundf(y*scale),
                            lroundf(w*scale), lroundf(h*scale), SWP_NOACTIVATE);
}

void bym_glass_float_home(void) {
    HWND w = windows().main;
    if (!w) return;
    if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
    SetForegroundWindow(w);
}
