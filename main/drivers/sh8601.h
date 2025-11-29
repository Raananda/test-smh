#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"

typedef struct {
    spi_host_device_t host;
    int sclk_io_num;
    int cs_io_num;
    int data0_io_num;
    int data1_io_num;
    int data2_io_num;
    int data3_io_num;
    int dc_io_num;
    int rst_io_num;
    int backlight_io_num;
    uint32_t clock_hz;
    uint16_t width;
    uint16_t height;
} sh8601_config_t;

typedef struct {
    spi_device_handle_t spi;
    gpio_num_t dc_gpio;
    gpio_num_t rst_gpio;
    gpio_num_t backlight_gpio;
    ledc_channel_t backlight_channel;
    bool backlight_ready;
    uint16_t width;
    uint16_t height;
} sh8601_t;

esp_err_t sh8601_init(const sh8601_config_t *cfg, sh8601_t *panel);
esp_err_t sh8601_draw_bitmap(sh8601_t *panel, int x1, int y1, int x2, int y2, const void *color_data);
void sh8601_set_backlight(sh8601_t *panel, uint8_t percent);
