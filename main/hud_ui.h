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

/* Refresh the visible widgets from the BLE nav state, or show the
 * disconnected screen when no phone data is available.
 * Must be called with the LVGL port locked. */
void hud_ui_update(void);

#ifdef __cplusplus
}
#endif
