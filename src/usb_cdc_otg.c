#include "usb_cdc.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "board.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_intr_alloc.h"
#include "esp_private/periph_ctrl.h"
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "esp32s3/rom/usb/chip_usb_dw_wrapper.h"
#include "esp32s3/rom/usb/usb_cdc.h"
#include "esp32s3/rom/usb/usb_common.h"
#include "esp32s3/rom/usb/usb_dc.h"
#include "esp32s3/rom/usb/usb_device.h"
#include "esp32s3/rom/usb/usb_os_glue.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"
#include "hal/efuse_hal.h"
#include "hal/usb_serial_jtag_ll.h"
#include "hal/usb_wrap_ll.h"
#include "ringbuf_spsc.h"
#include "soc/gpio_sig_map.h"
#include "soc/interrupts.h"
#include "soc/usb_pins.h"
#include "soc/usb_reg.h"
#include "soc/usb_serial_jtag_struct.h"
#include "soc/usb_struct.h"
#include "soc/usb_wrap_struct.h"

/* =========================================================================
 * ESP32-S3 USB-OTG CDC-ACM Driver backed by ESP32-S3 Mask ROM `usb_dc_*`
 *
 * Why USB-OTG instead of USB-Serial-JTAG on ESP32-S3:
 *  1. ESP32-S3's USB-Serial-JTAG hardware lacks SET_LINE_CODING / GET_LINE_CODING
 *     and lacks usb_uart_chip_rst_dis (unlike ESP32-C6).
 *  2. Switching the internal FSLS PHY to USB-OTG (DWC2) provides:
 *     - Full multi-baud & framing SET_LINE_CODING / GET_LINE_CODING (300-4M bps)
 *     - Complete immunity to Windows/macOS DTR/RTS chip resets
 *     - Hardware USB OUT NAK backpressure via usb_dc_ep_read_wait / read_continue
 *     - Exact-64B ZLP termination on Bulk IN
 *     - Zero USB-stack code footprint in SRAM (DWC2 HAL runs directly from ROM)
 * ========================================================================= */

#define OTG_EP0_OUT             0x00U
#define OTG_EP0_IN              0x80U
#define OTG_EP_BULK_IN          0x81U
#define OTG_EP_BULK_OUT         0x02U
#define OTG_EP_INT_IN           0x83U

#define OTG_EP0_MPS             64U
#define OTG_BULK_MPS            64U
#define OTG_INT_MPS             16U

#define OTG_RX_RINGBUF_SIZE     16384U  /* Host -> GNSS (power of 2) */
#define OTG_TX_RINGBUF_SIZE     16384U  /* GNSS -> Host (power of 2) */

#define OTG_POLL_TIMEOUT_US     500000LL
#define OTG_STALE_TX_TIMEOUT_US 300000LL

/* USB Standard Request codes */
#define USB_REQ_GET_STATUS          0x00U
#define USB_REQ_CLEAR_FEATURE       0x01U
#define USB_REQ_SET_FEATURE         0x03U
#define USB_REQ_SET_ADDRESS         0x05U
#define USB_REQ_GET_DESCRIPTOR      0x06U
#define USB_REQ_GET_CONFIGURATION   0x08U
#define USB_REQ_SET_CONFIGURATION   0x09U
#define USB_REQ_GET_INTERFACE       0x0AU
#define USB_REQ_SET_INTERFACE       0x0BU

/* CDC-ACM additional class request */
#define CDC_REQ_SEND_BREAK          0x23U

/* bmRequestType masks */
#define USB_REQ_DIR_IN              0x80U
#define USB_REQ_TYPE_MASK           0x60U
#define USB_REQ_TYPE_STANDARD       0x00U
#define USB_REQ_TYPE_CLASS          0x20U
#define USB_REQ_RECIP_MASK          0x1FU
#define USB_REQ_RECIP_DEVICE        0x00U
#define USB_REQ_RECIP_INTERFACE     0x01U
#define USB_REQ_RECIP_ENDPOINT      0x02U

/* Espressif VID + dedicated CDC-ACM Bridge PID (distinct from 0x1001 USJ) */
#define BRIDGE_USB_VID              0x303AU
#define BRIDGE_USB_PID              0x4001U

static const uint8_t kDeviceDesc[18] = {
    18,                         /* bLength */
    USB_DEVICE_DESC,            /* bDescriptorType */
    0x00, 0x02,                 /* bcdUSB = 2.00 */
    COMMUNICATION_DEVICE_CLASS, /* bDeviceClass = CDC (0x02) */
    0x00,                       /* bDeviceSubClass */
    0x00,                       /* bDeviceProtocol */
    OTG_EP0_MPS,                /* bMaxPacketSize0 = 64 */
    (uint8_t)(BRIDGE_USB_VID & 0xFFU),
    (uint8_t)(BRIDGE_USB_VID >> 8),
    (uint8_t)(BRIDGE_USB_PID & 0xFFU),
    (uint8_t)(BRIDGE_USB_PID >> 8),
    0x00, 0x01,                 /* bcdDevice = 1.00 */
    1,                          /* iManufacturer */
    2,                          /* iProduct */
    3,                          /* iSerialNumber */
    1,                          /* bNumConfigurations */
};

static const uint8_t kConfigDesc[67] = {
    /* Configuration Descriptor (9 bytes) */
    9, USB_CONFIGURATION_DESC,
    67, 0,                      /* wTotalLength = 67 */
    2,                          /* bNumInterfaces = 2 */
    1,                          /* bConfigurationValue = 1 */
    0,                          /* iConfiguration */
    0x80,                       /* bmAttributes: Bus Powered */
    250,                        /* bMaxPower: 500 mA */

    /* Interface 0: CDC Communication (9 bytes) */
    9, USB_INTERFACE_DESC,
    0,                          /* bInterfaceNumber = 0 */
    0,                          /* bAlternateSetting = 0 */
    1,                          /* bNumEndpoints = 1 (Interrupt IN) */
    COMMUNICATION_DEVICE_CLASS, /* bInterfaceClass = 0x02 */
    ACM_SUBCLASS,               /* bInterfaceSubClass = 0x02 (ACM) */
    0x00,                       /* bInterfaceProtocol = 0x00 (No class-specific protocol) */
    0,                          /* iInterface */

    /* CDC Header Functional Descriptor (5 bytes) */
    5, CS_INTERFACE, HEADER_FUNC_DESC,
    0x10, 0x01,                 /* bcdCDC = 1.10 */

    /* CDC Call Management Functional Descriptor (5 bytes) */
    5, CS_INTERFACE, CALL_MANAGEMENT_FUNC_DESC,
    0x00,                       /* bmCapabilities: none */
    1,                          /* bDataInterface = 1 */

    /* CDC ACM Functional Descriptor (4 bytes) */
    4, CS_INTERFACE, ACM_FUNC_DESC,
    0x02,                       /* bmCapabilities: Line Coding & Serial State */

    /* CDC Union Functional Descriptor (5 bytes) */
    5, CS_INTERFACE, UNION_FUNC_DESC,
    0,                          /* bControlInterface = 0 */
    1,                          /* bSubordinateInterface0 = 1 */

    /* Endpoint 3 IN: CDC Notification Interrupt (7 bytes) */
    7, USB_ENDPOINT_DESC,
    OTG_EP_INT_IN,              /* bEndpointAddress = 0x83 */
    0x03,                       /* bmAttributes = Interrupt */
    OTG_INT_MPS, 0,             /* wMaxPacketSize = 16 */
    16,                         /* bInterval = 16 ms */

    /* Interface 1: CDC Data (9 bytes) */
    9, USB_INTERFACE_DESC,
    1,                          /* bInterfaceNumber = 1 */
    0,                          /* bAlternateSetting = 0 */
    2,                          /* bNumEndpoints = 2 (Bulk OUT + Bulk IN) */
    DATA_INTERFACE_CLASS,       /* bInterfaceClass = 0x0A */
    0x00,                       /* bInterfaceSubClass */
    0x00,                       /* bInterfaceProtocol */
    0,                          /* iInterface */

    /* Endpoint 2 OUT: Bulk OUT (7 bytes) */
    7, USB_ENDPOINT_DESC,
    OTG_EP_BULK_OUT,            /* bEndpointAddress = 0x02 */
    0x02,                       /* bmAttributes = Bulk */
    OTG_BULK_MPS, 0,            /* wMaxPacketSize = 64 */
    0,                          /* bInterval */

    /* Endpoint 1 IN: Bulk IN (7 bytes) */
    7, USB_ENDPOINT_DESC,
    OTG_EP_BULK_IN,             /* bEndpointAddress = 0x81 */
    0x02,                       /* bmAttributes = Bulk */
    OTG_BULK_MPS, 0,            /* wMaxPacketSize = 64 */
    0,                          /* bInterval */
};

static const uint8_t kStrLangDesc[4] = {
    4, USB_STRING_DESC, 0x09, 0x04 /* en-US */
};

#ifndef BRIDGE_USB_MANUFACTURER
#define BRIDGE_USB_MANUFACTURER "Espressif"
#endif
#ifndef BRIDGE_USB_PRODUCT
#define BRIDGE_USB_PRODUCT      "ESP32 Flashless UART Bridge"
#endif

/* Populated from board macros / factory MAC at init (max 30 ASCII chars = 62 B) */
static uint8_t s_str_manuf_desc[64];
static uint8_t s_str_prod_desc[64];
static uint8_t s_str_serial_desc[26];

static portMUX_TYPE s_usb_spinlock = portMUX_INITIALIZER_UNLOCKED;

static uint8_t s_rx_storage[OTG_RX_RINGBUF_SIZE];
static uint8_t s_tx_storage[OTG_TX_RINGBUF_SIZE];
static ringbuf_spsc_t s_rx_rb;
static ringbuf_spsc_t s_tx_rb;

static TaskHandle_t s_notify_task = NULL;
static intr_handle_t s_intr_handle = NULL;
static volatile uint32_t s_isr_notify_bits = 0;

static volatile bool s_configured = false;
static volatile bool s_eps_configured = false;
static volatile uint8_t s_config_val = 0;
static volatile bool s_tx_busy = false;
static volatile bool s_need_zlp = false;
static volatile bool s_rx_backpressure = false;
static volatile bool s_dtr = false;
static volatile bool s_port_active = false;
static volatile bool s_baud_switching = false;
static volatile int64_t s_tx_armed_us = 0;

static usb_line_coding_t s_reported_lc = {
    .baud_rate = 115200U,
    .stop_bits = 0U,
    .parity = 0U,
    .data_bits = 8U,
};
static usb_line_coding_t s_pending_lc;
static volatile bool s_lc_pending = false;

static atomic_uint_fast32_t s_tx_drops = 0;
static atomic_uint_fast32_t s_lc_events = 0;
static atomic_int_fast64_t s_last_poll_us = 0;

/* EP0 Control Transfer state (4-byte aligned for ROM 32-bit FIFO access) */
static uint8_t s_ep0_in_buf[80] __attribute__((aligned(4)));
static uint16_t s_ep0_in_len = 0;
static uint16_t s_ep0_in_off = 0;
static bool s_ep0_in_zlp = false;

static struct usb_setup_packet s_ep0_out_setup;
static uint8_t s_ep0_out_buf[16] __attribute__((aligned(4)));
static uint16_t s_ep0_out_expected = 0;
static uint16_t s_ep0_out_received = 0;

static void IRAM_ATTR otg_osglue_dis_int(void)
{
    portENTER_CRITICAL_SAFE(&s_usb_spinlock);
}

static void IRAM_ATTR otg_osglue_ena_int(void)
{
    portEXIT_CRITICAL_SAFE(&s_usb_spinlock);
}

static int IRAM_ATTR otg_osglue_wait_proc(int delay_us)
{
    if (delay_us > 0) {
        esp_rom_delay_us((uint32_t)delay_us);
        return delay_us;
    }
    return 1;
}

static void build_ascii_string_desc(uint8_t *dst, size_t max_bytes, const char *ascii)
{
    size_t max_chars = (max_bytes >= 2U) ? ((max_bytes - 2U) / 2U) : 0U;
    size_t n = 0;
    while (ascii != NULL && ascii[n] != '\0' && n < max_chars) {
        dst[2U + n * 2U] = (uint8_t)ascii[n];
        dst[2U + n * 2U + 1U] = 0U;
        n++;
    }
    dst[0] = (uint8_t)(2U + n * 2U);
    dst[1] = USB_STRING_DESC;
}

static void build_serial_string_desc(void)
{
    static const char kHex[] = "0123456789ABCDEF";
    uint8_t mac[6] = {0};
    efuse_hal_get_mac(mac);

    s_str_serial_desc[0] = sizeof(s_str_serial_desc);
    s_str_serial_desc[1] = USB_STRING_DESC;
    size_t pos = 2;
    for (int i = 5; i >= 0; i--) {
        s_str_serial_desc[pos++] = (uint8_t)kHex[(mac[i] >> 4) & 0x0FU];
        s_str_serial_desc[pos++] = 0;
        s_str_serial_desc[pos++] = (uint8_t)kHex[mac[i] & 0x0FU];
        s_str_serial_desc[pos++] = 0;
    }
}

static void IRAM_ATTR otg_prime_bulk_in_locked(void)
{
    if (!s_configured || !s_port_active || s_baud_switching ||
        s_tx_busy || usb_dc_ep_write_would_block(OTG_EP_BULK_IN) != 0) {
        return;
    }

    uint8_t tmp[OTG_BULK_MPS] __attribute__((aligned(4)));
    size_t n = rb_read(&s_tx_rb, tmp, OTG_BULK_MPS);
    if (n > 0U) {
        uint32_t written = 0;
        if (usb_dc_ep_write(OTG_EP_BULK_IN, tmp, (uint32_t)n, &written) == 0) {
            s_tx_busy = true;
            s_tx_armed_us = esp_timer_get_time();
            s_need_zlp = (written == OTG_BULK_MPS);
        }
    } else if (s_need_zlp) {
        if (usb_dc_ep_write(OTG_EP_BULK_IN, NULL, 0, NULL) == 0) {
            s_tx_busy = true;
            s_tx_armed_us = esp_timer_get_time();
            s_need_zlp = false;
        }
    }
}

static void IRAM_ATTR otg_ep_in_cb(uint8_t ep, enum usb_dc_ep_cb_status_code status)
{
    (void)ep;
    if (status != USB_DC_EP_DATA_IN) {
        return;
    }
    atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);
    s_port_active = true;
    s_tx_busy = false;
    otg_prime_bulk_in_locked();
}

static void IRAM_ATTR otg_ep_out_cb(uint8_t ep, enum usb_dc_ep_cb_status_code status)
{
    if (status != USB_DC_EP_DATA_OUT) {
        return;
    }

    uint8_t tmp[OTG_BULK_MPS] __attribute__((aligned(4)));
    uint32_t got = 0;
    if (usb_dc_ep_read_wait(ep, tmp, sizeof(tmp), &got) == 0 && got > 0U) {
        rb_write(&s_rx_rb, tmp, (size_t)got);
        atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);
        s_port_active = true;
        s_isr_notify_bits |= USB_CDC_NOTIFY_RX_DATA;
    }

    if (rb_free(&s_rx_rb) >= OTG_BULK_MPS) {
        s_rx_backpressure = false;
        (void)usb_dc_ep_read_continue(ep);
    } else {
        /* Leave OUT endpoint NAKing until usb_cdc_read() frees >= 64 bytes */
        s_rx_backpressure = true;
    }
}

static void IRAM_ATTR ep0_send_next_in(void)
{
    uint16_t remaining = (uint16_t)(s_ep0_in_len - s_ep0_in_off);
    if (remaining > 0U) {
        uint16_t chunk = remaining > OTG_EP0_MPS ? OTG_EP0_MPS : remaining;
        uint32_t written = 0;
        (void)usb_dc_ep_write(OTG_EP0_IN, s_ep0_in_buf + s_ep0_in_off, chunk, &written);
        s_ep0_in_off = (uint16_t)(s_ep0_in_off + written);
    } else if (s_ep0_in_zlp) {
        s_ep0_in_zlp = false;
        (void)usb_dc_ep_write(OTG_EP0_IN, NULL, 0, NULL);
    }
}

static void IRAM_ATTR ep0_start_in(const uint8_t *data, uint16_t len, uint16_t req_len)
{
    uint16_t xfer = len < req_len ? len : req_len;
    if (xfer > sizeof(s_ep0_in_buf)) {
        xfer = sizeof(s_ep0_in_buf);
    }
    if (xfer > 0U && data != NULL) {
        memcpy(s_ep0_in_buf, data, xfer);
    }
    s_ep0_in_len = xfer;
    s_ep0_in_off = 0;
    s_ep0_in_zlp = (xfer > 0U) && (xfer < req_len) && ((xfer % OTG_EP0_MPS) == 0U);

    if (xfer == 0U) {
        (void)usb_dc_ep_write(OTG_EP0_IN, NULL, 0, NULL);
    } else {
        ep0_send_next_in();
    }
}

static void IRAM_ATTR ep0_stall(void)
{
    (void)usb_dc_ep_set_stall(OTG_EP0_IN);
    (void)usb_dc_ep_set_stall(OTG_EP0_OUT);
}

static void IRAM_ATTR configure_data_endpoints(bool enable)
{
    if (!enable) {
        s_configured = false;
        s_config_val = 0;
        s_tx_busy = false;
        s_need_zlp = false;
        s_rx_backpressure = false;
        s_port_active = false;
        s_baud_switching = false;
        rb_reset(&s_tx_rb);
        (void)usb_dc_ep_disable(OTG_EP_BULK_IN);
        (void)usb_dc_ep_disable(OTG_EP_BULK_OUT);
        (void)usb_dc_ep_disable(OTG_EP_INT_IN);
        return;
    }

    if (!s_eps_configured) {
        const struct usb_dc_ep_cfg_data ep_int_in = {
            .ep_addr = OTG_EP_INT_IN,
            .ep_mps = OTG_INT_MPS,
            .ep_type = USB_DC_EP_INTERRUPT,
        };
        const struct usb_dc_ep_cfg_data ep_bulk_out = {
            .ep_addr = OTG_EP_BULK_OUT,
            .ep_mps = OTG_BULK_MPS,
            .ep_type = USB_DC_EP_BULK,
        };
        const struct usb_dc_ep_cfg_data ep_bulk_in = {
            .ep_addr = OTG_EP_BULK_IN,
            .ep_mps = OTG_BULK_MPS,
            .ep_type = USB_DC_EP_BULK,
        };

        (void)usb_dc_ep_configure(&ep_int_in);
        (void)usb_dc_ep_configure(&ep_bulk_out);
        (void)usb_dc_ep_configure(&ep_bulk_in);

        (void)usb_dc_ep_set_callback(OTG_EP_BULK_OUT, otg_ep_out_cb);
        (void)usb_dc_ep_set_callback(OTG_EP_BULK_IN, otg_ep_in_cb);
        s_eps_configured = true;
    }

    (void)usb_dc_ep_enable(OTG_EP_INT_IN);
    (void)usb_dc_ep_enable(OTG_EP_BULK_OUT);
    (void)usb_dc_ep_enable(OTG_EP_BULK_IN);

    s_config_val = 1;
    s_configured = true;
    s_tx_busy = false;
    s_need_zlp = false;
    s_rx_backpressure = false;
    s_port_active = false;
    s_baud_switching = false;
    rb_reset(&s_tx_rb);
}

static void IRAM_ATTR handle_standard_setup(const struct usb_setup_packet *s)
{
    uint8_t recip = s->bmRequestType & USB_REQ_RECIP_MASK;

    switch (s->bRequest) {
        case USB_REQ_GET_STATUS: {
            uint8_t status[2] = {0, 0};
            if (recip == USB_REQ_RECIP_ENDPOINT) {
                uint8_t stalled = 0;
                (void)usb_dc_ep_is_stalled((uint8_t)(s->wIndex & 0xFFU), &stalled);
                status[0] = stalled ? 1U : 0U;
            }
            ep0_start_in(status, sizeof(status), s->wLength);
            return;
        }
        case USB_REQ_CLEAR_FEATURE:
            if (recip == USB_REQ_RECIP_ENDPOINT && s->wValue == 0U) {
                (void)usb_dc_ep_clear_stall((uint8_t)(s->wIndex & 0xFFU));
                ep0_start_in(NULL, 0, 0);
                return;
            }
            ep0_start_in(NULL, 0, 0);
            return;
        case USB_REQ_SET_FEATURE:
            if (recip == USB_REQ_RECIP_ENDPOINT && s->wValue == 0U) {
                (void)usb_dc_ep_set_stall((uint8_t)(s->wIndex & 0xFFU));
                ep0_start_in(NULL, 0, 0);
                return;
            }
            ep0_stall();
            return;
        case USB_REQ_SET_ADDRESS:
            /* DWC2 hardware applies new address after status ZLP completes */
            (void)usb_dc_set_address((uint8_t)(s->wValue & 0x7FU));
            ep0_start_in(NULL, 0, 0);
            return;
        case USB_REQ_GET_DESCRIPTOR: {
            uint8_t desc_type = (uint8_t)(s->wValue >> 8);
            uint8_t desc_idx = (uint8_t)(s->wValue & 0xFFU);
            if (desc_type == USB_DEVICE_DESC) {
                ep0_start_in(kDeviceDesc, sizeof(kDeviceDesc), s->wLength);
                return;
            }
            if (desc_type == USB_CONFIGURATION_DESC && desc_idx == 0U) {
                ep0_start_in(kConfigDesc, sizeof(kConfigDesc), s->wLength);
                return;
            }
            if (desc_type == USB_STRING_DESC) {
                switch (desc_idx) {
                    case 0U:
                        ep0_start_in(kStrLangDesc, sizeof(kStrLangDesc), s->wLength);
                        return;
                    case 1U:
                        ep0_start_in(s_str_manuf_desc, s_str_manuf_desc[0], s->wLength);
                        return;
                    case 2U:
                        ep0_start_in(s_str_prod_desc, s_str_prod_desc[0], s->wLength);
                        return;
                    case 3U:
                        ep0_start_in(s_str_serial_desc, sizeof(s_str_serial_desc), s->wLength);
                        return;
                    default:
                        break;
                }
            }
            ep0_stall();
            return;
        }
        case USB_REQ_GET_CONFIGURATION: {
            uint8_t cfg = s_config_val;
            ep0_start_in(&cfg, 1, s->wLength);
            return;
        }
        case USB_REQ_SET_CONFIGURATION: {
            uint8_t cfg = (uint8_t)(s->wValue & 0xFFU);
            if (cfg == 0U) {
                configure_data_endpoints(false);
                ep0_start_in(NULL, 0, 0);
                return;
            }
            if (cfg == 1U) {
                configure_data_endpoints(true);
                ep0_start_in(NULL, 0, 0);
                return;
            }
            ep0_stall();
            return;
        }
        case USB_REQ_GET_INTERFACE: {
            uint8_t alt = 0;
            ep0_start_in(&alt, 1, s->wLength);
            return;
        }
        case USB_REQ_SET_INTERFACE:
            ep0_start_in(NULL, 0, 0);
            return;
        default:
            ep0_stall();
            return;
    }
}

static void IRAM_ATTR handle_class_setup(const struct usb_setup_packet *s)
{
    switch (s->bRequest) {
        case GET_LINE_CODING: {
            struct cdc_acm_line_coding lc = {
                .dwDTERate = s_reported_lc.baud_rate,
                .bCharFormat = s_reported_lc.stop_bits,
                .bParityType = s_reported_lc.parity,
                .bDataBits = s_reported_lc.data_bits,
            };
            ep0_start_in((const uint8_t *)&lc, (uint16_t)sizeof(lc), s->wLength);
            return;
        }
        case SET_LINE_CODING:
            if (s->wLength == sizeof(struct cdc_acm_line_coding)) {
                s_ep0_out_setup = *s;
                s_ep0_out_expected = s->wLength;
                s_ep0_out_received = 0;
                return;
            }
            ep0_stall();
            return;
        case SET_CONTROL_LINE_STATE: {
            /* Never reset the chip on DTR/RTS transitions! */
            bool next_dtr = (s->wValue & SET_CONTROL_LINE_STATE_DTR) != 0U;
            if (next_dtr && !s_dtr) {
                /* Host opening port: drop any stale pre-open bytes */
                rb_reset(&s_tx_rb);
                s_need_zlp = false;
                s_port_active = true;
                atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);
            }
            s_dtr = next_dtr;
            ep0_start_in(NULL, 0, 0);
            return;
        }
        case CDC_REQ_SEND_BREAK:
            ep0_start_in(NULL, 0, 0);
            return;
        default:
            ep0_stall();
            return;
    }
}

static void IRAM_ATTR otg_ep0_cb(uint8_t ep, enum usb_dc_ep_cb_status_code status)
{
    if (ep == OTG_EP0_OUT && status == USB_DC_EP_SETUP) {
        union {
            uint32_t words[2];
            struct usb_setup_packet pkt;
        } setup_aligned;
        uint32_t got = 0;
        if (usb_dc_ep_read(OTG_EP0_OUT, (uint8_t *)setup_aligned.words, sizeof(setup_aligned.pkt), &got) != 0 ||
            got != sizeof(setup_aligned.pkt)) {
            ep0_stall();
            return;
        }

        s_ep0_in_len = 0;
        s_ep0_in_off = 0;
        s_ep0_in_zlp = false;
        s_ep0_out_expected = 0;
        s_ep0_out_received = 0;

        uint8_t req_type = setup_aligned.pkt.bmRequestType & USB_REQ_TYPE_MASK;
        if (req_type == USB_REQ_TYPE_STANDARD) {
            handle_standard_setup(&setup_aligned.pkt);
        } else if (req_type == USB_REQ_TYPE_CLASS) {
            handle_class_setup(&setup_aligned.pkt);
        } else {
            ep0_stall();
        }
        return;
    }

    if (ep == OTG_EP0_OUT && status == USB_DC_EP_DATA_OUT) {
        if (s_ep0_out_expected > 0U) {
            uint16_t rem = (uint16_t)(s_ep0_out_expected - s_ep0_out_received);
            uint8_t tmp[16] __attribute__((aligned(4)));
            uint16_t to_read = rem > sizeof(tmp) ? (uint16_t)sizeof(tmp) : rem;
            uint32_t got = 0;
            (void)usb_dc_ep_read(OTG_EP0_OUT, tmp, to_read, &got);
            if (got > 0U && (size_t)(s_ep0_out_received + got) <= sizeof(s_ep0_out_buf)) {
                memcpy(s_ep0_out_buf + s_ep0_out_received, tmp, got);
                s_ep0_out_received = (uint16_t)(s_ep0_out_received + got);
            }
            if (s_ep0_out_received >= s_ep0_out_expected) {
                s_ep0_out_expected = 0;
                if (s_ep0_out_setup.bRequest == SET_LINE_CODING &&
                    s_ep0_out_received == sizeof(struct cdc_acm_line_coding)) {
                    struct cdc_acm_line_coding lc;
                    memcpy(&lc, s_ep0_out_buf, sizeof(lc));
                    s_pending_lc.baud_rate = lc.dwDTERate;
                    s_pending_lc.stop_bits = lc.bCharFormat;
                    s_pending_lc.parity = lc.bParityType;
                    s_pending_lc.data_bits = lc.bDataBits;
                    s_lc_pending = true;
                    s_port_active = true;
                    if (lc.dwDTERate != s_reported_lc.baud_rate) {
                        /* Pause USB IN queueing & flush stale old-baud bytes until
                         * uart_bridge applies the new baud rate and flushes UART1 RX. */
                        s_baud_switching = true;
                        rb_reset(&s_tx_rb);
                        s_need_zlp = false;
                    }
                    atomic_fetch_add_explicit(&s_lc_events, 1U, memory_order_relaxed);
                    atomic_store_explicit(&s_last_poll_us, esp_timer_get_time(), memory_order_relaxed);
                    s_isr_notify_bits |= USB_CDC_NOTIFY_LINE_CODING;
                    ep0_start_in(NULL, 0, 0);
                } else {
                    ep0_stall();
                }
            }
        } else {
            /* Status OUT ZLP completing an IN control transfer: MUST pass non-null
             * buffer & non-zero max_len so ROM usb_dc_ep_read() calls read_continue(). */
            uint32_t zlp_dummy = 0;
            uint32_t dummy_len = 0;
            (void)usb_dc_ep_read(OTG_EP0_OUT, (uint8_t *)&zlp_dummy, sizeof(zlp_dummy), &dummy_len);
        }
        return;
    }

    if (ep == OTG_EP0_IN && status == USB_DC_EP_DATA_IN) {
        if (s_ep0_in_off < s_ep0_in_len || s_ep0_in_zlp) {
            ep0_send_next_in();
        }
    }
}

static void IRAM_ATTR otg_status_cb(enum usb_dc_status_code status_code, uint8_t *param)
{
    (void)param;
    if (status_code == USB_DC_RESET || status_code == USB_DC_DISCONNECTED) {
        s_configured = false;
        s_config_val = 0;
        s_tx_busy = false;
        s_need_zlp = false;
        s_rx_backpressure = false;
        s_dtr = false;
        s_port_active = false;
        s_baud_switching = false;
        rb_reset(&s_tx_rb);
        s_ep0_in_len = 0;
        s_ep0_in_off = 0;
        s_ep0_in_zlp = false;
        s_ep0_out_expected = 0;
        s_ep0_out_received = 0;
        if (status_code == USB_DC_RESET) {
            s_isr_notify_bits |= USB_CDC_NOTIFY_BUS_RESET;
        }
    }
}

static void IRAM_ATTR otg_usb_isr(void *arg)
{
    (void)arg;
    BaseType_t woken = pdFALSE;

    s_isr_notify_bits = 0;
    usb_dc_check_poll_for_interrupts();

    uint32_t bits = s_isr_notify_bits;
    if (bits != 0U && s_notify_task != NULL) {
        xTaskNotifyFromISR(s_notify_task, bits, eSetBits, &woken);
    }
    if (woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

void usb_cdc_lock_chip_reset(void)
{
    /* No-op on ESP32-S3: USB-OTG CDC-ACM replaces USB-Serial-JTAG on the PHY,
     * so host DTR/RTS toggles can never trigger hardware chip reset. */
}

esp_err_t usb_cdc_init(TaskHandle_t notify_task, const usb_line_coding_t *initial_lc)
{
    if (s_intr_handle != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    rb_init(&s_rx_rb, s_rx_storage, OTG_RX_RINGBUF_SIZE);
    rb_init(&s_tx_rb, s_tx_storage, OTG_TX_RINGBUF_SIZE);
    s_notify_task = notify_task;
    s_configured = false;
    s_eps_configured = false;
    s_config_val = 0;
    s_tx_busy = false;
    s_need_zlp = false;
    s_rx_backpressure = false;
    s_dtr = false;
    s_port_active = false;
    s_baud_switching = false;
    s_tx_armed_us = 0;
    s_lc_pending = false;

    if (initial_lc != NULL) {
        s_reported_lc = *initial_lc;
    }

    build_ascii_string_desc(s_str_manuf_desc, sizeof(s_str_manuf_desc), BRIDGE_USB_MANUFACTURER);
    build_ascii_string_desc(s_str_prod_desc, sizeof(s_str_prod_desc), BRIDGE_USB_PRODUCT);
    build_serial_string_desc();

    /* 1. Detach USB-Serial-JTAG cleanly (re-enable bus clock briefly so register
     *    writes take effect even when CONFIG_USJ_ENABLE_USB_SERIAL_JTAG=n). */
    PERIPH_RCC_ATOMIC() {
        usb_serial_jtag_ll_enable_bus_clock(true);
    }
    USB_SERIAL_JTAG.int_ena.val = 0;
    USB_SERIAL_JTAG.conf0.pad_pull_override = 1;
    USB_SERIAL_JTAG.conf0.dp_pullup = 0;
    USB_SERIAL_JTAG.conf0.dm_pullup = 0;
    USB_SERIAL_JTAG.conf0.dp_pulldown = 1;
    USB_SERIAL_JTAG.conf0.dm_pulldown = 1;
    USB_SERIAL_JTAG.conf0.usb_pad_enable = 0;
    PERIPH_RCC_ATOMIC() {
        usb_serial_jtag_ll_enable_bus_clock(false);
    }

    /* 2. Switch internal FSLS USB PHY from USJ to USB-OTG (USB Wrap) */
    PERIPH_RCC_ATOMIC() {
        usb_wrap_ll_enable_bus_clock(true);
        usb_wrap_ll_reset_register();
    }
    usb_wrap_ll_phy_enable_external(&USB_WRAP, false);
    usb_wrap_ll_phy_enable_pad(&USB_WRAP, true);

    /* Hold bus in SE0 (both D+/D- pulled low) for 80 ms so host cleanly tears down 303A:1001 */
    const usb_wrap_pull_override_vals_t se0_pulls = {
        .dp_pu = false,
        .dm_pu = false,
        .dp_pd = true,
        .dm_pd = true,
    };
    usb_wrap_ll_phy_enable_pull_override(&USB_WRAP, &se0_pulls);
    (void)gpio_set_drive_capability(USBPHY_DM_NUM, GPIO_DRIVE_CAP_3);
    (void)gpio_set_drive_capability(USBPHY_DP_NUM, GPIO_DRIVE_CAP_3);

    /* Force OTG peripheral into pure USB Device mode */
    esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ONE_INPUT, USB_OTG_IDDIG_IN_IDX, false);
    esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ONE_INPUT, USB_SRP_BVALID_IN_IDX, false);
    esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ONE_INPUT, USB_OTG_VBUSVALID_IN_IDX, false);
    esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ZERO_INPUT, USB_OTG_AVALID_IN_IDX, false);

    vTaskDelay(pdMS_TO_TICKS(80));
    usb_wrap_ll_phy_disable_pull_override(&USB_WRAP);

    /* 3. Reset ROM USB driver state and hook FreeRTOS spinlock glue */
    chip_usb_set_persist_flags(0);
    usb_dev_deinit();
    usb_dw_ctrl_deinit();

    rom_usb_osglue.int_dis_proc = otg_osglue_dis_int;
    rom_usb_osglue.int_ena_proc = otg_osglue_ena_int;
    rom_usb_osglue.wait_proc = otg_osglue_wait_proc;

    esp_err_t err = esp_intr_alloc(ETS_USB_INTR_SOURCE,
                                   ESP_INTR_FLAG_IRAM | ESP_INTR_FLAG_INTRDISABLED,
                                   otg_usb_isr,
                                   NULL,
                                   &s_intr_handle);
    if (err != ESP_OK) {
        return err;
    }

    /* 4. Attach ROM DWC2 controller and register EP0 control endpoints */
    (void)usb_dc_set_status_callback(otg_status_cb);
    if (usb_dc_attach() != 0) {
        return ESP_FAIL;
    }

    const struct usb_dc_ep_cfg_data ep0_out = {
        .ep_addr = OTG_EP0_OUT,
        .ep_mps = OTG_EP0_MPS,
        .ep_type = USB_DC_EP_CONTROL,
    };
    const struct usb_dc_ep_cfg_data ep0_in = {
        .ep_addr = OTG_EP0_IN,
        .ep_mps = OTG_EP0_MPS,
        .ep_type = USB_DC_EP_CONTROL,
    };
    (void)usb_dc_ep_configure(&ep0_out);
    (void)usb_dc_ep_configure(&ep0_in);
    (void)usb_dc_ep_set_callback(OTG_EP0_OUT, otg_ep0_cb);
    (void)usb_dc_ep_set_callback(OTG_EP0_IN, otg_ep0_cb);
    (void)usb_dc_ep_enable(OTG_EP0_OUT);
    (void)usb_dc_ep_enable(OTG_EP0_IN);

    /* Unmask DWC2 global interrupt and CPU interrupt line */
    USB0.gahbcfg |= USB_GLBLLNTRMSK_M;
    (void)esp_intr_enable(s_intr_handle);

    return ESP_OK;
}

size_t usb_cdc_read(uint8_t *dst, size_t max_len)
{
    size_t n = rb_read(&s_rx_rb, dst, max_len);

    if (s_rx_backpressure && rb_free(&s_rx_rb) >= OTG_BULK_MPS) {
        portENTER_CRITICAL(&s_usb_spinlock);
        if (s_rx_backpressure && s_configured && rb_free(&s_rx_rb) >= OTG_BULK_MPS) {
            s_rx_backpressure = false;
            (void)usb_dc_ep_read_continue(OTG_EP_BULK_OUT);
        }
        portEXIT_CRITICAL(&s_usb_spinlock);
    }

    return n;
}

size_t usb_cdc_rx_available(void)
{
    return (size_t)rb_used(&s_rx_rb);
}

size_t usb_cdc_write(const uint8_t *src, size_t len)
{
    if (src == NULL || len == 0U) {
        return 0U;
    }

    int64_t now = esp_timer_get_time();
    size_t written = 0U;

    portENTER_CRITICAL(&s_usb_spinlock);
    if (!s_configured || !s_port_active || s_baud_switching) {
        /* Host port is closed or mid baud-change: never accumulate stale history */
        portEXIT_CRITICAL(&s_usb_spinlock);
        atomic_fetch_add_explicit(&s_tx_drops, (uint32_t)len, memory_order_relaxed);
        return 0U;
    }

    if (s_tx_busy && (now - s_tx_armed_us) >= OTG_STALE_TX_TIMEOUT_US) {
        /* Host stopped draining Bulk IN (port closed without DTR drop):
         * discard queued backlog so reopening at another baud never sees old bytes. */
        rb_reset(&s_tx_rb);
        s_need_zlp = false;
        portEXIT_CRITICAL(&s_usb_spinlock);
        atomic_fetch_add_explicit(&s_tx_drops, (uint32_t)len, memory_order_relaxed);
        return 0U;
    }

    written = rb_write(&s_tx_rb, src, len);
    otg_prime_bulk_in_locked();
    portEXIT_CRITICAL(&s_usb_spinlock);

    if (written < len) {
        atomic_fetch_add_explicit(&s_tx_drops, (uint32_t)(len - written), memory_order_relaxed);
    }

    return written;
}

void usb_cdc_flush_tx(void)
{
    portENTER_CRITICAL(&s_usb_spinlock);
    rb_reset(&s_tx_rb);
    s_need_zlp = false;
    portEXIT_CRITICAL(&s_usb_spinlock);
}

bool usb_cdc_poll_line_coding(usb_line_coding_t *out)
{
    if (!s_lc_pending) {
        return false;
    }

    portENTER_CRITICAL(&s_usb_spinlock);
    bool had_pending = s_lc_pending;
    if (had_pending) {
        if (out != NULL) {
            *out = s_pending_lc;
        }
        s_lc_pending = false;
    }
    portEXIT_CRITICAL(&s_usb_spinlock);

    return had_pending;
}

void usb_cdc_set_reported_line_coding(const usb_line_coding_t *lc)
{
    if (lc == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_usb_spinlock);
    s_reported_lc = *lc;
    if (!s_lc_pending) {
        s_baud_switching = false;
    }
    portEXIT_CRITICAL(&s_usb_spinlock);
}

bool usb_cdc_is_bus_connected(void)
{
    return s_configured;
}

bool usb_cdc_is_host_polling(void)
{
    if (!s_configured) {
        return false;
    }
    if (s_dtr) {
        return true;
    }
    int64_t now = esp_timer_get_time();
    int64_t last = atomic_load_explicit(&s_last_poll_us, memory_order_relaxed);
    return (last > 0) && ((now - last) < OTG_POLL_TIMEOUT_US);
}

uint32_t usb_cdc_get_tx_drops(void)
{
    return (uint32_t)atomic_load_explicit(&s_tx_drops, memory_order_relaxed);
}

uint32_t usb_cdc_get_line_coding_events(void)
{
    return (uint32_t)atomic_load_explicit(&s_lc_events, memory_order_relaxed);
}
