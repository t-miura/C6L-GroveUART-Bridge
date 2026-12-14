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

/* Task notification bits sent from the USB ISR to the bridge task */
#define USB_CDC_NOTIFY_RX_DATA      (1UL << 0)
#define USB_CDC_NOTIFY_LINE_CODING  (1UL << 1)
#define USB_CDC_NOTIFY_BUS_RESET    (1UL << 2)

/**
 * @brief Lock out USB-CDC DTR/RTS chip reset in volatile hardware registers.
 *
 * On ESP32-C6 (USB-Serial-JTAG), sets usb_uart_chip_rst_dis = 1.
 * On ESP32-S3 (USB-OTG CDC-ACM), USB-Serial-JTAG is detached from the PHY so
 * DTR/RTS control requests never reset the chip. Never modifies eFuses.
 */
void usb_cdc_lock_chip_reset(void);

/**
 * @brief Initialize the platform USB CDC bridge driver.
 *
 * Supports:
 *  - Lossless USB OUT backpressure (hardware NAK when RX ringbuf < 64B free)
 *  - USB IN streaming with exact-64B ZLP termination
 *  - SET_LINE_CODING capture and GET_LINE_CODING mirroring
 *  - USB bus reset recovery
 *
 * @param notify_task Task to notify on incoming USB OUT data or line-coding updates.
 * @param initial_lc  Initial line coding reported to host GET_LINE_CODING requests.
 */
esp_err_t usb_cdc_init(TaskHandle_t notify_task, const usb_line_coding_t *initial_lc);

/**
 * @brief Read bytes received from USB host (Host -> UART path).
 *
 * Releases hardware NAK backpressure once sufficient ringbuffer space is free.
 */
size_t usb_cdc_read(uint8_t *dst, size_t max_len);

/**
 * @brief Number of unread bytes currently buffered from USB host.
 */
size_t usb_cdc_rx_available(void);

/**
 * @brief Queue bytes for transmission to USB host (UART -> Host path).
 *
 * Non-blocking: if the host port is closed/unpolled and the TX buffer fills,
 * excess bytes are dropped rather than stalling the bridge.
 */
size_t usb_cdc_write(const uint8_t *src, size_t len);

/**
 * @brief Discard any queued UART -> Host bytes waiting for USB IN transmission.
 *
 * Called when switching UART baud rates so stale bytes from the previous baud
 * rate are never delivered to the host under the new line coding.
 */
void usb_cdc_flush_tx(void);

/**
 * @brief Check and consume a pending SET_LINE_CODING update from the host.
 *
 * @return true if a new line-coding update was pending and written to *out.
 */
bool usb_cdc_poll_line_coding(usb_line_coding_t *out);

/**
 * @brief Update the reported GET_LINE_CODING parameters returned to the host.
 */
void usb_cdc_set_reported_line_coding(const usb_line_coding_t *lc);

/**
 * @brief Return true if the USB device is connected/configured on the bus.
 */
bool usb_cdc_is_bus_connected(void);

/**
 * @brief Return true if host has recently opened/polled the CDC serial port.
 */
bool usb_cdc_is_host_polling(void);

/**
 * @brief Return cumulative count of UART -> Host bytes dropped because the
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
