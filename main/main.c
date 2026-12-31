/*
 * ST7789 HUD demo - application entry
 *
 * Board : ESP32-S3 (N16R8)
 * Panel : ST7789 240x240 over SPI @24 MHz
 *   SCLK=GPIO18 MOSI=GPIO17 MISO=GPIO16 CS=GPIO5 DC=GPIO6 RST=GPIO15
 * Buttons : GPIO1 = previous screen, GPIO2 = next screen (active low)
 *
 * UI lives in hud_ui.c and is implemented with LVGL widgets.
 */
#include "hud_config.h"
#include "hud_ui.h"
#include "lcd_st7789.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

static const char *TAG = "hud";

static void buttons_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BTN_PIN_PREV) | (1ULL << BTN_PIN_NEXT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
}

static void hud_task(void *arg)
{
    (void)arg;

    uint32_t t_update = 0;
    uint32_t t_auto = 0;
    int prev = gpio_get_level(BTN_PIN_PREV);
    int next = gpio_get_level(BTN_PIN_NEXT);

    for (;;) {
        int p = gpio_get_level(BTN_PIN_PREV);
        int n = gpio_get_level(BTN_PIN_NEXT);

        if (p != prev && p == BTN_ACTIVE_LEVEL) {
            if (lvgl_port_lock(0)) {
                hud_ui_prev();
                lvgl_port_unlock();
            }
            t_auto = 0;
        }
        if (n != next && n == BTN_ACTIVE_LEVEL) {
            if (lvgl_port_lock(0)) {
                hud_ui_next();
                lvgl_port_unlock();
            }
            t_auto = 0;
        }
        prev = p;
        next = n;

        vTaskDelay(pdMS_TO_TICKS(BTN_POLL_MS));
        t_update += BTN_POLL_MS;
        t_auto += BTN_POLL_MS;

        if (t_update >= HUD_UPDATE_PERIOD_MS) {
            t_update = 0;
            if (lvgl_port_lock(0)) {
                hud_ui_update();
                lvgl_port_unlock();
            }
        }

#if (HUD_AUTO_ADVANCE_MS > 0)
        if (t_auto >= HUD_AUTO_ADVANCE_MS) {
            t_auto = 0;
            if (lvgl_port_lock(0)) {
                hud_ui_next();
                lvgl_port_unlock();
            }
        }
#endif
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "ST7789 HUD demo - LVGL %d.%d.%d",
             LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_handle_t panel = NULL;
    ESP_ERROR_CHECK(lcd_st7789_init(&io, &panel));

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

    buttons_init();
    xTaskCreate(hud_task, "hud", 4096, NULL, 4, NULL);

    ESP_LOGI(TAG, "running - GPIO%d prev / GPIO%d next", BTN_PIN_PREV, BTN_PIN_NEXT);
}
