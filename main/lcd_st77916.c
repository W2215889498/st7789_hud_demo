#include "lcd_st77916.h"
#include "hud_config.h"
#include "esp_lcd_st77916.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LCD_OPCODE_WRITE_CMD    0x02ULL
#define LCD_OPCODE_READ_CMD     0x0BULL
#define LCD_OPCODE_WRITE_COLOR  0x32ULL

#define TCA9554_I2C_ADDR        0x20
#define TCA9554_INPUT_REG       0x00
#define TCA9554_OUTPUT_REG      0x01
#define TCA9554_CONFIG_REG      0x03
#define TCA9554_EXIO2_BIT       0x02

static const char *TAG = "lcd";

static i2c_master_bus_handle_t s_i2c_bus;
static i2c_master_dev_handle_t s_tca9554;

#include "lcd_st77916_init_cmds.inc"

static esp_err_t tca9554_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c_master_transmit(s_tca9554, buf, sizeof(buf), 100);
}

static esp_err_t tca9554_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = LCD_I2C_SDA,
        .scl_io_num = LCD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = {
            .enable_internal_pullup = true,
        },
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &s_i2c_bus), TAG, "i2c_new_master_bus failed");

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = TCA9554_I2C_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_tca9554),
                        TAG, "i2c_master_bus_add_device failed");

    ESP_RETURN_ON_ERROR(tca9554_write_reg(TCA9554_CONFIG_REG, 0x00), TAG, "TCA9554 config failed");
    ESP_RETURN_ON_ERROR(tca9554_write_reg(TCA9554_OUTPUT_REG, 0x00), TAG, "TCA9554 output init failed");
    return ESP_OK;
}

static esp_err_t lcd_panel_reset_exio(void)
{
    ESP_RETURN_ON_ERROR(tca9554_write_reg(TCA9554_OUTPUT_REG, 0x00), TAG, "reset low failed");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(tca9554_write_reg(TCA9554_OUTPUT_REG, TCA9554_EXIO2_BIT), TAG, "reset high failed");
    vTaskDelay(pdMS_TO_TICKS(50));
    return ESP_OK;
}

esp_err_t lcd_st77916_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel)
{
    ESP_LOGI(TAG, "QSPI bus: sclk=%d d0=%d d1=%d d2=%d d3=%d cs=%d @ %d Hz",
             LCD_PIN_SCLK, LCD_PIN_D0, LCD_PIN_D1, LCD_PIN_D2, LCD_PIN_D3,
             LCD_PIN_CS, LCD_SPI_FREQ_HZ);

    ESP_RETURN_ON_ERROR(tca9554_init(), TAG, "TCA9554 init failed");
    ESP_RETURN_ON_ERROR(lcd_panel_reset_exio(), TAG, "panel reset failed");

    spi_bus_config_t buscfg = {
        .data0_io_num = LCD_PIN_D0,
        .data1_io_num = LCD_PIN_D1,
        .sclk_io_num = LCD_PIN_SCLK,
        .data2_io_num = LCD_PIN_D2,
        .data3_io_num = LCD_PIN_D3,
        .data4_io_num = -1,
        .data5_io_num = -1,
        .data6_io_num = -1,
        .data7_io_num = -1,
        .max_transfer_sz = LCD_SPI_MAX_TRANSFER_SZ,
        .flags = SPICOMMON_BUSFLAG_MASTER,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO),
                        TAG, "spi_bus_initialize failed");

    esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = LCD_PIN_CS,
        .dc_gpio_num = -1,
        .spi_mode = 0,
        .pclk_hz = LCD_SPI_INIT_FREQ_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 32,
        .lcd_param_bits = 8,
        .flags = {
            .quad_mode = 1,
        },
    };
    esp_lcd_panel_io_handle_t io_low = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST,
                                                 &io_config, &io_low),
                        TAG, "esp_lcd_new_panel_io_spi failed");

    int read_cmd = 0x04;
    read_cmd &= 0xff;
    read_cmd <<= 8;
    read_cmd |= LCD_OPCODE_READ_CMD << 24;
    uint8_t reg_data[4] = { 0 };
    esp_err_t read_ret = esp_lcd_panel_io_rx_param(io_low, read_cmd, reg_data, sizeof(reg_data));
    esp_lcd_panel_io_del(io_low);
    if (read_ret == ESP_OK) {
        ESP_LOGI(TAG, "register 0x04: %02x %02x %02x %02x",
                 reg_data[0], reg_data[1], reg_data[2], reg_data[3]);
    }

    io_config.pclk_hz = LCD_SPI_FREQ_HZ;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST,
                                                 &io_config, io),
                        TAG, "esp_lcd_new_panel_io_spi failed");

    st77916_vendor_config_t vendor_config = {
        .flags = {
            .use_qspi_interface = 1,
        },
    };
    if (read_ret == ESP_OK &&
        reg_data[0] == 0x00 && reg_data[1] == 0x02 &&
        reg_data[2] == 0x7F && reg_data[3] == 0x7F) {
        vendor_config.init_cmds = vendor_specific_init_new;
        vendor_config.init_cmds_size = sizeof(vendor_specific_init_new) / sizeof(st77916_lcd_init_cmd_t);
        ESP_LOGI(TAG, "using vendor init sequence");
    }

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .flags = {
            .reset_active_high = 0,
        },
        .vendor_config = (void *)&vendor_config,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st77916(*io, &panel_config, panel),
                        TAG, "esp_lcd_new_panel_st77916 failed");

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

    ESP_LOGI(TAG, "ST77916 ready (%dx%d)", LCD_H_RES, LCD_V_RES);
    return ESP_OK;
}
