#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "fx.h"

#define LEN 96000

static float pcm[LEN * 2];
static BymFx fx;

static void tone(float hz, float loud) {
    for (int32_t i = 0; i < LEN; i++) pcm[i * 2] = pcm[i * 2 + 1] = loud * sinf(2.0f * BYM_FX_PI * hz * (float)i / BYM_FX_RATE);
}

static float power(int32_t side, int32_t from, int32_t to) {
    double sum = 0;
    for (int32_t i = from; i < to; i++) sum += (double)pcm[i * 2 + side] * pcm[i * 2 + side];
    return (float)sqrt(sum / (to - from));
}

static void run(uint64_t code) {
    memset(&fx, 0, sizeof(fx));
    bym_fx_run(&fx, code, pcm, LEN);
    for (int32_t i = 0; i < LEN * 2; i++) assert(isfinite(pcm[i]) && fabsf(pcm[i]) <= 1.0f);
}

static float change(uint64_t code, float hz, float loud) {
    tone(hz, loud);
    float before = power(0, LEN / 2, LEN);
    run(code);
    return 20.0f * log10f(power(0, LEN / 2, LEN) / before);
}

static uint64_t band(int32_t i, int32_t db) { return (uint64_t)(db & 31) << (5 * i); }

int main(void) {
    static float kept[LEN * 2];
    tone(440.0f, 0.5f);
    memcpy(kept, pcm, sizeof(pcm));
    run(0);
    assert(!memcmp(kept, pcm, sizeof(pcm)));

    uint64_t bass = (uint64_t)3 << 25;
    assert(change(bass, 50.0f, 0.1f) - change(bass, 3000.0f, 0.1f) > 8.0f);
    assert(change(band(2, 6), 910.0f, 0.1f) > 2.5f);
    assert(change(band(2, -6), 910.0f, 0.1f) < -5.0f);
    assert(fabsf(change(band(2, -6), 60.0f, 0.1f)) < 1.0f);

    for (int32_t i = 0; i < 5; i++) change(band(i, 12) | bass, 60.0f, 1.0f);

    uint64_t night = (uint64_t)1 << 31;
    assert(change(night, 440.0f, 0.03f) - change(night, 440.0f, 0.8f) > 6.0f);

    for (uint64_t hall = 1; hall <= 2; hall++) {
        tone(440.0f, 0.5f);
        memset(pcm + LEN, 0, sizeof(float) * LEN);
        run(hall << 27);
        assert(power(0, LEN / 2, LEN / 2 + 4800) > 0.001f);
    }

    tone(440.0f, 0.3f);
    run((uint64_t)2 << 29);
    float start = power(0, 0, 4800) / power(1, 0, 4800);
    float later = power(0, LEN - 4800, LEN) / power(1, LEN - 4800, LEN);
    assert(fabsf(start - later) > 0.5f);

    for (int32_t i = 0; i < LEN; i++) { pcm[i * 2] = 0.2f; pcm[i * 2 + 1] = -0.2f; }
    run((uint64_t)1 << 29);
    assert(power(0, 100, LEN) > 0.3f);

    puts("ok: sound effects");
    return 0;
}
