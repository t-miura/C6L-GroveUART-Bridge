#!/usr/bin/env python3
"""Copy and validate the pure-RAM c6l_ram binary into docs/firmware/ with manifest.json."""

import hashlib
import json
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_BIN = ROOT / ".pio" / "build" / "c6l_ram" / "firmware.bin"
OUT_DIR = ROOT / "docs" / "firmware"
OUT_BIN = OUT_DIR / "c6l-grove-uart-bridge-ram.bin"
OUT_MANIFEST = OUT_DIR / "manifest.json"

ESP32C6_SRAM_START = 0x40800000
ESP32C6_SRAM_END = 0x40880000
ESP32C6_LPRAM_START = 0x50000000
ESP32C6_LPRAM_END = 0x50004000


def is_valid_ram(addr: int, length: int) -> bool:
    end = addr + length
    return (ESP32C6_SRAM_START <= addr and end <= ESP32C6_SRAM_END) or (
        ESP32C6_LPRAM_START <= addr and end <= ESP32C6_LPRAM_END
    )


def inspect_image(data: bytes) -> dict:
    if len(data) < 24:
        raise ValueError("Image too small")
    magic, seg_count, _spi_mode, _spi_speed, entry = struct.unpack_from("<BBBBI", data, 0)
    chip_id = struct.unpack_from("<H", data, 12)[0]
    if magic != 0xE9:
        raise ValueError(f"Bad ESP image magic 0x{magic:02x}")
    if chip_id != 13:
        raise ValueError(f"Expected ESP32-C6 chip_id=13, got {chip_id}")
    if not is_valid_ram(entry, 4):
        raise ValueError(f"Entrypoint 0x{entry:08x} outside ESP32-C6 RAM")

    offset = 24
    segments = []
    for idx in range(seg_count):
        load_addr, seg_len = struct.unpack_from("<II", data, offset)
        offset += 8 + seg_len
        if offset > len(data):
            raise ValueError(f"Truncated segment {idx}")
        if not is_valid_ram(load_addr, seg_len):
            raise ValueError(
                f"Refusing non-RAM segment {idx}: 0x{load_addr:08x} ({seg_len} bytes)"
            )
        segments.append({"addr": f"0x{load_addr:08x}", "size": seg_len})

    return {
        "chip": "ESP32-C6",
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
    if not SRC_BIN.is_file():
        print(f"ERROR: {SRC_BIN} not found. Run `pio run -e c6l_ram` first.", file=sys.stderr)
        return 1

    data = SRC_BIN.read_bytes()
    info = inspect_image(data)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    shutil.copy2(SRC_BIN, OUT_BIN)

    manifest = {
        "name": "C6L-GroveUART-Bridge (RAM)",
        "version": "0.1.0",
        "git_rev": git_short_rev(),
        "file": f"firmware/{OUT_BIN.name}",
        **info,
    }
    OUT_MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Synced {OUT_BIN.relative_to(ROOT)} ({info['size']} bytes, sha256={info['sha256'][:12]}...)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
