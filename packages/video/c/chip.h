#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct BymChip BymChip;

int32_t bym_chip_ready(void);
BymChip *bym_chip_open(uint32_t codec, uint32_t w, uint32_t h, uint32_t out_w, uint32_t out_h, const uint8_t *config, size_t len);
int32_t bym_chip_feed(BymChip *c, const uint8_t *data, size_t len, int64_t us, int32_t wanted);
int32_t bym_chip_finish(BymChip *c);
uint64_t bym_chip_take(BymChip *c, int64_t *us);
void bym_chip_close(BymChip *c);
void bym_chip_drop(uint64_t picture);
int32_t bym_chip_read(uint64_t picture, uint8_t *into, size_t len);
