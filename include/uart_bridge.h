#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "usb_cdc_jtag.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    usb_line_coding_t line_coding;
    uint32_t tx_bytes;          /* Host -> Grove bytes forwarded */
    uint32_t rx_bytes;          /* Grove -> Host bytes forwarded */
    int64_t tx_last_us;         /* esp_timer_get_time() of last Host -> Grove byte */
    int64_t rx_last_us;         /* esp_timer_get_time() of last Grove -> Host byte */
    uint32_t uart_errors;       /* UART framing / parity / FIFO overflow errors */
    uint32_t usb_tx_drops;      /* Bytes dropped while host port was closed */
    uint32_t line_coding_count; /* Number of SET_LINE_CODING updates applied */
    bool usb_bus_connected;
    bool usb_host_polling;
} bridge_stats_t;

/**
 * @brief Initialize UART1 on Grove pins (RX=G4, TX=G5), initialize the USB CDC
 *        driver, and spawn the high-priority bridge task.
 */
esp_err_t uart_bridge_start(void);

/**
 * @brief Capture a thread-safe snapshot of current bridge status and counters.
 */
void uart_bridge_get_stats(bridge_stats_t *out);

#ifdef __cplusplus
}
#endif
