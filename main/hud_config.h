/*
 * ST7789 HUD demo - hardware / theme configuration
 *
 * Wiring (as requested):
 *   SCLK = GPIO18, MOSI = GPIO17, MISO = GPIO16
 *   CS   = GPIO5,  DC   = GPIO6,  RST  = GPIO15
 *   buttons : GPIO1 = previous screen, GPIO2 = next screen (active low)
 *
 * Target : ESP32-S3  (N16R8 : 16MB flash / 8MB octal PSRAM)
 */
#pragma once

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "lvgl.h"

/* ---------------- LCD ---------------- */
#define LCD_H_RES              240
#define LCD_V_RES              240

#define LCD_SPI_HOST           SPI2_HOST
#define LCD_PIN_SCLK           GPIO_NUM_18
#define LCD_PIN_MOSI           GPIO_NUM_17
#define LCD_PIN_MISO           GPIO_NUM_16
#define LCD_PIN_CS             GPIO_NUM_5
#define LCD_PIN_DC             GPIO_NUM_6
#define LCD_PIN_RST            GPIO_NUM_15
#define LCD_PIN_BL             (-1)   /* set to e.g. 4 if your board has a BL pin */
#define LCD_SPI_FREQ_HZ        (24 * 1000 * 1000)   /* 24 MHz */

/* Panel geometry tweaks. Some 240x240 ST7789 modules are a 240x320 die with
 * a visible window; if the image is shifted, tune these gaps (try 0/80). */
#define LCD_X_GAP              0
#define LCD_Y_GAP              0
#define LCD_INVERT_COLOR       1
#define LCD_SWAP_BYTES         1   /* RGB565 byte order; flip to 0 if colours look wrong */

/* ---------------- buttons ---------------- */
#define BTN_PIN_PREV           GPIO_NUM_1
#define BTN_PIN_NEXT           GPIO_NUM_2
#define BTN_ACTIVE_LEVEL       0
#define BTN_POLL_MS            20

/* ---------------- behaviour ---------------- */
#define HUD_AUTO_ADVANCE_MS    8000   /* auto carousel like the HTML demo (0 = off) */
#define HUD_UPDATE_PERIOD_MS   1000   /* mock data refresh, 1 Hz */

/* ---------------- theme (matches st7789-hud-demo.html) ---------------- */
#define HUD_COL_CANVAS  lv_color_hex(0x000000)
#define HUD_COL_CARD    lv_color_hex(0x1c1c1e)
#define HUD_COL_TRACK   lv_color_hex(0x272729)
#define HUD_COL_TRACK2  lv_color_hex(0x3a3a3c)
#define HUD_COL_T1      lv_color_hex(0xffffff)
#define HUD_COL_T2      lv_color_hex(0x86868b)
#define HUD_COL_T3      lv_color_hex(0xcccccc)
#define HUD_COL_ACCENT  lv_color_hex(0x2997ff)
#define HUD_COL_OK      lv_color_hex(0x30d158)
#define HUD_COL_WARN    lv_color_hex(0xff9f0a)
#define HUD_COL_ALERT   lv_color_hex(0xff453a)
#define HUD_COL_ALBUM_A lv_color_hex(0x0d84ff)
#define HUD_COL_ALBUM_B lv_color_hex(0xbf5af2)
