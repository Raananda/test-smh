#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "driver/i2c.h"

typedef struct {
    uint8_t i2c_addr;
    i2c_port_t i2c_port;
    uint32_t mclk_hz;
} es8311_config_t;

esp_err_t es8311_init(const es8311_config_t *cfg);
void es8311_play_beep(uint16_t freq_hz, uint16_t duration_ms);
