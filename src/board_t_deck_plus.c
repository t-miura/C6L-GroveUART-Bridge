#include "board.h"

#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BTN_PRESS_COOLDOWN_US       250000LL
#define BTN_RELEASE_COOLDOWN_US     180000LL

static bool s_btn_held = false;
static int64_t s_btn_cooldown_until_us = 0;

bool board_poll_user_button(void)
{
    bool down = (gpio_get_level(TDECK_USER_BTN_PIN) == 0);
    int64_t now = esp_timer_get_time();

    if (s_btn_held) {
        if (!down) {
            s_btn_held = false;
            s_btn_cooldown_until_us = now + BTN_RELEASE_COOLDOWN_US;
        }
        return false;
    }

    if (down) {
        s_btn_held = true;
        if (now >= s_btn_cooldown_until_us) {
            s_btn_cooldown_until_us = now + BTN_PRESS_COOLDOWN_US;
            return true;
        }
    }

    return false;
}

esp_err_t board_init(void)
{
    /* 1. Enable T-Deck peripheral power rail IMMEDIATELY (powers TFT, AW9364
     *    backlight, GNSS module, MicroSD, keyboard/trackball). */
    gpio_config_t pwr_cfg = {
        .pin_bit_mask = (1ULL << TDECK_POWERON_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(TDECK_POWERON_PIN, 1);
    esp_err_t err = gpio_config(&pwr_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* 2. Deselect all shared SPI2 peripherals (SX1262 LoRa, MicroSD, ST7789 LCD)
     *    and hold SX1262 permanently in reset (zero RF, High-Z SPI). */
    gpio_config_t out_high_cfg = {
        .pin_bit_mask = (1ULL << TDECK_LORA_CS_PIN) |
                        (1ULL << TDECK_SD_CS_PIN) |
                        (1ULL << TDECK_LCD_CS_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(TDECK_LORA_CS_PIN, 1);
    gpio_set_level(TDECK_SD_CS_PIN, 1);
    gpio_set_level(TDECK_LCD_CS_PIN, 1);
    err = gpio_config(&out_high_cfg);
    if (err != ESP_OK) {
        return err;
    }

    gpio_config_t out_low_cfg = {
        .pin_bit_mask = (1ULL << TDECK_LORA_RST_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(TDECK_LORA_RST_PIN, 0);
    err = gpio_config(&out_low_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* 3. Release GPIO 43/44 from default ROM UART0 IO_MUX before UART1 takes
     *    ownership for the onboard GNSS bridge. */
    (void)gpio_reset_pin(TDECK_GNSS_TX_PIN);
    (void)gpio_reset_pin(TDECK_GNSS_RX_PIN);

    /* 4. Configure trackball press / BOOT button (G0, active LOW) for LCD toggle */
    gpio_config_t btn_cfg = {
        .pin_bit_mask = (1ULL << TDECK_USER_BTN_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    (void)gpio_config(&btn_cfg);
    s_btn_held = (gpio_get_level(TDECK_USER_BTN_PIN) == 0);

    /* 5. Allow peripheral power rails (ST7789 + AW9364 + GNSS) to settle cleanly */
    vTaskDelay(pdMS_TO_TICKS(100));

    return ESP_OK;
}
