#include "drivers/ft3168.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "board_bus.h"
#include "board_pins.h"
#include "driver/gpio.h"

#define TAG "FT3168"
#define FT3168_REG_TD_STATUS 0x02
#define FT3168_REG_TOUCH1 0x03

static bool s_ready = false;

esp_err_t ft3168_init(void)
{
    if (s_ready) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(board_i2c_init(), TAG, "i2c");
    if (BOARD_TOUCH_RST >= 0) {
        gpio_config_t rst_cfg = {
            .pin_bit_mask = 1ULL << BOARD_TOUCH_RST,
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&rst_cfg);
        gpio_set_level(BOARD_TOUCH_RST, 0);
        vTaskDelay(pdMS_TO_TICKS(5));
        gpio_set_level(BOARD_TOUCH_RST, 1);
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    s_ready = true;
    return ESP_OK;
}

esp_err_t ft3168_read_point(ft3168_point_t *point)
{
    if (!point) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(point, 0, sizeof(*point));

    uint8_t status;
    esp_err_t err = board_i2c_read(BOARD_TOUCH_I2C_ADDR, FT3168_REG_TD_STATUS, &status, 1);
    if (err != ESP_OK) {
        return err;
    }

    uint8_t touches = status & 0x0F;
    if (touches == 0) {
        point->touched = false;
        return ESP_OK;
    }

    uint8_t data[4];
    err = board_i2c_read(BOARD_TOUCH_I2C_ADDR, FT3168_REG_TOUCH1, data, sizeof(data));
    if (err != ESP_OK) {
        return err;
    }

    uint16_t raw_x = ((data[0] & 0x0F) << 8) | data[1];
    uint16_t raw_y = ((data[2] & 0x0F) << 8) | data[3];
    point->x = raw_x;
    point->y = (raw_y < BOARD_LCD_HEIGHT) ? (BOARD_LCD_HEIGHT - 1 - raw_y) : 0;
    point->touched = true;
    return ESP_OK;
}
