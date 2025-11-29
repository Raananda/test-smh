#include "config.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "HUB_CFG";
static const char *kNvsNamespace = "hub_cfg";
static const char *kNvsKey = "cfg";

static hub_config_t s_config;
static bool s_defaults_loaded = false;
static bool s_dirty = false;

void config_load_defaults_if_needed(void)
{
    if (s_defaults_loaded) {
        return;
    }

    s_config.max_magazines = 8;
    s_config.brightness_active = 90;
    s_config.brightness_dim = 25;
    s_config.mag_offline_timeout_ms = 60 * 1000;
    s_config.display_dim_timeout_ms = 15 * 1000;
    s_config.audio_enabled = true;
    s_config.critical_bullet_threshold = 5;

    s_defaults_loaded = true;
}

esp_err_t config_load_from_nvs(void)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_open failed (%s)", esp_err_to_name(err));
        return err;
    }

    size_t size = sizeof(s_config);
    err = nvs_get_blob(handle, kNvsKey, &s_config, &size);
    nvs_close(handle);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "config not found in NVS, keeping defaults");
        err = ESP_ERR_NOT_FOUND;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_get_blob failed (%s)", esp_err_to_name(err));
    }

    s_dirty = false;
    return err;
}

esp_err_t config_save_to_nvs(void)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed (%s)", esp_err_to_name(err));
        return err;
    }

    err = nvs_set_blob(handle, kNvsKey, &s_config, sizeof(s_config));
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err == ESP_OK) {
        s_dirty = false;
        ESP_LOGI(TAG, "configuration saved to NVS");
    } else {
        ESP_LOGE(TAG, "failed saving config (%s)", esp_err_to_name(err));
    }

    return err;
}

esp_err_t config_module_init(void)
{
    config_load_defaults_if_needed();
    esp_err_t err = config_load_from_nvs();
    if (err == ESP_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "writing default configuration to NVS");
        err = config_save_to_nvs();
    }
    return err;
}

const hub_config_t *config_get(void)
{
    return &s_config;
}

hub_config_t *config_get_mutable(void)
{
    return &s_config;
}

void config_mark_dirty(void)
{
    s_dirty = true;
}

bool config_is_dirty(void)
{
    return s_dirty;
}
