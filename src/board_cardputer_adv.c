#include "board.h"

#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Cap LoRa-1262 PI4IOE5V6408 I2C IO expander registers (@ 0x43 on SDA=8, SCL=9) */
#define PI4IO_REG_IO_DIR            0x03
#define PI4IO_REG_OUT_SET           0x05
#define PI4IO_REG_OUT_H_IM          0x07

#define PI4IO_I2C_SCL_HZ            100000U
#define PI4IO_I2C_INIT_TIMEOUT_MS   50

#define BTN_PRESS_COOLDOWN_US       250000LL
#define BTN_RELEASE_COOLDOWN_US     180000LL

static bool s_btn_held = false;
static int64_t s_btn_cooldown_until_us = 0;

static esp_err_t pi4io_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev, buf, sizeof(buf), PI4IO_I2C_INIT_TIMEOUT_MS);
}

static void pi4io_disable_lora_rf_switch(void)
{
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_dev_handle_t dev = NULL;

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = CPADV_I2C_SDA_PIN,
        .scl_io_num = CPADV_I2C_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
        return;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = CPADV_PI4IO_ADDR,
        .scl_speed_hz = PI4IO_I2C_SCL_HZ,
    };

    if (i2c_master_bus_add_device(bus, &dev_cfg, &dev) == ESP_OK) {
        /* Cap LoRa-1262 P0 = SX_ANT_SW. Drive P0 LOW so RF frontend stays off.
         * Degrades gracefully if Cap is not yet attached or doesn't ACK. */
        (void)pi4io_write_reg(dev, PI4IO_REG_IO_DIR, 0x01);
        (void)pi4io_write_reg(dev, PI4IO_REG_OUT_H_IM, 0x00);
        (void)pi4io_write_reg(dev, PI4IO_REG_OUT_SET, 0x00);
        (void)i2c_master_bus_rm_device(dev);
    }

    (void)i2c_del_master_bus(bus);
}

bool board_poll_user_button(void)
{
    bool down = (gpio_get_level(CPADV_USER_BTN_PIN) == 0);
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
    /* Deselect SX1262 (CS=G5 HIGH) and MicroSD (CS=G12 HIGH) on shared SPI bus,
     * hold SX1262 in reset (RST=G3 LOW), and keep NeoPixel data line LOW. */
    gpio_config_t out_high_cfg = {
        .pin_bit_mask = (1ULL << CPADV_LORA_CS_PIN) | (1ULL << CPADV_SD_CS_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(CPADV_LORA_CS_PIN, 1);
    gpio_set_level(CPADV_SD_CS_PIN, 1);
    esp_err_t err = gpio_config(&out_high_cfg);
    if (err != ESP_OK) {
        return err;
    }

    gpio_config_t out_low_cfg = {
        .pin_bit_mask = (1ULL << CPADV_LORA_RST_PIN) | (1ULL << CPADV_NEOPIXEL_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(CPADV_LORA_RST_PIN, 0);
    gpio_set_level(CPADV_NEOPIXEL_PIN, 0);
    err = gpio_config(&out_low_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Configure G0 user button (active LOW with internal pull-up) for LCD toggle */
    gpio_config_t btn_cfg = {
        .pin_bit_mask = (1ULL << CPADV_USER_BTN_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    (void)gpio_config(&btn_cfg);
    s_btn_held = (gpio_get_level(CPADV_USER_BTN_PIN) == 0);

    /* Ensure Cap LoRa-1262 RF switch is OFF via its PI4IOE5V6408 IO expander */
    pi4io_disable_lora_rf_switch();

    return ESP_OK;
}
