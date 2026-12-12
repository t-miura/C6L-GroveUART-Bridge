#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the 0.66" 64x48 SPI SSD1306 OLED on M5Stack Unit C6L.
 *
 * Uses SPI2 (SCK=20, MOSI=21, CS=6, DC=18, RST=15), horizontal column offset
 * 32 (columns 32..95, pages 0..5), and non-flipped orientation matching Unit C6L.
 */
esp_err_t oled_ssd1306_init(void);

/** Clear the internal 64x48 monochrome framebuffer to black. */
void oled_clear(void);

/** Set or clear a single pixel (bounds-checked). */
void oled_set_pixel(int x, int y, bool on);

/** Draw a filled rectangle (bounds-checked). */
void oled_fill_rect(int x, int y, int w, int h, bool on);

/** Draw a 1px outline rectangle (bounds-checked). */
void oled_draw_rect(int x, int y, int w, int h, bool on);

/** Draw a horizontal line (bounds-checked). */
void oled_draw_hline(int x, int y, int w, bool on);

/** Draw a single 5x7 ASCII character at (x, y). */
void oled_draw_char_5x7(int x, int y, char c, bool fg, bool bg_opaque);

/** Draw a NUL-terminated ASCII string in 5x7 font (6px pitch). */
void oled_draw_str_5x7(int x, int y, const char *s, bool fg, bool bg_opaque);

/** Draw a large 7x12 digit ('0'-'9') or space at (x, y) (8px pitch). */
void oled_draw_digit_7x12(int x, int y, char c, bool on);

/** Draw a centered numeric string in 7x12 digits across the 64px screen. */
void oled_draw_num_7x12_centered(int y, const char *s, bool on);

/** Flush the 384-byte framebuffer to the SSD1306 over SPI2. */
esp_err_t oled_flush(void);

/**
 * @brief Turn the OLED panel ON or OFF (true SSD1306 sleep mode).
 *
 * When disabled, sends DISPLAYOFF (0xAE) and disables the internal charge pump
 * (0x8D, 0x10) so the panel emits zero light and experiences zero burn-in.
 * When re-enabled, re-enables the charge pump (0x8D, 0x14) and DISPLAYON (0xAF).
 */
esp_err_t oled_set_power(bool on);

/** Return true if the OLED panel is currently powered ON. */
bool oled_is_on(void);

#ifdef __cplusplus
}
#endif
