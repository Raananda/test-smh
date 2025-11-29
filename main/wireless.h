#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "mag_store.h"

typedef struct {
    uint32_t packets_rx;
    uint32_t packets_invalid;
    int8_t last_rssi;
} wireless_stats_t;

esp_err_t wireless_init(void);
bool wireless_wait_for_packet(mag_update_t *update, TickType_t ticks_to_wait);
void wireless_get_stats(wireless_stats_t *stats);
