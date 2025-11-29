#pragma once

#include "esp_err.h"
#include "driver/i2c.h"

esp_err_t board_i2c_init(void);
i2c_port_t board_i2c_port(void);
esp_err_t board_i2c_read(uint8_t addr, uint8_t reg, uint8_t *data, size_t len);
esp_err_t board_i2c_write(uint8_t addr, uint8_t reg, const uint8_t *data, size_t len);
