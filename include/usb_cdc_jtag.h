#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief USB CDC-ACM LINE_CODING parameters.
 *
 * Field encoding follows USB CDC PSTN 1.2 specification:
 *  - stop_bits: 0 = 1 stop bit, 1 = 1.5 stop bits, 2 = 2 stop bits
 *  - parity:    0 = None, 1 = Odd, 2 = Even, 3 = Mark, 4 = Space
 *  - data_bits: 5, 6, 7, 8
 */
typedef struct {
    uint32_t baud_rate;
    uint8_t stop_bits;
    uint8_t parity;
    uint8_t data_bits;
} usb_line_coding_t;

/* Task notification bits sent from the USB-Serial-JTAG ISR to the bridge task */
#define USB_CDC_NOTIFY_RX_DATA      (1UL << 0)
#define USB_CDC_NOTIFY_LINE_CODING  (1UL << 1)
#define USB_CDC_NOTIFY_BUS_RESET    (1UL << 2)

/**
 * @brief Lock out USB-CDC DTR/RTS chip reset in volatile hardware registers.
 *
 * Sets USB_SERIAL_JTAG.chip_rst.usb_uart_chip_rst_dis = 1 and commits via
 * config_update. Never modifies eFuses.
 */
void usb_cdc_lock_chip_reset(void);

/**
 * @brief Initialize the custom ESP32-C6 USB-Serial-JTAG CDC bridge driver.
 *
 * Installs an exclusive ISR on ETS_USB_SERIAL_JTAG_INTR_SOURCE handling:
 *  - Lossless USB OUT backpressure (NAK when RX ringbuf < 64B free)
 *  - USB IN streaming with exact-64B ZLP termination
 *  - SET_LINE_CODING interrupt capture and GET_LINE_CODING mirroring
 *  - USB bus reset recovery (re-arming usb_uart_chip_rst_dis)
 *
 * @param notify_task Task to notify on incoming USB OUT data or line-coding updates.
 * @param initial_lc  Initial line coding reported to host GET_LINE_CODING requests.
 */
esp_err_t usb_cdc_init(TaskHandle_t notify_task, const usb_line_coding_t *initial_lc);

/**
 * @brief Read bytes received from USB host (Host -> Grove path).
 *
 * Automatically re-enables the USB OUT endpoint interrupt once sufficient
 * ringbuffer space is available, releasing hardware NAK backpressure.
 */
size_t usb_cdc_read(uint8_t *dst, size_t max_len);

/**
 * @brief Number of unread bytes currently buffered from USB host.
 */
size_t usb_cdc_rx_available(void);

/**
 * @brief Queue bytes for transmission to USB host (Grove -> Host path).
 *
 * Non-blocking: if the host port is closed/unpolled and the TX buffer fills,
 * excess bytes are dropped rather than stalling the bridge.
 */
size_t usb_cdc_write(const uint8_t *src, size_t len);

/**
 * @brief Check and consume a pending SET_LINE_CODING update from the host.
 *
 * @return true if a new line-coding update was pending and written to *out.
 */
bool usb_cdc_poll_line_coding(usb_line_coding_t *out);

/**
 * @brief Update the hardware GET_LINE_CODING registers reported to the host.
 */
void usb_cdc_set_reported_line_coding(const usb_line_coding_t *lc);

/**
 * @brief Return true if USB SOF frames have been observed recently (bus active).
 */
bool usb_cdc_is_bus_connected(void);

/**
 * @brief Return true if host has recently polled EP1 IN or sent EP1 OUT data.
 */
bool usb_cdc_is_host_polling(void);

/**
 * @brief Return cumulative count of Grove -> Host bytes dropped because the
 *        host port was not draining USB IN packets.
 */
uint32_t usb_cdc_get_tx_drops(void);

/**
 * @brief Return total count of SET_LINE_CODING requests received from host.
 */
uint32_t usb_cdc_get_line_coding_events(void);

#ifdef __cplusplus
}
#endif
