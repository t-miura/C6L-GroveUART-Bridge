#include "lcd_tft.h"

#include <string.h>
#include "board.h"
#include "driver/gpio.h"
#include "esp_private/periph_ctrl.h"
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "font_5x7.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"
#include "hal/spi_ll.h"
#include "soc/gpio_sig_map.h"
#include "soc/spi_struct.h"

#define LCD_SPI_CHUNK_MAX   64U /* GPSPI2 hardware buffer size in bytes */

/* Common MIPI DCS / ST7789 / ST7796 commands */
#define LCD_CMD_SWRESET     0x01U
#define LCD_CMD_SLPIN       0x10U
#define LCD_CMD_SLPOUT      0x11U
#define LCD_CMD_NORON       0x13U
#define LCD_CMD_INVON       0x21U
#define LCD_CMD_DISPOFF     0x28U
#define LCD_CMD_DISPON      0x29U
#define LCD_CMD_CASET       0x2AU
#define LCD_CMD_RASET       0x2BU
#define LCD_CMD_RAMWR       0x2CU
#define LCD_CMD_MADCTL      0x36U
#define LCD_CMD_IDMOFF      0x38U
#define LCD_CMD_COLMOD      0x3AU

static bool s_lcd_ready = false;
static bool s_lcd_on = false;

/* Single scanline RGB565 buffer (big-endian on wire): 480..960 bytes total RAM! */
static uint16_t s_line_buf[BRIDGE_LCD_WIDTH];

#if BRIDGE_LCD_BL_MODE == BRIDGE_LCD_BL_AW9364
static portMUX_TYPE s_bl_spinlock = portMUX_INITIALIZER_UNLOCKED;
#endif

static inline uint16_t rgb565_be(uint16_t c)
{
    return (uint16_t)((c >> 8) | (c << 8));
}

static void lcd_set_backlight(bool on)
{
#if BRIDGE_LCD_BL_MODE == BRIDGE_LCD_BL_AW9364
    /* AW9364 16-level single-wire pulse dimmer (T-LoRa Pager & T-Deck Plus):
     *  - Pull LOW >= 2.5 ms for full shutdown (level 0)
     *  - Drive HIGH >= 20 us to start at level 16 (100%)
     *  - Send (16 - target) short LOW/HIGH pulses (2 us each) inside a brief
     *    critical section so preemption cannot stretch LOW past 500 us.
     *  - Leaves pin HIGH at exit, so boards with a simple MOSFET BL also stay ON. */
    if (!on) {
        gpio_set_level(BRIDGE_LCD_BL_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(4));
        return;
    }

    /* Reset AW9364 counter cleanly to known state before setting target level */
    gpio_set_level(BRIDGE_LCD_BL_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(4));

    uint8_t level = BRIDGE_LCD_BL_LEVEL;
    if (level < 1U) {
        level = 1U;
    } else if (level > 16U) {
        level = 16U;
    }
    uint8_t pulses = (uint8_t)(16U - level);

    portENTER_CRITICAL(&s_bl_spinlock);
    gpio_set_level(BRIDGE_LCD_BL_PIN, 1);
    esp_rom_delay_us(40);
    for (uint8_t i = 0; i < pulses; i++) {
        gpio_set_level(BRIDGE_LCD_BL_PIN, 0);
        esp_rom_delay_us(2);
        gpio_set_level(BRIDGE_LCD_BL_PIN, 1);
        esp_rom_delay_us(2);
    }
    portEXIT_CRITICAL(&s_bl_spinlock);
#else
    gpio_set_level(BRIDGE_LCD_BL_PIN, on ? 1 : 0);
#endif
}

static void lcd_spi_init_hw(void)
{
    uint64_t pin_mask = (1ULL << BRIDGE_LCD_CS_PIN) |
                        (1ULL << BRIDGE_LCD_DC_PIN) |
                        (1ULL << BRIDGE_LCD_BL_PIN) |
                        (1ULL << BRIDGE_LCD_SCK_PIN) |
                        (1ULL << BRIDGE_LCD_MOSI_PIN);
#if BRIDGE_LCD_RST_PIN >= 0
    pin_mask |= (1ULL << BRIDGE_LCD_RST_PIN);
#endif

    gpio_config_t io_cfg = {
        .pin_bit_mask = pin_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(BRIDGE_LCD_CS_PIN, 1);
    gpio_set_level(BRIDGE_LCD_DC_PIN, 0);
#if BRIDGE_LCD_RST_PIN >= 0
    gpio_set_level(BRIDGE_LCD_RST_PIN, 1);
#endif
    gpio_set_level(BRIDGE_LCD_BL_PIN, 0); /* Keep backlight off until panel cleared */
    (void)gpio_config(&io_cfg);

    /* Route GPSPI2 CLK and MOSI to board TFT SPI pins */
    esp_rom_gpio_connect_out_signal(BRIDGE_LCD_SCK_PIN, FSPICLK_OUT_IDX, false, false);
    esp_rom_gpio_connect_out_signal(BRIDGE_LCD_MOSI_PIN, FSPID_OUT_IDX, false, false);

    PERIPH_RCC_ATOMIC() {
        spi_ll_enable_bus_clock(BRIDGE_LCD_SPI_HOST, true);
        spi_ll_reset_register(BRIDGE_LCD_SPI_HOST);
        spi_ll_enable_clock(BRIDGE_LCD_SPI_HOST, true);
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
    gpio_set_level(BRIDGE_LCD_DC_PIN, 0);
    gpio_set_level(BRIDGE_LCD_CS_PIN, 0);
    lcd_spi_tx_raw(&cmd, 1);
    if (args != NULL && arg_len > 0U) {
        gpio_set_level(BRIDGE_LCD_DC_PIN, 1);
        lcd_spi_tx_raw(args, arg_len);
    }
    gpio_set_level(BRIDGE_LCD_CS_PIN, 1);
}

static void lcd_begin_window(int x, int y, int w, int h)
{
    uint16_t x0 = (uint16_t)(x + BRIDGE_LCD_COL_OFFSET);
    uint16_t x1 = (uint16_t)(x0 + w - 1);
    uint16_t y0 = (uint16_t)(y + BRIDGE_LCD_ROW_OFFSET);
    uint16_t y1 = (uint16_t)(y0 + h - 1);

    uint8_t caset[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
    uint8_t raset[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
    uint8_t ramwr = LCD_CMD_RAMWR;

    gpio_set_level(BRIDGE_LCD_CS_PIN, 0);

    gpio_set_level(BRIDGE_LCD_DC_PIN, 0);
    uint8_t cmd = LCD_CMD_CASET;
    lcd_spi_tx_raw(&cmd, 1);
    gpio_set_level(BRIDGE_LCD_DC_PIN, 1);
    lcd_spi_tx_raw(caset, sizeof(caset));

    gpio_set_level(BRIDGE_LCD_DC_PIN, 0);
    cmd = LCD_CMD_RASET;
    lcd_spi_tx_raw(&cmd, 1);
    gpio_set_level(BRIDGE_LCD_DC_PIN, 1);
    lcd_spi_tx_raw(raset, sizeof(raset));

    gpio_set_level(BRIDGE_LCD_DC_PIN, 0);
    lcd_spi_tx_raw(&ramwr, 1);
    gpio_set_level(BRIDGE_LCD_DC_PIN, 1);
}

static inline void lcd_end_window(void)
{
    gpio_set_level(BRIDGE_LCD_CS_PIN, 1);
}

static void lcd_init_controller_regs(void)
{
    /* Always issue SWRESET first so panels without a hardware RST pin (T-LoRa Pager,
     * T-Deck Plus) start from clean POR register defaults regardless of previous firmware. */
    lcd_write_cmd(LCD_CMD_SWRESET, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));

#if BRIDGE_LCD_CONTROLLER == BRIDGE_LCD_CTRL_ST7796
    /* ST7796 panel sequence matching LovyanGFX Panel_ST7796 + LGFX_T_LORA_PAGER */
    static const uint8_t cscon_en1[] = {0xC3U};
    static const uint8_t cscon_en2[] = {0x96U};
    static const uint8_t invctr[]    = {0x01U};
    static const uint8_t dfunctr[]   = {0x80U, 0x22U, 0x3BU}; /* SS=1 paired with MADCTL 0xB8 */
    static const uint8_t doca[]      = {0x40U, 0x8AU, 0x00U, 0x00U, 0x29U, 0x19U, 0xA5U, 0x33U};
    static const uint8_t pwctr2[]    = {0x06U};
    static const uint8_t pwctr3[]    = {0xA7U};
    static const uint8_t vmctr[]     = {0x18U};
    static const uint8_t gmctrp1[]   = {0xF0U, 0x09U, 0x0BU, 0x06U, 0x04U, 0x15U, 0x2FU,
                                        0x54U, 0x42U, 0x3CU, 0x17U, 0x14U, 0x18U, 0x1BU};
    static const uint8_t gmctrn1[]   = {0xE0U, 0x09U, 0x0BU, 0x06U, 0x04U, 0x03U, 0x2BU,
                                        0x43U, 0x42U, 0x3BU, 0x16U, 0x14U, 0x17U, 0x1BU};
    static const uint8_t cscon_dis1[] = {0x3CU};
    static const uint8_t cscon_dis2[] = {0x69U};

    lcd_write_cmd(0xF0U, cscon_en1, sizeof(cscon_en1));
    lcd_write_cmd(0xF0U, cscon_en2, sizeof(cscon_en2));
    lcd_write_cmd(0xB4U, invctr, sizeof(invctr));
    lcd_write_cmd(0xB6U, dfunctr, sizeof(dfunctr));
    lcd_write_cmd(0xE8U, doca, sizeof(doca));
    lcd_write_cmd(0xC1U, pwctr2, sizeof(pwctr2));
    lcd_write_cmd(0xC2U, pwctr3, sizeof(pwctr3));
    lcd_write_cmd(0xC5U, vmctr, sizeof(vmctr));
    vTaskDelay(pdMS_TO_TICKS(120));
    lcd_write_cmd(0xE0U, gmctrp1, sizeof(gmctrp1));
    lcd_write_cmd(0xE1U, gmctrn1, sizeof(gmctrn1));
    vTaskDelay(pdMS_TO_TICKS(120));
    lcd_write_cmd(0xF0U, cscon_dis1, sizeof(cscon_dis1));
    lcd_write_cmd(0xF0U, cscon_dis2, sizeof(cscon_dis2));

    const uint8_t colmod = 0x55U; /* 16-bit RGB565 */
    lcd_write_cmd(LCD_CMD_COLMOD, &colmod, 1);

    const uint8_t madctl = BRIDGE_LCD_MADCTL;
    lcd_write_cmd(LCD_CMD_MADCTL, &madctl, 1);

    lcd_write_cmd(LCD_CMD_INVON, NULL, 0);
    lcd_write_cmd(LCD_CMD_NORON, NULL, 0);
    lcd_write_cmd(LCD_CMD_IDMOFF, NULL, 0);

    lcd_write_cmd(LCD_CMD_SLPOUT, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));
#else
    /* ST7789V / ST7789V2 panel sequence */
    lcd_write_cmd(LCD_CMD_SLPOUT, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));

    const uint8_t colmod = 0x55U; /* 16-bit RGB565 */
    lcd_write_cmd(LCD_CMD_COLMOD, &colmod, 1);

    const uint8_t madctl = BRIDGE_LCD_MADCTL;
    lcd_write_cmd(LCD_CMD_MADCTL, &madctl, 1);

#if BRIDGE_LCD_INIT_EXPLICIT
    /* Explicit power/LCM/gamma table matching LilyGo TDeckDisplayConfig.h.
     * Crucially writes LCMCTRL 0xC0 = 0x2C (XBGR=1, XMX=1, XMH=1) so RGB order
     * with MADCTL=0x60 is deterministic even if prior firmware left 0xC0=0x0C. */
    static const uint8_t porctrl[]  = {0x0CU, 0x0CU, 0x00U, 0x33U, 0x33U};
    static const uint8_t gctrl[]    = {0x75U};
    static const uint8_t vcoms[]    = {0x1AU};
    static const uint8_t lcmctrl[]  = {0x2CU};
    static const uint8_t vdvvrhen[] = {0x01U};
    static const uint8_t vrhs[]     = {0x13U};
    static const uint8_t vdvset[]   = {0x20U};
    static const uint8_t frctr2[]   = {0x0FU};
    static const uint8_t pvgam[]    = {0xD0U, 0x0DU, 0x14U, 0x0DU, 0x0DU, 0x09U, 0x38U,
                                       0x44U, 0x4EU, 0x3AU, 0x17U, 0x18U, 0x2FU, 0x30U};
    static const uint8_t nvgam[]    = {0xD0U, 0x09U, 0x0FU, 0x08U, 0x07U, 0x14U, 0x37U,
                                       0x44U, 0x4DU, 0x38U, 0x15U, 0x16U, 0x2CU, 0x3EU};
    lcd_write_cmd(0xB2U, porctrl, sizeof(porctrl));
    lcd_write_cmd(0xB7U, gctrl, sizeof(gctrl));
    lcd_write_cmd(0xBBU, vcoms, sizeof(vcoms));
    lcd_write_cmd(0xC0U, lcmctrl, sizeof(lcmctrl));
    lcd_write_cmd(0xC2U, vdvvrhen, sizeof(vdvvrhen));
    lcd_write_cmd(0xC3U, vrhs, sizeof(vrhs));
    lcd_write_cmd(0xC4U, vdvset, sizeof(vdvset));
    lcd_write_cmd(0xC6U, frctr2, sizeof(frctr2));
    lcd_write_cmd(0xE0U, pvgam, sizeof(pvgam));
    lcd_write_cmd(0xE1U, nvgam, sizeof(nvgam));
#endif

    lcd_write_cmd(LCD_CMD_INVON, NULL, 0); /* IPS panels require display inversion ON */
    lcd_write_cmd(LCD_CMD_NORON, NULL, 0);
    lcd_write_cmd(LCD_CMD_IDMOFF, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
#endif
}

esp_err_t lcd_tft_init(void)
{
    lcd_spi_init_hw();

#if BRIDGE_LCD_RST_PIN >= 0
    /* Hardware reset pulse */
    gpio_set_level(BRIDGE_LCD_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(BRIDGE_LCD_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(15));
    gpio_set_level(BRIDGE_LCD_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
#endif

    lcd_init_controller_regs();

    s_lcd_ready = true;
    lcd_fill_rect(0, 0, BRIDGE_LCD_WIDTH, BRIDGE_LCD_HEIGHT, LCD_RGB565(11, 17, 26));

    lcd_write_cmd(LCD_CMD_DISPON, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    lcd_set_backlight(true);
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
        lcd_write_cmd(LCD_CMD_SLPOUT, NULL, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
        lcd_write_cmd(LCD_CMD_DISPON, NULL, 0);
        lcd_set_backlight(true);
    } else {
        lcd_set_backlight(false);
        lcd_write_cmd(LCD_CMD_DISPOFF, NULL, 0);
        lcd_write_cmd(LCD_CMD_SLPIN, NULL, 0);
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
    if (x + w > BRIDGE_LCD_WIDTH) {
        w = BRIDGE_LCD_WIDTH - x;
    }
    if (y + h > BRIDGE_LCD_HEIGHT) {
        h = BRIDGE_LCD_HEIGHT - y;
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
    if (x < 0 || y < 0 || x + cell_w > BRIDGE_LCD_WIDTH || y + cell_h > BRIDGE_LCD_HEIGHT) {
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
    if (x < 0 || y < 0 || x + w > BRIDGE_LCD_WIDTH) {
        return;
    }
    int box_h = 12 * scale;
    if (y + box_h > BRIDGE_LCD_HEIGHT) {
        return;
    }

    size_t len = strlen(s);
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
        }
        for (int sy = 0; sy < scale; sy++) {
            lcd_spi_tx_raw((const uint8_t *)s_line_buf, (size_t)w * 2U);
        }
    }
    lcd_end_window();
}
