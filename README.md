# C6L-GroveUART-Bridge

RAM-loadable (and optionally flashable) USB-to-UART bridge firmware for the **M5Stack Unit C6L (ESP32-C6)**, built with PlatformIO (`pioarduino/platform-espressif32`) and pure ESP-IDF v5.5.5.

Designed for critical one-time or recurring serial operations against a UART device attached to the Unit C6L's external Grove port (`HY2.0-4P`) — such as **GNSS module firmware updates (e.g. M5Stack Unit GPS v1.1 / AT6668)** or parameter configuration — **without erasing or modifying the Unit C6L's flash or eFuses**.

## Key Features

- **Zero-Flash RAM Execution (`c6l_ram`, default):** Built with `CONFIG_APP_BUILD_TYPE_RAM=y` and `CONFIG_APP_BUILD_TYPE_PURE_RAM_APP=y` so SPI flash/MMU/cache drivers are physically excluded from the binary. Loaded directly into ESP32-C6 internal SRAM via `esptool --no-stub load-ram`.
- **Zero eFuse Modifications:** Never calls any eFuse write API.
- **USB-Reset Lockout (Windows-Safe):** Sets `USB_SERIAL_JTAG.chip_rst.usb_uart_chip_rst_dis = 1` (volatile register, committed via `config_update`) at early boot (~1–2 ms after jump to RAM) and on USB bus resets, eliminating unwanted resets on Windows port close / DTR-RTS toggles. Only physical hardware reset (RST button or USB-C replug) exits bridge mode and boots from flash.
- **Front User Button OLED Sleep/Wake (`PI4IOE5V6408 P0`):** Toggles the OLED panel ON/OFF (true SSD1306 sleep mode with charge pump disabled) without ever resetting the device. Polled strictly from the lowest-priority UI task (`prio 1`) using hardware IRQ latching (`IRQ_STA`) and deferred during active serial bursts so UART/USB throughput is unaffected.
- **Native Multi-Baud & Framing (`SET_LINE_CODING` / `GET_LINE_CODING`):** Handles ESP32-C6 hardware `SET_LINE_CODING` interrupts dynamically (300 bps – 4 Mbps, 5–8 data bits, N/O/E parity, 1/1.5/2 stop bits), drains queued UART TX bytes before switching baud mid-session, and mirrors active settings to `GET_LINE_CODING` for Windows `GetCommState()` compatibility. Defaults to `115200 8N1` at boot.
- **Lossless Transfer Integrity:**
  - Dedicated 16 KB lock-free SPSC ring buffers in both directions.
  - Hardware USB OUT NAK backpressure when Host → Grove buffer fills (zero dropped firmware blocks even at low UART baud rates).
  - Proper USB CDC Zero-Length Packet (ZLP) termination after exact 64-byte IN packets.
  - 40 MHz XTAL clock for UART1 (`< 0.1%` baud error) and low RX timeout (`2` symbol periods) for responsive firmware updater ACK/NAK handshakes.
  - Completely silent ESP-IDF console (`CONFIG_ESP_CONSOLE_NONE=y`, `CONFIG_ESP_CONSOLE_SECONDARY_NONE=y`) so zero log bytes ever pollute the data stream.
- **Compact 64×48 Low-Brightness OLED Status UI:** Runs at reduced burn-in-safe contrast (`0x28`) and displays run mode (`RAM`/`FLS`), framing (`8N1`), USB link state, large current baud rate, and live TX/RX activity indicators + byte counters. Press the front User Button to sleep/wake the display.
- **Zero-CLI WebSerial RAM Loader (`docs/`):** Self-contained static web app (GitHub Pages ready, default Japanese UI with live `日本語` / `English` toggle) that loads the bridge straight into ESP32-C6 SRAM from desktop Chrome or Edge and immediately releases the COM port for **GnssToolKit3** on Windows.

---

## Quick Start — Browser WebSerial Loader (Easiest for Windows & GnssToolKit3)

No Python, PlatformIO, or `esptool` installation is required for end users. The `docs/` directory is a zero-dependency static site (ready for GitHub Pages from `/docs`) implementing strictly RAM-only ESP32-C6 ROM opcodes (`SYNC`, `GET_SECURITY_INFO`, `MEM_BEGIN`, `MEM_DATA`, `MEM_END`) — no flash erase/write or eFuse commands exist in the loader.

### Using the Web Loader
1. Enable GitHub Pages from `/docs` on `main` (HTTPS) **or** serve it locally over `localhost` (WebSerial requires HTTPS or `localhost`, not `file://`):
   ```bash
   python3 -m http.server 8000 --directory docs
   ```
   Then open `http://localhost:8000` in **Google Chrome** or **Microsoft Edge** (defaults to Japanese; switchable to English via the top-right toggle or `?lang=en`).
2. Attach your Grove device (e.g. **M5Stack Unit GPS v1.1 / AT6668**) to the Unit C6L's Grove port, connect the Unit C6L via USB-C, and close any app holding its COM port.
3. Click **接続して RAM にブリッジを起動** (*Connect & Load Bridge into RAM*) and select *USB JTAG/serial debug unit* (`303A:1001`).
4. Wait ~2 seconds until the green completion banner appears and the C6L OLED shows `RAM 8N1` / `115200`. The browser automatically releases the COM port.
5. Open **GnssToolKit3** (or any serial tool) on the **same COM port** at `115200 8N1` to run AT6668 firmware updates (`.ubf`) or configuration changes.
6. When done, press the physical **RESET** button (or unplug/replug USB-C) to boot right back into your untouched flash firmware.

### Updating the Bundled Web Binary (Developers)
After rebuilding `c6l_ram`, validate and sync the SRAM image and manifest into `docs/firmware/`:
```bash
pio run -e c6l_ram
python3 scripts/sync_web_firmware.py
node tools/test_web_loader.mjs
```

---

## Hardware Wiring (M5Stack Unit C6L `SKU: U202`)

| Grove HY2.0-4P Pin | Wire Color | Unit C6L Signal | Bridge Function | Unit GPS v1.1 (AT6668) |
|---|---|---|---|---|
| Pin 1 | Black | `GND` | Ground | `GND` |
| Pin 2 | Red | `5V` | 5V Power | `5V` |
| Pin 3 | Yellow | **`GPIO 5` (`G5`)** | **UART1 TX** (Host → Grove) | `UART_RX` |
| Pin 4 | White | **`GPIO 4` (`G4`)** | **UART1 RX** (Grove → Host, pull-up) | `UART_TX` |

> **Note:** On M5Stack Unit C6L, `GPIO 6` is internally wired to the 0.66" SPI SSD1306 OLED Chip Select (`CS`), not to the Grove port. During bridge operation, `GPIO 23` (`LORA_CS`) is held HIGH and the SX1262 LoRa radio + LNA/RF switch are kept off via the `PI4IOE5V6408` IO expander so the shared SPI2 bus remains interference-free.

---

## Quick Start — CLI RAM-Only Mode (PlatformIO / esptool)

### 1. Build
```bash
pio run -e c6l_ram
```
The build script (`scripts/ram_app.py`) automatically verifies that **100% of image segments in `.pio/build/c6l_ram/firmware.bin` map strictly to ESP32-C6 internal SRAM/LP-RAM** before succeeding.

### 2. Load Into RAM and Run
Via PlatformIO (overrides `upload` to execute `esptool --no-stub load-ram`, never `write-flash`):
```bash
# macOS
pio run -e c6l_ram -t upload --upload-port /dev/cu.usbmodem1101

# Linux
pio run -e c6l_ram -t upload --upload-port /dev/ttyACM0

# Windows
pio run -e c6l_ram -t upload --upload-port COM3
```

Or load the built binary directly with standalone `esptool` (v5.x):
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/c6l_ram/firmware.bin
```
*(For `esptool` v4.x, use `load_ram` with an underscore instead of `load-ram`.)*

Immediately after loading, the OLED lights up with `RAM 8N1` and `115200`, and the same USB serial port (`/dev/cu.usbmodem1101` / `COMx`) behaves as a transparent multi-baud USB-UART converter bridged to Grove `G4`/`G5`.

### 3. Returning to Your Flashed Firmware (e.g. Meshtastic)
Because USB DTR/RTS reset is intentionally disabled while the bridge runs, simply:
- Press the physical **RESET** button on the Unit C6L, **or**
- Unplug and replug the **USB-C** cable.

RAM is cleared and the Unit C6L immediately boots back into its untouched flash firmware.

> **Reloading while the bridge is already running:** Because USB reset is locked out, `esptool` cannot auto-reset the chip while the bridge is active. Either press **RESET** first (returning to flash firmware that allows USB auto-reset) or enter ROM download mode manually before running `esptool`.

---

## Optional Flashable Variant (`c6l_flash`) & Flash Backup/Restore

If you explicitly want the bridge persisted in flash across power cycles, back up your entire 16 MB flash first.

### 1. Back Up Existing 16 MB Flash
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --baud 921600 \
  read-flash 0x0 0x1000000 c6l_backup_16mb.bin

# Verify backup file size (must be 16,777,216 bytes) and record checksum:
ls -l c6l_backup_16mb.bin
shasum -a 256 c6l_backup_16mb.bin   # macOS / Linux
# Windows PowerShell: Get-FileHash c6l_backup_16mb.bin -Algorithm SHA256
```

### 2. Build & Flash the Persistent Variant
```bash
pio run -e c6l_flash -t upload --upload-port /dev/cu.usbmodem1101
```
The OLED header displays `FLS` instead of `RAM`.

### 3. Restore Your Original 16 MB Flash
Because the flashed bridge disables USB DTR/RTS reset, **enter ESP32-C6 ROM download mode manually** first:
1. Unplug USB-C (or hold the Unit C6L side/BOOT button while plugging in USB-C / pressing RESET until the status LED indicates download mode).
2. Restore the full backup:
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --baud 921600 \
  write-flash 0x0 c6l_backup_16mb.bin
```
3. Reset or power-cycle the Unit C6L to boot your restored firmware.

---

## OLED Status Display (64×48)

```text
┌────────────────┐
│RAM 8N1 ■       │  Mode (RAM/FLS), framing (8N1/8E1/...), USB status:
│                │    solid box = host polling port, hollow box = USB idle,
│  115200        │    flashing '!' = UART framing/parity/overflow error
│────────────────│  Large 7x12 current baud rate (live on SET_LINE_CODING)
│TX ■  12.4K     │  Host -> Grove (G5): flashes solid on TX + byte count
│RX □   8.2K     │  Grove (G4) -> Host: flashes solid on RX + byte count
└────────────────┘
```

---

## Verification Tool

A host-side test script is included in `tools/verify_bridge.py`:

```bash
# Verify USB-reset lockout and multi-baud sweep:
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101

# Also verify live NMEA RX + $PCAS06,0 TX/RX against Unit GPS v1.1 (AT6668):
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --gnss

# Also test transient 115200 -> 38400 -> 115200 baud switching on AT6668:
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --gnss --gnss-baud-switch

# Run WebSerial RAM loader unit + mock-ROM protocol tests (Node.js):
node tools/test_web_loader.mjs
```
