#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t audio_init(bool enable_output);
void audio_notify_mag_offline(uint8_t mag_id);
void audio_notify_mag_low(uint8_t mag_id, uint16_t current_bullets);
void audio_task(void *arg);
