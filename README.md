# M5Stack RAM UART Bridge (`C6L-GroveUART-Bridge`)

RAM-loadable (and optionally flashable for Unit C6L) USB-to-UART bridge firmware for **M5Stack Unit C6L (ESP32-C6)** and **M5Stack Cardputer ADV + Cap LoRa-1262 (ESP32-S3)**, built with PlatformIO (`pioarduino/platform-espressif32`) and pure ESP-IDF v5.5.5.

Designed for one-time or recurring serial operations against attached UART peripherals — especially **AT6668 GNSS module firmware updates (`GnssToolKit3`)** on a Unit C6L's external Grove port (`Unit GPS v1.1`) or a Cardputer ADV's rear 14-pin **Cap LoRa-1262** — **without erasing or modifying the host board's flash or eFuses**.

## Supported Devices

| Device | SoC | Bridged UART1 Pins | USB CDC Transport | Status Display | Display Toggle | Exit Bridge |
|---|---|---|---|---|---|---|
| **M5Stack Unit C6L** (`c6l_ram`) | ESP32-C6 | Grove `G5` (TX) / `G4` (RX) | USB-Serial-JTAG (`303A:1001`, same COM port) | 0.66" 64×48 SSD1306 OLED | Front User Button (`PI4IO P0`) | Physical **RESET** or USB-C replug |
| **Cardputer ADV + Cap LoRa-1262** (`cardputer_adv_ram`) | ESP32-S3 | Rear EXT `G13` (TX) / `G15` (RX) | Native USB-OTG CDC-ACM (`303A:4001`, new COM port) | 1.14" 240×135 ST7789V2 Color LCD | Physical **G0** button | Physical **RST** (or power switch OFF/ON) |

---

## Key Features

- **100% Pure-RAM Execution (`c6l_ram`, `cardputer_adv_ram`):** Built with `CONFIG_APP_BUILD_TYPE_RAM=y` and `CONFIG_APP_BUILD_TYPE_PURE_RAM_APP=y` so SPI flash/MMU/cache drivers are physically excluded from the binary. Loaded directly into internal SRAM via `esptool --no-stub load-ram` or the browser WebSerial loader.
- **Zero eFuse Modifications:** Never calls any eFuse write API.
- **Native Multi-Baud & Framing (`SET_LINE_CODING` / `GET_LINE_CODING`) + USB-Reset Immunity:**
  - **Unit C6L (ESP32-C6):** Uses the native USB-Serial-JTAG peripheral with `usb_uart_chip_rst_dis = 1` (volatile register) and hardware `SET_LINE_CODING` interrupts (300 bps – 4 Mbps, 5–8 data bits, N/O/E parity, 1/1.5/2 stop bits). Keeps the exact same COM port and ignores Windows DTR/RTS reset toggles.
  - **Cardputer ADV (ESP32-S3):** Because ESP32-S3's USB-Serial-JTAG peripheral lacks `SET_LINE_CODING` and `usb_uart_chip_rst_dis`, the bridge switches the internal USB PHY at boot to **native USB-OTG CDC-ACM** (`303A:4001`, *"Cardputer ADV UART Bridge"*) powered directly by the ESP32-S3 Mask ROM `usb_dc_*` HAL (zero USB stack code in SRAM). Supports full multi-baud `SET_LINE_CODING`/`GET_LINE_CODING` and complete DTR/RTS reset immunity using standard built-in OS drivers.
  - Both targets default to `115200 8N1` at boot and drain queued UART TX bytes before switching baud mid-session.
- **Lossless Transfer Integrity:**
  - Dedicated 16 KB lock-free SPSC ring buffers in both directions.
  - Hardware USB OUT NAK backpressure when Host → Target buffer fills (zero dropped firmware blocks even at low UART baud rates).
  - Proper USB CDC Zero-Length Packet (ZLP) termination after exact 64-byte IN packets.
  - 40 MHz XTAL clock for UART1 (`< 0.1%` baud error), low RX timeout (`2` symbol periods) for responsive updater ACK/NAK handshakes, and completely silent ESP-IDF console (`CONFIG_ESP_CONSOLE_NONE=y`).
- **Low-Memory On-Device Status Displays (Traffic-Deferred Sleep/Wake):**
  - **Unit C6L:** 64×48 monochrome OLED at burn-in-safe contrast (`0x28`), toggled via the front User Button (`PI4IOE5V6408 P0`).
  - **Cardputer ADV:** Full-color 240×135 ST7789V2 IPS LCD rendered incrementally through a **480-byte scanline buffer** (no 64 KB framebuffer, leaving ~176 KB internal SRAM free), toggled via the **G0** button.
  - Both UIs run at lowest task priority (`prio 1`), defer display sleep/wake during active serial bursts, and auto-clear transient UART framing error alerts (`ERR!` / `!`) on baud change or after 5 seconds of clean traffic.
- **RF & Bus Isolation:** Keeps the SX1262 LoRa radio (`LORA_CS=HIGH`, `LORA_RST=LOW`) and RF switch (`PI4IOE5V6408 P0=LOW`) off during GNSS updates.
- **Zero-CLI Multi-Device WebSerial RAM Loader (`docs/`):** Self-contained static web app (GitHub Pages ready, default Japanese UI with live `日本語` / `English` toggle) featuring a **Select your device** flow for both Unit C6L and Cardputer ADV + Cap LoRa-1262.

---

## Quick Start — Browser WebSerial Loader (Easiest for Windows & GnssToolKit3)

No Python, PlatformIO, or `esptool` installation is required for end users. The `docs/` directory is a zero-dependency static site (ready for GitHub Pages from `/docs`) implementing strictly RAM-only ROM opcodes (`SYNC`, `GET_SECURITY_INFO`, `MEM_BEGIN`, `MEM_DATA`, `MEM_END`, plus volatile RTC WDT/SWD register disable on ESP32-S3 matching `esptool`) — zero flash erase/write or eFuse commands exist in the loader.

### Using the Web Loader
1. Open the hosted GitHub Pages URL (HTTPS) **or** serve `docs/` locally over `localhost` (WebSerial requires HTTPS or `localhost`, not `file://`):
   ```bash
   python3 -m http.server 8000 --directory docs
   ```
   Then open `http://localhost:8000` in **Google Chrome** or **Microsoft Edge** (defaults to Japanese; switchable via the top-right `日本語` / `English` toggle or `?lang=en`).
2. **Step 1 — Select your device:** Choose **M5Stack Unit C6L** or **Cardputer ADV + Cap LoRa-1262**.
3. Connect the device via USB-C (with Grove GNSS or Cap LoRa-1262 attached) and close any app holding its COM port.
4. **Step 2 — Load into RAM:** Click the connect button and choose *USB JTAG/serial debug unit* (`303A:1001`).
5. Wait ~2 seconds until the green completion banner appears:
   - **Unit C6L:** OLED shows `RAM 8N1` / `115200`. Open **GnssToolKit3** on the **same COM port** at `115200 8N1`.
   - **Cardputer ADV:** Color LCD shows `RAM 8N1` / `115200` / `CAP LORA-1262 GNSS G13/G15`, and the OS enumerates a **new COM port** (*Cardputer ADV UART Bridge*, `303A:4001`). Open **GnssToolKit3** on that **new COM port** at `115200 8N1`.
6. When done, press the physical **RESET / RST** button (note: on Cardputer ADV with the battery switch ON, unplugging USB-C alone does not reboot it) to boot right back into your untouched flash firmware.

> **Tip (Sleeping AT6668 on Cardputer ADV):** If your previous flash firmware (e.g. Plai) put the Cap LoRa-1262 AT6668 into standby sleep, NMEA output may be silent at first. Connecting with GnssToolKit3 or sending any command (such as `$PCAS06,0*1B`) wakes it immediately.

### Updating Bundled Web Binaries (Developers)
After rebuilding `c6l_ram` and `cardputer_adv_ram`, validate and sync both RAM images and `docs/firmware/manifest.json`:
```bash
pio run -e c6l_ram -e cardputer_adv_ram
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

> **Note:** `GPIO 6` is wired internally to the 0.66" SPI SSD1306 OLED `CS` and is not on the Grove port. `GPIO 23` (`LORA_CS`) is held HIGH and the SX1262 radio + LNA/RF switch are held off via `PI4IOE5V6408`.

### M5Stack Cardputer ADV (Stamp-S3A / ESP32-S3) + Cap LoRa-1262 — Rear 14-Pin EXT

| Signal | Cardputer ADV Pin | Bridge Function | Cap LoRa-1262 Connection |
|---|---|---|---|
| **GNSS TX** | **`GPIO 13` (`G13`)** | **UART1 TX** (Host → GNSS) | `GPS_RX` (AT6668) |
| **GNSS RX** | **`GPIO 15` (`G15`)** | **UART1 RX** (GNSS → Host, pull-up) | `GPS_TX` (AT6668) |
| **LoRa / SD Isolate** | `GPIO 5` (`LORA_CS`), `GPIO 12` (`SD_CS`), `GPIO 3` (`LORA_RST`) | `CS=HIGH`, `RST=LOW` holds SX1262 in reset | SX1262 + `PI4IOE5V6408` (`0x43` on `SDA=8, SCL=9`) `P0=LOW` |
| **Built-in 1.14" LCD** | `SCK=36, MOSI=35, CS=37, DC=34, RST=33, BL=38` | Dedicated SPI2 @ 20 MHz, 480 B scanline renderer | ST7789V2 240×135 IPS LCD |
| **User Button** | `GPIO 0` (`G0`, active LOW) | Toggles LCD sleep/wake (never resets) | Physical `G0` button |

---

## Quick Start — CLI RAM-Only Mode (PlatformIO / esptool)

### 1. Build
```bash
# Unit C6L (ESP32-C6)
pio run -e c6l_ram

# Cardputer ADV + Cap LoRa-1262 (ESP32-S3)
pio run -e cardputer_adv_ram
```
`scripts/ram_app.py` automatically verifies that **100% of image segments map strictly to internal RAM** (including rejecting ESP32-S3's forbidden `0x40370000..0x40377FFF` ICache bank) before the build succeeds.

### 2. Load Into RAM and Run
Via PlatformIO (`upload` is overridden to run `esptool --no-stub load-ram`, never `write-flash`):
```bash
# Unit C6L (replace port with COM3 on Windows or /dev/ttyACM0 on Linux)
pio run -e c6l_ram -t upload --upload-port /dev/cu.usbmodem1101

# Cardputer ADV + Cap LoRa-1262
pio run -e cardputer_adv_ram -t upload --upload-port /dev/cu.usbmodem1101
```

Or load directly with standalone `esptool` (v5.x):
```bash
# Unit C6L
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/c6l_ram/firmware.bin

# Cardputer ADV + Cap LoRa-1262
esptool --chip esp32s3 --port /dev/cu.usbmodem1101 --no-stub load-ram .pio/build/cardputer_adv_ram/firmware.bin
```
*(For `esptool` v4.x, use `load_ram` with an underscore instead of `load-ram`.)*

### 3. Returning to Your Flashed Firmware (Meshtastic, Plai, etc.)
- **Unit C6L:** Press the physical **RESET** button or unplug/replug USB-C.
- **Cardputer ADV:** Press the physical **RST** button (or toggle the battery power switch OFF → ON).

> **Reloading while the bridge is already running:** Because USB-Serial-JTAG auto-reset is disabled (Unit C6L) or replaced by USB-OTG CDC-ACM (Cardputer ADV), press physical **RESET / RST** once first (or enter ROM download mode manually by holding **BOOT / G0** while tapping **RESET / RST**).

---

## Optional Flashable Variant (`c6l_flash`) & Flash Backup/Restore (Unit C6L)

If you explicitly want the Unit C6L bridge persisted in flash across power cycles, back up your entire 16 MB flash first.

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
Enter ESP32-C6 ROM download mode manually (hold the side **BOOT** button while plugging in USB-C or tapping **RESET**), then restore:
```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem1101 --baud 921600 \
  write-flash 0x0 c6l_backup_16mb.bin
```

---

## On-Device Status Displays

### Unit C6L — 64×48 Monochrome OLED
```text
┌────────────────┐
│RAM 8N1 ■       │  Mode (RAM/FLS), framing (8N1/8E1/...), USB status:
│                │    solid box = host active, hollow box = USB idle,
│  115200        │    flashing '!' = recent UART error (auto-clears)
│────────────────│  Large 7x12 current baud rate (live on SET_LINE_CODING)
│TX ■  12.4K     │  Host -> Grove (G5): flashes solid on TX + byte count
│RX □   8.2K     │  Grove (G4) -> Host: flashes solid on RX + byte count
└────────────────┘
```

### Cardputer ADV — 240×135 Color ST7789V2 LCD
```text
┌────────────────────────────────────┐
│ RAM 8N1                    [ USB ] │  Header + status pill:
│     CAP LORA-1262 GNSS G13/G15     │    WAIT = USB waiting, USB = connected,
│                                    │    ACTV = traffic, ERR! = recent UART
│              115200                │    framing/parity error (auto-clears on
│────────────────────────────────────│    baud switch or after 5 s clean)
│ TX ■ G13>                    12.4K │  Host -> GNSS (G13) activity + bytes
│ RX □ G15<                     8.2K │  GNSS (G15) -> Host activity + bytes
│ G0:LCD OFF        RST:EXIT BRIDGE  │  Physical button legend
└────────────────────────────────────┘
```

---

## Verification Tools

A host-side hardware test script is included in `tools/verify_bridge.py` (works on both Unit C6L `303A:1001` and Cardputer ADV `303A:4001`):

```bash
# Verify USB-reset lockout and multi-baud sweep (+ EP0 GET_LINE_CODING):
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101

# Also verify live NMEA RX + $PCAS06,0 TX/RX against AT6668 GNSS:
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --gnss

# Also test transient 115200 -> 38400 -> 115200 baud switching on AT6668:
python3 tools/verify_bridge.py --port /dev/cu.usbmodem1101 --gnss --gnss-baud-switch

# Run WebSerial RAM loader unit + mock-ROM protocol tests (ESP32-C6 & ESP32-S3):
node tools/test_web_loader.mjs
```
