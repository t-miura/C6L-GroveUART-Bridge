#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the 64x48 OLED and launch the low-priority status UI task.
 */
esp_err_t oled_ui_start(void);

#ifdef __cplusplus
}
#endif
