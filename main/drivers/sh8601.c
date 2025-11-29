#include "drivers/sh8601.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "SH8601"
#define BACKLIGHT_TIMER LEDC_TIMER_0
#define BACKLIGHT_MODE LEDC_LOW_SPEED_MODE
#define BACKLIGHT_CHANNEL LEDC_CHANNEL_0
#define BACKLIGHT_FREQ_HZ 2000

static bool s_bus_initialized = false;

static esp_err_t init_backlight(sh8601_t *panel, int gpio_num)
{
    if (gpio_num < 0) {
        return ESP_OK;
    }

    ledc_timer_config_t timer_cfg = {
        .speed_mode = BACKLIGHT_MODE,
        .timer_num = BACKLIGHT_TIMER,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = BACKLIGHT_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_cfg), TAG, "ledc timer");

    ledc_channel_config_t ch_cfg = {
        .gpio_num = gpio_num,
        .speed_mode = BACKLIGHT_MODE,
        .channel = BACKLIGHT_CHANNEL,
        .timer_sel = BACKLIGHT_TIMER,
        .duty = 0,
        .hpoint = 0,
        .flags.output_invert = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ch_cfg), TAG, "ledc channel");
    panel->backlight_channel = BACKLIGHT_CHANNEL;
    panel->backlight_gpio = gpio_num;
    panel->backlight_ready = true;
    return ESP_OK;
}

static esp_err_t send_bytes(sh8601_t *panel, const uint8_t *data, size_t len)
{
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = data,
    };
    return spi_device_polling_transmit(panel->spi, &t);
}

static esp_err_t send_cmd(sh8601_t *panel, uint8_t cmd, const uint8_t *data, size_t len)
{
    gpio_set_level(panel->dc_gpio, 0);
    ESP_RETURN_ON_ERROR(send_bytes(panel, &cmd, 1), TAG, "cmd");
    if (len && data) {
        gpio_set_level(panel->dc_gpio, 1);
        ESP_RETURN_ON_ERROR(send_bytes(panel, data, len), TAG, "data");
    }
    return ESP_OK;
}

static esp_err_t reset_panel(const sh8601_config_t *cfg)
{
    if (cfg->rst_io_num < 0) {
        return ESP_OK;
    }
    gpio_config_t rst_cfg = {
        .pin_bit_mask = 1ULL << cfg->rst_io_num,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&rst_cfg));
    gpio_set_level(cfg->rst_io_num, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(cfg->rst_io_num, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(cfg->rst_io_num, 1);
    vTaskDelay(pdMS_TO_TICKS(120));
    return ESP_OK;
}

static esp_err_t init_bus(const sh8601_config_t *cfg)
{
    if (s_bus_initialized) {
        return ESP_OK;
    }
    spi_bus_config_t buscfg = {
        .sclk_io_num = cfg->sclk_io_num,
        .data0_io_num = cfg->data0_io_num,
        .data1_io_num = cfg->data1_io_num,
        .data2_io_num = cfg->data2_io_num,
        .data3_io_num = cfg->data3_io_num,
        .max_transfer_sz = cfg->width * cfg->height * 2,
        .flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS | SPICOMMON_BUSFLAG_QUAD,
    };
    esp_err_t err = spi_bus_initialize(cfg->host, &buscfg, SPI_DMA_CH_AUTO);
    if (err == ESP_ERR_INVALID_STATE) {
        err = ESP_OK;
    }
    if (err == ESP_OK) {
        s_bus_initialized = true;
    }
    return err;
}

static esp_err_t init_device(const sh8601_config_t *cfg, sh8601_t *panel)
{
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = cfg->clock_hz,
        .mode = 0,
        .spics_io_num = cfg->cs_io_num,
        .queue_size = 6,
        .flags = SPI_DEVICE_NO_DUMMY,
    };
    return spi_bus_add_device(cfg->host, &devcfg, &panel->spi);
}

static esp_err_t init_gpio(const sh8601_config_t *cfg, sh8601_t *panel)
{
    if (cfg->dc_io_num >= 0) {
        gpio_config_t io_cfg = {
            .pin_bit_mask = (1ULL << cfg->dc_io_num),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&io_cfg), TAG, "dc gpio");
        panel->dc_gpio = cfg->dc_io_num;
    }

    if (cfg->rst_io_num >= 0) {
        gpio_config_t io_cfg = {
            .pin_bit_mask = (1ULL << cfg->rst_io_num),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&io_cfg), TAG, "rst gpio");
        panel->rst_gpio = cfg->rst_io_num;
    }

    return init_backlight(panel, cfg->backlight_io_num);
}

static esp_err_t panel_init_sequence(sh8601_t *panel)
{
    // Basic init sequence based on SH8601 datasheet. Values are placeholders and may require tuning.
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x11, NULL, 0), TAG, "sleep out");
    vTaskDelay(pdMS_TO_TICKS(120));

    uint8_t pixel_format = 0x55; // 16-bit
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x3A, &pixel_format, 1), TAG, "pixel fmt");

    uint8_t madctl = 0x00;
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x36, &madctl, 1), TAG, "madctl");

    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x29, NULL, 0), TAG, "display on");
    return ESP_OK;
}

esp_err_t sh8601_init(const sh8601_config_t *cfg, sh8601_t *panel)
{
    if (!cfg || !panel) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(panel, 0, sizeof(*panel));
    panel->width = cfg->width;
    panel->height = cfg->height;

    ESP_RETURN_ON_ERROR(init_bus(cfg), TAG, "bus init");
    ESP_RETURN_ON_ERROR(init_device(cfg, panel), TAG, "device init");
    ESP_RETURN_ON_ERROR(init_gpio(cfg, panel), TAG, "gpio init");
    ESP_RETURN_ON_ERROR(reset_panel(cfg), TAG, "reset");
    ESP_RETURN_ON_ERROR(panel_init_sequence(panel), TAG, "sequence");
    return ESP_OK;
}

esp_err_t sh8601_draw_bitmap(sh8601_t *panel, int x1, int y1, int x2, int y2, const void *color_data)
{
    if (!panel || !color_data) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t col_data[4] = { (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF), (uint8_t)(x2 >> 8), (uint8_t)(x2 & 0xFF) };
    uint8_t row_data[4] = { (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF), (uint8_t)(y2 >> 8), (uint8_t)(y2 & 0xFF) };
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x2A, col_data, sizeof(col_data)), TAG, "set col");
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x2B, row_data, sizeof(row_data)), TAG, "set row");
    size_t bytes = (size_t)(x2 - x1 + 1) * (y2 - y1 + 1) * 2;
    ESP_RETURN_ON_ERROR(send_cmd(panel, 0x2C, (const uint8_t *)color_data, bytes), TAG, "mem write");
    return ESP_OK;
}

void sh8601_set_backlight(sh8601_t *panel, uint8_t percent)
{
    if (!panel || !panel->backlight_ready) {
        return;
    }
    uint32_t duty = (percent > 100 ? 100 : percent) * ((1 << 10) - 1) / 100;
    ledc_set_duty(BACKLIGHT_MODE, panel->backlight_channel, duty);
    ledc_update_duty(BACKLIGHT_MODE, panel->backlight_channel);
}
