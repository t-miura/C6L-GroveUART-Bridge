#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "sdkconfig.h"

/* LCD controller & backlight driver selectors for SPI TFT boards */
#define BRIDGE_LCD_CTRL_ST7789      1
#define BRIDGE_LCD_CTRL_ST7796      2

#define BRIDGE_LCD_BL_GPIO          1
#define BRIDGE_LCD_BL_AW9364        2

#if defined(BOARD_LILYGO_TLORA_PAGER)
#include "board_tlora_pager.h"
#define BRIDGE_UART_NUM             PAGER_GNSS_UART_NUM
#define BRIDGE_UART_RX_PIN          PAGER_GNSS_RX_PIN
#define BRIDGE_UART_TX_PIN          PAGER_GNSS_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    PAGER_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    PAGER_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       PAGER_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    PAGER_DEFAULT_STOP_BITS

#define BRIDGE_USB_MANUFACTURER     "LILYGO"
#define BRIDGE_USB_PRODUCT          "T-LoRa Pager UART Bridge"

#define BRIDGE_LCD_CONTROLLER       BRIDGE_LCD_CTRL_ST7796
#define BRIDGE_LCD_BL_MODE          BRIDGE_LCD_BL_AW9364
#define BRIDGE_LCD_BL_LEVEL         12U
#define BRIDGE_LCD_SPI_HOST         PAGER_LCD_SPI_HOST
#define BRIDGE_LCD_SCK_PIN          PAGER_LCD_SCK_PIN
#define BRIDGE_LCD_MOSI_PIN         PAGER_LCD_MOSI_PIN
#define BRIDGE_LCD_CS_PIN           PAGER_LCD_CS_PIN
#define BRIDGE_LCD_DC_PIN           PAGER_LCD_DC_PIN
#define BRIDGE_LCD_RST_PIN          PAGER_LCD_RST_PIN
#define BRIDGE_LCD_BL_PIN           PAGER_LCD_BL_PIN
#define BRIDGE_LCD_WIDTH            PAGER_LCD_WIDTH
#define BRIDGE_LCD_HEIGHT           PAGER_LCD_HEIGHT
#define BRIDGE_LCD_COL_OFFSET       PAGER_LCD_COL_OFFSET
#define BRIDGE_LCD_ROW_OFFSET       PAGER_LCD_ROW_OFFSET
#define BRIDGE_LCD_MADCTL           PAGER_LCD_MADCTL
#define BRIDGE_LCD_INIT_EXPLICIT    1

#define BRIDGE_UI_HEADER_TAG        "T-LORA PAGER"
#define BRIDGE_UI_SUBTITLE          "MIA-M10Q GNSS BRIDGE  G12/G4"
#define BRIDGE_UI_TX_HINT           "G12> GNSS RX"
#define BRIDGE_UI_RX_HINT           "G4<  GNSS TX"
#define BRIDGE_UI_FOOTER            "BTN/WHEEL:LCD OFF/ON   RST:EXIT"

#elif defined(BOARD_LILYGO_T_DECK_PLUS)
#include "board_t_deck_plus.h"
#define BRIDGE_UART_NUM             TDECK_GNSS_UART_NUM
#define BRIDGE_UART_RX_PIN          TDECK_GNSS_RX_PIN
#define BRIDGE_UART_TX_PIN          TDECK_GNSS_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    TDECK_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    TDECK_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       TDECK_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    TDECK_DEFAULT_STOP_BITS

#define BRIDGE_USB_MANUFACTURER     "LILYGO"
#define BRIDGE_USB_PRODUCT          "T-Deck Plus UART Bridge"

#define BRIDGE_LCD_CONTROLLER       BRIDGE_LCD_CTRL_ST7789
#define BRIDGE_LCD_BL_MODE          BRIDGE_LCD_BL_AW9364
#define BRIDGE_LCD_BL_LEVEL         12U
#define BRIDGE_LCD_SPI_HOST         TDECK_LCD_SPI_HOST
#define BRIDGE_LCD_SCK_PIN          TDECK_LCD_SCK_PIN
#define BRIDGE_LCD_MOSI_PIN         TDECK_LCD_MOSI_PIN
#define BRIDGE_LCD_CS_PIN           TDECK_LCD_CS_PIN
#define BRIDGE_LCD_DC_PIN           TDECK_LCD_DC_PIN
#define BRIDGE_LCD_RST_PIN          TDECK_LCD_RST_PIN
#define BRIDGE_LCD_BL_PIN           TDECK_LCD_BL_PIN
#define BRIDGE_LCD_WIDTH            TDECK_LCD_WIDTH
#define BRIDGE_LCD_HEIGHT           TDECK_LCD_HEIGHT
#define BRIDGE_LCD_COL_OFFSET       TDECK_LCD_COL_OFFSET
#define BRIDGE_LCD_ROW_OFFSET       TDECK_LCD_ROW_OFFSET
#define BRIDGE_LCD_MADCTL           TDECK_LCD_MADCTL
#define BRIDGE_LCD_INIT_EXPLICIT    1

#define BRIDGE_UI_HEADER_TAG        NULL
#define BRIDGE_UI_SUBTITLE          "T-DECK PLUS GNSS  G43/G44"
#define BRIDGE_UI_TX_HINT           "G43>"
#define BRIDGE_UI_RX_HINT           "G44<"
#define BRIDGE_UI_FOOTER            "TRACKBALL:LCD OFF/ON   RST:EXIT BRIDGE"

#elif defined(BOARD_M5STACK_CARDPUTER_ADV) || defined(CONFIG_IDF_TARGET_ESP32S3)
#include "board_cardputer_adv.h"
#define BRIDGE_UART_NUM             CPADV_GNSS_UART_NUM
#define BRIDGE_UART_RX_PIN          CPADV_GNSS_RX_PIN
#define BRIDGE_UART_TX_PIN          CPADV_GNSS_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    CPADV_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    CPADV_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       CPADV_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    CPADV_DEFAULT_STOP_BITS

#define BRIDGE_USB_MANUFACTURER     "M5Stack"
#define BRIDGE_USB_PRODUCT          "Cardputer ADV UART Bridge"

#define BRIDGE_LCD_CONTROLLER       BRIDGE_LCD_CTRL_ST7789
#define BRIDGE_LCD_BL_MODE          BRIDGE_LCD_BL_GPIO
#define BRIDGE_LCD_BL_LEVEL         16U
#define BRIDGE_LCD_SPI_HOST         CPADV_LCD_SPI_HOST
#define BRIDGE_LCD_SCK_PIN          CPADV_LCD_SCK_PIN
#define BRIDGE_LCD_MOSI_PIN         CPADV_LCD_MOSI_PIN
#define BRIDGE_LCD_CS_PIN           CPADV_LCD_CS_PIN
#define BRIDGE_LCD_DC_PIN           CPADV_LCD_DC_PIN
#define BRIDGE_LCD_RST_PIN          CPADV_LCD_RST_PIN
#define BRIDGE_LCD_BL_PIN           CPADV_LCD_BL_PIN
#define BRIDGE_LCD_WIDTH            CPADV_LCD_WIDTH
#define BRIDGE_LCD_HEIGHT           CPADV_LCD_HEIGHT
#define BRIDGE_LCD_COL_OFFSET       CPADV_LCD_COL_OFFSET
#define BRIDGE_LCD_ROW_OFFSET       CPADV_LCD_ROW_OFFSET
#define BRIDGE_LCD_MADCTL           CPADV_LCD_MADCTL
#define BRIDGE_LCD_INIT_EXPLICIT    0

#define BRIDGE_UI_HEADER_TAG        NULL
#define BRIDGE_UI_SUBTITLE          "CAP LORA-1262 GNSS  G13/G15"
#define BRIDGE_UI_TX_HINT           "G13>"
#define BRIDGE_UI_RX_HINT           "G15<"
#define BRIDGE_UI_FOOTER            "G0:LCD OFF/ON   RST:EXIT BRIDGE"

#else
#include "board_c6l.h"
#define BRIDGE_UART_NUM             C6L_GROVE_UART_NUM
#define BRIDGE_UART_RX_PIN          C6L_GROVE_RX_PIN
#define BRIDGE_UART_TX_PIN          C6L_GROVE_TX_PIN
#define BRIDGE_DEFAULT_BAUD_RATE    C6L_DEFAULT_BAUD_RATE
#define BRIDGE_DEFAULT_DATA_BITS    C6L_DEFAULT_DATA_BITS
#define BRIDGE_DEFAULT_PARITY       C6L_DEFAULT_PARITY
#define BRIDGE_DEFAULT_STOP_BITS    C6L_DEFAULT_STOP_BITS
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Isolate onboard radios/peripherals and enable GNSS power/reset rails
 *        so the USB-UART bridge and status display operate cleanly.
 */
esp_err_t board_init(void);

/**
 * @brief Poll the board's user button (debounced) for display on/off control.
 *
 * Must be called only from the low-priority UI task (never from ISRs or
 * bridge tasks).
 *
 * @return true once per debounced button press event; false otherwise.
 */
bool board_poll_user_button(void);

#ifdef __cplusplus
}
#endif
