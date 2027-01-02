#ifndef BLOODYTUBE_TASKBAR_WINDOWS_H
#define BLOODYTUBE_TASKBAR_WINDOWS_H

#include <windows.h>
#include "now_playing.h"

void bym_taskbar_show(HWND window, const BymNowFacts *facts);
void bym_taskbar_close(void);

// From now_playing_windows.c: queues an order if what plays allows it.
int bym_now_press(uint32_t kind, uint32_t needs, uint64_t pos_ms);

#endif
