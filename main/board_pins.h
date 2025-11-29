#pragma once

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"

// --- Display (SH8601 over QSPI) ---
#define BOARD_LCD_HOST             SPI2_HOST
#define BOARD_LCD_SCLK             GPIO_NUM_17
#define BOARD_LCD_CS               GPIO_NUM_6
#define BOARD_LCD_DATA0            GPIO_NUM_18
#define BOARD_LCD_DATA1            GPIO_NUM_8
#define BOARD_LCD_DATA2            GPIO_NUM_7
#define BOARD_LCD_DATA3            GPIO_NUM_9
#define BOARD_LCD_DC               GPIO_NUM_4
#define BOARD_LCD_RST              GPIO_NUM_5
#define BOARD_LCD_BL               GPIO_NUM_3

#define BOARD_LCD_WIDTH            368
#define BOARD_LCD_HEIGHT           448

// --- Capacitive touch (FT3168 over I2C) ---
#define BOARD_TOUCH_INT            GPIO_NUM_2
#define BOARD_TOUCH_RST            GPIO_NUM_1
#define BOARD_TOUCH_I2C_ADDR       0x38

// --- Shared I2C bus (touch, IMU, RTC, PMIC, audio codec) ---
#define BOARD_I2C_PORT             I2C_NUM_0
#define BOARD_I2C_SDA              GPIO_NUM_13
#define BOARD_I2C_SCL              GPIO_NUM_12
#define BOARD_I2C_CLK_HZ           400000

// --- IMU (QMI8658) ---
#define BOARD_QMI8658_I2C_ADDR     0x6B

// --- RTC (PCF85063) ---
#define BOARD_PCF85063_I2C_ADDR    0x51

// --- Audio codec (ES8311) ---
#define BOARD_AUDIO_I2C_ADDR       0x18
#define BOARD_AUDIO_I2S_BCK        GPIO_NUM_10
#define BOARD_AUDIO_I2S_WS         GPIO_NUM_11
#define BOARD_AUDIO_I2S_DOUT       GPIO_NUM_14
#define BOARD_AUDIO_I2S_DIN        GPIO_NUM_15

// --- PMIC (AXP2101) ---
#define BOARD_AXP2101_I2C_ADDR     0x34
#define BOARD_AXP2101_IRQ          GPIO_NUM_16

// --- Buttons ---
#define BOARD_BUTTON_PWR           GPIO_NUM_0
#define BOARD_BUTTON_BOOT          GPIO_NUM_21

// --- Misc ---
#define BOARD_WIRELESS_CHANNEL     6
