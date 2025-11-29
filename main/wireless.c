#include "wireless.h"

#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "board_pins.h"

#define TAG "HUB_WIRELESS"
#define WIRELESS_QUEUE_DEPTH 10
#define PROTOCOL_VERSION 1

typedef struct __attribute__((packed)) {
    uint8_t version;
    uint8_t mag_id;
    uint16_t current_bullets;
    uint16_t max_capacity;
    uint8_t battery_percent;
    uint8_t flags;
    uint16_t checksum;
} smartmag_packet_v1_t;

static QueueHandle_t s_packet_queue = NULL;
static wireless_stats_t s_stats = {0};

static uint16_t checksum16(const uint8_t *data, size_t len)
{
    uint16_t acc = 0;
    for (size_t i = 0; i < len; ++i) {
        acc += data[i];
    }
    return acc;
}

static bool parse_packet(const uint8_t *data, int len, mag_update_t *out, int8_t rssi)
{
    if (len < (int)sizeof(smartmag_packet_v1_t)) {
        return false;
    }

    const smartmag_packet_v1_t *pkt = (const smartmag_packet_v1_t *)data;
    if (pkt->version != PROTOCOL_VERSION) {
        ESP_LOGW(TAG, "protocol version mismatch (%u)", pkt->version);
        return false;
    }

    uint16_t expect = checksum16(data, sizeof(smartmag_packet_v1_t) - sizeof(pkt->checksum));
    if (expect != pkt->checksum) {
        ESP_LOGW(TAG, "checksum failed exp=%u got=%u", expect, pkt->checksum);
        return false;
    }

    out->proto_version = pkt->version;
    out->mag_id = pkt->mag_id;
    out->current_bullets = pkt->current_bullets;
    out->max_capacity = pkt->max_capacity;
    out->battery_percent = pkt->battery_percent;
    out->flags = pkt->flags;
    out->rssi = rssi;
    out->timestamp_ms = (uint32_t)(esp_timer_get_time() / 1000ULL);
    return true;
}

static void espnow_recv_cb(const esp_now_recv_info_t *recv_info, const uint8_t *data, int data_len)
{
    if (!s_packet_queue) {
        return;
    }

    int8_t rssi = 0;
    if (recv_info && recv_info->rx_ctrl) {
        rssi = recv_info->rx_ctrl->rssi;
    }
    mag_update_t update;
    if (!parse_packet(data, data_len, &update, rssi)) {
        s_stats.packets_invalid++;
        return;
    }

    s_stats.packets_rx++;
    s_stats.last_rssi = update.rssi;
    if (xQueueSendFromISR(s_packet_queue, &update, NULL) != pdTRUE) {
        ESP_LOGW(TAG, "wireless queue full, dropping packet");
    }
}

static esp_err_t init_wifi_stack(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_MIN_MODEM));
    ESP_ERROR_CHECK(esp_wifi_set_channel(BOARD_WIRELESS_CHANNEL, WIFI_SECOND_CHAN_NONE));
    return ESP_OK;
}

esp_err_t wireless_init(void)
{
    if (!s_packet_queue) {
        s_packet_queue = xQueueCreate(WIRELESS_QUEUE_DEPTH, sizeof(mag_update_t));
        ESP_RETURN_ON_FALSE(s_packet_queue != NULL, ESP_ERR_NO_MEM, TAG, "queue alloc");
    }

    esp_err_t err = init_wifi_stack();
    if (err != ESP_OK) {
        return err;
    }

    err = esp_now_init();
    if (err == ESP_ERR_ESPNOW_EXIST) {
        err = ESP_OK;
    }
    ESP_RETURN_ON_ERROR(err, TAG, "esp_now_init failed");

    ESP_RETURN_ON_ERROR(esp_now_register_recv_cb(espnow_recv_cb), TAG, "register_recv_cb failed");
    ESP_LOGI(TAG, "ESP-NOW initialized on channel %d", BOARD_WIRELESS_CHANNEL);
    return ESP_OK;
}

bool wireless_wait_for_packet(mag_update_t *update, TickType_t ticks_to_wait)
{
    if (!s_packet_queue || !update) {
        return false;
    }
    return xQueueReceive(s_packet_queue, update, ticks_to_wait) == pdTRUE;
}

void wireless_get_stats(wireless_stats_t *stats)
{
    if (!stats) {
        return;
    }
    *stats = s_stats;
}
