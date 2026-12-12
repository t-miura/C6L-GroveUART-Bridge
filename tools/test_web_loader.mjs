#!/usr/bin/env node
/**
 * Unit & mock-ROM protocol tests for docs/esp32c6_ram_loader.js.
 * Verifies:
 *  1. Real bundled RAM binary passes validation (chip_id=13, 100% SRAM, XOR + SHA-256).
 *  2. Flash-mapped binary (.pio/build/c6l_flash/firmware.bin) is strictly rejected.
 *  3. Corrupted RAM binary is rejected by checksum / SHA-256 verification.
 *  4. Full end-to-end WebSerial mock-ROM load_ram reconstructs every SRAM segment
 *     bit-for-bit, verifies MEM_END entrypoint, checks wrong-chip rejection, and
 *     closes the serial port cleanly.
 */

import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

import {
  ESP32C6_CHIP_ID,
  espChecksum,
  loadEsp32C6RamImage,
  parseAndValidateRamImage,
  slipEncode,
} from "../docs/esp32c6_ram_loader.js";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, "..");

function makeRomReply(op, val = 0, payload = new Uint8Array(0), status = 0, err = 0) {
  const data = new Uint8Array(payload.length + 4);
  data.set(payload, 0);
  data[payload.length] = status;
  data[payload.length + 1] = err;
  const frame = new Uint8Array(8 + data.length);
  const view = new DataView(frame.buffer);
  frame[0] = 0x01;
  frame[1] = op;
  view.setUint16(2, data.length, true);
  view.setUint32(4, val, true);
  frame.set(data, 8);
  return slipEncode(frame);
}

function createMockRomPort({ chipId = ESP32C6_CHIP_ID, needReset = true } = {}) {
  let controller = null;
  let inDownloadMode = !needReset;
  const signalHistory = [];
  let opened = false;
  let closed = false;
  let curSeg = null;
  const loadedSegments = [];
  let executedEntry = null;
  const seenOpcodes = [];

  const readable = new ReadableStream({
    start(c) {
      controller = c;
    },
  });

  function decodeSlipFrames(chunk, state) {
    const out = [];
    for (const b of chunk) {
      if (!state.inFrame) {
        if (b === 0xc0) {
          state.inFrame = true;
          state.esc = false;
          state.buf = [];
        }
        continue;
      }
      if (state.esc) {
        state.esc = false;
        state.buf.push(b === 0xdc ? 0xc0 : 0xdb);
        continue;
      }
      if (b === 0xc0) {
        if (state.buf.length > 0) {
          out.push(new Uint8Array(state.buf));
          state.buf = [];
        }
      } else if (b === 0xdb) {
        state.esc = true;
      } else {
        state.buf.push(b);
      }
    }
    return out;
  }

  const slipState = { inFrame: false, esc: false, buf: [] };

  const writable = new WritableStream({
    write(chunk) {
      for (const frame of decodeSlipFrames(chunk, slipState)) {
        assert.equal(frame[0], 0x00, "Host command direction must be 0x00");
        const view = new DataView(frame.buffer, frame.byteOffset, frame.byteLength);
        const op = frame[1];
        const len = view.getUint16(2, true);
        const chk = view.getUint32(4, true);
        const data = frame.subarray(8, 8 + len);
        seenOpcodes.push(op);

        if (!inDownloadMode) {
          continue; /* Running app ignores ROM SLIP commands until reset */
        }

        if (op === 0x08) {
          /* ROM replies 8 times to SYNC */
          for (let i = 0; i < 8; i++) {
            controller.enqueue(makeRomReply(0x08, 0x07071220));
          }
        } else if (op === 0x14) {
          const sec = new Uint8Array(20);
          new DataView(sec.buffer).setUint32(12, chipId, true);
          controller.enqueue(makeRomReply(0x14, 0, sec));
        } else if (op === 0x05) {
          const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
          curSeg = {
            size: dv.getUint32(0, true),
            blocks: dv.getUint32(4, true),
            blockSize: dv.getUint32(8, true),
            addr: dv.getUint32(12, true),
            chunks: [],
            expectedSeq: 0,
          };
          controller.enqueue(makeRomReply(0x05, 0));
        } else if (op === 0x07) {
          const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
          const dataLen = dv.getUint32(0, true);
          const seq = dv.getUint32(4, true);
          const payload = data.subarray(16, 16 + dataLen);
          assert.equal(seq, curSeg.expectedSeq++, "MEM_DATA sequence must increment");
          assert.equal(chk, espChecksum(payload), "MEM_DATA checksum must match ROM formula");
          curSeg.chunks.push(new Uint8Array(payload));
          if (curSeg.expectedSeq === curSeg.blocks) {
            const full = new Uint8Array(curSeg.size);
            let off = 0;
            for (const c of curSeg.chunks) {
              full.set(c, off);
              off += c.length;
            }
            assert.equal(off, curSeg.size);
            loadedSegments.push({ addr: curSeg.addr, data: full });
          }
          controller.enqueue(makeRomReply(0x07, 0));
        } else if (op === 0x06) {
          const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
          assert.equal(dv.getUint32(0, true), 0, "MEM_END execute flag must be 0");
          executedEntry = dv.getUint32(4, true);
          controller.enqueue(makeRomReply(0x06, 0));
        } else {
          throw new Error(`Unexpected non-RAM opcode 0x${op.toString(16)}`);
        }
      }
    },
  });

  return {
    readable,
    writable,
    async open() {
      opened = true;
    },
    async close() {
      closed = true;
    },
    async setSignals(sig) {
      signalHistory.push(sig);
      /* Detect USB-JTAG reset sequence entering ROM download mode */
      if (sig.requestToSend === false && sig.dataTerminalReady === false && signalHistory.length >= 4) {
        inDownloadMode = true;
      }
    },
    get state() {
      return { opened, closed, signalHistory, loadedSegments, executedEntry, seenOpcodes };
    },
  };
}

async function main() {
  /* 1. Validate real bundled RAM image */
  const ramBinPath = path.join(ROOT, "docs", "firmware", "c6l-grove-uart-bridge-ram.bin");
  const ramBytes = new Uint8Array(fs.readFileSync(ramBinPath));
  const parsed = await parseAndValidateRamImage(ramBytes);
  assert.equal(parsed.chipId, ESP32C6_CHIP_ID);
  assert.ok(parsed.segments.length >= 1, "Expected at least 1 SRAM segment");
  assert.ok(parsed.fileSha256 && parsed.fileSha256.length === 64);
  console.log(`[PASS] Bundled RAM image valid (${ramBytes.length} B, entry=0x${parsed.entrypoint.toString(16)})`);

  /* 2. Reject flash-mapped binary */
  const flashBinPath = path.join(ROOT, ".pio", "build", "c6l_flash", "firmware.bin");
  if (fs.existsSync(flashBinPath)) {
    const flashBytes = new Uint8Array(fs.readFileSync(flashBinPath));
    await assert.rejects(
      () => parseAndValidateRamImage(flashBytes),
      /non-RAM|outside ESP32-C6 internal RAM/i,
      "Flash-mapped firmware.bin MUST be rejected"
    );
    console.log("[PASS] Flash-mapped c6l_flash/firmware.bin properly rejected.");
  }

  /* 3. Reject corrupted RAM image */
  const corrupted = new Uint8Array(ramBytes);
  corrupted[100] ^= 0x01;
  await assert.rejects(
    () => parseAndValidateRamImage(corrupted),
    /checksum|digest/i,
    "Corrupted image MUST be rejected"
  );
  console.log("[PASS] Bit-flipped RAM image rejected by checksum/SHA-256.");

  /* 4. End-to-end mock ESP32-C6 ROM load-ram test */
  const mockPort = createMockRomPort({ chipId: ESP32C6_CHIP_ID, needReset: true });
  let lastPercent = -1;
  await loadEsp32C6RamImage(mockPort, ramBytes, {
    onProgress: ({ percent }) => {
      if (percent !== null) lastPercent = percent;
    },
  });

  const st = mockPort.state;
  assert.equal(st.opened, true);
  assert.equal(st.closed, true, "Port MUST be closed after load-ram");
  assert.equal(lastPercent, 100);
  assert.equal(st.executedEntry, parsed.entrypoint);
  assert.equal(st.loadedSegments.length, parsed.segments.length);
  for (let i = 0; i < parsed.segments.length; i++) {
    assert.equal(st.loadedSegments[i].addr, parsed.segments[i].addr);
    assert.deepEqual(st.loadedSegments[i].data, parsed.segments[i].data);
  }
  const allowedOps = new Set([0x05, 0x06, 0x07, 0x08, 0x14]);
  for (const op of st.seenOpcodes) {
    assert.ok(allowedOps.has(op), `Disallowed opcode 0x${op.toString(16)} transmitted!`);
  }
  console.log(
    `[PASS] End-to-end mock ESP32-C6 ROM load-ram transferred ${parsed.totalPayloadBytes} B bit-for-bit and closed port.`
  );

  /* 5. Reject wrong target chip (e.g. ESP32-S3 chip_id=9) */
  const wrongChipPort = createMockRomPort({ chipId: 9, needReset: false });
  await assert.rejects(
    () => loadEsp32C6RamImage(wrongChipPort, ramBytes, { skipReset: true }),
    /expected 13 \(ESP32-C6\)/i
  );
  assert.equal(wrongChipPort.state.closed, true, "Port MUST close even on chip mismatch");
  console.log("[PASS] Non-ESP32-C6 target rejected cleanly with port closed.");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
