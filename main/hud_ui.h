#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build every HUD screen. Must be called with the LVGL port locked. */
void hud_ui_init(void);

/* Switch to a screen (0..3). Must be called with the LVGL port locked. */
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
