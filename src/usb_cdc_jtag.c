#include "usb_cdc.h"

#include <stdatomic.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_intr_alloc.h"
#include "esp_private/periph_ctrl.h"
#include "esp_private/startup_internal.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"
#include "hal/usb_serial_jtag_ll.h"
#include "ringbuf_spsc.h"
#include "soc/interrupts.h"
#include "soc/usb_serial_jtag_reg.h"
#include "soc/usb_serial_jtag_struct.h"

#define USJ_EP_MAX_PKT_SIZE     64U
#define USJ_RX_RINGBUF_SIZE     16384U  /* Host -> Grove (power of 2) */
#define USJ_TX_RINGBUF_SIZE     16384U  /* Grove -> Host (power of 2) */

/* Activity windows for USB bus & active host terminal detection */
#define USJ_SOF_TIMEOUT_US      250000LL
#define USJ_POLL_TIMEOUT_US     500000LL

static portMUX_TYPE s_usj_spinlock = portMUX_INITIALIZER_UNLOCKED;

static uint8_t s_rx_storage[USJ_RX_RINGBUF_SIZE];
static uint8_t s_tx_storage[USJ_TX_RINGBUF_SIZE];
static ringbuf_spsc_t s_rx_rb;
static ringbuf_spsc_t s_tx_rb;

static TaskHandle_t s_notify_task = NULL;
static intr_handle_t s_intr_handle = NULL;

static volatile bool s_rx_backpressure = false;
static volatile bool s_need_zlp = false;
static volatile bool s_baud_switching = false;

static usb_line_coding_t s_reported_lc = {
    .baud_rate = 115200U,
    .stop_bits = 0U,
    .parity = 0U,
    .data_bits = 8U,
};

static usb_line_coding_t s_pending_lc;
static volatile bool s_lc_pending = false;

static atomic_uint_fast32_t s_tx_drops = 0;
static atomic_uint_fast32_t s_lc_events = 0;
static atomic_int_fast64_t s_last_sof_us = 0;
static atomic_int_fast64_t s_last_poll_us = 0;

static inline IRAM_ATTR void apply_chip_rst_lock_locked(void)
{
    USB_SERIAL_JTAG.chip_rst.usb_uart_chip_rst_dis = 1;
    USB_SERIAL_JTAG.config_update.config_update = 1;
}

static inline IRAM_ATTR void apply_get_line_coding_locked(const usb_line_coding_t *lc)
{
    /* Verified on live ESP32-C6 silicon (rev v0.2) via USB EP0 GET_LINE_CODING:
     * Unlike SET_LINE_CODE_W1_REG ([7:0]=bCharFormat, [23:16]=bDataBits),
     * GET_LINE_CODE_W1_REG hardware swaps the two fields relative to W1:
     *   [7:0]   get_bdata_bits   -> USB wire byte 6 (bDataBits)
     *   [15:8]  get_bparity_type -> USB wire byte 5 (bParityType)
     *   [23:16] get_bchar_format -> USB wire byte 4 (bCharFormat / stop bits)
     * (The ESP-IDF struct field names match silicon; its register comments are swapped.)
     */
    USB_SERIAL_JTAG.get_line_code_w0.val = lc->baud_rate;
    USB_SERIAL_JTAG.get_line_code_w1.get_bdata_bits = lc->data_bits;
    USB_SERIAL_JTAG.get_line_code_w1.get_bparity_type = lc->parity;
    USB_SERIAL_JTAG.get_line_code_w1.get_bchar_format = lc->stop_bits;
    USB_SERIAL_JTAG.chip_rst.usb_uart_chip_rst_dis = 1;
    USB_SERIAL_JTAG.config_update.config_update = 1;
}

/**
 * @brief Early boot hook: lock out USB DTR/RTS chip reset before FreeRTOS starts.
 *
 * Runs ~1-2 ms after esptool load-ram executes MEM_FINISH, closing the race
 * window where Windows/macOS closing esptool's serial handle toggles DTR/RTS.
 */
ESP_SYSTEM_INIT_FN(c6l_lock_usb_chip_rst_early, CORE, BIT(0), 100)
{
    USB_SERIAL_JTAG.chip_rst.usb_uart_chip_rst_dis = 1;
    USB_SERIAL_JTAG.config_update.config_update = 1;
    return ESP_OK;
}

void usb_cdc_lock_chip_reset(void)
{
    portENTER_CRITICAL(&s_usj_spinlock);
    apply_chip_rst_lock_locked();
    portEXIT_CRITICAL(&s_usj_spinlock);
}

static void IRAM_ATTR usb_cdc_isr(void *arg)
{
    (void)arg;
    BaseType_t woken = pdFALSE;
    uint32_t notify_bits = 0;

    portENTER_CRITICAL_ISR(&s_usj_spinlock);
    uint32_t int_st = USB_SERIAL_JTAG.int_st.val;

    /* 1. USB bus reset: re-assert reset lockout and GET_LINE_CODING registers */
    if (int_st & USB_SERIAL_JTAG_USB_BUS_RESET_INT_ST) {
        USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_USB_BUS_RESET_INT_CLR;
        s_need_zlp = false;
        apply_get_line_coding_locked(&s_reported_lc);
        notify_bits |= USB_CDC_NOTIFY_BUS_RESET;
    }

    /* 2. Host SET_LINE_CODING request (baud / data bits / parity / stop bits) */
    if (int_st & USB_SERIAL_JTAG_SET_LINE_CODE_INT_ST) {
        USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_SET_LINE_CODE_INT_CLR;
        uint32_t w0 = USB_SERIAL_JTAG.set_line_code_w0.val;
        uint32_t w1 = USB_SERIAL_JTAG.set_line_code_w1.val;
        s_pending_lc.baud_rate = w0;
        s_pending_lc.stop_bits = (uint8_t)(w1 & 0xFFU);
        s_pending_lc.parity = (uint8_t)((w1 >> 8) & 0xFFU);
        s_pending_lc.data_bits = (uint8_t)((w1 >> 16) & 0xFFU);
        s_lc_pending = true;
        if (w0 != s_reported_lc.baud_rate) {
            s_baud_switching = true;
            rb_reset(&s_tx_rb);
            s_need_zlp = false;
        }
        atomic_fetch_add_explicit(&s_lc_events, 1U, memory_order_relaxed);
        notify_bits |= USB_CDC_NOTIFY_LINE_CODING;
    }

    /* 3. Host -> Device (USB OUT EP1) with lossless hardware NAK backpressure */
    if (int_st & USB_SERIAL_JTAG_SERIAL_OUT_RECV_PKT_INT_ST) {
        if (rb_free(&s_rx_rb) >= USJ_EP_MAX_PKT_SIZE) {
            USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_SERIAL_OUT_RECV_PKT_INT_CLR;
            uint8_t tmp[USJ_EP_MAX_PKT_SIZE];
            int n = usb_serial_jtag_ll_read_rxfifo(tmp, USJ_EP_MAX_PKT_SIZE);
            if (n > 0) {
                rb_write(&s_rx_rb, tmp, (size_t)n);
                atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);
                notify_bits |= USB_CDC_NOTIFY_RX_DATA;
            }
        } else {
            /* Do NOT drain OUT FIFO or clear interrupt: hardware NAKs further
             * host OUT packets until usb_cdc_read() frees >= 64 bytes. */
            s_rx_backpressure = true;
            USB_SERIAL_JTAG.int_ena.serial_out_recv_pkt_int_ena = 0;
        }
    }

    /* 4. Device -> Host (USB IN EP1) with exact-64B ZLP termination */
    if (int_st & USB_SERIAL_JTAG_SERIAL_IN_EMPTY_INT_ST) {
        USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_SERIAL_IN_EMPTY_INT_CLR;
        atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);

        if (usb_serial_jtag_ll_txfifo_writable()) {
            uint8_t tmp[USJ_EP_MAX_PKT_SIZE];
            size_t n = rb_read(&s_tx_rb, tmp, USJ_EP_MAX_PKT_SIZE);
            if (n > 0U) {
                int sent = usb_serial_jtag_ll_write_txfifo(tmp, (uint32_t)n);
                usb_serial_jtag_ll_txfifo_flush();
                s_need_zlp = (sent == (int)USJ_EP_MAX_PKT_SIZE);
            } else if (s_need_zlp) {
                /* Terminate prior 64-byte bulk IN packet with a 0-byte ZLP */
                usb_serial_jtag_ll_txfifo_flush();
                s_need_zlp = false;
            } else {
                USB_SERIAL_JTAG.int_ena.serial_in_empty_int_ena = 0;
                /* Re-check in case producer pushed data concurrently */
                if (rb_used(&s_tx_rb) > 0U) {
                    USB_SERIAL_JTAG.int_ena.serial_in_empty_int_ena = 1;
                }
            }
        }
    }

    portEXIT_CRITICAL_ISR(&s_usj_spinlock);

    if (notify_bits != 0U && s_notify_task != NULL) {
        xTaskNotifyFromISR(s_notify_task, notify_bits, eSetBits, &woken);
    }
    if (woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

esp_err_t usb_cdc_init(TaskHandle_t notify_task, const usb_line_coding_t *initial_lc)
{
    if (s_intr_handle != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    rb_init(&s_rx_rb, s_rx_storage, USJ_RX_RINGBUF_SIZE);
    rb_init(&s_tx_rb, s_tx_storage, USJ_TX_RINGBUF_SIZE);
    s_notify_task = notify_task;
    s_rx_backpressure = false;
    s_need_zlp = false;
    s_baud_switching = false;
    s_lc_pending = false;

    if (initial_lc != NULL) {
        s_reported_lc = *initial_lc;
    }

    /* Ensure USJ bus clock and internal PHY pads stay active */
    PERIPH_RCC_ATOMIC() {
        usb_serial_jtag_ll_enable_bus_clock(true);
    }
    usb_serial_jtag_ll_phy_set_defaults();

    portENTER_CRITICAL(&s_usj_spinlock);

    /* Disable all USJ interrupts while configuring */
    USB_SERIAL_JTAG.int_ena.val = 0;

    /* Drain any residual bytes left in EP1 OUT FIFO from ROM loader */
    uint8_t discard[USJ_EP_MAX_PKT_SIZE];
    while (usb_serial_jtag_ll_rxfifo_data_available()) {
        (void)usb_serial_jtag_ll_read_rxfifo(discard, sizeof(discard));
    }

    /* Clear stale interrupt flags */
    USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_LL_INTR_MASK;

    /* Lock out USB DTR/RTS reset and report valid initial GET_LINE_CODING */
    apply_get_line_coding_locked(&s_reported_lc);

    /* Enable RX, SET_LINE_CODING, and USB bus reset interrupts.
     * TX (SERIAL_IN_EMPTY) is enabled on demand by usb_cdc_write(). */
    USB_SERIAL_JTAG.int_ena.val = USB_SERIAL_JTAG_SERIAL_OUT_RECV_PKT_INT_ENA |
                                  USB_SERIAL_JTAG_SET_LINE_CODE_INT_ENA |
                                  USB_SERIAL_JTAG_USB_BUS_RESET_INT_ENA;

    portEXIT_CRITICAL(&s_usj_spinlock);

    esp_err_t err = esp_intr_alloc(ETS_USB_SERIAL_JTAG_INTR_SOURCE,
                                   ESP_INTR_FLAG_IRAM,
                                   usb_cdc_isr,
                                   NULL,
                                   &s_intr_handle);
    if (err != ESP_OK) {
        return err;
    }

    return ESP_OK;
}

size_t usb_cdc_read(uint8_t *dst, size_t max_len)
{
    size_t n = rb_read(&s_rx_rb, dst, max_len);

    if (s_rx_backpressure && rb_free(&s_rx_rb) >= USJ_EP_MAX_PKT_SIZE) {
        portENTER_CRITICAL(&s_usj_spinlock);
        if (s_rx_backpressure && rb_free(&s_rx_rb) >= USJ_EP_MAX_PKT_SIZE) {
            s_rx_backpressure = false;
            USB_SERIAL_JTAG.int_ena.serial_out_recv_pkt_int_ena = 1;
        }
        portEXIT_CRITICAL(&s_usj_spinlock);
    }

    return n;
}

size_t usb_cdc_rx_available(void)
{
    return (size_t)rb_used(&s_rx_rb);
}

size_t usb_cdc_write(const uint8_t *src, size_t len)
{
    if (src == NULL || len == 0U) {
        return 0U;
    }

    bool host_polling = usb_cdc_is_host_polling();
    size_t written = 0U;

    /* Prime HW IN FIFO directly if idle so we never rely on a pre-latched
     * SERIAL_IN_EMPTY_INT_RAW edge; once committed, HW asserts SERIAL_IN_EMPTY
     * as soon as the host reads the packet, driving the ISR for the rest. */
    portENTER_CRITICAL(&s_usj_spinlock);
    if (s_baud_switching || (!host_polling && !usb_serial_jtag_ll_txfifo_writable())) {
        /* Host port is closed or mid baud-change: never accumulate stale history */
        rb_reset(&s_tx_rb);
        s_need_zlp = false;
        portEXIT_CRITICAL(&s_usj_spinlock);
        atomic_fetch_add_explicit(&s_tx_drops, (uint32_t)len, memory_order_relaxed);
        return 0U;
    }

    written = rb_write(&s_tx_rb, src, len);
    if (usb_serial_jtag_ll_txfifo_writable() && rb_used(&s_tx_rb) > 0U) {
        uint8_t tmp[USJ_EP_MAX_PKT_SIZE];
        size_t n = rb_read(&s_tx_rb, tmp, USJ_EP_MAX_PKT_SIZE);
        if (n > 0U) {
            int sent = usb_serial_jtag_ll_write_txfifo(tmp, (uint32_t)n);
            usb_serial_jtag_ll_txfifo_flush();
            s_need_zlp = (sent == (int)USJ_EP_MAX_PKT_SIZE);
        }
    }
    if (rb_used(&s_tx_rb) > 0U || s_need_zlp || !usb_serial_jtag_ll_txfifo_writable()) {
        USB_SERIAL_JTAG.int_ena.serial_in_empty_int_ena = 1;
    }
    portEXIT_CRITICAL(&s_usj_spinlock);

    if (written < len) {
        atomic_fetch_add_explicit(&s_tx_drops, (uint32_t)(len - written), memory_order_relaxed);
    }

    return written;
}

void usb_cdc_flush_tx(void)
{
    portENTER_CRITICAL(&s_usj_spinlock);
    rb_reset(&s_tx_rb);
    s_need_zlp = false;
    portEXIT_CRITICAL(&s_usj_spinlock);
}

bool usb_cdc_poll_line_coding(usb_line_coding_t *out)
{
    if (!s_lc_pending) {
        return false;
    }

    portENTER_CRITICAL(&s_usj_spinlock);
    bool had_pending = s_lc_pending;
    if (had_pending) {
        if (out != NULL) {
            *out = s_pending_lc;
        }
        s_lc_pending = false;
    }
    portEXIT_CRITICAL(&s_usj_spinlock);

    return had_pending;
}

void usb_cdc_set_reported_line_coding(const usb_line_coding_t *lc)
{
    if (lc == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_usj_spinlock);
    s_reported_lc = *lc;
    if (!s_lc_pending) {
        s_baud_switching = false;
    }
    apply_get_line_coding_locked(&s_reported_lc);
    portEXIT_CRITICAL(&s_usj_spinlock);
}

bool usb_cdc_is_bus_connected(void)
{
    int64_t now = esp_timer_get_time();
    if (USB_SERIAL_JTAG.int_raw.sof_int_raw) {
        USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_SOF_INT_CLR;
        atomic_store_explicit(&s_last_sof_us, now, memory_order_relaxed);
        return true;
    }
    int64_t last = atomic_load_explicit(&s_last_sof_us, memory_order_relaxed);
    return (last > 0) && ((now - last) < USJ_SOF_TIMEOUT_US);
}

bool usb_cdc_is_host_polling(void)
{
    int64_t now = esp_timer_get_time();
    if (USB_SERIAL_JTAG.int_raw.in_token_rec_in_ep1_int_raw) {
        USB_SERIAL_JTAG.int_clr.val = USB_SERIAL_JTAG_IN_TOKEN_REC_IN_EP1_INT_CLR;
        atomic_store_explicit(&s_last_poll_us, now, memory_order_relaxed);
        return true;
    }
    int64_t last = atomic_load_explicit(&s_last_poll_us, memory_order_relaxed);
    return (last > 0) && ((now - last) < USJ_POLL_TIMEOUT_US);
}

uint32_t usb_cdc_get_tx_drops(void)
{
    return (uint32_t)atomic_load_explicit(&s_tx_drops, memory_order_relaxed);
}

uint32_t usb_cdc_get_line_coding_events(void)
{
    return (uint32_t)atomic_load_explicit(&s_lc_events, memory_order_relaxed);
}
