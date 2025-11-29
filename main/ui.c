#include "ui.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "board_pins.h"
#include "drivers/ft3168.h"
#include "drivers/sh8601.h"

#define TAG "HUB_UI"
#define LVGL_BUFFER_LINES 40

typedef struct {
    lv_obj_t *card;
    lv_obj_t *label_id;
    lv_obj_t *label_count;
    lv_obj_t *label_status;
    lv_obj_t *battery_bar;
    lv_obj_t *battery_label;
    uint8_t mag_id;
} mag_widget_t;

static sh8601_t s_panel = {0};
static lv_color_t *s_buf1 = NULL;
static lv_color_t *s_buf2 = NULL;
static lv_disp_draw_buf_t s_draw_buf;
static lv_disp_drv_t s_disp_drv;
static lv_indev_drv_t s_touch_drv;
static lv_indev_t *s_touch_indev = NULL;
static esp_timer_handle_t s_lv_tick_timer = NULL;
static mag_widget_t s_widgets[UI_MAX_MAG_CARDS];
static lv_obj_t *s_grid = NULL;
static lv_obj_t *s_time_label = NULL;
static lv_obj_t *s_motion_label = NULL;
static lv_obj_t *s_detail_label = NULL;
static uint32_t s_ui_last_activity_ms = 0;
static sensor_motion_state_t s_motion_state = SENSOR_MOTION_STILL;
static uint8_t s_current_brightness = 0;

static void mag_card_event_cb(lv_event_t *e);

static void lvgl_tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(1);
}

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

void ui_note_activity(void)
{
    s_ui_last_activity_ms = now_ms();
}

uint32_t ui_last_activity_ms(void)
{
    return s_ui_last_activity_ms;
}

static void lvgl_flush_cb(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t const *color_p)
{
    (void)disp_drv;
    int32_t x1 = area->x1;
    int32_t y1 = area->y1;
    int32_t x2 = area->x2;
    int32_t y2 = area->y2;
    int32_t w = x2 - x1 + 1;
    int32_t h = y2 - y1 + 1;
    sh8601_draw_bitmap(&s_panel, x1, y1, x2, y2, color_p);
    lv_disp_flush_ready(disp_drv);
}

static void touch_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    ft3168_point_t point;
    if (ft3168_read_point(&point) == ESP_OK && point.touched) {
        data->state = LV_INDEV_STATE_PR;
        data->point.x = point.x;
        data->point.y = point.y;
        ui_note_activity();
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

static void ensure_widget_created(size_t index)
{
    if (index >= UI_MAX_MAG_CARDS) {
        return;
    }
    mag_widget_t *widget = &s_widgets[index];
    if (widget->card) {
        return;
    }

    widget->card = lv_obj_create(s_grid);
    lv_obj_set_width(widget->card, lv_pct(48));
    lv_obj_set_height(widget->card, LV_SIZE_CONTENT);
    lv_obj_add_flag(widget->card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(widget->card, 8, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->card, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(widget->card, LV_OPA_40, LV_PART_MAIN);

    widget->label_id = lv_label_create(widget->card);
    lv_obj_set_style_text_font(widget->label_id, LV_FONT_DEFAULT, LV_PART_MAIN);
    lv_label_set_text(widget->label_id, "M?");

    widget->label_count = lv_label_create(widget->card);
    lv_label_set_text(widget->label_count, "0 / 0");
    lv_obj_align(widget->label_count, LV_ALIGN_TOP_RIGHT, 0, 0);

    widget->battery_bar = lv_bar_create(widget->card);
    lv_bar_set_range(widget->battery_bar, 0, 100);
    lv_obj_set_size(widget->battery_bar, lv_pct(100), 8);
    lv_obj_align(widget->battery_bar, LV_ALIGN_BOTTOM_MID, 0, 0);

    widget->battery_label = lv_label_create(widget->card);
    lv_label_set_text(widget->battery_label, "0%");
    lv_obj_align_to(widget->battery_label, widget->battery_bar, LV_ALIGN_OUT_TOP_RIGHT, 0, -2);

    widget->label_status = lv_label_create(widget->card);
    lv_label_set_text(widget->label_status, "offline");
    lv_obj_align(widget->label_status, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_add_event_cb(widget->card, mag_card_event_cb, LV_EVENT_CLICKED, (void *)index);
}

static lv_color_t status_color(mag_status_t status)
{
    switch (status) {
        case MAG_STATUS_ONLINE:
            return lv_color_hex(0x48D597);
        case MAG_STATUS_STALE:
            return lv_color_hex(0xE5C06B);
        case MAG_STATUS_OFFLINE:
        default:
            return lv_color_hex(0xB04D4D);
    }
}

void ui_set_mag_data(const mag_record_t *records, size_t count)
{
    if (!records) {
        return;
    }

    for (size_t i = 0; i < UI_MAX_MAG_CARDS; ++i) {
        ensure_widget_created(i);
        if (i >= count) {
            lv_obj_add_flag(s_widgets[i].card, LV_OBJ_FLAG_HIDDEN);
            continue;
        }

        lv_obj_clear_flag(s_widgets[i].card, LV_OBJ_FLAG_HIDDEN);
        const mag_record_t *rec = &records[i];
        s_widgets[i].mag_id = rec->mag_id;

        char id_str[8];
        snprintf(id_str, sizeof(id_str), "M%u", rec->mag_id);
        lv_label_set_text(s_widgets[i].label_id, id_str);

        char count_str[32];
        snprintf(count_str, sizeof(count_str), "%u / %u", rec->current_bullets, rec->max_capacity);
        lv_label_set_text(s_widgets[i].label_count, count_str);

        lv_bar_set_value(s_widgets[i].battery_bar, rec->battery_percent, LV_ANIM_OFF);
        char batt_str[8];
        snprintf(batt_str, sizeof(batt_str), "%u%%", rec->battery_percent);
        lv_label_set_text(s_widgets[i].battery_label, batt_str);

        lv_obj_set_style_text_color(s_widgets[i].label_status, status_color(rec->status), LV_PART_MAIN);
        const char *status_txt = (rec->status == MAG_STATUS_ONLINE) ? "online" :
                                 (rec->status == MAG_STATUS_STALE) ? "stale" : "offline";
        lv_label_set_text(s_widgets[i].label_status, status_txt);
    }
}

static void mag_card_event_cb(lv_event_t *e)
{
    uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
    if (idx >= UI_MAX_MAG_CARDS) {
        return;
    }
    mag_widget_t *w = &s_widgets[idx];
    if (!w->card) {
        return;
    }
    const char *count_str = lv_label_get_text(w->label_count);
    char detail[96];
    snprintf(detail, sizeof(detail), "Mag %u: %s", w->mag_id, count_str ? count_str : \"--\");
    if (s_detail_label) {
        lv_label_set_text(s_detail_label, detail);
    }
    ui_note_activity();
}

void ui_set_motion_state(sensor_motion_state_t state)
{
    s_motion_state = state;
    if (!s_motion_label) {
        return;
    }
    const char *text = (state == SENSOR_MOTION_MOVING) ? "Moving" : "Still";
    lv_label_set_text_fmt(s_motion_label, LV_SYMBOL_REFRESH " %s", text);
}

void ui_set_time_text(const char *text)
{
    if (!s_time_label || !text) {
        return;
    }
    lv_label_set_text_fmt(s_time_label, LV_SYMBOL_HOME " %s", text);
}

static void create_layout(void)
{
    lv_obj_t *screen = lv_scr_act();

    s_time_label = lv_label_create(screen);
    lv_obj_align(s_time_label, LV_ALIGN_TOP_LEFT, 8, 6);
    lv_label_set_text(s_time_label, "--:--");

    s_motion_label = lv_label_create(screen);
    lv_obj_align(s_motion_label, LV_ALIGN_TOP_RIGHT, -8, 6);
    lv_label_set_text(s_motion_label, "Still");

    s_detail_label = lv_label_create(screen);
    lv_obj_align(s_detail_label, LV_ALIGN_BOTTOM_LEFT, 8, -8);
    lv_label_set_text(s_detail_label, "Tap a magazine for details");

    s_grid = lv_obj_create(screen);
    lv_obj_set_size(s_grid, lv_pct(100), lv_pct(100));
    lv_obj_align(s_grid, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_set_flex_flow(s_grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(s_grid, 8, LV_PART_MAIN);
    lv_obj_set_style_pad_all(s_grid, 8, LV_PART_MAIN);
    lv_obj_set_scroll_dir(s_grid, LV_DIR_VER);
}

static esp_err_t init_display(const hub_config_t *cfg)
{
    sh8601_config_t disp_cfg = {
        .host = BOARD_LCD_HOST,
        .sclk_io_num = BOARD_LCD_SCLK,
        .cs_io_num = BOARD_LCD_CS,
        .data0_io_num = BOARD_LCD_DATA0,
        .data1_io_num = BOARD_LCD_DATA1,
        .data2_io_num = BOARD_LCD_DATA2,
        .data3_io_num = BOARD_LCD_DATA3,
        .dc_io_num = BOARD_LCD_DC,
        .rst_io_num = BOARD_LCD_RST,
        .backlight_io_num = BOARD_LCD_BL,
        .clock_hz = 40 * 1000 * 1000,
        .width = BOARD_LCD_WIDTH,
        .height = BOARD_LCD_HEIGHT,
    };
    ESP_RETURN_ON_ERROR(sh8601_init(&disp_cfg, &s_panel), TAG, "display init failed");
    ui_set_brightness(cfg->brightness_active);
    return ESP_OK;
}

static esp_err_t init_lvgl(void)
{
    lv_init();

    size_t buffer_pixels = BOARD_LCD_WIDTH * LVGL_BUFFER_LINES;
    size_t buf_size_bytes = buffer_pixels * sizeof(lv_color_t);
    s_buf1 = heap_caps_malloc(buf_size_bytes, MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
    s_buf2 = heap_caps_malloc(buf_size_bytes, MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
    if (!s_buf1 || !s_buf2) {
        return ESP_ERR_NO_MEM;
    }

    lv_disp_draw_buf_init(&s_draw_buf, s_buf1, s_buf2, buffer_pixels);
    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res = BOARD_LCD_WIDTH;
    s_disp_drv.ver_res = BOARD_LCD_HEIGHT;
    s_disp_drv.flush_cb = lvgl_flush_cb;
    s_disp_drv.draw_buf = &s_draw_buf;
    lv_disp_drv_register(&s_disp_drv);

    const esp_timer_create_args_t tick_args = {
        .callback = lvgl_tick_cb,
        .name = "lv_tick",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&tick_args, &s_lv_tick_timer), TAG, "timer create failed");
    ESP_RETURN_ON_ERROR(esp_timer_start_periodic(s_lv_tick_timer, 1000), TAG, "timer start failed");

    return ESP_OK;
}

static esp_err_t init_touch(void)
{
    ESP_RETURN_ON_ERROR(ft3168_init(), TAG, "touch init failed");
    lv_indev_drv_init(&s_touch_drv);
    s_touch_drv.type = LV_INDEV_TYPE_POINTER;
    s_touch_drv.read_cb = touch_read_cb;
    s_touch_indev = lv_indev_drv_register(&s_touch_drv);
    (void)s_touch_indev;
    return ESP_OK;
}

esp_err_t ui_init(const hub_config_t *cfg)
{
    s_ui_last_activity_ms = now_ms();
    ESP_RETURN_ON_ERROR(init_display(cfg), TAG, "display setup failed");
    ESP_RETURN_ON_ERROR(init_lvgl(), TAG, "lvgl init failed");
    ESP_RETURN_ON_ERROR(init_touch(), TAG, "touch init failed");
    create_layout();
    return ESP_OK;
}

void ui_process(void)
{
    lv_timer_handler();
}

void ui_set_brightness(uint8_t percent)
{
    if (percent == s_current_brightness) {
        return;
    }
    sh8601_set_backlight(&s_panel, percent);
    s_current_brightness = percent;
}
