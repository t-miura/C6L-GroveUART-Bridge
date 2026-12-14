#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Convert 8-bit RGB to native RGB565 (host byte order; driver byte-swaps on wire) */
#define LCD_RGB565(r, g, b) \
    ((uint16_t)((((uint16_t)(r) & 0xF8U) << 8) | (((uint16_t)(g) & 0xFCU) << 3) | ((uint16_t)(b) >> 3)))

/**
 * @brief Initialize board SPI IPS TFT LCD (ST7789V/V2 or ST7796) using
 *        pure-RAM spi_ll and a single scanline buffer (zero framebuffer).
 */
esp_err_t lcd_tft_init(void);

/**
 * @brief Turn LCD display + backlight ON or OFF (DISPOFF + SLPIN + BL off).
 */
esp_err_t lcd_set_power(bool on);

/**
 * @brief Return true if LCD is initialized and currently powered on.
 */
bool lcd_is_on(void);

/**
 * @brief Fill a solid rectangle directly into LCD GRAM using the scanline buffer.
 */
void lcd_fill_rect(int x, int y, int w, int h, uint16_t color);

/**
 * @brief Draw a 1px/thick rectangle outline directly into LCD GRAM.
 */
void lcd_draw_rect(int x, int y, int w, int h, int thickness, uint16_t color);

/**
 * @brief Draw an integer-scaled 5x7 ASCII string directly into LCD GRAM.
 *
 * Renders opaque background per character cell so updating values in-place
 * produces zero flicker without needing a full-screen framebuffer.
 */
void lcd_draw_str_5x7(int x, int y, const char *s, int scale, uint16_t fg, uint16_t bg);

/**
 * @brief Draw an integer-scaled bold 7x12 numeric string centered inside [x..x+w).
 *
 * Clears left/right margins inside [x..x+w) with bg so width changes (e.g.
 * 921600 -> 9600) leave zero ghost digits.
 */
void lcd_draw_num_7x12_centered_box(int x, int y, int w, const char *s, int scale,
                                    uint16_t fg, uint16_t bg);

#ifdef __cplusplus
}
#endif
