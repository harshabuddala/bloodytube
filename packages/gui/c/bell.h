#ifndef BLOODYTUBE_BELL_H
#define BLOODYTUBE_BELL_H

#include <stdint.h>

typedef struct {
    int32_t read;
    int32_t write;
} BymWake;

void bym_bell_open(BymWake *out);
void bym_bell_hang(uint64_t window);
void bym_bell_ring(int32_t write_end);
int32_t bym_bell_rung(void);
void bym_bell_hush(int32_t read_end);

#endif
