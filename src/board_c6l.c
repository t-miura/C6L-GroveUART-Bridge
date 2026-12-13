#include "board.h"

#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* PI4IOE5V6408 I2C IO expander registers (M5Stack Unit C6L @ 0x43) */
#define PI4IO_REG_CHIP_RESET        0x01
#define PI4IO_REG_IO_DIR            0x03
#define PI4IO_REG_OUT_SET           0x05
#define PI4IO_REG_OUT_H_IM          0x07
#define PI4IO_REG_IN_DEF_STA        0x09
#define PI4IO_REG_PULL_EN           0x0B
#define PI4IO_REG_PULL_SEL          0x0D
#define PI4IO_REG_IN_STA            0x0F
#define PI4IO_REG_INT_MASK          0x11
#define PI4IO_REG_IRQ_STA           0x13

#define PI4IO_BTN_BIT               (1U << 0) /* P0 = front user button (active LOW) */
#define PI4IO_I2C_SCL_HZ            400000U   /* Fast-mode I2C: ~75 us per 1-byte reg read */
#define PI4IO_I2C_INIT_TIMEOUT_MS   50
#define PI4IO_I2C_POLL_TIMEOUT_MS   10

#define BTN_PRESS_COOLDOWN_US       250000LL  /* 250 ms post-press debounce lockout */
#define BTN_RELEASE_COOLDOWN_US     180000LL  /* 180 ms release-bounce guard */

static i2c_master_bus_handle_t s_pi4io_bus = NULL;
static i2c_master_dev_handle_t s_pi4io_dev = NULL;
static bool s_btn_held = false;
static int64_t s_btn_cooldown_until_us = 0;

static esp_err_t pi4io_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val, int timeout_ms)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev, buf, sizeof(buf), timeout_ms);
}

static esp_err_t pi4io_read_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *val, int timeout_ms)
{
    return i2c_master_transmit_receive(dev, &reg, 1, val, 1, timeout_ms);
}

static void pi4io_init_and_isolate_radio(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = C6L_I2C_SDA_PIN,
        .scl_io_num = C6L_I2C_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    if (i2c_new_master_bus(&bus_cfg, &s_pi4io_bus) != ESP_OK) {
        s_pi4io_bus = NULL;
        return;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = C6L_PI4IO_ADDR,
        .scl_speed_hz = PI4IO_I2C_SCL_HZ,
    };

    if (i2c_master_bus_add_device(s_pi4io_bus, &dev_cfg, &s_pi4io_dev) != ESP_OK) {
        s_pi4io_dev = NULL;
        (void)i2c_del_master_bus(s_pi4io_bus);
        s_pi4io_bus = NULL;
        return;
    }

    uint8_t val = 0;

    /* Soft-reset PI4IOE5V6408 and clear power-on reset status */
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_CHIP_RESET, 0xFF, PI4IO_I2C_INIT_TIMEOUT_MS);
    vTaskDelay(pdMS_TO_TICKS(5));
    (void)pi4io_read_reg(s_pi4io_dev, PI4IO_REG_CHIP_RESET, &val, PI4IO_I2C_INIT_TIMEOUT_MS);

    /* P5 (SX_LNA_EN), P6 (SX_ANT_SW), P7 (SX_NRST) as push-pull outputs = 0:
     * keeps SX1262 in reset with LNA & RF switch disabled (quiet & low power).
     * P0 (front user button) is input with pull-up, default HIGH (0x09 bit0=1),
     * and hardware IRQ latch enabled (0x11 bit0=0) so quick button taps during
     * heavy UART bursts remain latched in IRQ_STA until the UI task polls it. */
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_IO_DIR, 0xE0, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_OUT_H_IM, 0x1C, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_PULL_SEL, 0xE3, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_PULL_EN, 0xE3, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_IN_DEF_STA, 0x03, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_INT_MASK, 0xFE, PI4IO_I2C_INIT_TIMEOUT_MS);
    (void)pi4io_write_reg(s_pi4io_dev, PI4IO_REG_OUT_SET, 0x00, PI4IO_I2C_INIT_TIMEOUT_MS);

    /* Clear any initial power-on IRQ latch and snapshot initial button state */
    (void)pi4io_read_reg(s_pi4io_dev, PI4IO_REG_IRQ_STA, &val, PI4IO_I2C_INIT_TIMEOUT_MS);
    if (pi4io_read_reg(s_pi4io_dev, PI4IO_REG_IN_STA, &val, PI4IO_I2C_INIT_TIMEOUT_MS) == ESP_OK) {
        s_btn_held = ((val & PI4IO_BTN_BIT) == 0U);
    } else {
        /* If expander failed to respond on boot, release I2C cleanly and disable polling */
        (void)i2c_master_bus_rm_device(s_pi4io_dev);
        s_pi4io_dev = NULL;
        (void)i2c_del_master_bus(s_pi4io_bus);
        s_pi4io_bus = NULL;
    }
}

bool board_c6l_poll_user_button(void)
{
    if (s_pi4io_dev == NULL) {
        return false;
    }

    /* Reading IRQ_STA (0x13) returns and atomically clears latched P0 press events.
     * In the idle common case this is a single ~75 us I2C transaction. */
    uint8_t irq_sta = 0;
    if (pi4io_read_reg(s_pi4io_dev, PI4IO_REG_IRQ_STA, &irq_sta, PI4IO_I2C_POLL_TIMEOUT_MS) != ESP_OK) {
        return false;
    }

    bool irq_latched = (irq_sta & PI4IO_BTN_BIT) != 0U;
    if (!irq_latched && !s_btn_held) {
        return false;
    }

    uint8_t in_sta = PI4IO_BTN_BIT;
    if (pi4io_read_reg(s_pi4io_dev, PI4IO_REG_IN_STA, &in_sta, PI4IO_I2C_POLL_TIMEOUT_MS) != ESP_OK) {
        return false;
    }

    bool down = (in_sta & PI4IO_BTN_BIT) == 0U;
    int64_t now = esp_timer_get_time();

    if (s_btn_held) {
        if (!down) {
            /* Clean release: arm release-bounce guard so contact chatter cannot re-trigger */
            s_btn_held = false;
            s_btn_cooldown_until_us = now + BTN_RELEASE_COOLDOWN_US;
        }
        return false;
    }

    if (irq_latched || down) {
        s_btn_held = down;
        if (now >= s_btn_cooldown_until_us) {
            s_btn_cooldown_until_us = now + BTN_PRESS_COOLDOWN_US;
            return true;
        }
    }

    return false;
}

esp_err_t board_c6l_init(void)
{
    /* Deselect SX1262 on the shared SPI2 bus BEFORE initializing the OLED */
    gpio_config_t cs_cfg = {
        .pin_bit_mask = (1ULL << C6L_LORA_CS_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(C6L_LORA_CS_PIN, 1);
    esp_err_t err = gpio_config(&cs_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Keep buzzer silent and RGB LED pin low */
    gpio_config_t aux_cfg = {
        .pin_bit_mask = (1ULL << C6L_BUZZER_PIN) | (1ULL << C6L_RGB_LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(C6L_BUZZER_PIN, 0);
    gpio_set_level(C6L_RGB_LED_PIN, 0);
    err = gpio_config(&aux_cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Hold LoRa transceiver + RF frontend quiet via PI4IOE5V6408 and arm P0 button */
    pi4io_init_and_isolate_radio();

    return ESP_OK;
}

bool board_poll_user_button(void)
{
    return board_c6l_poll_user_button();
}

esp_err_t board_init(void)
{
    return board_c6l_init();
}
