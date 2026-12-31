/*
 * ST77916 HUD demo - hardware / theme configuration
 *
 * Board : Waveshare ESP32-S3-LCD-1.85 (V1/V2/V2.1)
 * Panel : ST77916 360x360 over QSPI
 *   SCK=GPIO40, D0=GPIO46, D1=GPIO45, D2=GPIO42, D3=GPIO41
 *   CS=GPIO21, TE=GPIO18, RST=TCA9554 EXIO2, BL=GPIO5
 *   I2C (TCA9554): SCL=GPIO10, SDA=GPIO11
 *
 * Target : ESP32-S3R8 (16MB flash / 8MB octal PSRAM)
 */
#pragma once

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "lvgl.h"

/* ---------------- LCD ---------------- */
#define LCD_H_RES              360
#define LCD_V_RES              360

#define LCD_SPI_HOST           SPI2_HOST
#define LCD_PIN_SCLK           GPIO_NUM_40
#define LCD_PIN_D0             GPIO_NUM_46
#define LCD_PIN_D1             GPIO_NUM_45
#define LCD_PIN_D2             GPIO_NUM_42
#define LCD_PIN_D3             GPIO_NUM_41
#define LCD_PIN_CS             GPIO_NUM_21
#define LCD_PIN_TE             GPIO_NUM_18
#define LCD_PIN_RST            (-1)   /* driven via TCA9554 EXIO2 */
#define LCD_PIN_BL             GPIO_NUM_5
#define LCD_SPI_FREQ_HZ        (80 * 1000 * 1000)   /* 80 MHz */
#define LCD_SPI_INIT_FREQ_HZ   (3 * 1000 * 1000)    /* reg 0x04 probe */
#define LCD_SPI_MAX_TRANSFER_SZ (LCD_H_RES * 40 * sizeof(uint16_t))

#define LCD_I2C_SCL            GPIO_NUM_10
#define LCD_I2C_SDA            GPIO_NUM_11

#define LCD_X_GAP              0
#define LCD_Y_GAP              0
#define LCD_INVERT_COLOR       1
#define LCD_SWAP_BYTES         1   /* RGB565 byte order; flip to 0 if colours look wrong */

/* ---------------- buttons (unused on this board branch) ---------------- */
#define BTN_PIN_PREV           GPIO_NUM_1
#define BTN_PIN_NEXT           GPIO_NUM_2
#define BTN_ACTIVE_LEVEL       0
#define BTN_POLL_MS            20

/* ---------------- behaviour ---------------- */
#define HUD_AUTO_ADVANCE_MS    8000   /* auto carousel like the HTML demo (0 = off) */
#define HUD_UPDATE_PERIOD_MS   1000   /* refresh period, 1 Hz */

/* ---------------- BLE (phone central -> ESP32 peripheral) ---------------- */
#define NAVI_BLE_NAME              "NaviRelay-HUD"
#define NAVI_BLE_SERVICE_UUID16    0xFFE0
#define NAVI_BLE_JSON_UUID16       0xFFE1
#define NAVI_BLE_TEXT_UUID16       0xFFE2
#define NAVI_BLE_PREFERRED_MTU     517
#define HUD_BLE_DATA_STALE_MS      15000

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
