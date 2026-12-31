#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build the navigation screen. Must be called with the LVGL port locked. */
void hud_ui_init(void);

/* Navigation-only build: only screen 0 exists; next/prev are no-ops.
 * Must be called with the LVGL port locked. */
void hud_ui_show(int idx);
void hud_ui_next(void);
void hud_ui_prev(void);
int  hud_ui_current(void);

/* Advance the mock data and refresh the visible widgets.
 * Must be called with the LVGL port locked. */
void hud_ui_update(void);

#ifdef __cplusplus
}
#endif
