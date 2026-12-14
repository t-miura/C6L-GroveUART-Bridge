#include "board.h"

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* XL9555 / PCA9555 16-bit I2C IO expander registers (@ 0x20 on SDA=3, SCL=2) */
#define XL9555_REG_OUT_PORT0        0x02U
#define XL9555_REG_OUT_PORT1        0x03U
#define XL9555_REG_CFG_PORT0        0x06U
#define XL9555_REG_CFG_PORT1        0x07U

#define XL9555_I2C_SCL_HZ           100000U
#define XL9555_I2C_TIMEOUT_MS       50

#define BTN_PRESS_COOLDOWN_US       250000LL
#define BTN_RELEASE_COOLDOWN_US     180000LL

static bool s_btn_held = false;
static int64_t s_btn_cooldown_until_us = 0;

static esp_err_t xl9555_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev, buf, sizeof(buf), XL9555_I2C_TIMEOUT_MS);
}

static void xl9555_init_power_rails(void)
{
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_dev_handle_t dev = NULL;

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PAGER_I2C_SDA_PIN,
        .scl_io_num = PAGER_I2C_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
        return;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = PAGER_XL9555_ADDR,
        .scl_speed_hz = XL9555_I2C_SCL_HZ,
    };

    if (i2c_master_bus_add_device(bus, &dev_cfg, &dev) == ESP_OK) {
        /* Port 0 outputs (0 = output, 1 = input):
         *  P0.0 DRV_EN   = 0 (haptic off)
         *  P0.1 AMP_EN   = 0 (speaker amp off)
         *  P0.2 KB_RST   = 0 (keyboard held in reset)
         *  P0.3 LORA_EN  = 1 (keep rail powered with LORA_CS=HIGH & LORA_RST=LOW
         *                     so unpowered ESD diodes cannot clamp shared SPI2)
         *  P0.4 GPS_EN   = 1 (power ON u-blox MIA-M10Q GNSS receiver!)
         *  P0.5 NFC_EN   = 1 (keep rail powered with NFC_CS=HIGH for clean SPI2)
         *  P0.6 unused   = input
         *  P0.7 GPS_RST  = 0 -> 1 reset release (undriven GPS_RST floats LOW)
         */
        const uint8_t port0_base = (uint8_t)((1U << PAGER_EXP_LORA_EN) |
                                             (1U << PAGER_EXP_GPS_EN) |
                                             (1U << PAGER_EXP_NFC_EN));
        const uint8_t port0_run  = (uint8_t)(port0_base | (1U << PAGER_EXP_GPS_RST));
        const uint8_t port0_cfg  = (uint8_t)(~(uint8_t)((1U << PAGER_EXP_DRV_EN) |
                                                        (1U << PAGER_EXP_AMP_EN) |
                                                        (1U << PAGER_EXP_KB_RST) |
                                                        (1U << PAGER_EXP_LORA_EN) |
                                                        (1U << PAGER_EXP_GPS_EN) |
                                                        (1U << PAGER_EXP_NFC_EN) |
                                                        (1U << PAGER_EXP_GPS_RST)));

        /* Port 1 outputs (bits 8..15 -> 0..7 in Port 1):
         *  P1.0 (8)  KB_EN     = 0 (keyboard power off)
         *  P1.1 (9)  GPIO_EN   = 0 (external header power off)
         *  P1.2 (10) SD_DET    = input
         *  P1.3 (11) SD_PULLEN = input
         *  P1.4 (12) SD_EN     = 1 (keep SD rail powered with SD_CS=HIGH for clean SPI2)
         */
        const uint8_t port1_out = (uint8_t)(1U << (PAGER_EXP_SD_EN - 8U));
        const uint8_t port1_cfg = (uint8_t)(~(uint8_t)((1U << (PAGER_EXP_KB_EN - 8U)) |
                                                       (1U << (PAGER_EXP_GPIO_EN - 8U)) |
                                                       (1U << (PAGER_EXP_SD_EN - 8U))));

        /* Program output latches before enabling output drivers to avoid glitches */
        (void)xl9555_write_reg(dev, XL9555_REG_OUT_PORT0, port0_base);
        (void)xl9555_write_reg(dev, XL9555_REG_OUT_PORT1, port1_out);
        (void)xl9555_write_reg(dev, XL9555_REG_CFG_PORT0, port0_cfg);
        (void)xl9555_write_reg(dev, XL9555_REG_CFG_PORT1, port1_cfg);

        /* Hold GNSS reset LOW briefly, then release HIGH so MIA-M10Q boots cleanly */
        vTaskDelay(pdMS_TO_TICKS(15));
        (void)xl9555_write_reg(dev, XL9555_REG_OUT_PORT0, port0_run);
        vTaskDelay(pdMS_TO_TICKS(150));

        (void)i2c_master_bus_rm_device(dev);
    }

    (void)i2c_del_master_bus(bus);
}

static bool any_user_button_down(void)
{
    return (gpio_get_level(PAGER_BOOT_BTN_PIN) == 0) ||
           (gpio_get_level(PAGER_ROTARY_BTN_PIN) == 0);
}

bool board_poll_user_button(void)
{
    bool down = any_user_button_down();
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
    /* Deselect all shared SPI2 peripherals (LoRa, SD, NFC, LCD) BEFORE
     * enabling their power rails via XL9555. */
    gpio_config_t out_high_cfg = {
        .pin_bit_mask = (1ULL << PAGER_LORA_CS_PIN) |
                        (1ULL << PAGER_SD_CS_PIN) |
                        (1ULL << PAGER_NFC_CS_PIN) |
                        (1ULL << PAGER_LCD_CS_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(PAGER_LORA_CS_PIN, 1);
    gpio_set_level(PAGER_SD_CS_PIN, 1);
    gpio_set_level(PAGER_NFC_CS_PIN, 1);
    gpio_set_level(PAGER_LCD_CS_PIN, 1);
    esp_err_t err = gpio_config(&out_high_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Hold LoRa transceiver in hardware reset (zero RF, SPI High-Z) and
     * turn keyboard backlight off. */
    gpio_config_t out_low_cfg = {
        .pin_bit_mask = (1ULL << PAGER_LORA_RST_PIN) | (1ULL << PAGER_KB_BL_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(PAGER_LORA_RST_PIN, 0);
    gpio_set_level(PAGER_KB_BL_PIN, 0);
    err = gpio_config(&out_low_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Configure BOOT (G0) and rotary encoder press (G7) buttons (active LOW) */
    gpio_config_t btn_cfg = {
        .pin_bit_mask = (1ULL << PAGER_BOOT_BTN_PIN) | (1ULL << PAGER_ROTARY_BTN_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    (void)gpio_config(&btn_cfg);
    s_btn_held = any_user_button_down();

    /* Power on GNSS & release GPS_RST via XL9555 while keeping audio/haptic off */
    xl9555_init_power_rails();

    return ESP_OK;
}
