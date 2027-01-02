#ifndef BLOODYTUBE_FX_H
#define BLOODYTUBE_FX_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#define BYM_FX_RATE 48000.0f
#define BYM_FX_PI 3.14159265f
#define BYM_BANDS 5
#define BYM_FILTERS (BYM_BANDS + 1)
#define BYM_COMBS 4
#define BYM_ALLS 2
#define BYM_COMB_ROOM 1700
#define BYM_ALL_ROOM 600
#define BYM_SPIN_HZ 0.12f

typedef struct {
    float b0, b1, b2, a1, a2;
    float z1[2], z2[2];
} BymBiquad;

typedef struct {
    uint64_t code;
    float pre;
    BymBiquad filter[BYM_FILTERS];
    float comb[2][BYM_COMBS][BYM_COMB_ROOM];
    float damp[2][BYM_COMBS];
    float all[2][BYM_ALLS][BYM_ALL_ROOM];
    int32_t comb_at[2][BYM_COMBS];
    int32_t all_at[2][BYM_ALLS];
    float level;
    float turn;
} BymFx;

static inline int32_t bym_fx_band(uint64_t code, int32_t i) {
    int32_t raw = (int32_t)((code >> (5 * i)) & 31);
    return raw > 15 ? raw - 32 : raw;
}

static inline int32_t bym_fx_bass(uint64_t code) { return (int32_t)((code >> 25) & 3); }
static inline int32_t bym_fx_reverb(uint64_t code) { return (int32_t)((code >> 27) & 3); }
static inline int32_t bym_fx_stereo(uint64_t code) { return (int32_t)((code >> 29) & 3); }
static inline int32_t bym_fx_night(uint64_t code) { return (int32_t)((code >> 31) & 1); }

static inline void bym_biquad_set(BymBiquad *f, float b0, float b1, float b2, float a0, float a1, float a2) {
    f->b0 = b0 / a0;
    f->b1 = b1 / a0;
    f->b2 = b2 / a0;
    f->a1 = a1 / a0;
    f->a2 = a2 / a0;
}

static inline void bym_peak(BymBiquad *f, float hz, float db) {
    float a = powf(10.0f, db / 40.0f);
    float w = 2.0f * BYM_FX_PI * hz / BYM_FX_RATE;
    float alpha = sinf(w) / 2.0f;
    float c = cosf(w);
    bym_biquad_set(f, 1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
}

static inline void bym_low_shelf(BymBiquad *f, float hz, float db) {
    float a = powf(10.0f, db / 40.0f);
    float w = 2.0f * BYM_FX_PI * hz / BYM_FX_RATE;
    float c = cosf(w);
    float k = 2.0f * sqrtf(a) * sinf(w) * 0.70710678f;
    bym_biquad_set(f,
        a * ((a + 1) - (a - 1) * c + k), 2 * a * ((a - 1) - (a + 1) * c), a * ((a + 1) - (a - 1) * c - k),
        (a + 1) + (a - 1) * c + k, -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - k);
}

static inline void bym_fx_forget(BymFx *fx) {
    uint64_t code = fx->code;
    float pre = fx->pre;
    for (int32_t i = 0; i < BYM_FILTERS; i++) {
        memset(fx->filter[i].z1, 0, sizeof(fx->filter[i].z1));
        memset(fx->filter[i].z2, 0, sizeof(fx->filter[i].z2));
    }
    memset(fx->comb, 0, sizeof(fx->comb));
    memset(fx->damp, 0, sizeof(fx->damp));
    memset(fx->all, 0, sizeof(fx->all));
    fx->level = 0.0f;
    fx->turn = 0.0f;
    fx->code = code;
    fx->pre = pre;
}

static inline void bym_fx_tune(BymFx *fx, uint64_t code) {
    static const float at[BYM_BANDS] = { 60.0f, 230.0f, 910.0f, 3600.0f, 12000.0f };
    static const float lift[4] = { 0.0f, 4.0f, 7.0f, 10.0f };
    float most = lift[bym_fx_bass(code)];
    for (int32_t i = 0; i < BYM_BANDS; i++) {
        float db = (float)bym_fx_band(code, i);
        bym_peak(&fx->filter[i], at[i], db);
        if (db > most) most = db;
    }
    bym_low_shelf(&fx->filter[BYM_BANDS], 110.0f, lift[bym_fx_bass(code)]);
    fx->pre = powf(10.0f, -most / 40.0f);
    fx->code = code;
}

static inline float bym_biquad_run(BymBiquad *f, int32_t side, float in) {
    float out = f->b0 * in + f->z1[side];
    f->z1[side] = f->b1 * in - f->a1 * out + f->z2[side];
    f->z2[side] = f->b2 * in - f->a2 * out;
    return out;
}

static inline float bym_reverb(BymFx *fx, int32_t side, float in, float keep) {
    static const int32_t comb_len[BYM_COMBS] = { 1557, 1617, 1491, 1422 };
    static const int32_t all_len[BYM_ALLS] = { 225, 556 };
    float sum = 0.0f;
    for (int32_t i = 0; i < BYM_COMBS; i++) {
        int32_t *at = &fx->comb_at[side][i];
        float old = fx->comb[side][i][*at];
        fx->damp[side][i] = old * 0.7f + fx->damp[side][i] * 0.3f;
        fx->comb[side][i][*at] = in + fx->damp[side][i] * keep;
        *at = (*at + 1) % (comb_len[i] + side * 23);
        sum += old;
    }
    sum *= 0.25f;
    for (int32_t i = 0; i < BYM_ALLS; i++) {
        int32_t *at = &fx->all_at[side][i];
        float old = fx->all[side][i][*at];
        fx->all[side][i][*at] = sum + old * 0.5f;
        sum = old - sum * 0.5f;
        *at = (*at + 1) % (all_len[i] + side * 23);
    }
    return sum;
}

static inline void bym_fx_space(BymFx *fx, uint64_t code, float *l, float *r) {
    int32_t stereo = bym_fx_stereo(code);
    int32_t reverb = bym_fx_reverb(code);
    if (stereo == 1) {
        float mid = (*l + *r) * 0.5f;
        float apart = (*l - *r) * 0.8f;
        *l = mid + apart;
        *r = mid - apart;
    }
    if (stereo == 2) {
        float where = sinf(fx->turn) * 0.9f;
        float angle = (where + 1.0f) * BYM_FX_PI / 4.0f;
        *l *= cosf(angle) * 1.41421356f;
        *r *= sinf(angle) * 1.41421356f;
        fx->turn += 2.0f * BYM_FX_PI * BYM_SPIN_HZ / BYM_FX_RATE;
        if (fx->turn > 2.0f * BYM_FX_PI) fx->turn -= 2.0f * BYM_FX_PI;
    }
    if (reverb) {
        float keep = reverb == 1 ? 0.72f : 0.86f;
        float wet = reverb == 1 ? 0.22f : 0.34f;
        float wet_l = bym_reverb(fx, 0, *l, keep);
        float wet_r = bym_reverb(fx, 1, *r, keep);
        *l = *l * (1.0f - wet * 0.5f) + wet_l * wet;
        *r = *r * (1.0f - wet * 0.5f) + wet_r * wet;
    }
}

static inline float bym_fx_squeeze(BymFx *fx, float l, float r) {
    float peak = fmaxf(fabsf(l), fabsf(r));
    float ease = peak > fx->level ? 0.004f : 0.0001f;
    fx->level += (peak - fx->level) * ease;
    float over = fx->level > 0.08f ? powf(fx->level / 0.08f, -0.6f) : 1.0f;
    return over * 2.2f;
}

static inline float bym_fx_limit(float x) {
    float size = fabsf(x);
    if (size <= 0.9f) return x;
    float soft = 0.9f + 0.1f * tanhf((size - 0.9f) / 0.1f);
    return x < 0 ? -soft : soft;
}

static inline void bym_fx_run(BymFx *fx, uint64_t code, float *pcm, int32_t frames) {
    if (code != fx->code) bym_fx_tune(fx, code);
    if (!code) return;
    for (int32_t i = 0; i < frames; i++) {
        float side[2] = { pcm[i * 2] * fx->pre, pcm[i * 2 + 1] * fx->pre };
        for (int32_t s = 0; s < 2; s++)
            for (int32_t n = 0; n < BYM_FILTERS; n++) side[s] = bym_biquad_run(&fx->filter[n], s, side[s]);
        bym_fx_space(fx, code, &side[0], &side[1]);
        float gain = bym_fx_night(code) ? bym_fx_squeeze(fx, side[0], side[1]) : 1.0f;
        pcm[i * 2] = bym_fx_limit(side[0] * gain);
        pcm[i * 2 + 1] = bym_fx_limit(side[1] * gain);
    }
}

#endif
