#include "lcd_st7789.h"

#include <string.h>
#include "board.h"
#include "driver/gpio.h"
#include "esp_private/periph_ctrl.h"
#include "esp_rom_gpio.h"
#include "font_5x7.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/spi_ll.h"
#include "soc/gpio_sig_map.h"
#include "soc/spi_struct.h"

#define LCD_SPI_CHUNK_MAX   64U /* GPSPI2 hardware buffer size in bytes */

/* ST7789V2 commands */
#define ST7789_SWRESET      0x01U
#define ST7789_SLPIN        0x10U
#define ST7789_SLPOUT       0x11U
#define ST7789_NORON        0x13U
#define ST7789_INVON        0x21U
#define ST7789_DISPOFF      0x28U
#define ST7789_DISPON       0x29U
#define ST7789_CASET        0x2AU
#define ST7789_RASET        0x2BU
#define ST7789_RAMWR        0x2CU
#define ST7789_MADCTL       0x36U
#define ST7789_COLMOD       0x3AU

static bool s_lcd_ready = false;
static bool s_lcd_on = false;

/* Single scanline RGB565 buffer (big-endian on wire): only 480 bytes of RAM! */
static uint16_t s_line_buf[CPADV_LCD_WIDTH];

static inline uint16_t rgb565_be(uint16_t c)
{
    return (uint16_t)((c >> 8) | (c << 8));
}

static void lcd_spi_init_hw(void)
{
    gpio_config_t io_cfg = {
        .pin_bit_mask = (1ULL << CPADV_LCD_CS_PIN) |
                        (1ULL << CPADV_LCD_DC_PIN) |
                        (1ULL << CPADV_LCD_RST_PIN) |
                        (1ULL << CPADV_LCD_BL_PIN) |
                        (1ULL << CPADV_LCD_SCK_PIN) |
                        (1ULL << CPADV_LCD_MOSI_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(CPADV_LCD_CS_PIN, 1);
    gpio_set_level(CPADV_LCD_DC_PIN, 0);
    gpio_set_level(CPADV_LCD_RST_PIN, 1);
    gpio_set_level(CPADV_LCD_BL_PIN, 0); /* Keep backlight off until panel cleared */
    (void)gpio_config(&io_cfg);

    /* Route GPSPI2 CLK and MOSI to Cardputer ADV dedicated ST7789 pins */
    esp_rom_gpio_connect_out_signal(CPADV_LCD_SCK_PIN, FSPICLK_OUT_IDX, false, false);
    esp_rom_gpio_connect_out_signal(CPADV_LCD_MOSI_PIN, FSPID_OUT_IDX, false, false);

    PERIPH_RCC_ATOMIC() {
        spi_ll_enable_bus_clock(CPADV_LCD_SPI_HOST, true);
        spi_ll_reset_register(CPADV_LCD_SPI_HOST);
        spi_ll_enable_clock(CPADV_LCD_SPI_HOST, true);
    }

    spi_ll_master_init(&GPSPI2);
    spi_ll_set_clk_source(&GPSPI2, SPI_CLK_SRC_XTAL); /* 40 MHz XTAL */
    spi_ll_master_set_clock(&GPSPI2, 40000000, 20000000, 128); /* 20 MHz SPI */
    spi_ll_master_set_mode(&GPSPI2, 0); /* CPOL=0, CPHA=0 */
    spi_ll_set_tx_lsbfirst(&GPSPI2, false);
    spi_ll_enable_mosi(&GPSPI2, 1);
    GPSPI2.user.usr_miso = 0;
    GPSPI2.user.usr_command = 0;
    GPSPI2.user.usr_addr = 0;
    GPSPI2.user.usr_dummy = 0;
    GPSPI2.misc.cs0_dis = 1;
    GPSPI2.misc.cs1_dis = 1;
    GPSPI2.misc.cs2_dis = 1;
    spi_ll_apply_config(&GPSPI2);
}

static void lcd_spi_tx_raw(const uint8_t *data, size_t len)
{
    uint8_t padded[LCD_SPI_CHUNK_MAX];
    size_t offset = 0;

    while (offset < len) {
        size_t chunk = len - offset;
        if (chunk > LCD_SPI_CHUNK_MAX) {
            chunk = LCD_SPI_CHUNK_MAX;
        }
        /* Fast path when chunk is a full 64-byte aligned transfer */
        if (chunk == LCD_SPI_CHUNK_MAX && (((uintptr_t)(data + offset) & 3U) == 0U)) {
            spi_ll_write_buffer(&GPSPI2, data + offset, LCD_SPI_CHUNK_MAX * 8U);
        } else {
            memset(padded, 0, sizeof(padded));
            memcpy(padded, data + offset, chunk);
            spi_ll_write_buffer(&GPSPI2, padded, chunk * 8U);
        }
        spi_ll_set_mosi_bitlen(&GPSPI2, chunk * 8U);
        GPSPI2.dma_int_clr.trans_done = 1;
        spi_ll_apply_config(&GPSPI2);
        spi_ll_user_start(&GPSPI2);
        while (!spi_ll_usr_is_done(&GPSPI2)) {
            /* ~25.6 us max per 64-byte chunk at 20 MHz */
        }
        offset += chunk;
    }
}

static void lcd_write_cmd(uint8_t cmd, const uint8_t *args, size_t arg_len)
{
    gpio_set_level(CPADV_LCD_DC_PIN, 0);
    gpio_set_level(CPADV_LCD_CS_PIN, 0);
    lcd_spi_tx_raw(&cmd, 1);
    if (args != NULL && arg_len > 0U) {
        gpio_set_level(CPADV_LCD_DC_PIN, 1);
        lcd_spi_tx_raw(args, arg_len);
    }
    gpio_set_level(CPADV_LCD_CS_PIN, 1);
}

static void lcd_begin_window(int x, int y, int w, int h)
{
    uint16_t x0 = (uint16_t)(x + CPADV_LCD_COL_OFFSET);
    uint16_t x1 = (uint16_t)(x0 + w - 1);
    uint16_t y0 = (uint16_t)(y + CPADV_LCD_ROW_OFFSET);
    uint16_t y1 = (uint16_t)(y0 + h - 1);

    uint8_t caset[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
    uint8_t raset[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
    uint8_t ramwr = ST7789_RAMWR;

    gpio_set_level(CPADV_LCD_CS_PIN, 0);

    gpio_set_level(CPADV_LCD_DC_PIN, 0);
    uint8_t cmd = ST7789_CASET;
    lcd_spi_tx_raw(&cmd, 1);
    gpio_set_level(CPADV_LCD_DC_PIN, 1);
    lcd_spi_tx_raw(caset, sizeof(caset));

    gpio_set_level(CPADV_LCD_DC_PIN, 0);
    cmd = ST7789_RASET;
    lcd_spi_tx_raw(&cmd, 1);
    gpio_set_level(CPADV_LCD_DC_PIN, 1);
    lcd_spi_tx_raw(raset, sizeof(raset));

    gpio_set_level(CPADV_LCD_DC_PIN, 0);
    lcd_spi_tx_raw(&ramwr, 1);
    gpio_set_level(CPADV_LCD_DC_PIN, 1);
}

static inline void lcd_end_window(void)
{
    gpio_set_level(CPADV_LCD_CS_PIN, 1);
}

esp_err_t lcd_st7789_init(void)
{
    lcd_spi_init_hw();

    /* Hardware reset pulse */
    gpio_set_level(CPADV_LCD_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(CPADV_LCD_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(15));
    gpio_set_level(CPADV_LCD_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(20));

    /* ST7789V2 initialization matching Cardputer ADV upright landscape (240x135) */
    lcd_write_cmd(ST7789_SWRESET, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));

    lcd_write_cmd(ST7789_SLPOUT, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    const uint8_t colmod = 0x55U; /* 16-bit RGB565 */
    lcd_write_cmd(ST7789_COLMOD, &colmod, 1);

    const uint8_t madctl = CPADV_LCD_MADCTL; /* RGB | MV | MX */
    lcd_write_cmd(ST7789_MADCTL, &madctl, 1);

    lcd_write_cmd(ST7789_INVON, NULL, 0); /* IPS panel requires display inversion ON */
    lcd_write_cmd(ST7789_NORON, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(10));

    s_lcd_ready = true;
    lcd_fill_rect(0, 0, CPADV_LCD_WIDTH, CPADV_LCD_HEIGHT, LCD_RGB565(11, 17, 26));

    lcd_write_cmd(ST7789_DISPON, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(CPADV_LCD_BL_PIN, 1);
    s_lcd_on = true;

    return ESP_OK;
}

esp_err_t lcd_set_power(bool on)
{
    if (!s_lcd_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_lcd_on == on) {
        return ESP_OK;
    }

    if (on) {
        lcd_write_cmd(ST7789_SLPOUT, NULL, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
        lcd_write_cmd(ST7789_DISPON, NULL, 0);
        gpio_set_level(CPADV_LCD_BL_PIN, 1);
    } else {
        gpio_set_level(CPADV_LCD_BL_PIN, 0);
        lcd_write_cmd(ST7789_DISPOFF, NULL, 0);
        lcd_write_cmd(ST7789_SLPIN, NULL, 0);
    }

    s_lcd_on = on;
    return ESP_OK;
}

bool lcd_is_on(void)
{
    return s_lcd_ready && s_lcd_on;
}

void lcd_fill_rect(int x, int y, int w, int h, uint16_t color)
{
    if (!s_lcd_ready || w <= 0 || h <= 0) {
        return;
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > CPADV_LCD_WIDTH) {
        w = CPADV_LCD_WIDTH - x;
    }
    if (y + h > CPADV_LCD_HEIGHT) {
        h = CPADV_LCD_HEIGHT - y;
    }
    if (w <= 0 || h <= 0) {
        return;
    }

    uint16_t be = rgb565_be(color);
    for (int i = 0; i < w; i++) {
        s_line_buf[i] = be;
    }

    lcd_begin_window(x, y, w, h);
    for (int row = 0; row < h; row++) {
        lcd_spi_tx_raw((const uint8_t *)s_line_buf, (size_t)w * 2U);
    }
    lcd_end_window();
}

void lcd_draw_rect(int x, int y, int w, int h, int thickness, uint16_t color)
{
    if (thickness <= 0 || w <= 0 || h <= 0) {
        return;
    }
    lcd_fill_rect(x, y, w, thickness, color);
    lcd_fill_rect(x, y + h - thickness, w, thickness, color);
    lcd_fill_rect(x, y, thickness, h, color);
    lcd_fill_rect(x + w - thickness, y, thickness, h, color);
}

static void lcd_draw_char_5x7_scaled(int x, int y, char c, int scale, uint16_t fg_be, uint16_t bg_be)
{
    if (c < 0x20 || c > 0x7E) {
        c = '?';
    }
    int cell_w = 6 * scale;
    int cell_h = 7 * scale;
    if (x < 0 || y < 0 || x + cell_w > CPADV_LCD_WIDTH || y + cell_h > CPADV_LCD_HEIGHT) {
        return;
    }

    const uint8_t *glyph = kFont5x7[(int)c - 0x20];
    lcd_begin_window(x, y, cell_w, cell_h);

    for (int row = 0; row < 7; row++) {
        int px = 0;
        uint8_t mask = (uint8_t)(1U << row);
        for (int col = 0; col < 5; col++) {
            uint16_t cval = (glyph[col] & mask) ? fg_be : bg_be;
            for (int sx = 0; sx < scale; sx++) {
                s_line_buf[px++] = cval;
            }
        }
        /* 1-column inter-character spacing in bg color */
        for (int sx = 0; sx < scale; sx++) {
            s_line_buf[px++] = bg_be;
        }
        for (int sy = 0; sy < scale; sy++) {
            lcd_spi_tx_raw((const uint8_t *)s_line_buf, (size_t)cell_w * 2U);
        }
    }

    lcd_end_window();
}

void lcd_draw_str_5x7(int x, int y, const char *s, int scale, uint16_t fg, uint16_t bg)
{
    if (!s_lcd_ready || s == NULL || scale < 1) {
        return;
    }
    uint16_t fg_be = rgb565_be(fg);
    uint16_t bg_be = rgb565_be(bg);
    int advance = 6 * scale;

    while (*s != '\0') {
        lcd_draw_char_5x7_scaled(x, y, *s++, scale, fg_be, bg_be);
        x += advance;
    }
}

void lcd_draw_num_7x12_centered_box(int x, int y, int w, const char *s, int scale,
                                    uint16_t fg, uint16_t bg)
{
    if (!s_lcd_ready || s == NULL || scale < 1 || w <= 0) {
        return;
    }
    if (x < 0 || y < 0 || x + w > CPADV_LCD_WIDTH) {
        return;
    }
    int box_h = 12 * scale;
    if (y + box_h > CPADV_LCD_HEIGHT) {
        return;
    }

    size_t len = strlen(s);
    int digit_w = 7 * scale;
    int step_w = 8 * scale;
    int total_w = (len > 0U) ? ((int)len * step_w - scale) : 0;
    int start_x = (w - total_w) / 2;
    if (start_x < 0) {
        start_x = 0;
    }

    uint16_t fg_be = rgb565_be(fg);
    uint16_t bg_be = rgb565_be(bg);

    lcd_begin_window(x, y, w, box_h);
    for (int row = 0; row < 12; row++) {
        for (int i = 0; i < w; i++) {
            s_line_buf[i] = bg_be;
        }
        for (size_t idx = 0; idx < len; idx++) {
            char ch = s[idx];
            if (ch < '0' || ch > '9') {
                continue;
            }
            uint8_t bits = kDigits7x12[(int)(ch - '0')][row];
            int dx = start_x + (int)idx * step_w;
            for (int col = 0; col < 7; col++) {
                if ((bits & (1U << (6 - col))) != 0U) {
                    int px0 = dx + col * scale;
                    for (int sx = 0; sx < scale; sx++) {
                        int px = px0 + sx;
                        if (px >= 0 && px < w) {
                            s_line_buf[px] = fg_be;
                        }
                    }
                }
            }
            (void)digit_w;
        }
        for (int sy = 0; sy < scale; sy++) {
            lcd_spi_tx_raw((const uint8_t *)s_line_buf, (size_t)w * 2U);
        }
    }
    lcd_end_window();
}
