/* Windows uses the standard native window decorations from Blood UI. */
void bym_glass_settle(void) {}
void bym_glass_keep_title_bar(void) {}
int bym_glass_seen(void) { return 1; }
int bym_glass_calm(void) { return 0; }
void bym_glass_look_again(void) {}
void bym_glass_float_dress(void) {}
int bym_glass_float_look(void *out) { (void)out; return 0; }
void bym_glass_float_place(float x, float y, float w, float h) { (void)x; (void)y; (void)w; (void)h; }
void bym_glass_float_home(void) {}
int bym_glass_main_seen(void) { return 1; }
