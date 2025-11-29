#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    uint8_t max_magazines;
    uint8_t brightness_active;
    uint8_t brightness_dim;
    uint32_t mag_offline_timeout_ms;
    uint32_t display_dim_timeout_ms;
    bool audio_enabled;
    uint8_t critical_bullet_threshold;
} hub_config_t;

esp_err_t config_module_init(void);
void config_load_defaults_if_needed(void);
esp_err_t config_load_from_nvs(void);
esp_err_t config_save_to_nvs(void);
const hub_config_t *config_get(void);
hub_config_t *config_get_mutable(void);
void config_mark_dirty(void);
bool config_is_dirty(void);
