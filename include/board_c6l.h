#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "hal/spi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * M5Stack Unit C6L (SKU: U202) Verified Hardware Pinout
 * Cross-verified against M5Stack U202 schematics, Zephyr m5stack_unit_c6l,
 * and meshtastic-firmware/variants/esp32c6/m5stack_unitc6l/variant.h.
 * ========================================================================= */

/* External Grove PORT.A / PORT.X (HY2.0-4P: Black=GND, Red=5V, Yellow=G5, White=G4) */
#define C6L_GROVE_UART_NUM      UART_NUM_1
#define C6L_GROVE_RX_PIN        GPIO_NUM_4  /* White wire: Grove device TX -> C6L RX */
#define C6L_GROVE_TX_PIN        GPIO_NUM_5  /* Yellow wire: C6L TX -> Grove device RX */

/* Default UART line coding at boot before host sends SET_LINE_CODING */
#define C6L_DEFAULT_BAUD_RATE   115200U
#define C6L_DEFAULT_DATA_BITS   8U
#define C6L_DEFAULT_PARITY      0U          /* USB CDC: 0 = None */
#define C6L_DEFAULT_STOP_BITS   0U          /* USB CDC: 0 = 1 stop bit */

/* Shared SPI2 bus (OLED SSD1306 + SX1262 LoRa) */
#define C6L_SPI_HOST            SPI2_HOST
#define C6L_SPI_SCK_PIN         GPIO_NUM_20
#define C6L_SPI_MOSI_PIN        GPIO_NUM_21
#define C6L_SPI_MISO_PIN        GPIO_NUM_22
#define C6L_LORA_CS_PIN         GPIO_NUM_23 /* Must be held HIGH to isolate SX1262 */

/* Onboard 0.66" monochrome OLED (SSD1306 64x48 over SPI2) */
#define C6L_OLED_CS_PIN         GPIO_NUM_6
#define C6L_OLED_DC_PIN         GPIO_NUM_18
#define C6L_OLED_RST_PIN        GPIO_NUM_15
#define C6L_OLED_WIDTH          64
#define C6L_OLED_HEIGHT         48
#define C6L_OLED_PAGES          (C6L_OLED_HEIGHT / 8)
#define C6L_OLED_COL_OFFSET     32          /* Active columns 32..95 in 128-col GDDRAM */
#define C6L_OLED_CONTRAST       0x28U       /* Dim anti-burn-in contrast for long-term use */

/* Internal I2C bus (PI4IOE5V6408 IO expander @ 0x43) */
#define C6L_I2C_SDA_PIN         GPIO_NUM_10
#define C6L_I2C_SCL_PIN         GPIO_NUM_8
#define C6L_PI4IO_ADDR          0x43

/* Auxiliary onboard peripherals kept quiet in bridge mode */
#define C6L_BUZZER_PIN          GPIO_NUM_11
#define C6L_RGB_LED_PIN         GPIO_NUM_2

/**
 * @brief Isolate onboard radio/buzzer/LED so they cannot interfere with the
 *        USB-UART bridge or shared SPI2 OLED bus.
 *
 * Drives LORA_CS HIGH, silences the buzzer/RGB LED, and configures the
 * PI4IOE5V6408 IO expander with SX1262 LNA/RF-switch OFF and LoRa held in
 * reset. Keeps the internal I2C expander handle open so the low-priority UI
 * task can poll the front user button (PI4IO P0) for OLED on/off control.
 */
esp_err_t board_c6l_init(void);

/**
 * @brief Poll the front user button (PI4IOE5V6408 P0, active-LOW) with
 *        hardware IRQ latching and software press/release debounce.
 *
 * Must be called only from the low-priority UI task (never from ISRs or the
 * bridge tasks). Uses a bounded short I2C timeout and degrades gracefully to
 * false if the expander is unavailable.
 *
 * @return true once per debounced button press event; false otherwise.
 */
bool board_c6l_poll_user_button(void);

#ifdef __cplusplus
}
#endif
