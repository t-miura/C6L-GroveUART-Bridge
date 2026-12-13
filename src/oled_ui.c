#include "bridge_ui.h"
#include "oled_ui.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "board.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "oled_ssd1306.h"
#include "uart_bridge.h"
#include "usb_cdc.h"

#define UI_LOOP_ON_IDLE_MS      80
#define UI_LOOP_ON_BUSY_MS      100
#define UI_LOOP_OFF_MS          120
#define UI_REFRESH_IDLE_US      80000LL  /* 12.5 Hz when bridge is idle */
#define UI_REFRESH_BUSY_US      200000LL /* 5 Hz during sustained serial bursts */
#define UI_BRIDGE_QUIET_US      25000LL  /* 25 ms without TX/RX = safe quiet window */
#define UI_BTN_BUSY_POLL_US     400000LL /* Max I2C poll deferral under nonstop load */
#define UI_TOGGLE_MAX_DEFER_US  600000LL /* Max OLED power-toggle deferral under nonstop load */
#define UI_ACTIVITY_PULSE_US    160000LL /* 160 ms visible blink per TX/RX burst */
#define UI_ERROR_HOLD_US        5000000LL /* Clear transient UART error indicator after 5 s */
#define UI_TASK_PRIO            1        /* Strictly lowest app priority (bridge is 15/16) */
#define UI_TASK_STACK           3072

#ifndef BRIDGE_RUN_MODE_RAM
#define BRIDGE_RUN_MODE_RAM     1
#endif

static char parity_char(uint8_t parity)
{
    switch (parity) {
        case 1U: return 'O';
        case 2U: return 'E';
        default: return 'N';
    }
}

static char stop_char(uint8_t stop_bits)
{
    switch (stop_bits) {
        case 1U: return '5'; /* 1.5 */
        case 2U: return '2';
        default: return '1';
    }
}

/* Format byte count into up to 5 right-aligned chars: "   42", " 1.2K", "999K", " 1.4M" */
static void format_count_5(char out[6], uint32_t count)
{
    if (count < 1000U) {
        snprintf(out, 6, "%5lu", (unsigned long)count);
    } else if (count < 10000U) {
        uint32_t whole = count / 1000U;
        uint32_t tenth = (count % 1000U) / 100U;
        snprintf(out, 6, " %lu.%luK", (unsigned long)whole, (unsigned long)tenth);
    } else if (count < 1000000U) {
        snprintf(out, 6, "%4luK", (unsigned long)(count / 1000U));
    } else if (count < 10000000U) {
        uint32_t whole = count / 1000000U;
        uint32_t tenth = (count % 1000000U) / 100000U;
        snprintf(out, 6, " %lu.%luM", (unsigned long)whole, (unsigned long)tenth);
    } else {
        snprintf(out, 6, "%4luM", (unsigned long)(count / 1000000U));
    }
}

static void render_frame(const bridge_stats_t *st)
{
    int64_t now = esp_timer_get_time();
    bool tx_active = (st->tx_last_us > 0) && ((now - st->tx_last_us) < UI_ACTIVITY_PULSE_US);
    bool rx_active = (st->rx_last_us > 0) && ((now - st->rx_last_us) < UI_ACTIVITY_PULSE_US);

    oled_clear();

    /* --- Row 0 (y=0..8): Inverted header bar: mode badge + framing + USB link --- */
    oled_fill_rect(0, 0, C6L_OLED_WIDTH, 9, true);

    char hdr[12];
    const char *mode = BRIDGE_RUN_MODE_RAM ? "RAM" : "FLS";
    snprintf(hdr, sizeof(hdr), "%s %u%c%c",
             mode,
             (unsigned)st->line_coding.data_bits,
             parity_char(st->line_coding.parity),
             stop_char(st->line_coding.stop_bits));
    oled_draw_str_5x7(2, 1, hdr, false, false);

    /* Right-most status glyph on header bar:
     *  - solid black dot inside white bar = host actively polling port
     *  - hollow square = USB connected, port idle
     *  - '!' = UART error observed */
    bool err_recent = (st->uart_err_last_us > 0) && ((now - st->uart_err_last_us) < UI_ERROR_HOLD_US);
    if (err_recent && ((now / 500000LL) & 1LL)) {
        oled_draw_char_5x7(57, 1, '!', false, false);
    } else if (st->usb_host_polling) {
        oled_fill_rect(57, 2, 5, 5, false);
    } else if (st->usb_bus_connected) {
        oled_draw_rect(57, 2, 5, 5, false);
    }

    /* --- Row 1 (y=12..23): Large crisp numeric baud rate (7x12 bold digits) --- */
    char baud_str[12];
    snprintf(baud_str, sizeof(baud_str), "%lu", (unsigned long)st->line_coding.baud_rate);
    if (baud_str[7] == '\0') {
        oled_draw_num_7x12_centered(12, baud_str, true);
    } else {
        /* Fallback for >7 digits (e.g. >9.99 Mbps) */
        oled_draw_str_5x7(2, 14, baud_str, true, false);
    }

    /* --- Divider line (y=26) --- */
    oled_draw_hline(0, 26, C6L_OLED_WIDTH, true);

    /* --- Row 2 (y=29..36): TX (Host -> Grove G5) activity box + counter --- */
    char cnt_buf[6];
    oled_draw_str_5x7(1, 29, "TX", true, false);
    if (tx_active) {
        oled_fill_rect(16, 29, 7, 7, true);
    } else {
        oled_draw_rect(16, 29, 7, 7, true);
    }
    format_count_5(cnt_buf, st->tx_bytes);
    oled_draw_str_5x7(27, 29, cnt_buf, true, false);

    /* --- Row 3 (y=39..46): RX (Grove G4 -> Host) activity box + counter --- */
    oled_draw_str_5x7(1, 39, "RX", true, false);
    if (rx_active) {
        oled_fill_rect(16, 39, 7, 7, true);
    } else {
        oled_draw_rect(16, 39, 7, 7, true);
    }
    format_count_5(cnt_buf, st->rx_bytes);
    oled_draw_str_5x7(27, 39, cnt_buf, true, false);

    (void)oled_flush();
}

static bool bridge_is_quiet(const bridge_stats_t *st, int64_t now)
{
    if (usb_cdc_rx_available() > 0U) {
        return false;
    }
    if (st->tx_last_us > 0 && (now - st->tx_last_us) < UI_BRIDGE_QUIET_US) {
        return false;
    }
    if (st->rx_last_us > 0 && (now - st->rx_last_us) < UI_BRIDGE_QUIET_US) {
        return false;
    }
    return true;
}

static void oled_ui_task(void *arg)
{
    (void)arg;
    bridge_stats_t st;
    bool screen_on = oled_is_on();
    bool desired_on = screen_on;
    bool toggle_pending = false;
    int64_t toggle_requested_us = 0;
    int64_t last_draw_us = -UI_REFRESH_IDLE_US;
    int64_t last_btn_poll_us = 0;

    while (1) {
        uart_bridge_get_stats(&st);
        int64_t now = esp_timer_get_time();
        bool quiet = bridge_is_quiet(&st, now);

        /* Poll PI4IO P0 button only during quiet gaps (or at bounded intervals if
         * traffic is nonstop); PI4IO hardware latches IRQ_STA so quick taps aren't lost. */
        if (quiet || (now - last_btn_poll_us) >= UI_BTN_BUSY_POLL_US) {
            last_btn_poll_us = now;
            if (board_poll_user_button()) {
                desired_on = !desired_on;
                if (desired_on != screen_on) {
                    if (!toggle_pending) {
                        toggle_pending = true;
                        toggle_requested_us = now;
                    }
                } else {
                    toggle_pending = false;
                }
            }
        }

        /* Defer OLED power-state transitions until the bridge hits a quiet gap
         * (with a bounded cap so nonstop streams still honor the button cleanly). */
        if (toggle_pending && (quiet || (now - toggle_requested_us) >= UI_TOGGLE_MAX_DEFER_US)) {
            if (desired_on) {
                /* Populate fresh frame in GDDRAM first to avoid stale flash on wake */
                render_frame(&st);
                (void)oled_set_power(true);
            } else {
                (void)oled_set_power(false);
            }
            screen_on = desired_on;
            toggle_pending = false;
            last_draw_us = now;
        } else if (screen_on) {
            int64_t refresh_us = quiet ? UI_REFRESH_IDLE_US : UI_REFRESH_BUSY_US;
            if ((now - last_draw_us) >= refresh_us) {
                render_frame(&st);
                last_draw_us = now;
            }
        }

        uint32_t sleep_ms = screen_on ? (quiet ? UI_LOOP_ON_IDLE_MS : UI_LOOP_ON_BUSY_MS)
                                      : UI_LOOP_OFF_MS;
        vTaskDelay(pdMS_TO_TICKS(sleep_ms));
    }
}

esp_err_t oled_ui_start(void)
{
    esp_err_t err = oled_ssd1306_init();
    if (err != ESP_OK) {
        return err;
    }

    if (xTaskCreate(oled_ui_task,
                    "oled_ui",
                    UI_TASK_STACK,
                    NULL,
                    UI_TASK_PRIO,
                    NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t bridge_ui_start(void)
{
    return oled_ui_start();
}
