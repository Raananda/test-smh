#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "audio.h"
#include "config.h"
#include "mag_store.h"
#include "sensors.h"
#include "ui.h"
#include "wireless.h"

#define TAG "HUB_MAIN"
#define UI_TASK_STACK 8192
#define WIRELESS_TASK_STACK 4096
#define HOUSEKEEPING_TASK_STACK 4096
#define AUDIO_TASK_STACK 4096

static void wireless_task(void *arg);
static void ui_task(void *arg);
static void housekeeping_task(void *arg);

static uint16_t s_last_bullet_counts[256];
static bool s_low_alerted[256];
static mag_status_t s_prev_status[256];
static bool s_status_valid[256];

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    init_nvs();
    ESP_ERROR_CHECK(config_module_init());
    const hub_config_t *cfg = config_get();

    mag_store_init(cfg->max_magazines);
    ESP_ERROR_CHECK(wireless_init());
    ESP_ERROR_CHECK(sensors_init());
    ESP_ERROR_CHECK(ui_init(cfg));
    ESP_ERROR_CHECK(audio_init(cfg->audio_enabled));

    xTaskCreatePinnedToCore(wireless_task, "wireless_task", WIRELESS_TASK_STACK, NULL, 6, NULL, 0);
    xTaskCreatePinnedToCore(ui_task, "ui_task", UI_TASK_STACK, NULL, 5, NULL, 1);
    xTaskCreate(housekeeping_task, "housekeeping_task", HOUSEKEEPING_TASK_STACK, NULL, 4, NULL);
    xTaskCreate(audio_task, "audio_task", AUDIO_TASK_STACK, NULL, 4, NULL);
}

static void handle_low_bullets(uint8_t mag_id, uint16_t bullets, const hub_config_t *cfg)
{
    if (!cfg->audio_enabled) {
        return;
    }
    bool below = bullets <= cfg->critical_bullet_threshold;
    if (below && !s_low_alerted[mag_id]) {
        audio_notify_mag_low(mag_id, bullets);
        s_low_alerted[mag_id] = true;
    } else if (!below) {
        s_low_alerted[mag_id] = false;
    }
    s_last_bullet_counts[mag_id] = bullets;
}

static void wireless_task(void *arg)
{
    (void)arg;
    const hub_config_t *cfg = config_get();
    mag_update_t update;
    while (true) {
        if (!wireless_wait_for_packet(&update, portMAX_DELAY)) {
            continue;
        }
        mag_store_update(&update);
        handle_low_bullets(update.mag_id, update.current_bullets, cfg);
        ui_note_activity();
    }
}

static void update_status_transitions(const mag_record_t *records, size_t count, const hub_config_t *cfg)
{
    for (size_t i = 0; i < count; ++i) {
        uint8_t id = records[i].mag_id;
        mag_status_t prev = s_status_valid[id] ? s_prev_status[id] : MAG_STATUS_OFFLINE;
        if (!s_status_valid[id] || prev != records[i].status) {
            if (records[i].status == MAG_STATUS_OFFLINE && cfg->audio_enabled) {
                audio_notify_mag_offline(id);
            }
            s_prev_status[id] = records[i].status;
            s_status_valid[id] = true;
        }
    }
}

static void ui_task(void *arg)
{
    (void)arg;
    mag_record_t snapshot[UI_MAX_MAG_CARDS];
    while (true) {
        size_t count = mag_store_snapshot(snapshot, UI_MAX_MAG_CARDS);
        ui_set_mag_data(snapshot, count);
        ui_set_motion_state(sensors_get_motion_state());
        char time_str[8] = {0};
        sensors_format_time(time_str, sizeof(time_str));
        ui_set_time_text(time_str);
        ui_process();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void housekeeping_task(void *arg)
{
    (void)arg;
    const hub_config_t *cfg = config_get();
    mag_record_t snapshot[UI_MAX_MAG_CARDS];
    while (true) {
        sensors_poll();
        uint32_t now = (uint32_t)(esp_timer_get_time() / 1000ULL);
        mag_store_tick(now, cfg->mag_offline_timeout_ms);
        size_t count = mag_store_snapshot(snapshot, UI_MAX_MAG_CARDS);
        update_status_transitions(snapshot, count, cfg);

        uint32_t inactive_ms = now - ui_last_activity_ms();
        if (inactive_ms > cfg->display_dim_timeout_ms) {
            ui_set_brightness(cfg->brightness_dim);
        } else {
            ui_set_brightness(cfg->brightness_active);
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
