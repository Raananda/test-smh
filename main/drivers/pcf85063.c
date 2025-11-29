#include "drivers/pcf85063.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"

#include "board_bus.h"
#include "board_pins.h"

#define TAG "PCF85063"
#define PCF85063_REG_CTRL1 0x00
#define PCF85063_REG_TIME  0x04

static inline uint8_t to_bcd(int value)
{
    return (uint8_t)(((value / 10) << 4) | (value % 10));
}

static inline int from_bcd(uint8_t value)
{
    return ((value >> 4) * 10) + (value & 0x0F);
}

esp_err_t pcf85063_init(void)
{
    ESP_RETURN_ON_ERROR(board_i2c_init(), TAG, "i2c");
    uint8_t ctrl1 = 0x00;
    return board_i2c_write(BOARD_PCF85063_I2C_ADDR, PCF85063_REG_CTRL1, &ctrl1, 1);
}

esp_err_t pcf85063_get_time(struct tm *out)
{
    if (!out) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t buf[7];
    esp_err_t err = board_i2c_read(BOARD_PCF85063_I2C_ADDR, PCF85063_REG_TIME, buf, sizeof(buf));
    if (err != ESP_OK) {
        return err;
    }
    out->tm_sec = from_bcd(buf[0] & 0x7F);
    out->tm_min = from_bcd(buf[1] & 0x7F);
    out->tm_hour = from_bcd(buf[2] & 0x3F);
    out->tm_mday = from_bcd(buf[3] & 0x3F);
    out->tm_wday = from_bcd(buf[4] & 0x07);
    out->tm_mon = from_bcd(buf[5] & 0x1F) - 1;
    out->tm_year = from_bcd(buf[6]) + 100; // years since 1900
    return ESP_OK;
}

esp_err_t pcf85063_set_time(const struct tm *in)
{
    if (!in) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t buf[7];
    buf[0] = to_bcd(in->tm_sec);
    buf[1] = to_bcd(in->tm_min);
    buf[2] = to_bcd(in->tm_hour);
    buf[3] = to_bcd(in->tm_mday);
    buf[4] = to_bcd(in->tm_wday);
    buf[5] = to_bcd(in->tm_mon + 1);
    buf[6] = to_bcd((in->tm_year + 1900) % 100);
    return board_i2c_write(BOARD_PCF85063_I2C_ADDR, PCF85063_REG_TIME, buf, sizeof(buf));
}
