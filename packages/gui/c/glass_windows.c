#include <stdatomic.h>
#include <windows.h>

#pragma comment(linker, "/subsystem:windows /entry:mainCRTStartup")

static _Atomic DWORD window_thread;

static BOOL CALLBACK note_open_window(HWND window, LPARAM found) {
    if (!IsWindowVisible(window) || IsIconic(window)) return TRUE;
    *(int *)found = 1;
    return FALSE;
}

static BOOL CALLBACK note_open_main_window(HWND window, LPARAM found) {
    int floats = (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP) != 0;
    return floats ? TRUE : note_open_window(window, found);
}

static int finds(WNDENUMPROC note) {
    DWORD thread = atomic_load(&window_thread);
    int found = !thread;
    if (thread) EnumThreadWindows(thread, note, (LPARAM)&found);
    return found;
}

void bym_glass_settle(void) { atomic_store(&window_thread, GetCurrentThreadId()); }

void bym_glass_keep_title_bar(void) {}

int bym_glass_seen(void) { return finds(note_open_window); }

int bym_glass_main_seen(void) { return finds(note_open_main_window); }

int bym_glass_calm(void) {
    BOOL animates = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animates, 0) && !animates;
}

void bym_glass_look_again(void) {}

void bym_glass_float_dress(void) {}

int bym_glass_float_look(void *out) {
    (void)out;
    return 0;
}

void bym_glass_float_place(float x, float y, float w, float h) {
    (void)x, (void)y, (void)w, (void)h;
}

void bym_glass_float_home(void) {}
