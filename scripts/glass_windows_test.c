#include <windows.h>
#include <dwmapi.h>

static BOOL fake_each(DWORD thread, WNDENUMPROC note, LPARAM found);
static BOOL fake_visible(HWND window);
static BOOL fake_minimised(HWND window);
static LONG_PTR fake_style(HWND window, int what);
static BOOL fake_setting(UINT what, UINT size, PVOID out, UINT save);
static int fake_title(HWND window, WCHAR *out, int room);
static HWND fake_find(HWND parent, HWND after, const WCHAR *class_name, const WCHAR *title);
static HANDLE fake_door(void *security, BOOL owned, const WCHAR *name);
static BOOL fake_front(HWND window);
static BOOL fake_every(WNDENUMPROC note, LPARAM data);
static HWND fake_foreground(void);
static DWORD fake_thread(HWND window, DWORD *process);
static BOOL fake_input(LASTINPUTINFO *out);
static HRESULT fake_look(HWND window, DWORD what, void *out, DWORD size);

#define EnumThreadWindows fake_each
#define IsWindowVisible fake_visible
#define IsIconic fake_minimised
#undef GetWindowLongPtrW
#define GetWindowLongPtrW fake_style
#define SystemParametersInfoW fake_setting
#undef GetWindowTextW
#define GetWindowTextW fake_title
#undef FindWindowExW
#define FindWindowExW fake_find
#undef CreateMutexW
#define CreateMutexW fake_door
#define SetForegroundWindow fake_front
#define EnumWindows fake_every
#define GetForegroundWindow fake_foreground
#define GetWindowThreadProcessId fake_thread
#define GetLastInputInfo fake_input
#define DwmGetWindowAttribute fake_look
#include "glass_windows.c"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

typedef struct {
    LONG_PTR style;
    int visible, minimised;
    DWORD cloaked;
    LONG_PTR ex_style;
    RECT frame;
} FakeWindow;

static const LONG_PTR FRAMED = WS_OVERLAPPEDWINDOW;
static const LONG_PTR FULL_SCREEN = 0;

static struct {
    FakeWindow main, panel, above[2];
    BOOL animates, knows_setting;
} fake;

static BOOL fake_each(DWORD thread, WNDENUMPROC note, LPARAM found) {
    assert(thread == GetCurrentThreadId());
    return note((HWND)&fake.panel, found) && note((HWND)&fake.main, found);
}

static BOOL fake_visible(HWND window) { return ((FakeWindow *)window)->visible; }
static BOOL fake_minimised(HWND window) { return ((FakeWindow *)window)->minimised; }

static LONG_PTR fake_style(HWND window, int what) {
    if (what == GWL_EXSTYLE) return ((FakeWindow *)window)->ex_style;
    assert(what == GWL_STYLE);
    if (window != (HWND)&fake.main && window != (HWND)&fake.panel) return GetWindowLongW(window, what);
    return ((FakeWindow *)window)->style;
}

static BOOL fake_every(WNDENUMPROC note, LPARAM data) {
    for (int i = 0; i < 2; i++) if (!note((HWND)&fake.above[i], data)) return FALSE;
    return note((HWND)&fake.panel, data) && note((HWND)&fake.main, data);
}

static HRESULT fake_look(HWND window, DWORD what, void *out, DWORD size) {
    FakeWindow *w = (FakeWindow *)window;
    memcpy(out, what == DWMWA_CLOAKED ? (void *)&w->cloaked : (void *)&w->frame, size);
    return S_OK;
}

static BOOL fake_setting(UINT what, UINT size, PVOID out, UINT save) {
    (void)size, (void)save;
    assert(what == SPI_GETCLIENTAREAANIMATION);
    *(BOOL *)out = fake.animates;
    return fake.knows_setting;
}

static int fake_title(HWND window, WCHAR *out, int room) {
    lstrcpynW(out, window == (HWND)&fake.main ? L"BloodyTube" : L"Picture in picture", room);
    return 1;
}

static void show(FakeWindow main, int panel) {
    memset(&fake.above, 0, sizeof fake.above);
    fake.main = main;
    fake.main.frame = (RECT){ 0, 0, 600, 400 };
    fake.panel = (FakeWindow){ .style = (LONG_PTR)WS_POPUP, .visible = panel, .ex_style = WS_EX_LAYERED, .frame = { 10, 10, 200, 100 } };
    memset(looks, 0, sizeof looks);
}

static HWND front;
static DWORD idle_ms;
static HWND fake_foreground(void) { return front; }
static DWORD fake_thread(HWND window, DWORD *process) { (void)process; return window == (HWND)&fake.main ? GetCurrentThreadId() : 1; }
static BOOL fake_input(LASTINPUTINFO *out) { out->dwTime = GetTickCount() - idle_ms; return TRUE; }

static void it_is_in_use_only_in_front_and_touched_lately(void) {
    front = (HWND)&fake.main;
    assert(bym_glass_in_use());
    idle_ms = IDLE_MS + 1000;
    assert(!bym_glass_in_use());
    idle_ms = 0, front = (HWND)&fake.above[0];
    assert(!bym_glass_in_use());
}

static void counts_as_seen_before_it_opens(void) {
    assert(bym_glass_seen() && bym_glass_main_seen());
}

static void the_main_window_is_seen_framed_and_in_full_screen(void) {
    show((FakeWindow){ .style = FRAMED, .visible = 1 }, 0);
    assert(bym_glass_seen() && bym_glass_main_seen());
    show((FakeWindow){ .style = FULL_SCREEN, .visible = 1 }, 0);
    assert(bym_glass_seen() && bym_glass_main_seen());
}

static void a_minimised_window_is_not_seen(void) {
    show((FakeWindow){ .style = FRAMED, .visible = 1, .minimised = 1 }, 0);
    assert(!bym_glass_seen() && !bym_glass_main_seen());
}

static void a_floating_panel_alone_is_not_the_main_window(void) {
    show((FakeWindow){ .style = FRAMED, .visible = 1, .minimised = 1 }, 1);
    assert(bym_glass_seen() && !bym_glass_main_seen());
}

static int rings;

static int sees(void) {
    looks[0].at = 0;
    return bym_glass_main_seen();
}

static void a_covered_window_is_not_seen_until_part_of_it_shows(void) {
    show((FakeWindow){ .style = FRAMED, .visible = 1 }, 0);
    fake.above[0] = (FakeWindow){ .visible = 1, .frame = { 0, 0, 300, 400 } };
    assert(sees());
    fake.above[1] = (FakeWindow){ .visible = 1, .frame = { 300, 0, 600, 400 } };
    assert(!sees() && watch);
    fake.above[1].ex_style = WS_EX_LAYERED;
    assert(sees());
    fake.above[1].ex_style = 0, fake.above[1].cloaked = DWM_CLOAKED_SHELL;
    assert(sees());
    fake.above[1].cloaked = 0;
    assert(!sees());
}

static void uncovering_wakes_the_app(void) {
    int before = rings;
    looks[0].covered = 1;
    fake.above[1].visible = 0;
    fake.main.visible = 1;
    HWND real = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 9, 9, HWND_MESSAGE, NULL, NULL, NULL);
    DestroyWindow(real);
    looks[0].window = real;
    look_again(NULL, WM_TIMER, watch, 0);
    assert(rings == before + 1 && !watch && sees());
}

static void another_desktop_or_a_locked_pc_hides_it(void) {
    show((FakeWindow){ .style = FRAMED, .visible = 1, .cloaked = DWM_CLOAKED_SHELL }, 0);
    assert(!sees());
    fake.main.cloaked = DWM_CLOAKED_APP;
    assert(sees());
    heed(NULL, WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK, 0, 1, 0);
    assert(!bym_glass_main_seen());
    heed(NULL, WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK, 0, 1, 0);
    assert(bym_glass_main_seen());
    rings = 0;
}

static int times_set;
static uint32_t last_count;
uint32_t blood_win_set_titlebar(void *window, float height, uint32_t flags, const float *patches, uint32_t count) {
    assert(window == &fake.main && height == 56.f && flags == 4 && (!count || patches[2] == 30.f));
    times_set++;
    last_count = count;
    return 1;
}

static void the_title_bar_is_set_only_when_it_changes(void) {
    for (int i = 0; i < 3; i++) {
        bym_glass_title_patch(10.f, 0.f, 30.f, 20.f);
        bym_glass_title_bar(56.f);
    }
    assert(times_set == 1 && last_count == 1);
    bym_glass_title_bar(56.f);
    assert(times_set == 2 && last_count == 0);
}

void bym_bell_ring(int32_t write_end) { (void)write_end; rings++; }

static LRESULT tell(UINT what, WPARAM w, LPARAM l) { return heed(NULL, what, w, l, 1, 0); }

static void back_and_forward_buttons_turn_pages(void) {
    assert(tell(WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_BROWSER_BACKWARD | FAPPCOMMAND_MOUSE)));
    assert(rings == 1 && bym_glass_take_turn() == -1 && !bym_glass_take_turn());
    assert(tell(WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_BROWSER_FORWARD | FAPPCOMMAND_MOUSE)));
    assert(rings == 2 && bym_glass_take_turn() == 1 && !bym_glass_take_turn());
}

static int passed_on;
static LRESULT CALLBACK count_wheels(HWND window, UINT what, WPARAM w, LPARAM l) {
    passed_on += what == WM_MOUSEWHEEL;
    return DefWindowProcW(window, what, w, l);
}

static void a_pinch_does_not_scroll(void) {
    HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 9, 9, HWND_MESSAGE, NULL, NULL, NULL);
    SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)count_wheels);
    assert(window && SetWindowSubclass(window, heed, 1, 0));
    SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(MK_CONTROL, 30), 0);
    assert(passed_on == 0);
    SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, 30), 0);
    assert(passed_on == 1);
    DestroyWindow(window);
}

static HANDLE door, held, leave;
static HWND open_copy, fronted;
static HWND fake_find(HWND parent, HWND after, const WCHAR *class_name, const WCHAR *title) {
    (void)parent, (void)after, (void)class_name, (void)title;
    return open_copy;
}
static HANDLE fake_door(void *security, BOOL owned, const WCHAR *name) { (void)security, (void)owned, (void)name; return door; }
static BOOL fake_front(HWND window) { fronted = window; return TRUE; }

static DWORD WINAPI first_copy(void *unused) {
    (void)unused;
    assert(bym_glass_only_copy());
    SetEvent(held);
    WaitForSingleObject(leave, INFINITE);
    return 0;
}

static void a_second_copy_shows_the_first_or_waits_for_it_to_leave(void) {
    door = CreateMutexExW(NULL, NULL, 0, MUTEX_ALL_ACCESS);
    held = CreateEventW(NULL, FALSE, FALSE, NULL), leave = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE first = CreateThread(NULL, 0, first_copy, NULL, 0, NULL);
    WaitForSingleObject(held, INFINITE);
    open_copy = (HWND)&fake.main;
    assert(!bym_glass_only_copy() && fronted == open_copy);
    open_copy = NULL;
    SetEvent(leave);
    assert(bym_glass_only_copy());
    WaitForSingleObject(first, INFINITE);
}

static void the_place_is_kept_from_before_full_screen(void) {
    Place seen;
    assert(!bym_glass_place(&seen));
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW, 50, 60, 700, 500, NULL, NULL, NULL, NULL);
    assert(window && SetWindowSubclass(window, heed, 1, 0));
    SetWindowLongW(window, GWL_STYLE, 0);
    SetWindowPos(window, NULL, 0, 0, 1200, 900, SWP_NOZORDER | SWP_NOACTIVATE);
    DestroyWindow(window);
    assert(bym_glass_place(&seen) && seen.right - seen.left == 700 && seen.bottom - seen.top == 500 && !seen.full);
}

static void the_screen_stays_on_only_while_asked(void) {
    bym_glass_stay_lit(1);
    assert(SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED) & ES_DISPLAY_REQUIRED);
    bym_glass_stay_lit(0);
    assert(!(SetThreadExecutionState(ES_CONTINUOUS) & ES_DISPLAY_REQUIRED));
}

static void calm_follows_the_animation_setting(void) {
    fake.knows_setting = TRUE;
    assert(bym_glass_calm());
    fake.animates = TRUE;
    assert(!bym_glass_calm());
    fake.knows_setting = FALSE;
    fake.animates = FALSE;
    assert(!bym_glass_calm());
}

int main(void) {
    _set_error_mode(_OUT_TO_STDERR);
    counts_as_seen_before_it_opens();
    bym_glass_settle();
    it_is_in_use_only_in_front_and_touched_lately();
    the_main_window_is_seen_framed_and_in_full_screen();
    a_minimised_window_is_not_seen();
    a_floating_panel_alone_is_not_the_main_window();
    a_covered_window_is_not_seen_until_part_of_it_shows();
    uncovering_wakes_the_app();
    another_desktop_or_a_locked_pc_hides_it();
    calm_follows_the_animation_setting();
    the_title_bar_is_set_only_when_it_changes();
    the_place_is_kept_from_before_full_screen();
    back_and_forward_buttons_turn_pages();
    a_pinch_does_not_scroll();
    the_screen_stays_on_only_while_asked();
    a_second_copy_shows_the_first_or_waits_for_it_to_leave();
    return 0;
}
