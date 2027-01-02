#include <windows.h>

static BOOL fake_each(DWORD thread, WNDENUMPROC note, LPARAM found);
static BOOL fake_visible(HWND window);
static BOOL fake_minimised(HWND window);
static LONG_PTR fake_style(HWND window, int what);
static BOOL fake_setting(UINT what, UINT size, PVOID out, UINT save);
static int fake_title(HWND window, WCHAR *out, int room);

#define EnumThreadWindows fake_each
#define IsWindowVisible fake_visible
#define IsIconic fake_minimised
#undef GetWindowLongPtrW
#define GetWindowLongPtrW fake_style
#define SystemParametersInfoW fake_setting
#undef GetWindowTextW
#define GetWindowTextW fake_title
#include "glass_windows.c"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

typedef struct {
    LONG_PTR style;
    int visible, minimised;
} FakeWindow;

static const LONG_PTR FRAMED = WS_OVERLAPPEDWINDOW;
static const LONG_PTR FULL_SCREEN = 0;

static struct {
    FakeWindow main, panel;
    BOOL animates, knows_setting;
} fake;

static BOOL fake_each(DWORD thread, WNDENUMPROC note, LPARAM found) {
    assert(thread == GetCurrentThreadId());
    return note((HWND)&fake.panel, found) && note((HWND)&fake.main, found);
}

static BOOL fake_visible(HWND window) { return ((FakeWindow *)window)->visible; }
static BOOL fake_minimised(HWND window) { return ((FakeWindow *)window)->minimised; }

static LONG_PTR fake_style(HWND window, int what) {
    assert(what == GWL_STYLE);
    return ((FakeWindow *)window)->style;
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
    fake.main = main;
    fake.panel = (FakeWindow){ .style = (LONG_PTR)WS_POPUP, .visible = panel };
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

static int times_set;
static uint32_t last_count;
uint32_t blood_win_set_titlebar(void *window, float height, uint32_t flags, const float *patches, uint32_t count) {
    assert(window == &fake.main && height == 56.f && !flags && (!count || patches[2] == 30.f));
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
    the_main_window_is_seen_framed_and_in_full_screen();
    a_minimised_window_is_not_seen();
    a_floating_panel_alone_is_not_the_main_window();
    calm_follows_the_animation_setting();
    the_title_bar_is_set_only_when_it_changes();
    return 0;
}
