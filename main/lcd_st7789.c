#include "lcd_st7789.h"
#include "hud_config.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"

static const char *TAG = "lcd";

esp_err_t lcd_st7789_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel)
{
    ESP_LOGI(TAG, "SPI bus: sclk=%d mosi=%d miso=%d @ %d Hz",
             LCD_PIN_SCLK, LCD_PIN_MOSI, LCD_PIN_MISO, LCD_SPI_FREQ_HZ);

    spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_PIN_SCLK,
        .mosi_io_num = LCD_PIN_MOSI,
        .miso_io_num = LCD_PIN_MISO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * 80 * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO),
                        TAG, "spi_bus_initialize failed");

    esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = LCD_PIN_CS,
        .dc_gpio_num = LCD_PIN_DC,
        .spi_mode = 0,
        .pclk_hz = LCD_SPI_FREQ_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST,
                                                 &io_config, io),
                        TAG, "esp_lcd_new_panel_io_spi failed");

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(*io, &panel_config, panel),
                        TAG, "esp_lcd_new_panel_st7789 failed");

    ESP_ERROR_CHECK(esp_lcd_panel_reset(*panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(*panel));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(*panel, LCD_X_GAP, LCD_Y_GAP));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(*panel, LCD_INVERT_COLOR));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(*panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(*panel, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(*panel, true));

#if (LCD_PIN_BL >= 0)
    gpio_config_t bl = {
        .pin_bit_mask = 1ULL << LCD_PIN_BL,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&bl));
    gpio_set_level(LCD_PIN_BL, 1);
    ESP_LOGI(TAG, "backlight on GPIO%d", LCD_PIN_BL);
#endif

    ESP_LOGI(TAG, "ST7789 ready (%dx%d)", LCD_H_RES, LCD_V_RES);
    return ESP_OK;
}
