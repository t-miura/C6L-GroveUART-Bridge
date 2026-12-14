#!/usr/bin/env python3
"""Copy and validate pure-RAM firmware binaries into docs/firmware/ with manifest.json."""

import hashlib
import json
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "docs" / "firmware"
OUT_MANIFEST = OUT_DIR / "manifest.json"
VERSION = "0.3.0"

ESP32C6_RAM_RANGES = (
    (0x40800000, 0x40880000),
    (0x50000000, 0x50004000),
)
ESP32C6_ENTRY_RANGES = ESP32C6_RAM_RANGES

ESP32S3_RAM_RANGES = (
    (0x3FC88000, 0x3FD00000),
    (0x40378000, 0x403E0000),
    (0x50000000, 0x50002000),
    (0x600FE000, 0x60100000),
)
ESP32S3_ENTRY_RANGES = (
    (0x40378000, 0x403E0000),
    (0x600FE000, 0x60100000),
)

TARGETS = (
    {
        "id": "c6l",
        "pio_env": "c6l_ram",
        "name": "M5Stack Unit C6L — Grove UART Bridge (RAM)",
        "out_bin": "c6l-grove-uart-bridge-ram.bin",
        "chip": "ESP32-C6",
        "chip_id": 13,
        "ram_ranges": ESP32C6_RAM_RANGES,
        "entry_ranges": ESP32C6_ENTRY_RANGES,
    },
    {
        "id": "cardputer_adv",
        "pio_env": "cardputer_adv_ram",
        "name": "M5Stack Cardputer ADV + Cap LoRa-1262 — GNSS UART Bridge (RAM)",
        "out_bin": "cardputer-adv-gnss-uart-bridge-ram.bin",
        "chip": "ESP32-S3",
        "chip_id": 9,
        "ram_ranges": ESP32S3_RAM_RANGES,
        "entry_ranges": ESP32S3_ENTRY_RANGES,
    },
    {
        "id": "tlora_pager",
        "pio_env": "tlora_pager_ram",
        "name": "LILYGO T-LoRa Pager — GNSS UART Bridge (RAM)",
        "out_bin": "tlora-pager-gnss-uart-bridge-ram.bin",
        "chip": "ESP32-S3",
        "chip_id": 9,
        "ram_ranges": ESP32S3_RAM_RANGES,
        "entry_ranges": ESP32S3_ENTRY_RANGES,
    },
    {
        "id": "t_deck_plus",
        "pio_env": "t_deck_plus_ram",
        "name": "LILYGO T-Deck Plus — GNSS UART Bridge (RAM)",
        "out_bin": "t-deck-plus-gnss-uart-bridge-ram.bin",
        "chip": "ESP32-S3",
        "chip_id": 9,
        "ram_ranges": ESP32S3_RAM_RANGES,
        "entry_ranges": ESP32S3_ENTRY_RANGES,
    },
)


def in_ranges(addr: int, length: int, ranges: tuple) -> bool:
    if length == 0:
        return True
    end = addr + length
    return any(start <= addr and end <= stop for start, stop in ranges)


def inspect_image(data: bytes, target: dict) -> dict:
    if len(data) < 24:
        raise ValueError("Image too small")
    magic, seg_count, _spi_mode, _spi_speed, entry = struct.unpack_from("<BBBBI", data, 0)
    chip_id = struct.unpack_from("<H", data, 12)[0]
    if magic != 0xE9:
        raise ValueError(f"Bad ESP image magic 0x{magic:02x}")
    if chip_id != target["chip_id"]:
        raise ValueError(
            f"Expected {target['chip']} chip_id={target['chip_id']}, got {chip_id}"
        )
    if not in_ranges(entry, 4, target["entry_ranges"]):
        raise ValueError(f"Entrypoint 0x{entry:08x} outside {target['chip']} executable RAM")

    offset = 24
    segments = []
    for idx in range(seg_count):
        load_addr, seg_len = struct.unpack_from("<II", data, offset)
        offset += 8 + seg_len
        if offset > len(data):
            raise ValueError(f"Truncated segment {idx}")
        if not in_ranges(load_addr, seg_len, target["ram_ranges"]):
            raise ValueError(
                f"Refusing non-RAM segment {idx}: 0x{load_addr:08x} ({seg_len} bytes)"
            )
        segments.append({"addr": f"0x{load_addr:08x}", "size": seg_len})

    return {
        "chip": target["chip"],
        "chip_id": chip_id,
        "entrypoint": f"0x{entry:08x}",
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "segments": segments,
    }


def git_short_rev() -> str:
    try:
        return (
            subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT)
            .decode()
            .strip()
        )
    except Exception:
        return "dev"


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    devices = {}
    rev = git_short_rev()

    for target in TARGETS:
        src_bin = ROOT / ".pio" / "build" / target["pio_env"] / "firmware.bin"
        if not src_bin.is_file():
            print(
                f"ERROR: {src_bin} not found. Run `pio run -e {target['pio_env']}` first.",
                file=sys.stderr,
            )
            return 1

        data = src_bin.read_bytes()
        info = inspect_image(data, target)
        out_bin = OUT_DIR / target["out_bin"]
        shutil.copy2(src_bin, out_bin)

        devices[target["id"]] = {
            "id": target["id"],
            "name": target["name"],
            "version": VERSION,
            "git_rev": rev,
            "file": f"firmware/{out_bin.name}",
            **info,
        }
        print(
            f"Synced {out_bin.relative_to(ROOT)} "
            f"({info['chip']}, {info['size']} bytes, sha256={info['sha256'][:12]}...)"
        )

    manifest = {
        "version": VERSION,
        "git_rev": rev,
        "devices": devices,
    }
    OUT_MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {OUT_MANIFEST.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
