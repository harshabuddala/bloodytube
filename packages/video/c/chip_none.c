#include "chip.h"

int32_t bym_chip_ready(void) { return 0; }

BymChip *bym_chip_open(uint32_t codec, uint32_t w, uint32_t h, uint32_t out_w, uint32_t out_h, const uint8_t *config, size_t len) {
    (void)codec, (void)w, (void)h, (void)out_w, (void)out_h, (void)config, (void)len;
    return NULL;
}

int32_t bym_chip_feed(BymChip *c, const uint8_t *data, size_t len, int64_t us, int32_t wanted) {
    (void)c, (void)data, (void)len, (void)us, (void)wanted;
    return -1;
}

int32_t bym_chip_finish(BymChip *c) {
    (void)c;
    return 0;
}

uint64_t bym_chip_take(BymChip *c, int64_t *us) {
    (void)c, (void)us;
    return 0;
}

void bym_chip_close(BymChip *c) { (void)c; }

void bym_chip_drop(uint64_t picture) { (void)picture; }

int32_t bym_chip_read(uint64_t picture, uint8_t *into, size_t len) {
    (void)picture, (void)into, (void)len;
    return -1;
}
