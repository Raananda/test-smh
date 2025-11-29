#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MAG_STATUS_OFFLINE = 0,
    MAG_STATUS_STALE,
    MAG_STATUS_ONLINE,
} mag_status_t;

typedef struct {
    uint8_t proto_version;
    uint8_t mag_id;
    uint16_t current_bullets;
    uint16_t max_capacity;
    uint8_t battery_percent;
    uint8_t flags;
    int8_t rssi;
    uint32_t timestamp_ms;
} mag_update_t;

typedef struct {
    bool in_use;
    uint8_t mag_id;
    uint16_t current_bullets;
    uint16_t max_capacity;
    uint8_t battery_percent;
    int8_t rssi;
    uint32_t last_seen_ms;
    mag_status_t status;
} mag_record_t;

void mag_store_init(uint8_t max_slots);
void mag_store_update(const mag_update_t *update);
size_t mag_store_snapshot(mag_record_t *out, size_t max_items);
void mag_store_tick(uint32_t now_ms, uint32_t offline_timeout_ms);
uint32_t mag_store_last_activity_ms(void);
uint8_t mag_store_max_slots(void);
