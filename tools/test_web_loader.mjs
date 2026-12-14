#!/usr/bin/env node
/**
 * Unit & mock-ROM protocol tests for docs/esp_ram_loader.js (ESP32-C6 & ESP32-S3).
 *
 * Verifies:
 *  1. docs/firmware/manifest.json matches both bundled RAM binaries (size, SHA-256,
 *     chip_id, entrypoint, and every segment address/length).
 *  2. Both bundled RAM binaries pass validation (ESP32-C6 chip_id=13, ESP32-S3 chip_id=9).
 *  3. Cross-chip image mismatches, flash-mapped firmware.bin, ESP32-S3 ICache-bank
 *     segments (0x40370000..0x40377FFF), and bit-flipped images are strictly rejected.
 *  4. Full end-to-end mock-ROM loadEspRamImage() for ESP32-C6 uses ONLY RAM opcodes
 *     (0x05/0x06/0x07/0x08/0x14), reconstructs every segment bit-for-bit, jumps to
 *     entrypoint, and closes the port cleanly.
 *  5. Full end-to-end mock-ROM loadEspRamImage() for ESP32-S3 disables volatile RTC WDT
 *     and enables SWD auto-feed (preserving other SWD_CONF bits) on ONLY the 4 allowed
 *     RTC_CNTL registers, reconstructs every segment bit-for-bit, and tolerates USB
 *     detach on MEM_END / port.close() during USB-OTG re-enumeration.
 *  6. Live target chip mismatch (C6 image on S3 ROM, S3 image on C6 ROM) is rejected
 *     cleanly with the port closed.
 */

import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

import {
  ESP32C6_CHIP_ID,
  ESP32S3_CHIP_ID,
  espChecksum,
  hex32,
  loadEsp32C6RamImage,
  loadEspRamImage,
  parseAndValidateRamImage,
  slipEncode,
} from "../docs/esp_ram_loader.js";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, "..");

const ALLOWED_S3_WDT_REGS = new Set([
  0x60008098, /* RTC_CNTL_WDTCONFIG0_REG */
  0x600080b0, /* RTC_CNTL_WDTWPROTECT_REG */
  0x600080b4, /* RTC_CNTL_SWD_CONF_REG */
  0x600080b8, /* RTC_CNTL_SWD_WPROTECT_REG */
]);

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
  view.setUint32(4, val >>> 0, true);
  frame.set(data, 8);
  return slipEncode(frame);
}

function createMockRomPort({
  chipId = ESP32C6_CHIP_ID,
  needReset = true,
  detachOnMemEnd = false,
} = {}) {
  let controller = null;
  let inDownloadMode = !needReset;
  const signalHistory = [];
  let opened = false;
  let closed = false;
  let curSeg = null;
  const loadedSegments = [];
  let executedEntry = null;
  const seenOpcodes = [];
  const regOps = [];
  const regs = new Map([
    [0x600080b4, 0x04b00000], /* Realistic non-zero initial SWD_CONF */
  ]);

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
          for (let i = 0; i < 8; i++) {
            controller.enqueue(makeRomReply(0x08, 0x07071220));
          }
        } else if (op === 0x14) {
          const sec = new Uint8Array(20);
          new DataView(sec.buffer).setUint32(12, chipId, true);
          controller.enqueue(makeRomReply(0x14, 0, sec));
        } else if (op === 0x0a) {
          const addr = new DataView(data.buffer, data.byteOffset, data.byteLength).getUint32(0, true);
          const val = regs.get(addr) ?? 0;
          regOps.push({ op: "READ", addr, val });
          controller.enqueue(makeRomReply(0x0a, val));
        } else if (op === 0x09) {
          const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
          const addr = dv.getUint32(0, true);
          const val = dv.getUint32(4, true);
          const mask = dv.getUint32(8, true);
          const prev = regs.get(addr) ?? 0;
          const next = ((prev & ~mask) | (val & mask)) >>> 0;
          regs.set(addr, next);
          regOps.push({ op: "WRITE", addr, val, mask, next });
          controller.enqueue(makeRomReply(0x09, 0));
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
          if (!detachOnMemEnd) {
            controller.enqueue(makeRomReply(0x06, 0));
          }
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
      if (detachOnMemEnd && executedEntry !== null) {
        throw new Error("The device has been lost.");
      }
    },
    async setSignals(sig) {
      signalHistory.push(sig);
      if (sig.requestToSend === false && sig.dataTerminalReady === false && signalHistory.length >= 4) {
        inDownloadMode = true;
      }
    },
    get state() {
      return { opened, closed, signalHistory, loadedSegments, executedEntry, seenOpcodes, regOps, regs };
    },
  };
}

/** Build a synthetic minimal ESP image to test boundary validation rules. */
function buildSyntheticEspImage({ chipId, entrypoint, segAddr, segLen = 16 }) {
  const segData = new Uint8Array(segLen).fill(0x42);
  const bodyLen = 24 + 8 + segLen;
  const padLen = 15 - (bodyLen % 16);
  const totalLen = bodyLen + padLen + 1;
  const img = new Uint8Array(totalLen);
  const dv = new DataView(img.buffer);
  img[0] = 0xe9;
  img[1] = 1;
  dv.setUint32(4, entrypoint >>> 0, true);
  dv.setUint16(12, chipId, true);
  img[23] = 0; /* no trailing SHA-256 */
  dv.setUint32(24, segAddr >>> 0, true);
  dv.setUint32(28, segLen >>> 0, true);
  img.set(segData, 32);
  img[totalLen - 1] = espChecksum(segData);
  return img;
}

async function main() {
  /* 1. Validate docs/firmware/manifest.json and all 4 bundled RAM binaries */
  const manifestPath = path.join(ROOT, "docs", "firmware", "manifest.json");
  const manifest = JSON.parse(fs.readFileSync(manifestPath, "utf8"));
  const expectedDevices = [
    ["c6l", ESP32C6_CHIP_ID],
    ["cardputer_adv", ESP32S3_CHIP_ID],
    ["tlora_pager", ESP32S3_CHIP_ID],
    ["t_deck_plus", ESP32S3_CHIP_ID],
  ];
  for (const [key] of expectedDevices) {
    assert.ok(manifest.devices?.[key], `manifest.devices.${key} must exist`);
  }

  const parsedByDevice = {};
  const bytesByDevice = {};

  for (const [key, expectedChipId] of expectedDevices) {
    const entry = manifest.devices[key];
    assert.equal(entry.chip_id, expectedChipId);
    const binPath = path.join(ROOT, "docs", entry.file);
    const binBytes = new Uint8Array(fs.readFileSync(binPath));
    const parsed = await parseAndValidateRamImage(binBytes, { expectedChipId });

    assert.equal(binBytes.length, entry.size, `${key} file size must match manifest`);
    assert.equal(parsed.fileSha256, entry.sha256, `${key} SHA-256 must match manifest`);
    assert.equal(hex32(parsed.entrypoint), entry.entrypoint, `${key} entrypoint must match manifest`);
    assert.equal(parsed.segments.length, entry.segments.length, `${key} segment count must match manifest`);
    for (let i = 0; i < parsed.segments.length; i++) {
      assert.equal(hex32(parsed.segments[i].addr), entry.segments[i].addr);
      assert.equal(parsed.segments[i].length, entry.segments[i].size);
    }

    parsedByDevice[key] = parsed;
    bytesByDevice[key] = binBytes;
    console.log(
      `[PASS] Bundled ${key} (${parsed.chipName}) RAM image & manifest match ` +
        `(${binBytes.length} B, entry=${hex32(parsed.entrypoint)}, segments=${parsed.segments.length})`
    );
  }

  /* 2. Reject cross-chip expectedChipId mismatches */
  await assert.rejects(
    () => parseAndValidateRamImage(bytesByDevice.c6l, { expectedChipId: ESP32S3_CHIP_ID }),
    (err) => err.code === "IMAGE_CHIP_MISMATCH"
  );
  for (const s3Key of ["cardputer_adv", "tlora_pager", "t_deck_plus"]) {
    await assert.rejects(
      () => parseAndValidateRamImage(bytesByDevice[s3Key], { expectedChipId: ESP32C6_CHIP_ID }),
      (err) => err.code === "IMAGE_CHIP_MISMATCH"
    );
  }
  console.log("[PASS] Cross-chip image mismatches strictly rejected.");

  /* 3. Reject flash-mapped binary */
  const flashBinPath = path.join(ROOT, ".pio", "build", "c6l_flash", "firmware.bin");
  if (fs.existsSync(flashBinPath)) {
    const flashBytes = new Uint8Array(fs.readFileSync(flashBinPath));
    await assert.rejects(
      () => parseAndValidateRamImage(flashBytes),
      (err) => err.code === "NON_RAM_SEGMENT" || err.code === "ENTRYPOINT_OUT_OF_RAM",
      "Flash-mapped firmware.bin MUST be rejected"
    );
    console.log("[PASS] Flash-mapped c6l_flash/firmware.bin properly rejected.");
  }

  /* 4. Reject ESP32-S3 segment inside 32 KB SRAM0 ICache bank (0x40370000..0x40377FFF) */
  const badS3IcacheSeg = buildSyntheticEspImage({
    chipId: ESP32S3_CHIP_ID,
    entrypoint: 0x40378100,
    segAddr: 0x40374000,
  });
  await assert.rejects(
    () => parseAndValidateRamImage(badS3IcacheSeg, { expectedChipId: ESP32S3_CHIP_ID }),
    (err) => err.code === "NON_RAM_SEGMENT"
  );
  const badS3IcacheEntry = buildSyntheticEspImage({
    chipId: ESP32S3_CHIP_ID,
    entrypoint: 0x40374000,
    segAddr: 0x40378000,
  });
  await assert.rejects(
    () => parseAndValidateRamImage(badS3IcacheEntry, { expectedChipId: ESP32S3_CHIP_ID }),
    (err) => err.code === "ENTRYPOINT_OUT_OF_RAM"
  );
  console.log("[PASS] ESP32-S3 32 KB SRAM0 ICache bank addresses properly rejected.");

  /* 5. Reject corrupted RAM images (all bundled devices) */
  for (const [key] of expectedDevices) {
    const corrupted = new Uint8Array(bytesByDevice[key]);
    corrupted[100] ^= 0x01;
    await assert.rejects(
      () => parseAndValidateRamImage(corrupted),
      (err) => err.code === "CHECKSUM_MISMATCH" || err.code === "SHA256_MISMATCH"
    );
  }
  console.log("[PASS] Bit-flipped RAM images rejected by checksum/SHA-256 for all 4 boards.");

  /* 6. End-to-end mock ESP32-C6 ROM load-ram test (backwards-compatible wrapper too) */
  const c6Port = createMockRomPort({ chipId: ESP32C6_CHIP_ID, needReset: true });
  let c6Percent = -1;
  await loadEsp32C6RamImage(c6Port, bytesByDevice.c6l, {
    onProgress: ({ percent }) => {
      if (percent !== null) c6Percent = percent;
    },
  });
  const c6State = c6Port.state;
  const c6Parsed = parsedByDevice.c6l;
  assert.equal(c6State.opened, true);
  assert.equal(c6State.closed, true, "ESP32-C6 port MUST be closed after load-ram");
  assert.equal(c6Percent, 100);
  assert.equal(c6State.executedEntry, c6Parsed.entrypoint);
  assert.equal(c6State.loadedSegments.length, c6Parsed.segments.length);
  for (let i = 0; i < c6Parsed.segments.length; i++) {
    assert.equal(c6State.loadedSegments[i].addr, c6Parsed.segments[i].addr);
    assert.deepEqual(c6State.loadedSegments[i].data, c6Parsed.segments[i].data);
  }
  const c6AllowedOps = new Set([0x05, 0x06, 0x07, 0x08, 0x14]);
  for (const op of c6State.seenOpcodes) {
    assert.ok(c6AllowedOps.has(op), `Disallowed C6 opcode 0x${op.toString(16)} transmitted!`);
  }
  assert.equal(c6State.regOps.length, 0, "ESP32-C6 must not emit register ops");
  console.log(
    `[PASS] End-to-end mock ESP32-C6 ROM load-ram transferred ${c6Parsed.totalPayloadBytes} B bit-for-bit.`
  );

  /* 7. End-to-end mock ESP32-S3 ROM load-ram test across all 3 S3 boards
   *    (WDT disable + USB-OTG detach on MEM_END) */
  for (const s3Key of ["cardputer_adv", "tlora_pager", "t_deck_plus"]) {
    const s3Port = createMockRomPort({
      chipId: ESP32S3_CHIP_ID,
      needReset: true,
      detachOnMemEnd: true,
    });
    let s3Percent = -1;
    await loadEspRamImage(s3Port, bytesByDevice[s3Key], {
      expectedChipId: ESP32S3_CHIP_ID,
      onProgress: ({ percent }) => {
        if (percent !== null) s3Percent = percent;
      },
    });
    const s3State = s3Port.state;
    const s3Parsed = parsedByDevice[s3Key];
    assert.equal(s3State.opened, true);
    assert.equal(s3State.closed, true, `${s3Key} port close MUST be attempted even when detached`);
    assert.equal(s3Percent, 100);
    assert.equal(s3State.executedEntry, s3Parsed.entrypoint);
    assert.equal(s3State.loadedSegments.length, s3Parsed.segments.length);
    for (let i = 0; i < s3Parsed.segments.length; i++) {
      assert.equal(s3State.loadedSegments[i].addr, s3Parsed.segments[i].addr);
      assert.deepEqual(s3State.loadedSegments[i].data, s3Parsed.segments[i].data);
    }
    const s3AllowedOps = new Set([0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x14]);
    for (const op of s3State.seenOpcodes) {
      assert.ok(s3AllowedOps.has(op), `Disallowed S3 opcode 0x${op.toString(16)} transmitted!`);
    }
    assert.ok(s3State.regOps.length > 0, `${s3Key} must disable volatile RTC WDT / SWD`);
    for (const rop of s3State.regOps) {
      assert.ok(
        ALLOWED_S3_WDT_REGS.has(rop.addr),
        `Unexpected register access at ${hex32(rop.addr)}`
      );
    }
    assert.equal(s3State.regs.get(0x60008098), 0, "RTC WDTCONFIG0 must be cleared");
    assert.equal(s3State.regs.get(0x600080b0), 0, "RTC WDTWPROTECT must be re-locked");
    assert.equal(
      s3State.regs.get(0x600080b4),
      0x84b00000,
      "SWD_AUTO_FEED_EN must be OR'd without clobbering existing SWD_CONF bits"
    );
    assert.equal(s3State.regs.get(0x600080b8), 0, "SWD_WPROTECT must be re-locked");
    console.log(
      `[PASS] End-to-end mock ESP32-S3 (${s3Key}) ROM load-ram disabled WDT/SWD, transferred ` +
        `${s3Parsed.totalPayloadBytes} B bit-for-bit, and handled USB-OTG detach cleanly.`
    );
  }

  /* 8. Reject live target silicon mismatch in both directions */
  const s3WithC6Img = createMockRomPort({ chipId: ESP32S3_CHIP_ID, needReset: false });
  await assert.rejects(
    () => loadEspRamImage(s3WithC6Img, bytesByDevice.c6l, { expectedChipId: ESP32C6_CHIP_ID, skipReset: true }),
    (err) => err.code === "TARGET_CHIP_MISMATCH"
  );
  assert.equal(s3WithC6Img.state.closed, true, "Port MUST close on C6-on-S3 mismatch");

  const c6WithS3Img = createMockRomPort({ chipId: ESP32C6_CHIP_ID, needReset: false });
  await assert.rejects(
    () =>
      loadEspRamImage(c6WithS3Img, bytesByDevice.cardputer_adv, {
        expectedChipId: ESP32S3_CHIP_ID,
        skipReset: true,
      }),
    (err) => err.code === "TARGET_CHIP_MISMATCH"
  );
  assert.equal(c6WithS3Img.state.closed, true, "Port MUST close on S3-on-C6 mismatch");
  console.log("[PASS] Live silicon mismatches (C6↔S3) rejected cleanly with port closed.");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
