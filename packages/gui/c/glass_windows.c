#include <stdatomic.h>
#include <windows.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <wtsapi32.h>

#include "bell.h"

#pragma comment(linker, "/subsystem:windows /entry:mainCRTStartup")

static _Atomic DWORD window_thread;

enum { LOOK_MS = 250, EDGE = 2, IDLE_MS = 30000 };

static int locked;
static UINT_PTR watch;
static struct { HWND window; ULONGLONG at; int covered; } looks[2];

static int is_cloaked(HWND window) {
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && (cloaked & ~(DWORD)DWM_CLOAKED_APP);
}

static RECT frame_of(HWND window) {
    RECT r = {0};
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) SetRectEmpty(&r);
    return r;
}

typedef struct { HWND window; HRGN left; } Cover;

// Takes away what the windows above hide. One that may be seen through hides nothing.
static BOOL CALLBACK take_away(HWND above, LPARAM data) {
    Cover *c = (Cover *)data;
    if (above == c->window) return FALSE;
    RECT box;
    LONG_PTR clear = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP;
    if (!IsWindowVisible(above) || IsIconic(above) || (GetWindowLongPtrW(above, GWL_EXSTYLE) & clear) ||
        GetWindowRgnBox(above, &box) != ERROR || is_cloaked(above)) return TRUE;
    RECT r = frame_of(above);
    HRGN hidden = CreateRectRgnIndirect(&r);
    int shape = CombineRgn(c->left, c->left, hidden, RGN_DIFF);
    DeleteObject(hidden);
    return shape != NULLREGION;
}

static int is_covered(HWND window) {
    if (locked || is_cloaked(window)) return 1;
    int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    RECT seen, r = frame_of(window);
    RECT screens = { x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN) };
    InflateRect(&r, -EDGE, -EDGE);
    if (!IntersectRect(&seen, &r, &screens)) return 0;
    Cover c = { window, CreateRectRgnIndirect(&seen) };
    EnumWindows(take_away, (LPARAM)&c);
    int covered = GetRgnBox(c.left, &r) == NULLREGION;
    DeleteObject(c.left);
    return covered;
}

// Nothing tells a window that it was uncovered, and the app sleeps once it has stopped the video.
static void CALLBACK look_again(HWND none, UINT what, UINT_PTR id, DWORD now) {
    (void)none, (void)what, (void)now;
    for (int i = 0; i < 2; i++)
        if (looks[i].covered && (!IsWindow(looks[i].window) || !is_covered(looks[i].window))) {
            looks[i].at = 0;
            KillTimer(NULL, id);
            watch = 0;
            bym_bell_ring(-1);
            return;
        }
}

static int covered_lately(HWND window, int floats) {
    ULONGLONG now = GetTickCount64();
    if (looks[floats].window != window || now - looks[floats].at >= LOOK_MS) {
        looks[floats].window = window;
        looks[floats].at = now;
        looks[floats].covered = is_covered(window);
    }
    if (looks[floats].covered && !watch) watch = SetTimer(NULL, 0, LOOK_MS * 2, look_again);
    return looks[floats].covered;
}

static BOOL CALLBACK note_open_window(HWND window, LPARAM found) {
    if (!IsWindowVisible(window) || IsIconic(window)) return TRUE;
    if (covered_lately(window, (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP) != 0)) return TRUE;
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

// The installer gives its shortcut the same name, so Windows knows the two as one app.
void bym_glass_settle(void) {
    SetCurrentProcessExplicitAppUserModelID(L"local.bloodytube.app");
    atomic_store(&window_thread, GetCurrentThreadId());
}

void bym_glass_keep_title_bar(void) {}

int bym_glass_seen(void) { return finds(note_open_window); }

// Whether the app is in front of someone who touched the PC lately.
int bym_glass_in_use(void) {
    LASTINPUTINFO last = { .cbSize = sizeof last };
    HWND front = GetForegroundWindow();
    DWORD thread = atomic_load(&window_thread);
    if (!thread) return 1;
    return front && GetWindowThreadProcessId(front, NULL) == thread && GetLastInputInfo(&last) && GetTickCount() - last.dwTime < IDLE_MS;
}

int bym_glass_main_seen(void) { return finds(note_open_main_window); }

int bym_glass_calm(void) {
    BOOL animates = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animates, 0) && !animates;
}

#include <commctrl.h>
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

void *bym_glass_main_window(void) { return windows().main; }

void bym_glass_look_again(void) {}

typedef struct { int32_t left, top, right, bottom; uint32_t full; } Place;
static Place last_place;

// A window in full screen has no frame, and keeps the place it had before.
static void note_place(HWND window) {
    WINDOWPLACEMENT p = { .length = sizeof p };
    if (!(GetWindowLongPtrW(window, GWL_STYLE) & WS_CAPTION) || !GetWindowPlacement(window, &p)) return;
    int full = p.showCmd == SW_SHOWMAXIMIZED || (p.showCmd == SW_SHOWMINIMIZED && (p.flags & WPF_RESTORETOMAXIMIZED));
    RECT r = p.rcNormalPosition;
    last_place = (Place){ r.left, r.top, r.right, r.bottom, (uint32_t)full };
}

int bym_glass_place(Place *out) {
    *out = last_place;
    return last_place.right > last_place.left;
}

static Place wanted_place;
static HHOOK opening;

// A place whose top edge is on no screen, such as one on a screen since unplugged, is left alone.
static void put_place(HWND window, const Place *to) {
    RECT top = { to->left, to->top, to->right, to->top + 32 };
    if (!MonitorFromRect(&top, MONITOR_DEFAULTTONULL)) return;
    WINDOWPLACEMENT p = { .length = sizeof p, .showCmd = to->full ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL,
                          .rcNormalPosition = { to->left, to->top, to->right, to->bottom } };
    SetWindowPlacement(window, &p);
}

// The toolkit activates its window before the first frame shows it, so a move here is not seen.
static LRESULT CALLBACK heed_opening(int what, WPARAM w, LPARAM l) {
    if (what != HCBT_ACTIVATE || (HWND)w != windows().main) return CallNextHookEx(NULL, what, w, l);
    UnhookWindowsHookEx(opening);
    opening = NULL;
    put_place((HWND)w, &wanted_place);
    return 0;
}

void bym_glass_open_at(const Place *to) {
    wanted_place = *to;
    if (!opening) opening = SetWindowsHookExW(WH_CBT, heed_opening, NULL, GetCurrentThreadId());
}

static int turns;

// What the UI toolkit leaves out. Windows makes a browser command of a mouse's back and forward
// buttons, and a wheel with Ctrl held of a pinch.
static LRESULT CALLBACK heed(HWND window, UINT what, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    (void)data;
    if (what == WM_DESTROY || (what == WM_STYLECHANGING && (int)w == GWL_STYLE)) note_place(window);
    if (what == WM_NCDESTROY) {
        WTSUnRegisterSessionNotification(window);
        RemoveWindowSubclass(window, heed, id);
    }
    if (what == WM_WTSSESSION_CHANGE && (w == WTS_SESSION_LOCK || w == WTS_SESSION_UNLOCK)) {
        locked = w == WTS_SESSION_LOCK;
        looks[0].at = looks[1].at = 0;
        bym_bell_ring(-1);
    }
    if (what == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(w) & MK_CONTROL)) return 0;
    int command = what == WM_APPCOMMAND ? GET_APPCOMMAND_LPARAM(l) : 0;
    if (command != APPCOMMAND_BROWSER_BACKWARD && command != APPCOMMAND_BROWSER_FORWARD) return DefSubclassProc(window, what, w, l);
    turns += command == APPCOMMAND_BROWSER_FORWARD ? 1 : -1;
    bym_bell_ring(-1);
    return TRUE;
}

int bym_glass_take_turn(void) {
    int way = (turns > 0) - (turns < 0);
    turns -= way;
    return way;
}

void bym_glass_stay_lit(int on) {
    static int lit;
    if (on == lit) return;
    lit = on;
    SetThreadExecutionState(on ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
}

static int show_open_copy(void) {
    HWND window = FindWindowExW(NULL, NULL, L"BloodUiWindowClass", L"BloodyTube");
    if (!window) return 0;
    if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
    SetForegroundWindow(window);
    return 1;
}

// A copy that is still saving has no window left, so it gets a moment to finish.
int bym_glass_only_copy(void) {
    HANDLE door = CreateMutexW(NULL, FALSE, L"Local\\BloodyTube");
    if (!door) return 1;
    for (int i = 0; i < 50; i++) {
        if (WaitForSingleObject(door, 100) != WAIT_TIMEOUT) return 1;
        if (show_open_copy()) return 0;
    }
    return 0;
}

// From the UI toolkit, which draws the caption buttons and answers the hit tests.
uint32_t blood_win_set_titlebar(void *window, float height, uint32_t flags, const float *patches, uint32_t count);

enum { PATCHES = 8, GIVE_US_F11 = 4 };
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
    if (window && blood_win_set_titlebar(window, deep, GIVE_US_F11, wanted.patches[0], wanted.count)) {
        set = wanted;
        DWORD_PTR known;
        if (!GetWindowSubclass(window, heed, 1, &known)) WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION);
        SetWindowSubclass(window, heed, 1, 0);
    }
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
