#include "bridge_ui.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lcd_tft.h"
#include "uart_bridge.h"
#include "usb_cdc.h"

#define UI_LOOP_ON_IDLE_MS      80
#define UI_LOOP_ON_BUSY_MS      100
#define UI_LOOP_OFF_MS          120
#define UI_REFRESH_IDLE_US      80000LL  /* 12.5 Hz when bridge is idle */
#define UI_REFRESH_BUSY_US      200000LL /* 5 Hz during sustained serial bursts */
#define UI_BRIDGE_QUIET_US      25000LL  /* 25 ms without TX/RX = quiet window */
#define UI_TOGGLE_MAX_DEFER_US  600000LL /* Max LCD power-toggle deferral */
#define UI_ACTIVITY_PULSE_US    160000LL /* 160 ms visible blink per TX/RX burst */
#define UI_ERROR_HOLD_US        5000000LL /* Clear transient UART error indicator after 5 s */
#define UI_TASK_PRIO            1        /* Strictly lowest app priority (bridge is 15/16) */
#define UI_TASK_STACK           3072

#ifndef BRIDGE_RUN_MODE_RAM
#define BRIDGE_RUN_MODE_RAM     1
#endif

/* Color palette (RGB565) */
#define COL_BG          LCD_RGB565(11, 17, 26)
#define COL_HDR_BG      LCD_RGB565(15, 41, 66)
#define COL_HDR_LINE    LCD_RGB565(37, 99, 235)
#define COL_DIVIDER     LCD_RGB565(34, 49, 68)
#define COL_FOOTER_BG   LCD_RGB565(17, 26, 39)
#define COL_WHITE       LCD_RGB565(248, 250, 252)
#define COL_BAUD        LCD_RGB565(224, 242, 254)
#define COL_MUTED       LCD_RGB565(132, 152, 176)
#define COL_SUBTLE      LCD_RGB565(100, 118, 140)
#define COL_TX_ON       LCD_RGB565(34, 197, 94)
#define COL_RX_ON       LCD_RGB565(56, 189, 248)
#define COL_LED_OFF     LCD_RGB565(54, 70, 90)
#define COL_PILL_ACT    LCD_RGB565(22, 163, 74)
#define COL_PILL_USB    LCD_RGB565(2, 132, 199)
#define COL_PILL_WAIT   LCD_RGB565(180, 83, 9)
#define COL_PILL_ERR    LCD_RGB565(220, 38, 38)

/* Per-panel geometry tailored for 240x135 (Cardputer ADV), 320x240 (T-Deck Plus),
 * and 480x222 (T-LoRa Pager) while keeping zero-framebuffer rendering. */
typedef struct {
    int hdr_h;
    int hdr_line_h;
    int hdr_x;
    int hdr_y;
    int hdr_clear_w;
    int hdr_clear_h;
    int hdr_scale;
    int tag_y;
    int tag_scale;
    int pill_x;
    int pill_y;
    int pill_w;
    int pill_h;
    int pill_tx;
    int pill_ty;
    int pill_scale;
    int sub_y;
    int sub_scale;
    int baud_x;
    int baud_y;
    int baud_w;
    int baud_scale;
    int div_x;
    int div_y;
    int div_h;
    int row_label_x;
    int row_scale;
    int led_x;
    int led_size;
    int hint_x;
    int hint_dy;
    int hint_scale;
    int cnt_x;
    int cnt_scale;
    int tx_y;
    int rx_y;
    int footer_y;
    int footer_h;
    int footer_ty;
    int footer_scale;
} lcd_layout_t;

#if (BRIDGE_LCD_WIDTH >= 400)
/* LILYGO T-LoRa Pager: 480x222 panoramic IPS LCD */
static const lcd_layout_t kLayout = {
    .hdr_h = 34, .hdr_line_h = 2,
    .hdr_x = 14, .hdr_y = 7, .hdr_clear_w = 148, .hdr_clear_h = 22, .hdr_scale = 3,
    .tag_y = 10, .tag_scale = 2,
    .pill_x = 380, .pill_y = 4, .pill_w = 86, .pill_h = 26,
    .pill_tx = 387, .pill_ty = 7, .pill_scale = 3,
    .sub_y = 44, .sub_scale = 2,
    .baud_x = 12, .baud_y = 68, .baud_w = 456, .baud_scale = 4,
    .div_x = 16, .div_y = 125, .div_h = 2,
    .row_label_x = 20, .row_scale = 3,
    .led_x = 68, .led_size = 20,
    .hint_x = 104, .hint_dy = 4, .hint_scale = 2,
    .cnt_x = 352, .cnt_scale = 3,
    .tx_y = 137, .rx_y = 167,
    .footer_y = 198, .footer_h = 24, .footer_ty = 203, .footer_scale = 2,
};
#elif (BRIDGE_LCD_WIDTH >= 300)
/* LILYGO T-Deck Plus: 320x240 IPS LCD */
static const lcd_layout_t kLayout = {
    .hdr_h = 34, .hdr_line_h = 2,
    .hdr_x = 12, .hdr_y = 7, .hdr_clear_w = 150, .hdr_clear_h = 22, .hdr_scale = 3,
    .tag_y = 10, .tag_scale = 2,
    .pill_x = 224, .pill_y = 4, .pill_w = 86, .pill_h = 26,
    .pill_tx = 231, .pill_ty = 7, .pill_scale = 3,
    .sub_y = 46, .sub_scale = 2,
    .baud_x = 8, .baud_y = 74, .baud_w = 304, .baud_scale = 4,
    .div_x = 12, .div_y = 134, .div_h = 2,
    .row_label_x = 14, .row_scale = 3,
    .led_x = 58, .led_size = 20,
    .hint_x = 90, .hint_dy = 4, .hint_scale = 2,
    .cnt_x = 198, .cnt_scale = 3,
    .tx_y = 148, .rx_y = 180,
    .footer_y = 216, .footer_h = 24, .footer_ty = 225, .footer_scale = 1,
};
#else
/* M5Stack Cardputer ADV: 240x135 IPS LCD */
static const lcd_layout_t kLayout = {
    .hdr_h = 24, .hdr_line_h = 1,
    .hdr_x = 8, .hdr_y = 5, .hdr_clear_w = 110, .hdr_clear_h = 16, .hdr_scale = 2,
    .tag_y = 5, .tag_scale = 1,
    .pill_x = 176, .pill_y = 3, .pill_w = 58, .pill_h = 18,
    .pill_tx = 181, .pill_ty = 5, .pill_scale = 2,
    .sub_y = 29, .sub_scale = 1,
    .baud_x = 4, .baud_y = 40, .baud_w = 232, .baud_scale = 3,
    .div_x = 8, .div_y = 79, .div_h = 1,
    .row_label_x = 10, .row_scale = 2,
    .led_x = 38, .led_size = 14,
    .hint_x = 60, .hint_dy = 4, .hint_scale = 1,
    .cnt_x = 156, .cnt_scale = 2,
    .tx_y = 84, .rx_y = 103,
    .footer_y = 121, .footer_h = 14, .footer_ty = 125, .footer_scale = 1,
};
#endif

typedef struct {
    bool initialized;
    char hdr[16];
    uint8_t link_state;
    uint32_t baud_rate;
    bool tx_active;
    bool rx_active;
    char tx_str[8];
    char rx_str[8];
} ui_cache_t;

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

/* Format byte count into up to 6 right-aligned chars: "    42", "  1.2K", "  999K", "  1.4M" */
static void format_count_6(char out[7], uint32_t count)
{
    if (count < 1000U) {
        snprintf(out, 7, "%6lu", (unsigned long)count);
    } else if (count < 10000U) {
        uint32_t whole = count / 1000U;
        uint32_t tenth = (count % 1000U) / 100U;
        snprintf(out, 7, "  %lu.%luK", (unsigned long)whole, (unsigned long)tenth);
    } else if (count < 1000000U) {
        snprintf(out, 7, "%5luK", (unsigned long)(count / 1000U));
    } else if (count < 10000000U) {
        uint32_t whole = count / 1000000U;
        uint32_t tenth = (count % 1000000U) / 100000U;
        snprintf(out, 7, "  %lu.%luM", (unsigned long)whole, (unsigned long)tenth);
    } else {
        snprintf(out, 7, "%5luM", (unsigned long)(count / 1000000U));
    }
}

static int centered_x(const char *s, int scale)
{
    int text_w = (int)strlen(s) * 6 * scale;
    int x = (BRIDGE_LCD_WIDTH - text_w) / 2;
    return (x < 0) ? 0 : x;
}

static void draw_static_chrome(void)
{
    lcd_fill_rect(0, 0, BRIDGE_LCD_WIDTH, BRIDGE_LCD_HEIGHT, COL_BG);

    /* Top header bar + accent divider */
    lcd_fill_rect(0, 0, BRIDGE_LCD_WIDTH, kLayout.hdr_h, COL_HDR_BG);
    lcd_fill_rect(0, kLayout.hdr_h, BRIDGE_LCD_WIDTH, kLayout.hdr_line_h, COL_HDR_LINE);

    /* Optional centered device tag inside wide header bar */
    const char *hdr_tag = BRIDGE_UI_HEADER_TAG;
    if (hdr_tag != NULL) {
        lcd_draw_str_5x7(centered_x(hdr_tag, kLayout.tag_scale),
                         kLayout.tag_y, hdr_tag, kLayout.tag_scale, COL_MUTED, COL_HDR_BG);
    }

    /* Subtitle identifying bridged GNSS UART pins */
    lcd_draw_str_5x7(centered_x(BRIDGE_UI_SUBTITLE, kLayout.sub_scale),
                     kLayout.sub_y, BRIDGE_UI_SUBTITLE, kLayout.sub_scale, COL_MUTED, COL_BG);

    /* Divider above TX/RX telemetry rows */
    lcd_fill_rect(kLayout.div_x, kLayout.div_y,
                  BRIDGE_LCD_WIDTH - 2 * kLayout.div_x, kLayout.div_h, COL_DIVIDER);

    /* Static TX/RX labels & pin hints */
    lcd_draw_str_5x7(kLayout.row_label_x, kLayout.tx_y, "TX", kLayout.row_scale, COL_MUTED, COL_BG);
    lcd_draw_str_5x7(kLayout.hint_x, kLayout.tx_y + kLayout.hint_dy,
                     BRIDGE_UI_TX_HINT, kLayout.hint_scale, COL_SUBTLE, COL_BG);

    lcd_draw_str_5x7(kLayout.row_label_x, kLayout.rx_y, "RX", kLayout.row_scale, COL_MUTED, COL_BG);
    lcd_draw_str_5x7(kLayout.hint_x, kLayout.rx_y + kLayout.hint_dy,
                     BRIDGE_UI_RX_HINT, kLayout.hint_scale, COL_SUBTLE, COL_BG);

    /* Footer hint strip */
    lcd_fill_rect(0, kLayout.footer_y, BRIDGE_LCD_WIDTH, kLayout.footer_h, COL_FOOTER_BG);
    lcd_draw_str_5x7(centered_x(BRIDGE_UI_FOOTER, kLayout.footer_scale),
                     kLayout.footer_ty, BRIDGE_UI_FOOTER, kLayout.footer_scale,
                     COL_SUBTLE, COL_FOOTER_BG);
}

static void draw_link_pill(uint8_t state)
{
    const char *label = "WAIT";
    uint16_t bg = COL_PILL_WAIT;

    switch (state) {
        case 3U:
            label = "ERR!";
            bg = COL_PILL_ERR;
            break;
        case 2U:
            label = "ACTV";
            bg = COL_PILL_ACT;
            break;
        case 1U:
            label = "USB ";
            bg = COL_PILL_USB;
            break;
        default:
            label = "WAIT";
            bg = COL_PILL_WAIT;
            break;
    }

    lcd_fill_rect(kLayout.pill_x, kLayout.pill_y, kLayout.pill_w, kLayout.pill_h, bg);
    lcd_draw_str_5x7(kLayout.pill_tx, kLayout.pill_ty, label, kLayout.pill_scale, COL_WHITE, bg);
}

static void draw_led_box(int x, int y, bool active, uint16_t on_color)
{
    if (active) {
        lcd_fill_rect(x, y, kLayout.led_size, kLayout.led_size, on_color);
    } else {
        lcd_fill_rect(x, y, kLayout.led_size, kLayout.led_size, COL_BG);
        lcd_draw_rect(x, y, kLayout.led_size, kLayout.led_size, 2, COL_LED_OFF);
    }
}

static void render_frame(const bridge_stats_t *st, ui_cache_t *cache, bool force_full)
{
    int64_t now = esp_timer_get_time();
    bool tx_active = (st->tx_last_us > 0) && ((now - st->tx_last_us) < UI_ACTIVITY_PULSE_US);
    bool rx_active = (st->rx_last_us > 0) && ((now - st->rx_last_us) < UI_ACTIVITY_PULSE_US);

    if (force_full || !cache->initialized) {
        draw_static_chrome();
    }

    /* Header text: "RAM 8N1" */
    char hdr[16];
    const char *mode = BRIDGE_RUN_MODE_RAM ? "RAM" : "FLS";
    snprintf(hdr, sizeof(hdr), "%s %u%c%c",
             mode,
             (unsigned)st->line_coding.data_bits,
             parity_char(st->line_coding.parity),
             stop_char(st->line_coding.stop_bits));
    if (force_full || !cache->initialized || strcmp(hdr, cache->hdr) != 0) {
        lcd_fill_rect(kLayout.hdr_x, kLayout.hdr_y - 1,
                      kLayout.hdr_clear_w, kLayout.hdr_clear_h, COL_HDR_BG);
        lcd_draw_str_5x7(kLayout.hdr_x, kLayout.hdr_y, hdr,
                         kLayout.hdr_scale, COL_WHITE, COL_HDR_BG);
        strncpy(cache->hdr, hdr, sizeof(cache->hdr) - 1);
        cache->hdr[sizeof(cache->hdr) - 1] = '\0';
    }

    /* Right-side status pill */
    uint8_t link_state = 0U;
    bool err_recent = (st->uart_err_last_us > 0) && ((now - st->uart_err_last_us) < UI_ERROR_HOLD_US);
    if (err_recent && ((now / 500000LL) & 1LL)) {
        link_state = 3U;
    } else if (st->usb_host_polling) {
        link_state = 2U;
    } else if (st->usb_bus_connected) {
        link_state = 1U;
    }
    if (force_full || !cache->initialized || link_state != cache->link_state) {
        draw_link_pill(link_state);
        cache->link_state = link_state;
    }

    /* Center hero baud rate */
    if (force_full || !cache->initialized || st->line_coding.baud_rate != cache->baud_rate) {
        char baud_str[12];
        snprintf(baud_str, sizeof(baud_str), "%lu", (unsigned long)st->line_coding.baud_rate);
        if (strlen(baud_str) <= 7U) {
            lcd_draw_num_7x12_centered_box(kLayout.baud_x, kLayout.baud_y, kLayout.baud_w,
                                           baud_str, kLayout.baud_scale, COL_BAUD, COL_BG);
        } else {
            lcd_fill_rect(kLayout.baud_x, kLayout.baud_y,
                          kLayout.baud_w, 12 * kLayout.baud_scale, COL_BG);
            lcd_draw_str_5x7(centered_x(baud_str, 3), kLayout.baud_y + 8,
                             baud_str, 3, COL_BAUD, COL_BG);
        }
        cache->baud_rate = st->line_coding.baud_rate;
    }

    /* TX indicator & byte count */
    if (force_full || !cache->initialized || tx_active != cache->tx_active) {
        draw_led_box(kLayout.led_x, kLayout.tx_y, tx_active, COL_TX_ON);
        cache->tx_active = tx_active;
    }
    char cnt_buf[7];
    format_count_6(cnt_buf, st->tx_bytes);
    if (force_full || !cache->initialized || strcmp(cnt_buf, cache->tx_str) != 0) {
        lcd_draw_str_5x7(kLayout.cnt_x, kLayout.tx_y, cnt_buf,
                         kLayout.cnt_scale, COL_WHITE, COL_BG);
        strncpy(cache->tx_str, cnt_buf, sizeof(cache->tx_str) - 1);
        cache->tx_str[sizeof(cache->tx_str) - 1] = '\0';
    }

    /* RX indicator & byte count */
    if (force_full || !cache->initialized || rx_active != cache->rx_active) {
        draw_led_box(kLayout.led_x, kLayout.rx_y, rx_active, COL_RX_ON);
        cache->rx_active = rx_active;
    }
    format_count_6(cnt_buf, st->rx_bytes);
    if (force_full || !cache->initialized || strcmp(cnt_buf, cache->rx_str) != 0) {
        lcd_draw_str_5x7(kLayout.cnt_x, kLayout.rx_y, cnt_buf,
                         kLayout.cnt_scale, COL_WHITE, COL_BG);
        strncpy(cache->rx_str, cnt_buf, sizeof(cache->rx_str) - 1);
        cache->rx_str[sizeof(cache->rx_str) - 1] = '\0';
    }

    cache->initialized = true;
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

static void lcd_ui_task(void *arg)
{
    (void)arg;
    bridge_stats_t st;
    ui_cache_t cache = {0};
    bool screen_on = lcd_is_on();
    bool desired_on = screen_on;
    bool toggle_pending = false;
    int64_t toggle_requested_us = 0;
    int64_t last_draw_us = -UI_REFRESH_IDLE_US;

    while (1) {
        uart_bridge_get_stats(&st);
        int64_t now = esp_timer_get_time();
        bool quiet = bridge_is_quiet(&st, now);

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

        if (toggle_pending && (quiet || (now - toggle_requested_us) >= UI_TOGGLE_MAX_DEFER_US)) {
            if (desired_on) {
                (void)lcd_set_power(true);
                render_frame(&st, &cache, true);
            } else {
                (void)lcd_set_power(false);
            }
            screen_on = desired_on;
            toggle_pending = false;
            last_draw_us = now;
        } else if (screen_on) {
            int64_t refresh_us = quiet ? UI_REFRESH_IDLE_US : UI_REFRESH_BUSY_US;
            if ((now - last_draw_us) >= refresh_us) {
                render_frame(&st, &cache, false);
                last_draw_us = now;
            }
        }

        uint32_t sleep_ms = screen_on ? (quiet ? UI_LOOP_ON_IDLE_MS : UI_LOOP_ON_BUSY_MS)
                                      : UI_LOOP_OFF_MS;
        vTaskDelay(pdMS_TO_TICKS(sleep_ms));
    }
}

esp_err_t bridge_ui_start(void)
{
    esp_err_t err = lcd_tft_init();
    if (err != ESP_OK) {
        return err;
    }

    if (xTaskCreate(lcd_ui_task,
                    "lcd_ui",
                    UI_TASK_STACK,
                    NULL,
                    UI_TASK_PRIO,
                    NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}
