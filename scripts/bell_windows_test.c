#include "bell_windows.c"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

#define WINDOW 77u

static struct {
    uint64_t window;
    int posts;
} fake;

uint64_t blood_ui_post_event(uint64_t host, uint64_t kind, uint64_t mods, int64_t a, int64_t b) {
    (void)mods, (void)a, (void)b;
    assert(kind == BYM_RING_EVENT);
    fake.window = host;
    fake.posts++;
    return 1;
}

static void a_ring_before_the_window_opens_is_kept(void) {
    bym_bell_ring(-1);
    assert(fake.posts == 0 && bym_bell_rung());
    bym_bell_hang(WINDOW);
    assert(bym_bell_rung());
    bym_bell_hush(-1);
    assert(!bym_bell_rung());
}

static void many_rings_wake_the_window_once(void) {
    for (int i = 0; i < 5; i++) bym_bell_ring(-1);
    assert(fake.posts == 1 && fake.window == WINDOW && bym_bell_rung());
}

static void a_ring_after_the_hush_wakes_it_again(void) {
    bym_bell_hush(-1);
    bym_bell_ring(-1);
    assert(fake.posts == 2);
}

int main(void) {
    _set_error_mode(_OUT_TO_STDERR);
    BymWake wake = { .read = 0, .write = 0 };
    bym_bell_open(&wake);
    assert(wake.read == -1 && wake.write == -1);
    a_ring_before_the_window_opens_is_kept();
    many_rings_wake_the_window_once();
    a_ring_after_the_hush_wakes_it_again();
    return 0;
}
