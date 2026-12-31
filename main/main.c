/*
 * ST77916 HUD demo - application entry (navigation screen only)
 *
 * Board : Waveshare ESP32-S3-LCD-1.85 (V1/V2/V2.1)
 * Panel : ST77916 360x360 over QSPI
 *   SCK=GPIO40 D0=GPIO46 D1=GPIO45 D2=GPIO42 D3=GPIO41
 *   CS=GPIO21 RST=TCA9554 EXIO2 BL=GPIO5
 *
 * UI lives in hud_ui.c and is implemented with LVGL widgets.
 */
#include "ble_navi.h"
#include "hud_config.h"
#include "hud_state.h"
#include "hud_ui.h"
#include "lcd_st77916.h"

#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "nvs_flash.h"

static const char *TAG = "hud";

static void hud_task(void *arg)
{
    (void)arg;

    uint32_t t_update = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(BTN_POLL_MS));
        t_update += BTN_POLL_MS;

        if (t_update >= HUD_UPDATE_PERIOD_MS) {
            t_update = 0;
            if (lvgl_port_lock(0)) {
                hud_ui_update();
                lvgl_port_unlock();
            }
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "ST77916 HUD demo - LVGL %d.%d.%d",
             LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);

    esp_err_t nvs_ret = nvs_flash_init();
    if (nvs_ret == ESP_ERR_NVS_NO_FREE_PAGES || nvs_ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_ret);
    hud_state_init();

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_handle_t panel = NULL;
    ESP_ERROR_CHECK(lcd_st77916_init(&io, &panel));

    const lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&port_cfg));

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io,
        .panel_handle = panel,
        .buffer_size = LCD_H_RES * 40,
        .double_buffer = true,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = false,
            .mirror_x = false,
            .mirror_y = false,
        },
        .flags = {
            .buff_dma = true,
            .swap_bytes = LCD_SWAP_BYTES,
        },
    };
    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
    if (disp == NULL) {
        ESP_LOGE(TAG, "lvgl_port_add_disp failed");
        return;
    }
    ESP_LOGI(TAG, "display registered (%p)", (void *)disp);

    if (lvgl_port_lock(0)) {
        hud_ui_init();
        lvgl_port_unlock();
    }

    ESP_ERROR_CHECK(ble_navi_init());

    xTaskCreate(hud_task, "hud", 4096, NULL, 4, NULL);

    ESP_LOGI(TAG, "running - navigation screen + BLE %s", NAVI_BLE_NAME);
}
