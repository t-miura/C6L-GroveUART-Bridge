#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "hal/spi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * M5Stack Cardputer ADV (K132-Adv / Stamp-S3A ESP32-S3FN8) + Cap LoRa-1262
 * Verified against M5Stack schematics, Cap LoRa-1262 EXT 14-pin pinout, and
 * meshtastic-firmware/variants/esp32s3/m5stack_cardputer_adv/variant.{h,cpp}.
 * ========================================================================= */

/* Cap LoRa-1262 GNSS (AT6668) UART over rear 14-pin EXT header */
#define CPADV_GNSS_UART_NUM         UART_NUM_1
#define CPADV_GNSS_RX_PIN           GPIO_NUM_15 /* Cap GPS TX -> ESP32-S3 RX */
#define CPADV_GNSS_TX_PIN           GPIO_NUM_13 /* ESP32-S3 TX -> Cap GPS RX */

/* Default UART line coding at boot before host sends SET_LINE_CODING */
#define CPADV_DEFAULT_BAUD_RATE     115200U
#define CPADV_DEFAULT_DATA_BITS     8U
#define CPADV_DEFAULT_PARITY        0U          /* USB CDC: 0 = None */
#define CPADV_DEFAULT_STOP_BITS     0U          /* USB CDC: 0 = 1 stop bit */

/* Cap LoRa-1262 SX1262 & MicroSD shared SPI pins (held idle/isolated) */
#define CPADV_LORA_CS_PIN           GPIO_NUM_5  /* Held HIGH to deselect SX1262 */
#define CPADV_LORA_RST_PIN          GPIO_NUM_3  /* Held LOW to keep SX1262 in reset */
#define CPADV_SD_CS_PIN             GPIO_NUM_12 /* Held HIGH to deselect MicroSD */

/* Internal I2C bus (shared with Cap LoRa-1262 PI4IOE5V6408 @ 0x43) */
#define CPADV_I2C_SDA_PIN           GPIO_NUM_8
#define CPADV_I2C_SCL_PIN           GPIO_NUM_9
#define CPADV_PI4IO_ADDR            0x43

/* Built-in 1.14" IPS LCD (ST7789V2 240x135 over dedicated SPI2 pins) */
#define CPADV_LCD_SPI_HOST          SPI2_HOST
#define CPADV_LCD_SCK_PIN           GPIO_NUM_36
#define CPADV_LCD_MOSI_PIN          GPIO_NUM_35
#define CPADV_LCD_CS_PIN            GPIO_NUM_37
#define CPADV_LCD_DC_PIN            GPIO_NUM_34
#define CPADV_LCD_RST_PIN           GPIO_NUM_33
#define CPADV_LCD_BL_PIN            GPIO_NUM_38 /* Active HIGH backlight / TFT power rail */
#define CPADV_LCD_WIDTH             240
#define CPADV_LCD_HEIGHT            135
#define CPADV_LCD_COL_OFFSET        40          /* (320 - 240) / 2 in landscape (MV|MX) */
#define CPADV_LCD_ROW_OFFSET        52          /* (240 - 135) / 2 in landscape (MV|MX) */
#define CPADV_LCD_MADCTL            0x60U       /* RGB | MV | MX: Cardputer ADV upright landscape */

/* Onboard user button (G0 / BOOT, active LOW) & quiet NeoPixel pin */
#define CPADV_USER_BTN_PIN          GPIO_NUM_0
#define CPADV_NEOPIXEL_PIN          GPIO_NUM_21

#ifdef __cplusplus
}
#endif
