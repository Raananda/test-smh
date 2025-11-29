#pragma once

#include <stdint.h>

#include "esp_err.h"

typedef struct {
    int16_t accel[3];
    int16_t gyro[3];
} qmi8658_sample_t;

esp_err_t qmi8658_init(void);
esp_err_t qmi8658_read_sample(qmi8658_sample_t *sample);
