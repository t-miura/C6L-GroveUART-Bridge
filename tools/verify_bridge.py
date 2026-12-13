#!/usr/bin/env python3
"""Host-side verification suite for C6L-GroveUART-Bridge.

Tests:
  1. USB-reset lockout (repeated open/close + ESP32-C6 DTR/RTS reset sequences)
  2. Multi-baud & framing SET_LINE_CODING transitions (9600..921600, 8N1/8E1/8O1/7E1)
  3. Live Grove UART traffic against an attached GNSS module (e.g. Unit GPS v1.1 AT6668),
     including valid NMEA checksum verification, bidirectional $PCAS06,0 version query,
     and optional transient mid-session baud switch (115200 -> 38400 -> 115200).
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
    for cycle in range(5):
        with serial.Serial(port, baud, timeout=0.5) as ser:
            # Exercise all DTR/RTS transitions, including ESP32-C6's hardware
            # chip-reset sequence (DTR=0, RTS=1 -> DTR=0, RTS=0) and
            # download-boot sequence (DTR=1, RTS=0 -> DTR=0, RTS=1).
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

    # Confirm the port is still alive immediately without re-enumeration delay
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


def test_line_coding_sweep(port: str) -> None:
    print(f"[2/3] Testing multi-baud & framing SET/GET_LINE_CODING sweep on {port}...")
    bauds = [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600, 115200]
    checked_ep0 = False
    with serial.Serial(port, 115200, timeout=0.2) as ser:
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
            (serial.EIGHTBITS, serial.PARITY_EVEN, serial.STOPBITS_ONE, (115200, 0, 2, 8)),
            (serial.EIGHTBITS, serial.PARITY_ODD, serial.STOPBITS_ONE, (115200, 0, 1, 8)),
            (serial.SEVENBITS, serial.PARITY_EVEN, serial.STOPBITS_TWO, (115200, 2, 2, 7)),
            (serial.EIGHTBITS, serial.PARITY_NONE, serial.STOPBITS_TWO, (115200, 2, 0, 8)),
            (serial.EIGHTBITS, serial.PARITY_NONE, serial.STOPBITS_ONE, (115200, 0, 0, 8)),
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
    print(f"[3/3] Testing live Grove UART against GNSS module @ {baud} 8N1...")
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

        # Send read-only CASIC product/firmware query: $PCAS06,0*1B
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
            # $PCAS01,3 = 38400 bps (RAM-only on AT6668, not saved to flash)
            ser.write(make_nmea("PCAS01,3"))
            ser.flush()
            time.sleep(0.15)
            ser.baudrate = 38400
            time.sleep(0.15)
            ser.reset_input_buffer()

            lines_38400 = read_nmea_lines(ser, 2.2)
            print(f"    @ 38400 bps: received {len(lines_38400)} valid NMEA sentences.")
            if len(lines_38400) < 2:
                # Attempt recovery back to 115200 before raising
                ser.write(make_nmea("PCAS01,5"))
                ser.flush()
                time.sleep(0.15)
                ser.baudrate = 115200
                raise RuntimeError("GNSS did not stream valid NMEA after switching to 38400!")

            # Switch back to 115200 ($PCAS01,5)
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

    print("  PASS: Bidirectional GNSS UART bridge verified!")


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify C6L-GroveUART-Bridge over USB CDC.")
    parser.add_argument("--port", required=True, help="Serial port (e.g. /dev/cu.usbmodem1101)")
    parser.add_argument("--baud", type=int, default=115200, help="Target GNSS baud (default 115200)")
    parser.add_argument("--gnss", action="store_true", help="Run live AT6668 GNSS RX/TX check")
    parser.add_argument(
        "--gnss-baud-switch",
        action="store_true",
        help="Also test transient 115200->38400->115200 baud switch on AT6668 (requires --gnss)",
    )
    args = parser.parse_args()

    test_reset_lockout(args.port, args.baud)
    test_line_coding_sweep(args.port)
    if args.gnss:
        test_gnss_at6668(args.port, args.baud, args.gnss_baud_switch)
    print("\nALL CHECKS PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
