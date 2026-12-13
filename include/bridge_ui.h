#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the board-specific low-priority status display UI task.
 *
 * Optional peripheral: failures degrade gracefully without affecting the
 * USB-UART bridge.
 */
esp_err_t bridge_ui_start(void);

#ifdef __cplusplus
}
#endif
