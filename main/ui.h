#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#include "config.h"
#include "mag_store.h"
#include "sensors.h"

#define UI_MAX_MAG_CARDS 8

esp_err_t ui_init(const hub_config_t *cfg);
void ui_process(void);
void ui_set_mag_data(const mag_record_t *records, size_t count);
void ui_set_motion_state(sensor_motion_state_t state);
void ui_set_time_text(const char *text);
void ui_note_activity(void);
uint32_t ui_last_activity_ms(void);
void ui_set_brightness(uint8_t percent);
