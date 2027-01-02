#include "now_playing.h"

int32_t bym_now_open(int32_t wake_fd) {
    (void)wake_fd;
    return 0;
}

void bym_now_close(void) {}

void bym_now_show(const uint8_t *title, size_t title_len, const uint8_t *artist, size_t artist_len,
                  const uint8_t *album, size_t album_len, const BymNowFacts *facts) {
    (void)title;
    (void)title_len;
    (void)artist;
    (void)artist_len;
    (void)album;
    (void)album_len;
    (void)facts;
}

void bym_now_art(const uint8_t *rgba, size_t len, uint32_t side) {
    (void)rgba;
    (void)len;
    (void)side;
}

int32_t bym_now_take(BymNowOrder *out) {
    (void)out;
    return 0;
}
