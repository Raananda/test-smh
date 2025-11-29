#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "esp_err.h"

typedef enum {
    SENSOR_MOTION_STILL = 0,
    SENSOR_MOTION_MOVING,
} sensor_motion_state_t;

esp_err_t sensors_init(void);
void sensors_poll(void);
sensor_motion_state_t sensors_get_motion_state(void);
esp_err_t sensors_get_time(struct tm *out);
void sensors_format_time(char *buffer, size_t length);
