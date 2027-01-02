#include "bell.h"

#include <stdatomic.h>

#define BYM_RING_EVENT 0x4259u

extern uint64_t blood_ui_post_event(uint64_t host, uint64_t kind, uint64_t mods, int64_t a, int64_t b);

static _Atomic uint64_t bell_window;
static atomic_int bell_rung;

void bym_bell_open(BymWake *out) { *out = (BymWake){ .read = -1, .write = -1 }; }

void bym_bell_hang(uint64_t window) { atomic_store(&bell_window, window); }

void bym_bell_ring(int32_t write_end) {
    (void)write_end;
    if (atomic_exchange(&bell_rung, 1)) return;
    uint64_t window = atomic_load(&bell_window);
    if (window) blood_ui_post_event(window, BYM_RING_EVENT, 0, 0, 0);
}

int32_t bym_bell_rung(void) { return atomic_load(&bell_rung); }

void bym_bell_hush(int32_t read_end) {
    (void)read_end;
    atomic_store(&bell_rung, 0);
}
