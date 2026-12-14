#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "hal/spi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * LILYGO T-Deck Plus (ESP32-S3)
 * Verified against LilyGo T-Deck utilities.h, TDeckDisplayConfig.h, and
 * meshtastic-firmware/variants/esp32s3/t-deck/{variant.h,variant.cpp,pins_arduino.h}.
 * ========================================================================= */

/* Onboard GNSS module UART (u-blox MIA-M10Q @ 38400 or Quectel L76K @ 9600)
 * Wired to ESP32-S3 GPIO 43 (TX) / GPIO 44 (RX). */
#define TDECK_GNSS_UART_NUM         UART_NUM_1
#define TDECK_GNSS_RX_PIN           GPIO_NUM_44 /* GNSS TX -> ESP32-S3 RX */
#define TDECK_GNSS_TX_PIN           GPIO_NUM_43 /* ESP32-S3 TX -> GNSS RX */

/* Default UART line coding at boot before host sends SET_LINE_CODING
 * (38400 matches u-blox MIA-M10Q; host SET_LINE_CODING switches live for L76K @ 9600). */
#define TDECK_DEFAULT_BAUD_RATE     38400U
#define TDECK_DEFAULT_DATA_BITS     8U
#define TDECK_DEFAULT_PARITY        0U          /* USB CDC: 0 = None */
#define TDECK_DEFAULT_STOP_BITS     0U          /* USB CDC: 0 = 1 stop bit */

/* Board peripheral power enable (MUST be driven HIGH for TFT, BL, GNSS, SD, trackball) */
#define TDECK_POWERON_PIN           GPIO_NUM_10

/* Shared SPI2 bus chip-selects & SX1262 LoRa reset */
#define TDECK_SPI_HOST              SPI2_HOST
#define TDECK_SPI_SCK_PIN           GPIO_NUM_40
#define TDECK_SPI_MOSI_PIN          GPIO_NUM_41
#define TDECK_SPI_MISO_PIN          GPIO_NUM_38
#define TDECK_LORA_CS_PIN           GPIO_NUM_9  /* Held HIGH to deselect SX1262 */
#define TDECK_LORA_RST_PIN          GPIO_NUM_17 /* Held LOW to keep SX1262 in reset */
#define TDECK_SD_CS_PIN             GPIO_NUM_39 /* Held HIGH to deselect MicroSD */

/* Built-in 2.8" IPS LCD (ST7789V 320x240 upright landscape over SPI2) */
#define TDECK_LCD_SPI_HOST          TDECK_SPI_HOST
#define TDECK_LCD_SCK_PIN           TDECK_SPI_SCK_PIN
#define TDECK_LCD_MOSI_PIN          TDECK_SPI_MOSI_PIN
#define TDECK_LCD_CS_PIN            GPIO_NUM_12
#define TDECK_LCD_DC_PIN            GPIO_NUM_11
#define TDECK_LCD_RST_PIN           (-1)        /* No hardware RST pin; uses SWRESET */
#define TDECK_LCD_BL_PIN            GPIO_NUM_42 /* AW9364 16-level single-wire backlight driver */
#define TDECK_LCD_WIDTH             320
#define TDECK_LCD_HEIGHT            240
#define TDECK_LCD_COL_OFFSET        0
#define TDECK_LCD_ROW_OFFSET        0
#define TDECK_LCD_MADCTL            0x60U       /* MV | MX (RGB=0, paired with ST7789 LCMCTRL 0xC0=0x2C) */

/* Onboard trackball center press / BOOT button (active LOW) for LCD sleep/wake */
#define TDECK_USER_BTN_PIN          GPIO_NUM_0

#ifdef __cplusplus
}
#endif
