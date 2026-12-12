#include "board_c6l.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "oled_ui.h"
#include "uart_bridge.h"
#include "usb_cdc_jtag.h"

void app_main(void)
{
    /* Re-assert USB DTR/RTS reset lockout immediately in app_main
     * (already armed during early CORE init in usb_cdc_jtag.c). */
    usb_cdc_lock_chip_reset();

    /* Isolate SX1262 LoRa on shared SPI2, silence buzzer/LED, hold radio off. */
    (void)board_c6l_init();

    /* Start high-priority lossless multi-baud USB <-> Grove UART1 bridge first
     * so serial traffic is active immediately even if OLED init fails. */
    (void)uart_bridge_start();

    /* Start low-priority 64x48 SPI SSD1306 status UI (optional peripheral). */
    (void)oled_ui_start();

    /* Reclaim app_main stack once worker tasks are running. */
    vTaskDelete(NULL);
}
