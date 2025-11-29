#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    uint16_t x;
    uint16_t y;
    bool touched;
} ft3168_point_t;

esp_err_t ft3168_init(void);
esp_err_t ft3168_read_point(ft3168_point_t *point);
