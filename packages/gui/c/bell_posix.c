#include "bell.h"

#include <fcntl.h>
#include <unistd.h>

void bym_bell_open(BymWake *out) {
    int ends[2];
    if (pipe(ends) != 0) return;
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
    fcntl(ends[1], F_SETFL, O_NONBLOCK);
    *out = (BymWake){ .read = ends[0], .write = ends[1] };
}

void bym_bell_hang(uint64_t window) { (void)window; }

void bym_bell_ring(int32_t write_end) {
    ssize_t sent = write(write_end, "", 1);
    (void)sent;
}

int32_t bym_bell_rung(void) { return 0; }

void bym_bell_hush(int32_t read_end) {
    char rings[64];
    while (read(read_end, rings, sizeof(rings)) == (ssize_t)sizeof(rings)) {}
}
