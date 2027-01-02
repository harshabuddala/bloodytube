#include "now_playing_windows.c"
#define attach attach_taskbar
#include "taskbar_windows.c"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

static int rings;
void bym_bell_ring(int32_t write_end) { (void)write_end; rings++; }
void *bym_glass_main_window(void) { return NULL; }

static void only_allowed_orders_are_taken(void) {
    BymNowOrder order;
    assert(!bym_now_press(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0));
    assert(bym_now_open(-1));
    set_allows(BYM_CAN_SEEK);
    assert(!bym_now_press(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0) && !rings);
    assert(bym_now_press(BYM_ORDER_SEEK, BYM_CAN_SEEK, 4200) && rings == 1);
    assert(bym_now_take(&order) && order.kind == BYM_ORDER_SEEK && order.pos_ms == 4200);
    assert(!bym_now_take(&order));
}

static void a_full_desk_takes_no_more(void) {
    BymNowOrder order;
    for (int i = 0; i < ORDERS_KEPT; i++) assert(bym_now_press(BYM_ORDER_SEEK, BYM_CAN_SEEK, (uint64_t)i));
    assert(!bym_now_press(BYM_ORDER_SEEK, BYM_CAN_SEEK, 99));
    for (int i = 0; i < ORDERS_KEPT; i++) assert(bym_now_take(&order) && order.pos_ms == (uint64_t)i);
}

static void showing_before_the_window_opens_does_no_harm(void) {
    bym_now_show((const uint8_t *)"a", 1, NULL, 0, NULL, 0, &(BymNowFacts){ .state = BYM_NOW_PLAYING });
    assert(!controls);
}

static void a_cover_becomes_a_bitmap_from_the_bottom_up(void) {
    const uint8_t rgba[16] = { 1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255 };
    const uint8_t want[16] = { 9, 8, 7, 255, 12, 11, 10, 255, 3, 2, 1, 255, 6, 5, 4, 255 };
    UINT size;
    uint8_t *made = bitmap_of(rgba, 2, &size);
    assert(made && size == BMP_HEAD + 16 && !memcmp(made, "BM", 2) && !memcmp(made + BMP_HEAD, want, 16));
    free(made);
    bym_now_art(rgba, 16, 2);
    assert(picture);
    bym_now_art(rgba, 15, 2);
    assert(!picture);
}

static struct { int added, updated; THUMBBUTTON buttons[BUTTONS]; ULONGLONG done; TBPFLAG state; } seen;

static HRESULT STDMETHODCALLTYPE fake_add(ITaskbarList3 *b, HWND w, UINT n, THUMBBUTTON *all) {
    (void)b, (void)w;
    assert(n == BUTTONS);
    seen.added++;
    memcpy(seen.buttons, all, sizeof seen.buttons);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE fake_update(ITaskbarList3 *b, HWND w, UINT n, THUMBBUTTON *all) {
    HRESULT done = fake_add(b, w, n, all);
    seen.added--, seen.updated++;
    return done;
}
static HRESULT STDMETHODCALLTYPE fake_value(ITaskbarList3 *b, HWND w, ULONGLONG done, ULONGLONG all) {
    (void)b, (void)w;
    assert(all == STEPS);
    seen.done = done;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE fake_state(ITaskbarList3 *b, HWND w, TBPFLAG state) { (void)b, (void)w; seen.state = state; return S_OK; }
static ULONG STDMETHODCALLTYPE fake_release(ITaskbarList3 *b) { (void)b; return 0; }

static ITaskbarList3Vtbl fake_table = { .Release = fake_release, .ThumbBarAddButtons = fake_add, .ThumbBarUpdateButtons = fake_update, .SetProgressValue = fake_value, .SetProgressState = fake_state };
static ITaskbarList3 fake_bar = { &fake_table };

static uint32_t clicked(HWND window, int button) {
    BymNowOrder order = {0};
    SendMessageW(window, WM_COMMAND, MAKEWPARAM(FIRST_ID + button, THBN_CLICKED), 0);
    return bym_now_take(&order) ? order.kind : BYM_ORDER_NONE;
}

static void the_taskbar_shows_and_steers_what_plays(void) {
    HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    BymNowFacts facts = { .pos_ms = 30000, .dur_ms = 120000, .state = BYM_NOW_PLAYING, .allows = BYM_CAN_PLAY | BYM_CAN_NEXT, .speed = 200 };
    bar = &fake_bar;
    set_allows(facts.allows);
    bym_taskbar_show(window, &facts);
    assert(seen.added == 1 && seen.state == TBPF_NORMAL && seen.done == 250);
    assert(seen.buttons[PREV].dwFlags == THBF_DISABLED && seen.buttons[NEXT].dwFlags == THBF_ENABLED && !lstrcmpW(seen.buttons[PLAY].szTip, L"Pause"));
    assert(clicked(window, PLAY) == BYM_ORDER_TOGGLE && clicked(window, NEXT) == BYM_ORDER_NEXT && clicked(window, PREV) == BYM_ORDER_NONE);
    assert(steps_at(now_at + 15000) == 500 && steps_at(now_at + 900000) == STEPS);

    facts.state = BYM_NOW_PAUSED;
    bym_taskbar_show(window, &facts);
    assert(seen.added == 1 && seen.updated == 1 && seen.state == TBPF_PAUSED && !lstrcmpW(seen.buttons[PLAY].szTip, L"Play"));
    assert(steps_at(now_at + 15000) == 250);
    SendMessageW(window, button_made, 0, 0);
    assert(seen.added == 2);

    facts.allows |= BYM_ON_AIR;
    bym_taskbar_show(window, &facts);
    assert(seen.state == TBPF_NOPROGRESS && seen.buttons[PLAY].dwFlags == THBF_ENABLED);
    bym_taskbar_show(window, &(BymNowFacts){0});
    assert(seen.state == TBPF_NOPROGRESS && seen.buttons[PLAY].dwFlags == THBF_HIDDEN);
    DestroyWindow(window);
    assert(!owner);
}

static void every_button_has_a_picture(void) {
    for (int i = 0; i < ICONS; i++) {
        ICONINFO made;
        DWORD pixels[32 * 32];
        int inked = 0;
        HICON icon = icon_of(GLYPHS[i], 32, RGB(255, 255, 255));
        assert(icon && GetIconInfo(icon, &made) && GetBitmapBits(made.hbmColor, sizeof pixels, pixels) == sizeof pixels);
        for (int p = 0; p < 32 * 32; p++) inked += pixels[p] >> 24 > 128;
        assert(inked > 40 && inked < 700);
        DeleteObject(made.hbmColor);
        DeleteObject(made.hbmMask);
        DestroyIcon(icon);
    }
}

int main(void) {
    _set_error_mode(_OUT_TO_STDERR);
    only_allowed_orders_are_taken();
    a_full_desk_takes_no_more();
    showing_before_the_window_opens_does_no_harm();
    a_cover_becomes_a_bitmap_from_the_bottom_up();
    the_taskbar_shows_and_steers_what_plays();
    every_button_has_a_picture();
    bym_now_close();
    return 0;
}
