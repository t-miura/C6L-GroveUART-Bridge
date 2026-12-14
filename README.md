# ESP32 Flashless UART Bridge

RAM-loadable (and optionally flashable for Unit C6L) zero-flash USB-to-UART bridge firmware for **ESP32-C6** and **ESP32-S3** LoRa/GNSS handhelds and modules — built with PlatformIO (`pioarduino/platform-espressif32`) and pure ESP-IDF v5.5.5.

Designed for one-time or recurring direct serial access to onboard or external UART GNSS receivers — including **QZSS L1S capability verification** with [LoRa-Device-GNSS-Inspector](https://github.com/jpeqtx/LoRa-Device-GNSS-Inspector), **u-center 2** / **PyGPSClient** diagnostics (u-blox MIA-M10Q / Quectel L76K), and **AT6668 firmware updates (`GnssToolKit3`)** — **without erasing or modifying the host board's flash or eFuses**.

## Supported Devices

| Device | SoC | Bridged UART1 Pins | Default Baud | USB CDC Transport | Status Display | Display Toggle | Exit Bridge |
|---|---|---|---|---|---|---|---|
| **M5Stack Unit C6L** (`c6l_ram`) | ESP32-C6 | Grove `G5` (TX) / `G4` (RX) | `115200 8N1` | USB-Serial-JTAG (`303A:1001`, same COM port) | 0.66" 64×48 SSD1306 OLED | Front User Button (`PI4IO P0`) | Physical **RESET** or USB-C replug |
| **M5Stack Cardputer ADV + Cap LoRa-1262** (`cardputer_adv_ram`) | ESP32-S3 | Rear EXT `G13` (TX) / `G15` (RX) | `115200 8N1` | Native USB-OTG CDC-ACM (`303A:4001`, new COM port) | 1.14" 240×135 ST7789V2 Color LCD | Physical **G0** button | Physical **RST** (or power switch OFF/ON) |
| **LILYGO T-LoRa Pager** (`tlora_pager_ram`) | ESP32-S3 | Onboard GNSS `G12` (TX) / `G4` (RX) | `38400 8N1` | Native USB-OTG CDC-ACM (`303A:4001`, new COM port) | 2.33" 480×222 ST7796 Color LCD | **BOOT (`G0`)** or **Rotary Wheel Press (`G7`)** | Physical **RST** button |
| **LILYGO T-Deck Plus** (`t_deck_plus_ram`) | ESP32-S3 | Onboard GNSS `G43` (TX) / `G44` (RX) | `38400 8N1` | Native USB-OTG CDC-ACM (`303A:4001`, new COM port) | 2.8" 320×240 ST7789V Color LCD | **Trackball Press (`G0`)** | Physical **RESET** (or power switch OFF/ON) |

---

## Key Features

- **100% Pure-RAM Execution (`c6l_ram`, `cardputer_adv_ram`, `tlora_pager_ram`, `t_deck_plus_ram`):** Built with `CONFIG_APP_BUILD_TYPE_RAM=y` and `CONFIG_APP_BUILD_TYPE_PURE_RAM_APP=y` so SPI flash/MMU/cache drivers are physically excluded from the binary. Loaded directly into internal SRAM via `esptool --no-stub load-ram` or the browser WebSerial loader.
- **Zero eFuse Modifications:** Never calls any eFuse write API.
- **Native Multi-Baud & Framing (`SET_LINE_CODING` / `GET_LINE_CODING`) + USB-Reset Immunity:**
  - **ESP32-C6 (Unit C6L):** Uses the native USB-Serial-JTAG peripheral with `usb_uart_chip_rst_dis = 1` (volatile register) and hardware `SET_LINE_CODING` interrupts (300 bps – 4 Mbps, 5–8 data bits, N/O/E parity, 1/1.5/2 stop bits). Keeps the exact same COM port and ignores host DTR/RTS reset toggles.
  - **ESP32-S3 (Cardputer ADV, T-LoRa Pager, T-Deck Plus):** Because ESP32-S3's USB-Serial-JTAG peripheral lacks `SET_LINE_CODING` and `usb_uart_chip_rst_dis`, the bridge switches the internal USB PHY at boot to **native USB-OTG CDC-ACM** (`303A:4001`, per-board USB product name) powered directly by the ESP32-S3 Mask ROM `usb_dc_*` HAL (zero USB stack code in SRAM). Supports full multi-baud `SET_LINE_CODING`/`GET_LINE_CODING` and complete DTR/RTS reset immunity using standard built-in OS drivers.
  - Drains queued UART TX bytes before switching baud mid-session, allowing tools like `LoRa-Device-GNSS-Inspector` to sweep `115200` / `38400` / `9600` bps cleanly (including distinguishing u-blox MIA-M10Q vs. Quectel L76K batches on T-Deck Plus).
- **Lossless Transfer Integrity:**
  - Dedicated 16 KB lock-free SPSC ring buffers in both directions.
  - Hardware USB OUT NAK backpressure when Host → Target buffer fills (zero dropped firmware/UBX packets even at low UART baud rates).
  - Proper USB CDC Zero-Length Packet (ZLP) termination after exact 64-byte IN packets.
  - 40 MHz XTAL clock for UART1 (`< 0.1%` baud error), low RX timeout (`2` symbol periods) for responsive handshakes, and completely silent ESP-IDF console (`CONFIG_ESP_CONSOLE_NONE=y`).
- **Low-Memory On-Device Status Displays (Traffic-Deferred Sleep/Wake):**
  - **Unit C6L:** 64×48 monochrome OLED at burn-in-safe contrast (`0x28`), toggled via the front User Button (`PI4IOE5V6408 P0`).
  - **Cardputer ADV / T-LoRa Pager / T-Deck Plus:** Full-color ST7789 / ST7796 IPS LCDs rendered incrementally through a **single-scanline buffer** (480 B / 640 B / 960 B — zero framebuffer!), with AW9364 single-wire dimming on LILYGO boards.
  - All UIs run at lowest task priority (`prio 1`), defer display sleep/wake during active serial bursts, and auto-clear transient UART framing error alerts (`ERR!` / `!`) on baud change or after 5 seconds of clean traffic.
- **RF & Bus Isolation + Automatic GNSS Power-Up:**
  - Keeps onboard LoRa transceivers (`LORA_CS=HIGH`, `LORA_RST=LOW`) and RF switches off so no RF is transmitted while bridging GNSS.
  - **T-LoRa Pager:** Automatically powers on MIA-M10Q (`GPS_EN`) and releases `GPS_RST` via the onboard `XL9555` (`0x20`) while keeping speaker amp, haptics, and keyboard backlight off.
  - **T-Deck Plus:** Immediately drives `GPIO 10` (`BOARD_POWERON`) HIGH to power the GNSS, LCD, backlight, and trackball rails, and cleanly re-muxes `GPIO 43/44` from ROM UART0 to `UART1`.
- **Zero-CLI Multi-Device WebSerial RAM Loader (`docs/`):** Self-contained static web app (GitHub Pages ready, default Japanese UI with live `日本語` / `English` toggle) with tailored device-specific instructions for all 4 boards.

---

## Quick Start — Browser WebSerial Loader (Zero CLI Needed)

No Python, PlatformIO, or `esptool` installation is required for end users. The `docs/` directory is a zero-dependency static site (ready for GitHub Pages from `/docs`) implementing strictly RAM-only ROM opcodes (`SYNC`, `GET_SECURITY_INFO`, `MEM_BEGIN`, `MEM_DATA`, `MEM_END`, plus volatile RTC WDT/SWD register disable on ESP32-S3 matching `esptool`) — zero flash erase/write or eFuse commands exist in the loader.

### Using the Web Loader
1. Open the hosted GitHub Pages URL (HTTPS) **or** serve `docs/` locally over `localhost` (WebSerial requires HTTPS or `localhost`, not `file://`):
   ```bash
   python3 -m http.server 8000 --directory docs
   ```
   Then open `http://localhost:8000` in **Google Chrome** or **Microsoft Edge** (defaults to Japanese; switchable via the top-right `日本語` / `English` toggle or `?lang=en`).
2. **Step 1 — Select your device:** Choose **M5Stack Unit C6L**, **M5Stack Cardputer ADV**, **LILYGO T-LoRa Pager**, or **LILYGO T-Deck Plus**.
3. Connect the device via USB-C and close any app holding its COM port.
4. **Step 2 — Load into RAM:** Click the connect button and choose *USB JTAG/serial debug unit* (`303A:1001`).
5. Wait ~2 seconds until the green completion banner appears:
   - **Unit C6L:** OLED shows `RAM 8N1` / `115200`. Open **GnssToolKit3** or **LoRa-Device-GNSS-Inspector** on the **same COM port** at `115200 8N1`.
   - **Cardputer ADV:** LCD shows `RAM 8N1` / `115200`, and a **new COM port** (*Cardputer ADV UART Bridge*, `303A:4001`) enumerates. Open **GnssToolKit3** or **LoRa-Device-GNSS-Inspector** on that **new COM port** at `115200 8N1`.
   - **LILYGO T-LoRa Pager:** LCD shows `RAM 8N1` / `38400`, and a **new COM port** (*T-LoRa Pager UART Bridge*, `303A:4001`) enumerates. Open **LoRa-Device-GNSS-Inspector**, **u-center 2**, or **PyGPSClient** on that **new COM port** at `38400 8N1`.
   - **LILYGO T-Deck Plus:** LCD shows `RAM 8N1` / `38400`, and a **new COM port** (*T-Deck Plus UART Bridge*, `303A:4001`) enumerates. Open **LoRa-Device-GNSS-Inspector**, **u-center 2**, or **PyGPSClient** on that **new COM port** (`38400` bps for u-blox MIA-M10Q, `9600` bps for Quectel L76K — switches automatically).
6. When done, press the physical **RESET / RST** button (or toggle the power switch OFF → ON on battery-powered boards) to boot right back into your untouched flash firmware.

### Updating Bundled Web Binaries (Developers)
After rebuilding all 4 RAM environments, validate and sync all RAM images and `docs/firmware/manifest.json`:
```bash
pio run -e c6l_ram -e cardputer_adv_ram -e tlora_pager_ram -e t_deck_plus_ram
python3 scripts/sync_web_firmware.py
node tools/test_web_loader.mjs
```

---

## Hardware Wiring & Pinouts

### M5Stack Unit C6L (`SKU: U202`) — Grove HY2.0-4P

| Grove HY2.0-4P Pin | Wire Color | Unit C6L Signal | Bridge Function | Unit GPS v1.1 (AT6668) |
|---|---|---|---|---|
| Pin 1 | Black | `GND` | Ground | `GND` |
| Pin 2 | Red | `5V` | 5V Power | `5V` |
| Pin 3 | Yellow | **`GPIO 5` (`G5`)** | **UART1 TX** (Host → Grove) | `UART_RX` |
| Pin 4 | White | **`GPIO 4` (`G4`)** | **UART1 RX** (Grove → Host, pull-up) | `UART_TX` |

### M5Stack Cardputer ADV (Stamp-S3A / ESP32-S3) + Cap LoRa-1262

| Signal | Cardputer ADV Pin | Bridge Function | Cap LoRa-1262 Connection |
|---|---|---|---|
| **GNSS TX** | **`GPIO 13` (`G13`)** | **UART1 TX** (Host → GNSS) | `GPS_RX` (AT6668) |
| **GNSS RX** | **`GPIO 15` (`G15`)** | **UART1 RX** (GNSS → Host, pull-up) | `GPS_TX` (AT6668) |
| **LoRa / SD Isolate** | `G5` (`LORA_CS`), `G12` (`SD_CS`), `G3` (`LORA_RST`) | `CS=HIGH`, `RST=LOW` holds SX1262 in reset | SX1262 + `PI4IOE5V6408` (`0x43` on `SDA=8, SCL=9`) `P0=LOW` |
| **Built-in 1.14" LCD** | `SCK=36, MOSI=35, CS=37, DC=34, RST=33, BL=38` | SPI2 @ 20 MHz, 480 B scanline renderer | ST7789V2 240×135 IPS LCD |
| **User Button** | `GPIO 0` (`G0`, active LOW) | Toggles LCD sleep/wake | Physical `G0` button |

### LILYGO T-LoRa Pager (ESP32-S3)

| Signal | T-LoRa Pager Pin | Bridge Function | Onboard Connection |
|---|---|---|---|
| **GNSS TX** | **`GPIO 12` (`G12`)** | **UART1 TX** (Host → GNSS) | u-blox MIA-M10Q `RX` |
| **GNSS RX** | **`GPIO 4` (`G4`)** | **UART1 RX** (GNSS → Host, pull-up) | u-blox MIA-M10Q `TX` |
| **GNSS Power / Reset** | `XL9555` (`0x20`, `SDA=3, SCL=2`) `P4` / `P7` | Powers on `GPS_EN` & pulses/releases `GPS_RST` | MIA-M10Q `GPS_EN` / `GPS_RST` |
| **LoRa / Shared SPI2** | `G36` (`LORA_CS`), `G47` (`LORA_RST`), `G21` (`SD_CS`), `G39` (`NFC_CS`) | `CS=HIGH`, `LORA_RST=LOW` holds radio off | SX1262 / LR1121, MicroSD, ST25R3916 NFC |
| **Built-in 2.33" LCD** | `SCK=35, MOSI=34, CS=38, DC=37, BL=42` (AW9364) | SPI2 @ 20 MHz, 960 B scanline renderer | ST7796 480×222 IPS LCD |
| **User Buttons** | `GPIO 0` (`BOOT`) / `GPIO 7` (`ROTARY_PRESS`) | Either toggles LCD sleep/wake | Physical BOOT or Rotary press |

### LILYGO T-Deck Plus (ESP32-S3)

| Signal | T-Deck Plus Pin | Bridge Function | Onboard Connection |
|---|---|---|---|
| **GNSS TX** | **`GPIO 43` (`G43`)** | **UART1 TX** (Host → GNSS, detached from UART0) | Onboard GNSS `RX` (MIA-M10Q / L76K) |
| **GNSS RX** | **`GPIO 44` (`G44`)** | **UART1 RX** (GNSS → Host, pull-up) | Onboard GNSS `TX` (MIA-M10Q / L76K) |
| **Peripheral Power** | **`GPIO 10` (`BOARD_POWERON`)** | Driven HIGH immediately at boot | Powers TFT, AW9364 BL, GNSS, SD, trackball |
| **LoRa / Shared SPI2** | `G9` (`LORA_CS`), `G17` (`LORA_RST`), `G39` (`SD_CS`) | `CS=HIGH`, `LORA_RST=LOW` holds SX1262 off | SX1262, MicroSD |
| **Built-in 2.8" LCD** | `SCK=40, MOSI=41, CS=12, DC=11, BL=42` (AW9364) | SPI2 @ 20 MHz, 640 B scanline renderer | ST7789V 320×240 IPS LCD |
| **User Button** | `GPIO 0` (`TB_PRESS`, active LOW) | Toggles LCD sleep/wake | Trackball center press |

---

## Quick Start — CLI RAM-Only Mode (PlatformIO / esptool)

### 1. Build
```bash
pio run -e c6l_ram
pio run -e cardputer_adv_ram
pio run -e tlora_pager_ram
pio run -e t_deck_plus_ram
```
`scripts/ram_app.py` automatically verifies that **100% of image segments map strictly to internal RAM** (including rejecting ESP32-S3's forbidden `0x40370000..0x40377FFF` ICache bank) before the build succeeds.

### 2. Load Into RAM and Run
Via PlatformIO (`upload` is overridden to run `esptool --no-stub load-ram`, never `write-flash`):
```bash
pio run -e c6l_ram           -t upload --upload-port /dev/cu.usbmodem1101
pio run -e cardputer_adv_ram -t upload --upload-port /dev/cu.usbmodem1101
pio run -e tlora_pager_ram   -t upload --upload-port /dev/cu.usbmodem1101
pio run -e t_deck_plus_ram   -t upload --upload-port /dev/cu.usbmodem1101
```

Or load directly with standalone `esptool` (v5.x):
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/c6l_ram/firmware.bin
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/cardputer_adv_ram/firmware.bin
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/tlora_pager_ram/firmware.bin
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/t_deck_plus_ram/firmware.bin
```
*(For `esptool` v4.x, use `load_ram` with an underscore instead of `load-ram`.)*

### 3. Returning to Your Flashed Firmware
- **Unit C6L:** Press the physical **RESET** button or unplug/replug USB-C.
- **Cardputer ADV / T-LoRa Pager / T-Deck Plus:** Press the physical **RST / RESET** button (or toggle the battery power switch OFF → ON).

> **Reloading while the bridge is already running:** Because USB-Serial-JTAG auto-reset is disabled (Unit C6L) or replaced by USB-OTG CDC-ACM (ESP32-S3 targets), press physical **RESET / RST** once first (or enter ROM download mode manually by holding **BOOT / G0 / Trackball** while tapping **RESET / RST**).

---

## Optional Flashable Variant (`c6l_flash`) & Flash Backup/Restore (Unit C6L)

If you explicitly want the Unit C6L bridge persisted in flash across power cycles, back up your entire 16 MB flash first:
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --baud 921600 \
  read-flash 0x0 0x1000000 c6l_backup_16mb.bin

pio run -e c6l_flash -t upload --upload-port /dev/cu.usbmodem1101
```
To restore your original 16 MB flash, enter ESP32-C6 ROM download mode manually (hold side **BOOT** while plugging USB-C or tapping **RESET**) and run `esptool --chip esp32c6 --port ... --baud 921600 write-flash 0x0 c6l_backup_16mb.bin`.

---

## Verification Tools

A host-side hardware test script is included in `tools/verify_bridge.py` (works on all 4 boards):

```bash
# Verify USB-reset lockout and multi-baud sweep (+ EP0 GET_LINE_CODING):
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101

# Verify live CASIC/AT6668 NMEA RX + $PCAS06,0 TX/RX (Unit C6L / Cardputer ADV):
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --gnss

# Verify live u-blox M10 UBX-MON-VER + NMEA RX/TX (T-LoRa Pager / T-Deck Plus):
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --ubx

# Run WebSerial RAM loader unit + mock-ROM protocol tests (all 4 bundled boards):
node tools/test_web_loader.mjs
```
