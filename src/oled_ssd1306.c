#include "oled_ssd1306.h"

#include <string.h>
#include "board_c6l.h"
#include "driver/gpio.h"
#include "esp_private/periph_ctrl.h"
#include "esp_rom_gpio.h"
#include "font_5x7.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/spi_ll.h"
#include "soc/gpio_sig_map.h"
#include "soc/spi_struct.h"

#define OLED_FB_SIZE        (C6L_OLED_WIDTH * C6L_OLED_PAGES) /* 64 * 6 = 384 bytes */
#define OLED_SPI_CHUNK_MAX  64U /* GPSPI2 hardware buffer size in bytes */

static bool s_oled_ready = false;
static bool s_oled_on = false;
static uint8_t s_fb[OLED_FB_SIZE];

static void oled_spi_init_hw(void)
{
    /* Configure OLED CS, DC, RST, and SPI2 SCK/MOSI pins as push-pull outputs */
    gpio_config_t io_cfg = {
        .pin_bit_mask = (1ULL << C6L_OLED_CS_PIN) |
                        (1ULL << C6L_OLED_DC_PIN) |
                        (1ULL << C6L_OLED_RST_PIN) |
                        (1ULL << C6L_SPI_SCK_PIN) |
                        (1ULL << C6L_SPI_MOSI_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(C6L_OLED_CS_PIN, 1);
    gpio_set_level(C6L_OLED_DC_PIN, 0);
    gpio_set_level(C6L_OLED_RST_PIN, 1);
    (void)gpio_config(&io_cfg);

    /* Route GPSPI2 CLK and MOSI signals to Unit C6L SPI2 pins via GPIO matrix */
    esp_rom_gpio_connect_out_signal(C6L_SPI_SCK_PIN, FSPICLK_OUT_IDX, false, false);
    esp_rom_gpio_connect_out_signal(C6L_SPI_MOSI_PIN, FSPID_OUT_IDX, false, false);

    /* Enable GPSPI2 clocks and reset peripheral (pure-RAM LL, zero flash/cache deps) */
    PERIPH_RCC_ATOMIC() {
        spi_ll_enable_bus_clock(C6L_SPI_HOST, true);
        spi_ll_reset_register(C6L_SPI_HOST);
        spi_ll_enable_clock(C6L_SPI_HOST, true);
    }

    spi_ll_master_init(&GPSPI2);
    spi_ll_set_clk_source(&GPSPI2, SPI_CLK_SRC_XTAL); /* 40 MHz XTAL */
    spi_ll_master_set_clock(&GPSPI2, 40000000, 10000000, 128); /* 10 MHz SPI */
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

static void oled_spi_tx_bytes(const uint8_t *data, size_t len, bool is_data)
{
    uint8_t padded[OLED_SPI_CHUNK_MAX];

    gpio_set_level(C6L_OLED_DC_PIN, is_data ? 1 : 0);
    gpio_set_level(C6L_OLED_CS_PIN, 0);

    size_t offset = 0;
    while (offset < len) {
        size_t chunk = len - offset;
        if (chunk > OLED_SPI_CHUNK_MAX) {
            chunk = OLED_SPI_CHUNK_MAX;
        }
        /* Zero-pad tail to 4-byte boundary so spi_ll_write_buffer reads safely */
        memset(padded, 0, sizeof(padded));
        memcpy(padded, data + offset, chunk);

        spi_ll_write_buffer(&GPSPI2, padded, chunk * 8U);
        spi_ll_set_mosi_bitlen(&GPSPI2, chunk * 8U);
        GPSPI2.dma_int_clr.trans_done = 1;
        spi_ll_apply_config(&GPSPI2);
        spi_ll_user_start(&GPSPI2);
        while (!spi_ll_usr_is_done(&GPSPI2)) {
            /* ~51 us max per 64-byte chunk at 10 MHz */
        }

        offset += chunk;
    }

    gpio_set_level(C6L_OLED_CS_PIN, 1);
}

esp_err_t oled_ssd1306_init(void)
{
    oled_spi_init_hw();

    /* Hardware reset pulse (10 ms low) */
    gpio_set_level(C6L_OLED_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(2));
    gpio_set_level(C6L_OLED_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(C6L_OLED_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* SSD1306 64x48 initialization sequence verified against Unit C6L
     * (non-flipped orientation: SEGREMAP=0xA0, COMSCANINC=0xC0). */
    static const uint8_t init_seq[] = {
        0xAE,                      /* DISPLAYOFF */
        0xD5, 0xF0,                /* SETDISPLAYCLOCKDIV */
        0xA8, C6L_OLED_HEIGHT - 1, /* SETMULTIPLEX = 47 (48 rows) */
        0xD3, 0x00,                /* SETDISPLAYOFFSET = 0 */
        0x40,                      /* SETSTARTLINE = 0 */
        0x8D, 0x14,                /* CHARGEPUMP = enable internal VCC */
        0x20, 0x00,                /* MEMORYMODE = horizontal addressing */
        0xA0,                      /* SEGREMAP = col 0 -> SEG0 (Unit C6L upright) */
        0xC0,                      /* COMSCANINC = COM0 -> COM[N-1] (Unit C6L upright) */
        0xDA, 0x12,                /* SETCOMPINS = alternative, no L/R remap */
        0x81, C6L_OLED_CONTRAST,   /* SETCONTRAST = dim anti-burn-in brightness */
        0xD9, 0x22,                /* SETPRECHARGE = gentle standard pre-charge */
        0xDB, 0x20,                /* SETVCOMDETECT = 0.77xVCC (lower luminance) */
        0xA4,                      /* DISPLAYALLON_RESUME */
        0xA6,                      /* NORMALDISPLAY */
        0x2E,                      /* DEACTIVATE_SCROLL */
        0xAF,                      /* DISPLAYON */
    };

    oled_spi_tx_bytes(init_seq, sizeof(init_seq), false);
    s_oled_ready = true;
    s_oled_on = true;

    oled_clear();
    return oled_flush();
}

void oled_clear(void)
{
    memset(s_fb, 0x00, sizeof(s_fb));
}

void oled_set_pixel(int x, int y, bool on)
{
    if (x < 0 || x >= C6L_OLED_WIDTH || y < 0 || y >= C6L_OLED_HEIGHT) {
        return;
    }
    uint8_t mask = (uint8_t)(1U << (y & 7));
    uint8_t *cell = &s_fb[(y >> 3) * C6L_OLED_WIDTH + x];
    if (on) {
        *cell |= mask;
    } else {
        *cell &= (uint8_t)~mask;
    }
}

void oled_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            oled_set_pixel(xx, yy, on);
        }
    }
}

void oled_draw_rect(int x, int y, int w, int h, bool on)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    oled_draw_hline(x, y, w, on);
    oled_draw_hline(x, y + h - 1, w, on);
    for (int yy = y; yy < y + h; yy++) {
        oled_set_pixel(x, yy, on);
        oled_set_pixel(x + w - 1, yy, on);
    }
}

void oled_draw_hline(int x, int y, int w, bool on)
{
    for (int xx = x; xx < x + w; xx++) {
        oled_set_pixel(xx, y, on);
    }
}

void oled_draw_char_5x7(int x, int y, char c, bool fg, bool bg_opaque)
{
    if (c < 0x20 || c > 0x7E) {
        c = '?';
    }
    const uint8_t *glyph = kFont5x7[(int)c - 0x20];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            bool lit = (bits & (1U << row)) != 0U;
            if (lit) {
                oled_set_pixel(x + col, y + row, fg);
            } else if (bg_opaque) {
                oled_set_pixel(x + col, y + row, !fg);
            }
        }
    }
    if (bg_opaque) {
        for (int row = 0; row < 7; row++) {
            oled_set_pixel(x + 5, y + row, !fg);
        }
    }
}

void oled_draw_str_5x7(int x, int y, const char *s, bool fg, bool bg_opaque)
{
    if (s == NULL) {
        return;
    }
    while (*s != '\0') {
        oled_draw_char_5x7(x, y, *s++, fg, bg_opaque);
        x += 6;
    }
}

void oled_draw_digit_7x12(int x, int y, char c, bool on)
{
    if (c < '0' || c > '9') {
        return;
    }
    const uint8_t *rows = kDigits7x12[(int)(c - '0')];
    for (int r = 0; r < 12; r++) {
        uint8_t bits = rows[r];
        for (int col = 0; col < 7; col++) {
            if ((bits & (1U << (6 - col))) != 0U) {
                oled_set_pixel(x + col, y + r, on);
            }
        }
    }
}

void oled_draw_num_7x12_centered(int y, const char *s, bool on)
{
    if (s == NULL) {
        return;
    }
    size_t len = strlen(s);
    if (len == 0U) {
        return;
    }
    int total_w = (int)len * 8 - 1;
    int x = (C6L_OLED_WIDTH - total_w) / 2;
    if (x < 0) {
        x = 0;
    }
    for (size_t i = 0; i < len; i++) {
        oled_draw_digit_7x12(x + (int)i * 8, y, s[i], on);
    }
}

esp_err_t oled_flush(void)
{
    if (!s_oled_ready) {
        return ESP_ERR_INVALID_STATE;
    }

    const uint8_t window_cmds[] = {
        0x21, /* COLUMNADDR */
        C6L_OLED_COL_OFFSET,
        C6L_OLED_COL_OFFSET + C6L_OLED_WIDTH - 1,
        0x22, /* PAGEADDR */
        0x00,
        C6L_OLED_PAGES - 1,
    };

    oled_spi_tx_bytes(window_cmds, sizeof(window_cmds), false);
    oled_spi_tx_bytes(s_fb, sizeof(s_fb), true);
    return ESP_OK;
}

esp_err_t oled_set_power(bool on)
{
    if (!s_oled_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_oled_on == on) {
        return ESP_OK;
    }

    if (on) {
        static const uint8_t wake_seq[] = {
            0x8D, 0x14, /* CHARGEPUMP = enable internal VCC */
            0xAF,       /* DISPLAYON */
        };
        oled_spi_tx_bytes(wake_seq, sizeof(wake_seq), false);
    } else {
        static const uint8_t sleep_seq[] = {
            0xAE,       /* DISPLAYOFF */
            0x8D, 0x10, /* CHARGEPUMP = disable internal VCC (true sleep) */
        };
        oled_spi_tx_bytes(sleep_seq, sizeof(sleep_seq), false);
    }

    s_oled_on = on;
    return ESP_OK;
}

bool oled_is_on(void)
{
    return s_oled_ready && s_oled_on;
}
