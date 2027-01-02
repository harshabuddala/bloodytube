// The buttons under the taskbar's preview of the window, and the progress on its taskbar button.
#define COBJMACROS
#include "taskbar_windows.h"

#include <commctrl.h>
#include <shobjidl.h>

enum { PREV, PLAY, NEXT, BUTTONS, PAUSE = BUTTONS, ICONS };
enum { FIRST_ID = 0xB10, HOOK_ID = 2, TICK_ID = 0xB10, TICK_MS = 1000, STEPS = 1000 };

static const WCHAR GLYPHS[ICONS] = { 0xE892, 0xE768, 0xE893, 0xE769 };
static const WCHAR *const TIPS[ICONS] = { L"Previous", L"Play", L"Next", L"Pause" };
static const CLSID ID_TASKBAR = {0x56fdf344, 0xfd6d, 0x11d0, {0x95, 0x8a, 0x00, 0x60, 0x97, 0xc9, 0xa0, 0x90}};
static const IID ID_TASKBAR3 = {0xea1afb91, 0x9e28, 0x4b86, {0x90, 0xe9, 0x9e, 0x9f, 0x8a, 0x5e, 0xef, 0xaf}};

static ITaskbarList3 *bar;
static HWND owner;
static UINT button_made;
static HICON icons[ICONS];
static COLORREF ink = CLR_INVALID;
static BymNowFacts now;
static ULONGLONG now_at;

static COLORREF wanted_ink(void) {
    DWORD light = 0, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme",
                 RRF_RT_REG_DWORD, NULL, &light, &size);
    return light ? RGB(0, 0, 0) : RGB(255, 255, 255);
}

// The glyph is drawn white on black, so its brightness is its cover.
static HICON icon_of(WCHAR glyph, int side, COLORREF color) {
    BITMAPINFO how = { .bmiHeader = { sizeof how.bmiHeader, side, -side, 1, 32, BI_RGB, 0, 0, 0, 0, 0 } };
    DWORD *pixels = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP face = CreateDIBSection(dc, &how, DIB_RGB_COLORS, (void **)&pixels, NULL, 0), mask = CreateBitmap(side, side, 1, 1, NULL);
    HFONT font = CreateFontW(-side, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe MDL2 Assets");
    HICON made = NULL;
    if (face && mask && font) {
        HGDIOBJ old_face = SelectObject(dc, face), old_font = SelectObject(dc, font);
        RECT all = { 0, 0, side, side };
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, &glyph, 1, &all, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        GdiFlush();
        for (int i = 0; i < side * side; i++) pixels[i] = (pixels[i] & 0xFF) << 24 | (color & 0xFFFFFF);
        SelectObject(dc, old_face);
        SelectObject(dc, old_font);
        made = CreateIconIndirect(&(ICONINFO){ .fIcon = TRUE, .hbmMask = mask, .hbmColor = face });
    }
    DeleteObject(font);
    DeleteObject(mask);
    DeleteObject(face);
    DeleteDC(dc);
    return made;
}

static void drop_icons(void) {
    for (int i = 0; i < ICONS; i++) if (icons[i]) DestroyIcon(icons[i]);
    memset(icons, 0, sizeof icons);
}

static void ready_icons(void) {
    COLORREF color = wanted_ink();
    if (color == ink && icons[0]) return;
    drop_icons();
    ink = color;
    int side = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(owner));
    for (int i = 0; i < ICONS; i++) icons[i] = icon_of(GLYPHS[i], side, color);
}

static void show_buttons(int first) {
    static const uint32_t needs[BUTTONS] = { BYM_CAN_PREV, BYM_CAN_PLAY, BYM_CAN_NEXT };
    THUMBBUTTON buttons[BUTTONS] = {0};
    ready_icons();
    for (int i = 0; i < BUTTONS; i++) {
        int look = i == PLAY && now.state != BYM_NOW_PAUSED ? PAUSE : i;
        buttons[i] = (THUMBBUTTON){ .dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS, .iId = (UINT)(FIRST_ID + i), .hIcon = icons[look] };
        buttons[i].dwFlags = now.state == BYM_NOW_STOPPED ? THBF_HIDDEN : now.allows & needs[i] ? THBF_ENABLED : THBF_DISABLED;
        lstrcpynW(buttons[i].szTip, TIPS[look], ARRAYSIZE(buttons[i].szTip));
    }
    if (first) ITaskbarList3_ThumbBarAddButtons(bar, owner, BUTTONS, buttons);
    else ITaskbarList3_ThumbBarUpdateButtons(bar, owner, BUTTONS, buttons);
}

static uint64_t steps_at(ULONGLONG at) {
    uint64_t pos = now.pos_ms + (now.state == BYM_NOW_PLAYING ? (at - now_at) * now.speed / 100 : 0);
    return pos < now.dur_ms ? pos * STEPS / now.dur_ms : STEPS;
}

static void show_progress(void) {
    int known = now.state != BYM_NOW_STOPPED && now.dur_ms && !(now.allows & BYM_ON_AIR);
    if (known) ITaskbarList3_SetProgressValue(bar, owner, steps_at(GetTickCount64()), STEPS);
    ITaskbarList3_SetProgressState(bar, owner, !known ? TBPF_NOPROGRESS : now.state == BYM_NOW_PAUSED ? TBPF_PAUSED : TBPF_NORMAL);
    if (known && now.state == BYM_NOW_PLAYING) SetTimer(owner, TICK_ID, TICK_MS, NULL);
    else KillTimer(owner, TICK_ID);
}

static void press(int button) {
    if (button == PREV) bym_now_press(BYM_ORDER_PREV, BYM_CAN_PREV, 0);
    if (button == PLAY) bym_now_press(BYM_ORDER_TOGGLE, BYM_CAN_PLAY, 0);
    if (button == NEXT) bym_now_press(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0);
}

static LRESULT CALLBACK heed_taskbar(HWND window, UINT what, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    (void)data;
    if (what == WM_NCDESTROY) {
        RemoveWindowSubclass(window, heed_taskbar, id);
        owner = NULL;
    } else if (bar && what == button_made) {
        show_buttons(1);
        show_progress();
    } else if (bar && what == WM_TIMER && w == TICK_ID) {
        show_progress();
        return 0;
    } else if (what == WM_COMMAND && HIWORD(w) == THBN_CLICKED && LOWORD(w) >= FIRST_ID && LOWORD(w) < FIRST_ID + BUTTONS) {
        press(LOWORD(w) - FIRST_ID);
        return 0;
    }
    return DefSubclassProc(window, what, w, l);
}

static int attach(HWND window) {
    if (!bar && (FAILED(CoCreateInstance(&ID_TASKBAR, NULL, CLSCTX_INPROC_SERVER, &ID_TASKBAR3, (void **)&bar)) || FAILED(ITaskbarList3_HrInit(bar)))) {
        if (bar) ITaskbarList3_Release(bar);
        bar = NULL;
        return 0;
    }
    button_made = RegisterWindowMessageW(L"TaskbarButtonCreated");
    if (!SetWindowSubclass(window, heed_taskbar, HOOK_ID, 0)) return 0;
    owner = window;
    return 1;
}

void bym_taskbar_show(HWND window, const BymNowFacts *facts) {
    int first = window != owner;
    if (!window || (first && !attach(window))) return;
    now = *facts;
    now_at = GetTickCount64();
    show_buttons(first);
    show_progress();
}

void bym_taskbar_close(void) {
    if (owner) {
        now = (BymNowFacts){0};
        show_progress();
        RemoveWindowSubclass(owner, heed_taskbar, HOOK_ID);
    }
    if (bar) ITaskbarList3_Release(bar);
    drop_icons();
    bar = NULL, owner = NULL;
}
