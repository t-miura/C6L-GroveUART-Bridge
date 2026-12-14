#include "uart_bridge.h"

#include <stdatomic.h>
#include <string.h>
#include "board.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define UART_RX_DRIVER_BUF_SIZE     8192
#define UART_TX_DRIVER_BUF_SIZE     4096
#define UART_EVENT_QUEUE_DEPTH      32
#define BRIDGE_CHUNK_SIZE           512

#define BRIDGE_BAUD_MIN             300U
#define BRIDGE_BAUD_MAX             4000000U

#define BRIDGE_TX_TASK_PRIO         15
#define BRIDGE_RX_TASK_PRIO         16
#define BRIDGE_TASK_STACK           3072

static portMUX_TYPE s_stats_lock = portMUX_INITIALIZER_UNLOCKED;

static usb_line_coding_t s_active_lc = {
    .baud_rate = BRIDGE_DEFAULT_BAUD_RATE,
    .stop_bits = BRIDGE_DEFAULT_STOP_BITS,
    .parity = BRIDGE_DEFAULT_PARITY,
    .data_bits = BRIDGE_DEFAULT_DATA_BITS,
};

static atomic_uint_fast32_t s_tx_bytes = 0;
static atomic_uint_fast32_t s_rx_bytes = 0;
static atomic_int_fast64_t s_tx_last_us = 0;
static atomic_int_fast64_t s_rx_last_us = 0;
static atomic_uint_fast32_t s_uart_errors = 0;
static atomic_int_fast64_t s_uart_err_last_us = 0;

static QueueHandle_t s_uart_queue = NULL;
static TaskHandle_t s_tx_task_handle = NULL;

static usb_line_coding_t sanitize_line_coding(const usb_line_coding_t *req,
                                              const usb_line_coding_t *fallback)
{
    usb_line_coding_t out = *fallback;

    if (req->baud_rate >= BRIDGE_BAUD_MIN && req->baud_rate <= BRIDGE_BAUD_MAX) {
        out.baud_rate = req->baud_rate;
    }

    if (req->data_bits >= 5U && req->data_bits <= 8U) {
        out.data_bits = req->data_bits;
    }

    if (req->parity <= 2U) { /* 0=None, 1=Odd, 2=Even supported by ESP32-C6 UART */
        out.parity = req->parity;
    } else {
        out.parity = 0U;
    }

    if (req->stop_bits <= 2U) { /* 0=1, 1=1.5, 2=2 */
        out.stop_bits = req->stop_bits;
    } else {
        out.stop_bits = 0U;
    }

    return out;
}

static uart_word_length_t to_uart_word_length(uint8_t data_bits)
{
    switch (data_bits) {
        case 5U: return UART_DATA_5_BITS;
        case 6U: return UART_DATA_6_BITS;
        case 7U: return UART_DATA_7_BITS;
        default: return UART_DATA_8_BITS;
    }
}

static uart_parity_t to_uart_parity(uint8_t parity)
{
    switch (parity) {
        case 1U: return UART_PARITY_ODD;
        case 2U: return UART_PARITY_EVEN;
        default: return UART_PARITY_DISABLE;
    }
}

static uart_stop_bits_t to_uart_stop_bits(uint8_t stop_bits)
{
    switch (stop_bits) {
        case 1U: return UART_STOP_BITS_1_5;
        case 2U: return UART_STOP_BITS_2;
        default: return UART_STOP_BITS_1;
    }
}

static void apply_uart_line_coding(const usb_line_coding_t *req)
{
    usb_line_coding_t next = sanitize_line_coding(req, &s_active_lc);

    bool changed = (next.baud_rate != s_active_lc.baud_rate) ||
                   (next.data_bits != s_active_lc.data_bits) ||
                   (next.parity != s_active_lc.parity) ||
                   (next.stop_bits != s_active_lc.stop_bits);

    if (changed) {
        /* Wait for any already-queued bytes (e.g. a GNSS baud-change command)
         * to finish shifting out cleanly at the old baud rate before switching. */
        (void)uart_wait_tx_done(BRIDGE_UART_NUM, pdMS_TO_TICKS(150));

        (void)uart_set_baudrate(BRIDGE_UART_NUM, next.baud_rate);
        (void)uart_set_word_length(BRIDGE_UART_NUM, to_uart_word_length(next.data_bits));
        (void)uart_set_parity(BRIDGE_UART_NUM, to_uart_parity(next.parity));
        (void)uart_set_stop_bits(BRIDGE_UART_NUM, to_uart_stop_bits(next.stop_bits));

        /* Flush stale RX & USB IN bytes received at the old baud rate and clear transient error banner */
        if (next.baud_rate != s_active_lc.baud_rate) {
            (void)uart_flush_input(BRIDGE_UART_NUM);
            usb_cdc_flush_tx();
            atomic_store_explicit(&s_uart_err_last_us, 0, memory_order_relaxed);
        }

        portENTER_CRITICAL(&s_stats_lock);
        s_active_lc = next;
        portEXIT_CRITICAL(&s_stats_lock);
    }

    /* Always mirror active settings back to GET_LINE_CODING hardware registers */
    usb_cdc_set_reported_line_coding(&s_active_lc);
}

static void drain_usb_to_uart(uint8_t *buf, size_t buf_size)
{
    while (usb_cdc_rx_available() > 0U) {
        size_t n = usb_cdc_read(buf, buf_size);
        if (n == 0U) {
            break;
        }
        int sent = uart_write_bytes(BRIDGE_UART_NUM, buf, n);
        if (sent > 0) {
            atomic_fetch_add_explicit(&s_tx_bytes, (uint32_t)sent, memory_order_relaxed);
            atomic_store_explicit(&s_tx_last_us, esp_timer_get_time(), memory_order_relaxed);
        }
    }
}

/**
 * @brief Host -> Grove TX task + SET_LINE_CODING coordinator.
 *
 * Wakes immediately via task notifications from the USB-Serial-JTAG ISR.
 * Drains queued USB OUT bytes before applying any pending baud/framing change
 * so mid-session baud-switch commands are never truncated.
 */
static void bridge_usb_to_uart_task(void *arg)
{
    (void)arg;
    static uint8_t tx_buf[BRIDGE_CHUNK_SIZE];

    while (1) {
        uint32_t notif = 0;
        (void)xTaskNotifyWait(0, UINT32_MAX, &notif, pdMS_TO_TICKS(20));

        /* Forward any bytes received prior to a line-coding change first */
        drain_usb_to_uart(tx_buf, sizeof(tx_buf));

        usb_line_coding_t req;
        if (usb_cdc_poll_line_coding(&req)) {
            apply_uart_line_coding(&req);
            /* Drain anything that arrived right after reconfiguration */
            drain_usb_to_uart(tx_buf, sizeof(tx_buf));
        }
    }
}

/**
 * @brief Grove -> Host RX task (event-driven from UART1 hardware ISR).
 *
 * Immediately forwards received bytes to USB IN EP1 with sub-millisecond
 * latency for short handshake ACKs as well as high-rate streaming.
 */
static void bridge_uart_to_usb_task(void *arg)
{
    (void)arg;
    static uint8_t rx_buf[BRIDGE_CHUNK_SIZE];
    uart_event_t evt;

    while (1) {
        if (xQueueReceive(s_uart_queue, &evt, pdMS_TO_TICKS(50)) == pdTRUE) {
            switch (evt.type) {
                case UART_DATA: {
                    size_t remaining = evt.size;
                    while (remaining > 0U) {
                        size_t to_read = remaining > sizeof(rx_buf) ? sizeof(rx_buf) : remaining;
                        int got = uart_read_bytes(BRIDGE_UART_NUM, rx_buf, to_read, 0);
                        if (got <= 0) {
                            break;
                        }
                        (void)usb_cdc_write(rx_buf, (size_t)got);
                        atomic_fetch_add_explicit(&s_rx_bytes, (uint32_t)got, memory_order_relaxed);
                        atomic_store_explicit(&s_rx_last_us, esp_timer_get_time(), memory_order_relaxed);
                        remaining -= (size_t)got;
                    }
                    break;
                }
                case UART_FIFO_OVF:
                case UART_BUFFER_FULL:
                    atomic_fetch_add_explicit(&s_uart_errors, 1U, memory_order_relaxed);
                    atomic_store_explicit(&s_uart_err_last_us, esp_timer_get_time(), memory_order_relaxed);
                    (void)uart_flush_input(BRIDGE_UART_NUM);
                    xQueueReset(s_uart_queue);
                    break;
                case UART_PARITY_ERR:
                case UART_FRAME_ERR:
                    atomic_fetch_add_explicit(&s_uart_errors, 1U, memory_order_relaxed);
                    atomic_store_explicit(&s_uart_err_last_us, esp_timer_get_time(), memory_order_relaxed);
                    break;
                default:
                    break;
            }
        }

        /* Opportunistic drain in case bytes arrived without a queued event */
        size_t avail = 0;
        if (uart_get_buffered_data_len(BRIDGE_UART_NUM, &avail) == ESP_OK && avail > 0U) {
            while (avail > 0U) {
                size_t to_read = avail > sizeof(rx_buf) ? sizeof(rx_buf) : avail;
                int got = uart_read_bytes(BRIDGE_UART_NUM, rx_buf, to_read, 0);
                if (got <= 0) {
                    break;
                }
                (void)usb_cdc_write(rx_buf, (size_t)got);
                atomic_fetch_add_explicit(&s_rx_bytes, (uint32_t)got, memory_order_relaxed);
                atomic_store_explicit(&s_rx_last_us, esp_timer_get_time(), memory_order_relaxed);
                avail -= (size_t)got;
            }
        }
    }
}

esp_err_t uart_bridge_start(void)
{
    /* Configure UART1 with 40 MHz XTAL clock for <0.1% baud accuracy up to 4 Mbps */
    uart_config_t cfg = {
        .baud_rate = (int)s_active_lc.baud_rate,
        .data_bits = to_uart_word_length(s_active_lc.data_bits),
        .parity = to_uart_parity(s_active_lc.parity),
        .stop_bits = to_uart_stop_bits(s_active_lc.stop_bits),
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 0,
        .source_clk = UART_SCLK_XTAL,
    };

    esp_err_t err = uart_driver_install(BRIDGE_UART_NUM,
                                        UART_RX_DRIVER_BUF_SIZE,
                                        UART_TX_DRIVER_BUF_SIZE,
                                        UART_EVENT_QUEUE_DEPTH,
                                        &s_uart_queue,
                                        0);
    if (err != ESP_OK) {
        return err;
    }

    err = uart_param_config(BRIDGE_UART_NUM, &cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = uart_set_pin(BRIDGE_UART_NUM,
                       BRIDGE_UART_TX_PIN,
                       BRIDGE_UART_RX_PIN,
                       UART_PIN_NO_CHANGE,
                       UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        return err;
    }

    /* Pull RX high so an unconnected UART line idles cleanly HIGH */
    (void)gpio_set_pull_mode(BRIDGE_UART_RX_PIN, GPIO_PULLUP_ONLY);

    /* Low latency forwarding for single-byte ACK/NAK firmware update handshakes */
    (void)uart_set_rx_full_threshold(BRIDGE_UART_NUM, 32);
    (void)uart_set_rx_timeout(BRIDGE_UART_NUM, 2);

    /* Create TX coordinator task first so its handle can receive ISR notifications */
    if (xTaskCreate(bridge_usb_to_uart_task,
                    "usj_to_uart",
                    BRIDGE_TASK_STACK,
                    NULL,
                    BRIDGE_TX_TASK_PRIO,
                    &s_tx_task_handle) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    /* Install custom USB-Serial-JTAG CDC bridge driver */
    err = usb_cdc_init(s_tx_task_handle, &s_active_lc);
    if (err != ESP_OK) {
        return err;
    }

    if (xTaskCreate(bridge_uart_to_usb_task,
                    "uart_to_usj",
                    BRIDGE_TASK_STACK,
                    NULL,
                    BRIDGE_RX_TASK_PRIO,
                    NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

void uart_bridge_get_stats(bridge_stats_t *out)
{
    if (out == NULL) {
        return;
    }

    portENTER_CRITICAL(&s_stats_lock);
    out->line_coding = s_active_lc;
    portEXIT_CRITICAL(&s_stats_lock);

    out->tx_bytes = (uint32_t)atomic_load_explicit(&s_tx_bytes, memory_order_relaxed);
    out->rx_bytes = (uint32_t)atomic_load_explicit(&s_rx_bytes, memory_order_relaxed);
    out->tx_last_us = atomic_load_explicit(&s_tx_last_us, memory_order_relaxed);
    out->rx_last_us = atomic_load_explicit(&s_rx_last_us, memory_order_relaxed);
    out->uart_errors = (uint32_t)atomic_load_explicit(&s_uart_errors, memory_order_relaxed);
    out->uart_err_last_us = atomic_load_explicit(&s_uart_err_last_us, memory_order_relaxed);
    out->usb_tx_drops = usb_cdc_get_tx_drops();
    out->line_coding_count = usb_cdc_get_line_coding_events();
    out->usb_bus_connected = usb_cdc_is_bus_connected();
    out->usb_host_polling = usb_cdc_is_host_polling();
}
