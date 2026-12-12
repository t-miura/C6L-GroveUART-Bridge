#include "board_c6l.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* PI4IOE5V6408 I2C IO expander registers (M5Stack Unit C6L @ 0x43) */
#define PI4IO_REG_CHIP_RESET    0x01
#define PI4IO_REG_IO_DIR        0x03
#define PI4IO_REG_OUT_SET       0x05
#define PI4IO_REG_OUT_H_IM      0x07
#define PI4IO_REG_IN_DEF_STA    0x09
#define PI4IO_REG_PULL_EN       0x0B
#define PI4IO_REG_PULL_SEL      0x0D
#define PI4IO_REG_INT_MASK      0x11
#define PI4IO_REG_IRQ_STA       0x13

static esp_err_t pi4io_write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev, buf, sizeof(buf), 50);
}

static esp_err_t pi4io_read_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(dev, &reg, 1, val, 1, 50);
}

static void pi4io_isolate_radio(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = C6L_I2C_SDA_PIN,
        .scl_io_num = C6L_I2C_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus = NULL;
    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
        return;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = C6L_PI4IO_ADDR,
        .scl_speed_hz = 100000,
    };

    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(bus, &dev_cfg, &dev) == ESP_OK) {
        uint8_t dummy = 0;

        /* Soft-reset PI4IOE5V6408 and clear power-on status */
        (void)pi4io_write_reg(dev, PI4IO_REG_CHIP_RESET, 0xFF);
        vTaskDelay(pdMS_TO_TICKS(5));
        (void)pi4io_read_reg(dev, PI4IO_REG_CHIP_RESET, &dummy);

        /* P5 (SX_LNA_EN), P6 (SX_ANT_SW), P7 (SX_NRST) as push-pull outputs = 0
         * Keeps SX1262 in reset with LNA & RF switch disabled (quiet & low power).
         * P0 (front user button) stays input with pull-up, all IRQs masked off. */
        (void)pi4io_write_reg(dev, PI4IO_REG_IO_DIR, 0xE0);
        (void)pi4io_write_reg(dev, PI4IO_REG_OUT_H_IM, 0x1C);
        (void)pi4io_write_reg(dev, PI4IO_REG_PULL_SEL, 0xE3);
        (void)pi4io_write_reg(dev, PI4IO_REG_PULL_EN, 0xE3);
        (void)pi4io_write_reg(dev, PI4IO_REG_IN_DEF_STA, 0x03);
        (void)pi4io_write_reg(dev, PI4IO_REG_INT_MASK, 0xFF);
        (void)pi4io_write_reg(dev, PI4IO_REG_OUT_SET, 0x00);
        (void)pi4io_read_reg(dev, PI4IO_REG_IRQ_STA, &dummy);

        (void)i2c_master_bus_rm_device(dev);
    }

    /* Release temporary I2C master bus (button is intentionally ignored) */
    (void)i2c_del_master_bus(bus);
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

    /* Hold LoRa transceiver + RF frontend quiet via PI4IOE5V6408 */
    pi4io_isolate_radio();

    return ESP_OK;
}
