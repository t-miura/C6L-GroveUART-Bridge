#include "board.h"
#include "bridge_ui.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "uart_bridge.h"
#include "usb_cdc.h"

void app_main(void)
{
    /* Re-assert USB DTR/RTS reset lockout immediately in app_main
     * (already armed during early CORE init on ESP32-C6). */
    usb_cdc_lock_chip_reset();

    /* Isolate onboard LoRa radio / auxiliary peripherals before starting bridge. */
    (void)board_init();

    /* Start high-priority lossless multi-baud USB <-> UART1 bridge first
     * so serial traffic is active immediately even if display init fails. */
    (void)uart_bridge_start();

    /* Start low-priority status display UI (optional peripheral). */
    (void)bridge_ui_start();

    /* Reclaim app_main stack once worker tasks are running. */
    vTaskDelete(NULL);
}
