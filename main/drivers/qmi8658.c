#include "drivers/qmi8658.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"

#include "board_bus.h"
#include "board_pins.h"

#define TAG "QMI8658"
#define QMI8658_REG_WHOAMI 0x00
#define QMI8658_REG_CTRL1 0x02
#define QMI8658_REG_CTRL7 0x0A
#define QMI8658_REG_ACC_X_L 0x35
#define QMI8658_REG_GYR_X_L 0x3B
#define QMI8658_WHOAMI_VALUE 0x05

static bool s_ready = false;

esp_err_t qmi8658_init(void)
{
    if (s_ready) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(board_i2c_init(), TAG, "i2c");

    uint8_t whoami = 0;
    esp_err_t err = board_i2c_read(BOARD_QMI8658_I2C_ADDR, QMI8658_REG_WHOAMI, &whoami, 1);
    if (err == ESP_OK && whoami != QMI8658_WHOAMI_VALUE) {
        ESP_LOGW(TAG, "unexpected WHOAMI 0x%02X", whoami);
    }

    uint8_t ctrl1 = 0x60; // Enable accelerometer + gyro @ 104 Hz
    board_i2c_write(BOARD_QMI8658_I2C_ADDR, QMI8658_REG_CTRL1, &ctrl1, 1);
    uint8_t ctrl7 = 0x03; // Normal power
    board_i2c_write(BOARD_QMI8658_I2C_ADDR, QMI8658_REG_CTRL7, &ctrl7, 1);

    s_ready = true;
    return ESP_OK;
}

esp_err_t qmi8658_read_sample(qmi8658_sample_t *sample)
{
    if (!sample) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(sample, 0, sizeof(*sample));

    uint8_t accel_buf[6];
    esp_err_t err = board_i2c_read(BOARD_QMI8658_I2C_ADDR, QMI8658_REG_ACC_X_L, accel_buf, sizeof(accel_buf));
    if (err != ESP_OK) {
        return err;
    }
    uint8_t gyro_buf[6];
    err = board_i2c_read(BOARD_QMI8658_I2C_ADDR, QMI8658_REG_GYR_X_L, gyro_buf, sizeof(gyro_buf));
    if (err != ESP_OK) {
        return err;
    }

    for (int i = 0; i < 3; ++i) {
        sample->accel[i] = (int16_t)((accel_buf[2 * i + 1] << 8) | accel_buf[2 * i]);
        sample->gyro[i] = (int16_t)((gyro_buf[2 * i + 1] << 8) | gyro_buf[2 * i]);
    }
    return ESP_OK;
}
