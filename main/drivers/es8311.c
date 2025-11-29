#include "drivers/es8311.h"

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "board_bus.h"
#include "board_pins.h"

#define TAG "ES8311"

static es8311_config_t s_cfg = {0};

static esp_err_t write_reg(uint8_t reg, uint8_t value)
{
    return board_i2c_write(s_cfg.i2c_addr, reg, &value, 1);
}

esp_err_t es8311_init(const es8311_config_t *cfg)
{
    if (!cfg) {
        return ESP_ERR_INVALID_ARG;
    }
    s_cfg = *cfg;
    ESP_RETURN_ON_ERROR(board_i2c_init(), TAG, "i2c");

    // Basic reset + power up sequence (simplified).
    ESP_RETURN_ON_ERROR(write_reg(0x00, 0x80), TAG, "reset");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(write_reg(0x00, 0x00), TAG, "leave reset");
    ESP_RETURN_ON_ERROR(write_reg(0x01, 0x3F), TAG, "clock cfg");
    ESP_RETURN_ON_ERROR(write_reg(0x02, 0x10), TAG, "pll cfg");
    ESP_RETURN_ON_ERROR(write_reg(0x0A, 0x1F), TAG, "dac cfg");
    ESP_RETURN_ON_ERROR(write_reg(0x31, 0x70), TAG, "spk drv");
    ESP_LOGI(TAG, "codec initialized (stub)");
    return ESP_OK;
}

void es8311_play_beep(uint16_t freq_hz, uint16_t duration_ms)
{
    (void)freq_hz;
    (void)duration_ms;
    ESP_LOGI(TAG, "Beep %u Hz for %u ms (stub)", freq_hz, duration_ms);
}
