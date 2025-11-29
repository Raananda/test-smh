#include "audio.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "config.h"
#include "board_bus.h"
#include "board_pins.h"
#include "drivers/es8311.h"

#define TAG "HUB_AUDIO"

typedef enum {
    AUDIO_EVENT_OFFLINE,
    AUDIO_EVENT_LOW,
} audio_event_type_t;

typedef struct {
    audio_event_type_t type;
    uint8_t mag_id;
    uint16_t bullets;
} audio_event_t;

static QueueHandle_t s_audio_queue = NULL;
static bool s_audio_enabled = false;

esp_err_t audio_init(bool enable_output)
{
    s_audio_enabled = enable_output;
    s_audio_queue = xQueueCreate(8, sizeof(audio_event_t));
    if (!s_audio_queue) {
        return ESP_ERR_NO_MEM;
    }

    if (s_audio_enabled) {
        es8311_config_t cfg = {
            .i2c_addr = BOARD_AUDIO_I2C_ADDR,
            .i2c_port = board_i2c_port(),
            .mclk_hz = 12 * 1000 * 1000,
        };
        esp_err_t err = es8311_init(&cfg);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "codec init failed: %s", esp_err_to_name(err));
            s_audio_enabled = false;
        }
    }
    return ESP_OK;
}

static void queue_event(audio_event_type_t type, uint8_t mag_id, uint16_t bullets)
{
    if (!s_audio_queue) {
        return;
    }
    audio_event_t evt = {
        .type = type,
        .mag_id = mag_id,
        .bullets = bullets,
    };
    xQueueSend(s_audio_queue, &evt, 0);
}

void audio_notify_mag_offline(uint8_t mag_id)
{
    queue_event(AUDIO_EVENT_OFFLINE, mag_id, 0);
}

void audio_notify_mag_low(uint8_t mag_id, uint16_t current_bullets)
{
    queue_event(AUDIO_EVENT_LOW, mag_id, current_bullets);
}

static void play_tone(uint16_t freq_hz, uint16_t duration_ms)
{
    if (s_audio_enabled) {
        es8311_play_beep(freq_hz, duration_ms);
    } else {
        ESP_LOGI(TAG, "Beep %uHz %ums (codec disabled)", freq_hz, duration_ms);
    }
}

void audio_task(void *arg)
{
    (void)arg;
    audio_event_t evt;
    while (true) {
        if (xQueueReceive(s_audio_queue, &evt, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (evt.type) {
            case AUDIO_EVENT_OFFLINE:
                play_tone(900, 100);
                break;
            case AUDIO_EVENT_LOW:
                play_tone(600, 120);
                break;
            default:
                break;
        }
    }
}
