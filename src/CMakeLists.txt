idf_component_register(
    SRCS
        "main.c"
        "board_c6l.c"
        "usb_cdc_jtag.c"
        "uart_bridge.c"
        "oled_ssd1306.c"
        "oled_ui.c"
    INCLUDE_DIRS
        "../include"
    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_uart
        esp_driver_usb_serial_jtag
        esp_timer
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Werror=implicit-function-declaration)
