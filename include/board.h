#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "sdkconfig.h"

#if defined(BOARD_M5STACK_CARDPUTER_ADV) || defined(CONFIG_IDF_TARGET_ESP32S3)
#include "board_cardputer_adv.h"
#define BRIDGE_UART_NUM             CPADV_GNSS_UART_NUM
#define BRIDGE_UART_RX_PIN          CPADV_GNSS_RX_PIN
#define BRIDGE_UART_TX_PIN          CPADV_GNSS_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    CPADV_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    CPADV_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       CPADV_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    CPADV_DEFAULT_STOP_BITS
#else
#include "board_c6l.h"
#define BRIDGE_UART_NUM             C6L_GROVE_UART_NUM
#define BRIDGE_UART_RX_PIN          C6L_GROVE_RX_PIN
#define BRIDGE_UART_TX_PIN          C6L_GROVE_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    C6L_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    C6L_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       C6L_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    C6L_DEFAULT_STOP_BITS
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Isolate onboard radios/peripherals so they cannot interfere with
 *        the USB-UART bridge or display bus.
 */
esp_err_t board_init(void);

/**
 * @brief Poll the board's user button (debounced) for display on/off control.
 *
 * Must be called only from the low-priority UI task (never from ISRs or
 * bridge tasks).
 *
 * @return true once per debounced button press event; false otherwise.
 */
bool board_poll_user_button(void);

#ifdef __cplusplus
}
#endif
