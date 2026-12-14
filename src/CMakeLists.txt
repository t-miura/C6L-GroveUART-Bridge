if(IDF_TARGET STREQUAL "esp32s3")
    if(BRIDGE_BOARD STREQUAL "tlora_pager")
        set(BOARD_SRC "board_tlora_pager.c")
        set(BOARD_EXTRA_REQUIRES esp_driver_i2c)
    elseif(BRIDGE_BOARD STREQUAL "t_deck_plus")
        set(BOARD_SRC "board_t_deck_plus.c")
        set(BOARD_EXTRA_REQUIRES)
    else()
        set(BOARD_SRC "board_cardputer_adv.c")
        set(BOARD_EXTRA_REQUIRES esp_driver_i2c)
    endif()

    set(BOARD_SRCS
        "${BOARD_SRC}"
        "usb_cdc_otg.c"
        "lcd_tft.c"
        "lcd_ui.c"
    )
    set(BOARD_REQUIRES
        esp_driver_gpio
        esp_driver_uart
        esp_timer
        esp_hw_support
        ${BOARD_EXTRA_REQUIRES}
    )
else()
    set(BOARD_SRCS
        "board_c6l.c"
        "usb_cdc_jtag.c"
        "oled_ssd1306.c"
        "oled_ui.c"
    )
    set(BOARD_REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_uart
        esp_driver_usb_serial_jtag
        esp_timer
    )
endif()

idf_component_register(
    SRCS
        "main.c"
        "uart_bridge.c"
        ${BOARD_SRCS}
    INCLUDE_DIRS
        "../include"
    PRIV_REQUIRES
        ${BOARD_REQUIRES}
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Werror=implicit-function-declaration)
