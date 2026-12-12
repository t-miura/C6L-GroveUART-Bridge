#include "oled_ui.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "board_c6l.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "oled_ssd1306.h"
#include "uart_bridge.h"

#define UI_REFRESH_MS           80
#define UI_ACTIVITY_PULSE_US    160000LL /* 160 ms visible blink per TX/RX burst */
#define UI_TASK_PRIO            2
#define UI_TASK_STACK           2560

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
    if (st->uart_errors > 0U && ((now / 500000LL) & 1LL)) {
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

static void oled_ui_task(void *arg)
{
    (void)arg;
    bridge_stats_t st;

    while (1) {
        uart_bridge_get_stats(&st);
        render_frame(&st);
        vTaskDelay(pdMS_TO_TICKS(UI_REFRESH_MS));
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
