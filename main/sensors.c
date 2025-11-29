#include "sensors.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "board_bus.h"
#include "board_pins.h"
#include "drivers/pcf85063.h"
#include "drivers/qmi8658.h"

#define TAG "HUB_SENSORS"
#define TIME_REFRESH_INTERVAL_MS 1000
#define MOTION_THRESHOLD_G2 0.04f

static sensor_motion_state_t s_motion_state = SENSOR_MOTION_STILL;
static struct tm s_cached_time = {0};
static uint32_t s_last_time_read_ms = 0;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

esp_err_t sensors_init(void)
{
    ESP_RETURN_ON_ERROR(board_i2c_init(), TAG, "i2c init failed");
    ESP_RETURN_ON_ERROR(qmi8658_init(), TAG, "imu init failed");
    ESP_RETURN_ON_ERROR(pcf85063_init(), TAG, "rtc init failed");
    sensors_poll();
    return ESP_OK;
}

void sensors_poll(void)
{
    qmi8658_sample_t sample;
    if (qmi8658_read_sample(&sample) == ESP_OK) {
        float ax = sample.accel[0] / 16384.0f;
        float ay = sample.accel[1] / 16384.0f;
        float az = sample.accel[2] / 16384.0f;
        float magnitude = ax * ax + ay * ay + az * az;
        s_motion_state = (fabsf(magnitude - 1.0f) > MOTION_THRESHOLD_G2) ? SENSOR_MOTION_MOVING : SENSOR_MOTION_STILL;
    }

    uint32_t now = now_ms();
    if ((now - s_last_time_read_ms) > TIME_REFRESH_INTERVAL_MS) {
        struct tm tm_now;
        if (pcf85063_get_time(&tm_now) == ESP_OK) {
            s_cached_time = tm_now;
            s_last_time_read_ms = now;
        }
    }
}

sensor_motion_state_t sensors_get_motion_state(void)
{
    return s_motion_state;
}

esp_err_t sensors_get_time(struct tm *out)
{
    if (!out) {
        return ESP_ERR_INVALID_ARG;
    }
    *out = s_cached_time;
    return ESP_OK;
}

void sensors_format_time(char *buffer, size_t length)
{
    if (!buffer || length == 0) {
        return;
    }
    snprintf(buffer, length, "%02d:%02d", s_cached_time.tm_hour, s_cached_time.tm_min);
}
