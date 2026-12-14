#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "hal/spi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * LILYGO T-LoRa Pager (ESP32-S3)
 * Verified against LilyGoLib (LilyGo_LoRa_Pager.{h,cpp}) and
 * meshtastic-firmware/variants/esp32s3/tlora-pager/{variant.h,variant.cpp,pins_arduino.h}.
 * ========================================================================= */

/* Onboard u-blox MIA-M10Q GNSS module UART */
#define PAGER_GNSS_UART_NUM         UART_NUM_1
#define PAGER_GNSS_RX_PIN           GPIO_NUM_4  /* MIA-M10Q TX -> ESP32-S3 RX */
#define PAGER_GNSS_TX_PIN           GPIO_NUM_12 /* ESP32-S3 TX -> MIA-M10Q RX */
#define PAGER_GNSS_PPS_PIN          GPIO_NUM_13 /* 1PPS input (left hi-Z) */

/* Default UART line coding at boot before host sends SET_LINE_CODING
 * (u-blox MIA-M10Q factory default is 38400 8N1). */
#define PAGER_DEFAULT_BAUD_RATE     38400U
#define PAGER_DEFAULT_DATA_BITS     8U
#define PAGER_DEFAULT_PARITY        0U          /* USB CDC: 0 = None */
#define PAGER_DEFAULT_STOP_BITS     0U          /* USB CDC: 0 = 1 stop bit */

/* Shared SPI2 bus chip-selects & radio reset (all isolated from ST7796 LCD) */
#define PAGER_SPI_HOST              SPI2_HOST
#define PAGER_SPI_SCK_PIN           GPIO_NUM_35
#define PAGER_SPI_MOSI_PIN          GPIO_NUM_34
#define PAGER_SPI_MISO_PIN          GPIO_NUM_33
#define PAGER_LORA_CS_PIN           GPIO_NUM_36 /* Held HIGH to deselect LoRa */
#define PAGER_LORA_RST_PIN          GPIO_NUM_47 /* Held LOW to keep SX1262/LR1121 in reset */
#define PAGER_SD_CS_PIN             GPIO_NUM_21 /* Held HIGH to deselect MicroSD */
#define PAGER_NFC_CS_PIN            GPIO_NUM_39 /* Held HIGH to deselect ST25R3916 NFC */
#define PAGER_KB_BL_PIN             GPIO_NUM_46 /* Held LOW (keyboard backlight off) */

/* Internal I2C bus (XL9555 16-bit IO expander @ 0x20) */
#define PAGER_I2C_SDA_PIN           GPIO_NUM_3
#define PAGER_I2C_SCL_PIN           GPIO_NUM_2
#define PAGER_XL9555_ADDR           0x20

/* XL9555 expander pin assignments (Port 0: bits 0..7, Port 1: bits 8..15) */
#define PAGER_EXP_DRV_EN            0U  /* Haptic driver enable */
#define PAGER_EXP_AMP_EN            1U  /* Speaker amplifier enable */
#define PAGER_EXP_KB_RST            2U  /* Keyboard controller reset */
#define PAGER_EXP_LORA_EN           3U  /* LoRa radio power rail */
#define PAGER_EXP_GPS_EN            4U  /* GNSS module power rail */
#define PAGER_EXP_NFC_EN            5U  /* NFC reader power rail */
#define PAGER_EXP_GPS_RST           7U  /* GNSS module reset (active LOW; must be driven HIGH) */
#define PAGER_EXP_KB_EN             8U  /* Keyboard power rail */
#define PAGER_EXP_GPIO_EN           9U  /* External GPIO power rail */
#define PAGER_EXP_SD_DET            10U /* SD card detect (input) */
#define PAGER_EXP_SD_PULLEN         11U /* SD card pull-up enable (input) */
#define PAGER_EXP_SD_EN             12U /* SD card power rail */

/* Built-in 2.33" IPS LCD (ST7796 480x222 upright landscape over SPI2) */
#define PAGER_LCD_SPI_HOST          PAGER_SPI_HOST
#define PAGER_LCD_SCK_PIN           PAGER_SPI_SCK_PIN
#define PAGER_LCD_MOSI_PIN          PAGER_SPI_MOSI_PIN
#define PAGER_LCD_CS_PIN            GPIO_NUM_38
#define PAGER_LCD_DC_PIN            GPIO_NUM_37
#define PAGER_LCD_RST_PIN           (-1)        /* No hardware RST pin; uses SWRESET */
#define PAGER_LCD_BL_PIN            GPIO_NUM_42 /* AW9364 16-level single-wire backlight driver */
#define PAGER_LCD_WIDTH             480
#define PAGER_LCD_HEIGHT            222
#define PAGER_LCD_COL_OFFSET        0
#define PAGER_LCD_ROW_OFFSET        49          /* (320 - 222) / 2 = 49 in landscape */
#define PAGER_LCD_MADCTL            0xB8U       /* MY | MV | ML | BGR (paired with ST7796 DFUNCTR SS=1) */

/* Onboard user buttons (active LOW with internal pull-up) for LCD sleep/wake */
#define PAGER_BOOT_BTN_PIN          GPIO_NUM_0
#define PAGER_ROTARY_BTN_PIN        GPIO_NUM_7

#ifdef __cplusplus
}
#endif
