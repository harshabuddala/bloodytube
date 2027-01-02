#include "now_playing_windows.c"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

static int rings;
void bym_bell_ring(int32_t write_end) { (void)write_end; rings++; }
void *bym_glass_main_window(void) { return NULL; }

static void only_allowed_orders_are_taken(void) {
    BymNowOrder order;
    assert(!push_order(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0));
    assert(bym_now_open(-1));
    set_allows(BYM_CAN_SEEK);
    assert(!push_order(BYM_ORDER_NEXT, BYM_CAN_NEXT, 0) && !rings);
    assert(push_order(BYM_ORDER_SEEK, BYM_CAN_SEEK, 4200) && rings == 1);
    assert(bym_now_take(&order) && order.kind == BYM_ORDER_SEEK && order.pos_ms == 4200);
    assert(!bym_now_take(&order));
}

static void a_full_desk_takes_no_more(void) {
    BymNowOrder order;
    for (int i = 0; i < ORDERS_KEPT; i++) assert(push_order(BYM_ORDER_SEEK, BYM_CAN_SEEK, (uint64_t)i));
    assert(!push_order(BYM_ORDER_SEEK, BYM_CAN_SEEK, 99));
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

int main(void) {
    _set_error_mode(_OUT_TO_STDERR);
    only_allowed_orders_are_taken();
    a_full_desk_takes_no_more();
    showing_before_the_window_opens_does_no_harm();
    a_cover_becomes_a_bitmap_from_the_bottom_up();
    bym_now_close();
    return 0;
}
