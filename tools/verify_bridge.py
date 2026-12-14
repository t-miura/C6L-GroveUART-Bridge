#!/usr/bin/env python3
"""Host-side verification suite for ESP32 Flashless UART Bridge.

Tests:
  1. USB-reset lockout (repeated open/close + ESP32 DTR/RTS reset sequences)
  2. Multi-baud & framing SET_LINE_CODING transitions (9600..921600, 8N1/8E1/8O1/7E2)
  3. Optional live GNSS checks:
     - `--gnss`: AT6668 CASIC NMEA RX + $PCAS06,0 version query (+ optional baud switch)
     - `--ubx`:  u-blox M10 (MIA-M10Q) NMEA RX + UBX-MON-VER binary query (T-LoRa Pager / T-Deck Plus)
"""

import argparse
import array
import struct
import sys
import time
import serial

try:
    import usb.core
except ImportError:
    usb = None


def nmea_checksum(body: str) -> str:
    acc = 0
    for ch in body.encode("ascii"):
        acc ^= ch
    return f"{acc:02X}"


def make_nmea(body: str) -> bytes:
    return f"${body}*{nmea_checksum(body)}\r\n".encode("ascii")


def make_ubx(cls_id: int, msg_id: int, payload: bytes = b"") -> bytes:
    body = struct.pack("<BBH", cls_id, msg_id, len(payload)) + payload
    ck_a = 0
    ck_b = 0
    for b in body:
        ck_a = (ck_a + b) & 0xFF
        ck_b = (ck_b + ck_a) & 0xFF
    return b"\xb5\x62" + body + bytes((ck_a, ck_b))


def extract_ubx_packets(buf: bytes) -> list[tuple[int, int, bytes]]:
    found: list[tuple[int, int, bytes]] = []
    i = 0
    n = len(buf)
    while i + 8 <= n:
        if buf[i] == 0xB5 and buf[i + 1] == 0x62:
            cls_id, msg_id, length = struct.unpack_from("<BBH", buf, i + 2)
            end = i + 6 + length + 2
            if end <= n:
                body = buf[i + 2 : i + 6 + length]
                ck_a = 0
                ck_b = 0
                for b in body:
                    ck_a = (ck_a + b) & 0xFF
                    ck_b = (ck_b + ck_a) & 0xFF
                if buf[end - 2] == ck_a and buf[end - 1] == ck_b:
                    found.append((cls_id, msg_id, buf[i + 6 : i + 6 + length]))
                    i = end
                    continue
        i += 1
    return found


def verify_nmea_line(line: bytes) -> bool:
    try:
        s = line.decode("ascii").strip()
    except UnicodeDecodeError:
        return False
    if not s.startswith("$") or "*" not in s:
        return False
    body, cs = s[1:].split("*", 1)
    if len(cs) < 2:
        return False
    return cs[:2].upper() == nmea_checksum(body)


def test_reset_lockout(port: str, baud: int) -> None:
    print(f"[1/3] Testing USB-reset lockout on {port} (open/close + DTR/RTS stress)...")
    for _cycle in range(5):
        with serial.Serial(port, baud, timeout=0.5) as ser:
            for dtr, rts in (
                (False, False),
                (False, True),
                (False, False),
                (True, False),
                (False, True),
                (True, True),
                (False, False),
            ):
                ser.dtr = dtr
                ser.rts = rts
                time.sleep(0.03)
        time.sleep(0.08)

    with serial.Serial(port, baud, timeout=1.0) as ser:
        assert ser.is_open
    print("  PASS: Device survived 5 open/close cycles and all DTR/RTS reset sequences.")


def _read_usb_get_line_coding() -> tuple[int, int, int, int] | None:
    if usb is None:
        return None
    dev = (
        usb.core.find(idVendor=0x303A, idProduct=0x4001)
        or usb.core.find(idVendor=0x303A, idProduct=0x1001)
    )
    if dev is None:
        return None
    dev._ctx.managed_open()
    buf = array.array("B", [0] * 7)
    n = dev._ctx.backend.ctrl_transfer(dev._ctx.handle, 0xA1, 0x21, 0, 0, buf, 1000)
    if n != 7:
        raise RuntimeError(f"GET_LINE_CODING returned {n} bytes (expected 7)")
    return struct.unpack("<IBBB", bytes(buf[:7]))


def test_line_coding_sweep(port: str, final_baud: int) -> None:
    print(f"[2/3] Testing multi-baud & framing SET/GET_LINE_CODING sweep on {port}...")
    bauds = [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600, final_baud]
    checked_ep0 = False
    with serial.Serial(port, final_baud, timeout=0.2) as ser:
        for b in bauds:
            ser.baudrate = b
            time.sleep(0.12)
            lc = _read_usb_get_line_coding()
            if lc is not None:
                checked_ep0 = True
                rate, stop, par, bits = lc
                if (rate, stop, par, bits) != (b, 0, 0, 8):
                    raise RuntimeError(
                        f"GET_LINE_CODING mismatch at {b} 8N1: got {lc}"
                    )
        for bs, par, sb, exp in (
            (serial.EIGHTBITS, serial.PARITY_EVEN, serial.STOPBITS_ONE, (final_baud, 0, 2, 8)),
            (serial.EIGHTBITS, serial.PARITY_ODD, serial.STOPBITS_ONE, (final_baud, 0, 1, 8)),
            (serial.SEVENBITS, serial.PARITY_EVEN, serial.STOPBITS_TWO, (final_baud, 2, 2, 7)),
            (serial.EIGHTBITS, serial.PARITY_NONE, serial.STOPBITS_TWO, (final_baud, 2, 0, 8)),
            (serial.EIGHTBITS, serial.PARITY_NONE, serial.STOPBITS_ONE, (final_baud, 0, 0, 8)),
        ):
            ser.bytesize = bs
            ser.parity = par
            ser.stopbits = sb
            time.sleep(0.12)
            lc = _read_usb_get_line_coding()
            if lc is not None and lc != exp:
                raise RuntimeError(
                    f"GET_LINE_CODING framing mismatch: expected {exp}, got {lc}"
                )
    ep0_note = " (EP0 GET_LINE_CODING verified)" if checked_ep0 else ""
    print(f"  PASS: Swept 9600..921600 bps and 8E1/8O1/7E2/8N2/8N1 cleanly{ep0_note}.")


def read_nmea_lines(ser: serial.Serial, duration_s: float) -> list[str]:
    deadline = time.monotonic() + duration_s
    valid: list[str] = []
    buf = b""
    while time.monotonic() < deadline:
        chunk = ser.read(256)
        if chunk:
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                if verify_nmea_line(line):
                    valid.append(line.decode("ascii", errors="ignore").strip())
    return valid


def test_gnss_at6668(port: str, baud: int, test_baud_switch: bool) -> None:
    print(f"[3/3] Testing live UART against CASIC/AT6668 GNSS @ {baud} 8N1...")
    with serial.Serial(port, baud, timeout=0.1) as ser:
        ser.reset_input_buffer()
        lines = read_nmea_lines(ser, 2.2)
        print(f"  Received {len(lines)} valid checksummed NMEA sentences.")
        if lines:
            print(f"  Sample: {lines[0]}")
        if len(lines) < 2:
            raise RuntimeError(
                f"Expected >= 2 valid NMEA sentences at {baud} bps, got {len(lines)}"
            )

        query = make_nmea("PCAS06,0")
        ser.reset_input_buffer()
        ser.write(query)
        ser.flush()
        resp = read_nmea_lines(ser, 1.5)
        txt_lines = [l for l in resp if l.startswith("$GPTXT")]
        print(f"  Sent {query.decode().strip()} -> received {len(txt_lines)} $GPTXT lines.")
        for l in txt_lines[:4]:
            print(f"    {l}")
        if not txt_lines:
            raise RuntimeError("No $GPTXT response to $PCAS06,0 (TX path check failed!)")

        if test_baud_switch:
            print("  Testing transient mid-session GNSS baud switch (115200 -> 38400 -> 115200)...")
            ser.write(make_nmea("PCAS01,3"))
            ser.flush()
            time.sleep(0.15)
            ser.baudrate = 38400
            time.sleep(0.15)
            ser.reset_input_buffer()

            lines_38400 = read_nmea_lines(ser, 2.2)
            print(f"    @ 38400 bps: received {len(lines_38400)} valid NMEA sentences.")
            if len(lines_38400) < 2:
                ser.write(make_nmea("PCAS01,5"))
                ser.flush()
                time.sleep(0.15)
                ser.baudrate = 115200
                raise RuntimeError("GNSS did not stream valid NMEA after switching to 38400!")

            ser.write(make_nmea("PCAS01,5"))
            ser.flush()
            time.sleep(0.15)
            ser.baudrate = 115200
            time.sleep(0.15)
            ser.reset_input_buffer()

            lines_back = read_nmea_lines(ser, 2.2)
            print(f"    @ 115200 bps (restored): received {len(lines_back)} valid NMEA sentences.")
            if len(lines_back) < 2:
                raise RuntimeError("Failed to verify restored 115200 bps NMEA stream!")

    print("  PASS: Bidirectional CASIC GNSS UART bridge verified!")


def test_gnss_ublox(port: str, baud: int) -> None:
    print(f"[3/3] Testing live UART against u-blox GNSS (UBX-MON-VER) @ {baud} 8N1...")
    with serial.Serial(port, baud, timeout=0.1) as ser:
        ser.reset_input_buffer()
        # Poll UBX-MON-VER (class 0x0A, id 0x04, empty payload)
        poll = make_ubx(0x0A, 0x04)
        raw = b""
        mon_ver = None
        for _attempt in range(3):
            ser.write(poll)
            ser.flush()
            deadline = time.monotonic() + 1.2
            while time.monotonic() < deadline:
                chunk = ser.read(512)
                if chunk:
                    raw += chunk
                    for cls_id, msg_id, payload in extract_ubx_packets(raw):
                        if cls_id == 0x0A and msg_id == 0x04 and len(payload) >= 40:
                            mon_ver = payload
                            break
                if mon_ver is not None:
                    break
            if mon_ver is not None:
                break

        if mon_ver is None:
            raise RuntimeError(
                f"No UBX-MON-VER response at {baud} bps (received {len(raw)} bytes total)."
            )

        sw_ver = mon_ver[0:30].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        hw_ver = mon_ver[30:40].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        exts = []
        for off in range(40, len(mon_ver), 30):
            s = mon_ver[off : off + 30].split(b"\x00", 1)[0].decode("ascii", errors="replace")
            if s:
                exts.append(s)
        print(f"  UBX-MON-VER received ({len(mon_ver)} B):")
        print(f"    SW: {sw_ver}")
        print(f"    HW: {hw_ver}")
        for ext in exts:
            print(f"    EXT: {ext}")

        # Also inspect passive NMEA stream if enabled
        nmea = read_nmea_lines(ser, 1.6)
        print(f"  Received {len(nmea)} valid checksummed NMEA sentences.")
        if nmea:
            print(f"  Sample: {nmea[0]}")

    print("  PASS: Bidirectional u-blox GNSS UART bridge verified!")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Verify ESP32 Flashless UART Bridge over USB CDC."
    )
    parser.add_argument("--port", required=True, help="Serial port (e.g. /dev/cu.usbmodem1101)")
    parser.add_argument(
        "--baud",
        type=int,
        default=None,
        help="Target GNSS baud (default 38400 for --ubx, 115200 otherwise)",
    )
    parser.add_argument("--gnss", action="store_true", help="Run live CASIC/AT6668 GNSS RX/TX check")
    parser.add_argument(
        "--ubx",
        action="store_true",
        help="Run live u-blox M10 UBX-MON-VER RX/TX check (T-LoRa Pager / T-Deck Plus)",
    )
    parser.add_argument(
        "--gnss-baud-switch",
        action="store_true",
        help="Also test transient 115200->38400->115200 baud switch on AT6668 (requires --gnss)",
    )
    args = parser.parse_args()

    baud = args.baud if args.baud is not None else (38400 if args.ubx else 115200)

    test_reset_lockout(args.port, baud)
    test_line_coding_sweep(args.port, baud)
    if args.ubx:
        test_gnss_ublox(args.port, baud)
    elif args.gnss:
        test_gnss_at6668(args.port, baud, args.gnss_baud_switch)
    print("\nALL CHECKS PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
