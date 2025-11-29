#include "board_bus.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "board_pins.h"
#include "esp_log.h"

static const char *TAG = "BOARD_BUS";
static bool s_i2c_ready = false;

esp_err_t board_i2c_init(void)
{
    if (s_i2c_ready) {
        return ESP_OK;
    }

    i2c_config_t cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = BOARD_I2C_CLK_HZ,
        .clk_flags = 0,
    };

    ESP_ERROR_CHECK(i2c_param_config(BOARD_I2C_PORT, &cfg));
    esp_err_t err = i2c_driver_install(BOARD_I2C_PORT, cfg.mode, 0, 0, 0);
    if (err == ESP_OK) {
        s_i2c_ready = true;
    } else if (err == ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "I2C driver already installed");
        s_i2c_ready = true;
        err = ESP_OK;
    }
    return err;
}

i2c_port_t board_i2c_port(void)
{
    return BOARD_I2C_PORT;
}

esp_err_t board_i2c_read(uint8_t addr, uint8_t reg, uint8_t *data, size_t len)
{
    esp_err_t err = board_i2c_init();
    if (err != ESP_OK) {
        return err;
    }
    return i2c_master_write_read_device(BOARD_I2C_PORT, addr, &reg, 1, data, len, pdMS_TO_TICKS(50));
}

esp_err_t board_i2c_write(uint8_t addr, uint8_t reg, const uint8_t *data, size_t len)
{
    esp_err_t err = board_i2c_init();
    if (err != ESP_OK) {
        return err;
    }
    uint8_t buffer[1 + len];
    buffer[0] = reg;
    if (len > 0 && data != NULL) {
        memcpy(&buffer[1], data, len);
    }
    return i2c_master_write_to_device(BOARD_I2C_PORT, addr, buffer, len + 1, pdMS_TO_TICKS(50));
}
