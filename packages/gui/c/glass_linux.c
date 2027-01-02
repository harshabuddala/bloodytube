void bym_glass_settle(void) {}

int bym_glass_seen(void) { return 1; }

int bym_glass_calm(void) { return 0; }

void bym_glass_look_again(void) {}

void bym_glass_float_dress(void) {}

int bym_glass_float_look(void *out) {
    (void)out;
    return 0;
}

void bym_glass_float_place(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

void bym_glass_float_home(void) {}

int bym_glass_in_use(void) { return 1; }

int bym_glass_main_seen(void) { return 1; }

void bym_glass_title_patch(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

void bym_glass_title_bar(float deep) {
    (void)deep;
}

int bym_glass_take_turn(void) { return 0; }

void bym_glass_stay_lit(int on) { (void)on; }

int bym_glass_only_copy(void) { return 1; }

int bym_glass_place(void *out) {
    (void)out;
    return 0;
}

void bym_glass_open_at(const void *to) { (void)to; }
