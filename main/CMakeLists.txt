set(SOURCES
    main.c
    config.c
    mag_store.c
    wireless.c
    ui.c
    sensors.c
    audio.c
    board_bus.c
    drivers/sh8601.c
    drivers/ft3168.c
    drivers/qmi8658.c
    drivers/pcf85063.c
    drivers/es8311.c
)

idf_component_register(
    SRCS ${SOURCES}
    INCLUDE_DIRS . drivers
    REQUIRES lvgl esp_lcd esp_wifi esp_event esp_netif nvs_flash driver esp_timer spi_flash
)
