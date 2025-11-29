#include "mag_store.h"

#include <limits.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"

#define TAG "HUB_MAG"
#define MAG_STORE_LIMIT 8
#define ONLINE_THRESHOLD_MS (10 * 1000)

static mag_record_t s_records[MAG_STORE_LIMIT];
static uint8_t s_max_slots = MAG_STORE_LIMIT;
static uint32_t s_last_activity_ms = 0;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

static mag_record_t *find_record(uint8_t mag_id)
{
    for (size_t i = 0; i < s_max_slots; ++i) {
        if (s_records[i].in_use && s_records[i].mag_id == mag_id) {
            return &s_records[i];
        }
    }
    return NULL;
}

static mag_record_t *allocate_slot(void)
{
    for (size_t i = 0; i < s_max_slots; ++i) {
        if (!s_records[i].in_use) {
            s_records[i].in_use = true;
            return &s_records[i];
        }
    }

    // Replace the stalest record if we run out of slots.
    size_t replace_idx = 0;
    uint32_t oldest = 0;
    uint32_t now = now_ms();
    for (size_t i = 0; i < s_max_slots; ++i) {
        uint32_t age = now - s_records[i].last_seen_ms;
        if (age >= oldest) {
            oldest = age;
            replace_idx = i;
        }
    }
    ESP_LOGW(TAG, "Replacing record slot %zu due to capacity", replace_idx);
    return &s_records[replace_idx];
}

void mag_store_init(uint8_t max_slots)
{
    s_max_slots = (max_slots > MAG_STORE_LIMIT) ? MAG_STORE_LIMIT : max_slots;
    memset(s_records, 0, sizeof(s_records));
    s_last_activity_ms = now_ms();
}

void mag_store_update(const mag_update_t *update)
{
    if (!update) {
        return;
    }

    mag_record_t *rec = find_record(update->mag_id);
    if (!rec) {
        rec = allocate_slot();
    }

    rec->in_use = true;
    rec->mag_id = update->mag_id;
    rec->current_bullets = update->current_bullets;
    rec->max_capacity = update->max_capacity;
    rec->battery_percent = update->battery_percent;
    rec->rssi = update->rssi;
    rec->last_seen_ms = update->timestamp_ms ? update->timestamp_ms : now_ms();
    rec->status = MAG_STATUS_ONLINE;

    s_last_activity_ms = now_ms();
}

size_t mag_store_snapshot(mag_record_t *out, size_t max_items)
{
    if (!out || max_items == 0) {
        return 0;
    }

    size_t count = 0;
    for (size_t i = 0; i < s_max_slots && count < max_items; ++i) {
        if (!s_records[i].in_use) {
            continue;
        }
        out[count++] = s_records[i];
    }
    return count;
}

void mag_store_tick(uint32_t now, uint32_t offline_timeout_ms)
{
    for (size_t i = 0; i < s_max_slots; ++i) {
        if (!s_records[i].in_use) {
            continue;
        }

        uint32_t age = now - s_records[i].last_seen_ms;
        if (age >= offline_timeout_ms) {
            s_records[i].status = MAG_STATUS_OFFLINE;
        } else if (age >= ONLINE_THRESHOLD_MS) {
            s_records[i].status = MAG_STATUS_STALE;
        } else {
            s_records[i].status = MAG_STATUS_ONLINE;
        }
    }
}

uint32_t mag_store_last_activity_ms(void)
{
    return s_last_activity_ms;
}

uint8_t mag_store_max_slots(void)
{
    return s_max_slots;
}
