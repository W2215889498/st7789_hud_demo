#pragma once

#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the QSPI bus, TCA9554 IO expander and the ST77916 panel.
 *
 * @param[out] io     panel IO handle (needed by esp_lvgl_port)
 * @param[out] panel  panel handle  (needed by esp_lvgl_port)
 */
esp_err_t lcd_st77916_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel);

#ifdef __cplusplus
}
#endif
