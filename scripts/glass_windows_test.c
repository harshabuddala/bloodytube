#include <windows.h>

static BOOL fake_each(DWORD thread, WNDENUMPROC note, LPARAM found);
static BOOL fake_visible(HWND window);
static BOOL fake_minimised(HWND window);
static LONG_PTR fake_style(HWND window, int what);
static BOOL fake_setting(UINT what, UINT size, PVOID out, UINT save);

#define EnumThreadWindows fake_each
#define IsWindowVisible fake_visible
#define IsIconic fake_minimised
#undef GetWindowLongPtrW
#define GetWindowLongPtrW fake_style
#define SystemParametersInfoW fake_setting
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
    return 0;
}
