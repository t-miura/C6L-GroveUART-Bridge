/**
 * Zero-dependency WebSerial ESP32-C6 / ESP32-S3 ROM `load-ram` loader.
 *
 * Implements ONLY volatile RAM loading opcodes against the ESP ROM bootloader:
 *  - SYNC (0x08)
 *  - GET_SECURITY_INFO (0x14)
 *  - MEM_BEGIN (0x05), MEM_DATA (0x07), MEM_END (0x06)
 *  - On ESP32-S3 only: volatile RTC_CNTL WDT/SWD register disable (READ_REG 0x0A,
 *    WRITE_REG 0x09 strictly on RTC_CNTL_WDT* / SWD* addresses, matching esptool)
 *
 * Zero SPI flash, erase, or eFuse opcodes exist in this module.
 */

export const ESP_USB_JTAG_FILTER = Object.freeze({
  usbVendorId: 0x303a,
  usbProductId: 0x1001,
});

/* Backwards-compatible alias */
export const ESP32C6_USB_FILTER = ESP_USB_JTAG_FILTER;

export const ESP32C6_CHIP_ID = 13;
export const ESP32S3_CHIP_ID = 9;

export const CHIP_PROFILES = Object.freeze({
  [ESP32C6_CHIP_ID]: Object.freeze({
    chipId: ESP32C6_CHIP_ID,
    name: "ESP32-C6",
    disableWatchdogs: false,
    ramRanges: Object.freeze([
      [0x40800000, 0x40880000], /* Internal SRAM */
      [0x50000000, 0x50004000], /* LP RAM */
    ]),
    entryRanges: Object.freeze([
      [0x40800000, 0x40880000],
      [0x50000000, 0x50004000],
    ]),
  }),
  [ESP32S3_CHIP_ID]: Object.freeze({
    chipId: ESP32S3_CHIP_ID,
    name: "ESP32-S3",
    disableWatchdogs: true,
    ramRanges: Object.freeze([
      [0x3fc88000, 0x3fd00000], /* Internal DRAM */
      [0x40378000, 0x403e0000], /* Internal D/IRAM (above 32 KB SRAM0 ICache bank) */
      [0x50000000, 0x50002000], /* RTC Slow RAM */
      [0x600fe000, 0x60100000], /* RTC Fast RAM */
    ]),
    entryRanges: Object.freeze([
      [0x40378000, 0x403e0000],
      [0x600fe000, 0x60100000],
    ]),
  }),
});

const SLIP_END = 0xc0;
const SLIP_ESC = 0xdb;
const SLIP_ESC_END = 0xdc;
const SLIP_ESC_ESC = 0xdd;

const ESP_CHECKSUM_MAGIC = 0xef;

/* Strictly RAM-only ROM opcodes (plus volatile RTC WDT register ops for ESP32-S3) */
const OP_MEM_BEGIN = 0x05;
const OP_MEM_END = 0x06;
const OP_MEM_DATA = 0x07;
const OP_SYNC = 0x08;
const OP_WRITE_REG = 0x09;
const OP_READ_REG = 0x0a;
const OP_GET_SECURITY_INFO = 0x14;

/* ESP32-S3 volatile RTC_CNTL watchdog registers (matching esptool ESP32S3ROM) */
const S3_RTC_CNTL_WDTCONFIG0_REG = 0x60008098;
const S3_RTC_CNTL_WDTWPROTECT_REG = 0x600080b0;
const S3_RTC_CNTL_WDT_WKEY = 0x50d83aa1;
const S3_RTC_CNTL_SWD_CONF_REG = 0x600080b4;
const S3_RTC_CNTL_SWD_WPROTECT_REG = 0x600080b8;
const S3_RTC_CNTL_SWD_WKEY = 0x8f1d312a;
const S3_RTC_CNTL_SWD_AUTO_FEED_EN = 0x80000000;

/* 2048 B blocks balance fast Full-Speed USB throughput with smooth UI progress */
const RAM_BLOCK_SIZE = 0x0800;

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function makeLoaderError(code, message, details = {}) {
  const err = new Error(message);
  err.code = code;
  err.details = details;
  return err;
}

function inRanges(addr, length, ranges) {
  if (length < 0) return false;
  if (length === 0) return true;
  const end = addr + length;
  for (const [start, stop] of ranges) {
    if (addr >= start && end <= stop) return true;
  }
  return false;
}

export function getChipProfile(chipId) {
  return CHIP_PROFILES[chipId] || null;
}

export function isValidChipRamRange(chipId, addr, length) {
  const profile = getChipProfile(chipId);
  if (!profile) return false;
  return inRanges(addr, length, profile.ramRanges);
}

export function isValidEsp32C6RamRange(addr, length) {
  return isValidChipRamRange(ESP32C6_CHIP_ID, addr, length);
}

export function espChecksum(bytes, state = ESP_CHECKSUM_MAGIC) {
  let acc = state & 0xff;
  for (let i = 0; i < bytes.length; i++) {
    acc ^= bytes[i];
  }
  return acc & 0xff;
}

export function hex32(n) {
  return `0x${(n >>> 0).toString(16).padStart(8, "0")}`;
}

export function bytesToHex(bytes) {
  return Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
}

/**
 * Parse and strictly validate an ESP32-C6 or ESP32-S3 RAM-only firmware image (.bin).
 * Rejects any image containing non-RAM segments, invalid magic/chip ID,
 * mismatched expectedChipId, or bad XOR checksum / SHA-256 validation digest.
 *
 * @param {ArrayBuffer|Uint8Array} buffer
 * @param {object} [options]
 * @param {number|null} [options.expectedChipId=null] Enforce specific target chip_id (9 or 13)
 */
export async function parseAndValidateRamImage(buffer, options = {}) {
  const { expectedChipId = null } = options;
  const bytes = buffer instanceof Uint8Array ? buffer : new Uint8Array(buffer);
  if (bytes.length < 24) {
    throw makeLoaderError("IMAGE_TOO_SMALL", `Image too small (${bytes.length} bytes).`, {
      size: bytes.length,
    });
  }

  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const magic = bytes[0];
  const segCount = bytes[1];
  const entrypoint = view.getUint32(4, true);
  const chipId = view.getUint16(12, true);
  const hashAppended = bytes[23] === 1;

  if (magic !== 0xe9) {
    throw makeLoaderError(
      "INVALID_MAGIC",
      `Invalid ESP image magic 0x${magic.toString(16)} (expected 0xe9).`,
      { magic }
    );
  }

  const profile = getChipProfile(chipId);
  if (!profile) {
    throw makeLoaderError(
      "UNSUPPORTED_CHIP_ID",
      `Unsupported chip ID ${chipId} (supported: ESP32-C6=${ESP32C6_CHIP_ID}, ESP32-S3=${ESP32S3_CHIP_ID}).`,
      { chipId, expectedChipId }
    );
  }

  if (expectedChipId !== null && chipId !== expectedChipId) {
    const expProfile = getChipProfile(expectedChipId);
    const expName = expProfile ? expProfile.name : `chip_id=${expectedChipId}`;
    throw makeLoaderError(
      "IMAGE_CHIP_MISMATCH",
      `Image is built for ${profile.name} (chip_id=${chipId}), but selected device expects ${expName} (chip_id=${expectedChipId}).`,
      { chipId, chipName: profile.name, expectedChipId, expectedChipName: expName }
    );
  }

  if (segCount < 1 || segCount > 16) {
    throw makeLoaderError(
      "INVALID_SEGMENT_COUNT",
      `Invalid segment count ${segCount} (expected 1..16).`,
      { segCount }
    );
  }

  if (!inRanges(entrypoint, 4, profile.entryRanges)) {
    throw makeLoaderError(
      "ENTRYPOINT_OUT_OF_RAM",
      `Refusing image: entrypoint ${hex32(entrypoint)} is outside ${profile.name} executable internal RAM.`,
      { entrypoint: hex32(entrypoint), chipName: profile.name }
    );
  }

  let offset = 24;
  let calcChecksum = ESP_CHECKSUM_MAGIC;
  let totalPayloadBytes = 0;
  const segments = [];

  for (let i = 0; i < segCount; i++) {
    if (offset + 8 > bytes.length) {
      throw makeLoaderError("TRUNCATED_HEADER", `Truncated header for segment ${i}.`, { index: i });
    }
    const addr = view.getUint32(offset, true);
    const length = view.getUint32(offset + 4, true);
    offset += 8;

    if (offset + length > bytes.length) {
      throw makeLoaderError(
        "TRUNCATED_PAYLOAD",
        `Truncated payload for segment ${i} (${length} bytes).`,
        { index: i, length }
      );
    }
    if (!inRanges(addr, length, profile.ramRanges)) {
      throw makeLoaderError(
        "NON_RAM_SEGMENT",
        `Refusing non-RAM image: segment ${i} (${hex32(addr)}..${hex32(addr + length)}) is outside ${profile.name} internal RAM.`,
        { index: i, start: hex32(addr), end: hex32(addr + length), chipName: profile.name }
      );
    }

    const data = bytes.subarray(offset, offset + length);
    calcChecksum = espChecksum(data, calcChecksum);
    totalPayloadBytes += length;
    segments.push({ addr, length, data });
    offset += length;
  }

  /* Verify 16-byte aligned XOR checksum byte */
  const padLen = 15 - (offset % 16);
  const checksumOffset = offset + padLen;
  if (checksumOffset >= bytes.length) {
    throw makeLoaderError(
      "TRUNCATED_FOOTER",
      "Truncated image footer (missing XOR checksum byte)."
    );
  }
  const storedChecksum = bytes[checksumOffset];
  if (storedChecksum !== calcChecksum) {
    throw makeLoaderError(
      "CHECKSUM_MISMATCH",
      `Image XOR checksum mismatch: stored 0x${storedChecksum.toString(16)}, computed 0x${calcChecksum.toString(16)}.`,
      { stored: storedChecksum, computed: calcChecksum }
    );
  }

  /* Verify optional appended SHA-256 image digest when WebCrypto is available */
  let fileSha256 = null;
  if (globalThis.crypto?.subtle) {
    const fullDigest = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
    fileSha256 = bytesToHex(fullDigest);

    if (hashAppended) {
      const digestOffset = checksumOffset + 1;
      if (digestOffset + 32 > bytes.length) {
        throw makeLoaderError(
          "TRUNCATED_SHA256",
          "Truncated image footer (missing 32-byte SHA-256 digest)."
        );
      }
      const expected = bytes.subarray(digestOffset, digestOffset + 32);
      const computed = new Uint8Array(
        await crypto.subtle.digest("SHA-256", bytes.subarray(0, digestOffset))
      );
      for (let i = 0; i < 32; i++) {
        if (expected[i] !== computed[i]) {
          throw makeLoaderError("SHA256_MISMATCH", "Image SHA-256 validation digest mismatch.");
        }
      }
    }
  }

  return {
    chipId,
    chipName: profile.name,
    entrypoint,
    fileSize: bytes.length,
    totalPayloadBytes,
    checksum: storedChecksum,
    fileSha256,
    segments,
  };
}

export function slipEncode(payload) {
  let extra = 2;
  for (let i = 0; i < payload.length; i++) {
    if (payload[i] === SLIP_END || payload[i] === SLIP_ESC) extra++;
  }
  const out = new Uint8Array(payload.length + extra);
  let pos = 0;
  out[pos++] = SLIP_END;
  for (let i = 0; i < payload.length; i++) {
    const b = payload[i];
    if (b === SLIP_END) {
      out[pos++] = SLIP_ESC;
      out[pos++] = SLIP_ESC_END;
    } else if (b === SLIP_ESC) {
      out[pos++] = SLIP_ESC;
      out[pos++] = SLIP_ESC_ESC;
    } else {
      out[pos++] = b;
    }
  }
  out[pos++] = SLIP_END;
  return out;
}

export function buildRomCommandPacket(op, data = new Uint8Array(0), chk = 0) {
  const pkt = new Uint8Array(8 + data.length);
  const view = new DataView(pkt.buffer);
  pkt[0] = 0x00; /* Request direction */
  pkt[1] = op & 0xff;
  view.setUint16(2, data.length, true);
  view.setUint32(4, chk >>> 0, true);
  pkt.set(data, 8);
  return pkt;
}

/**
 * Persistent background SLIP frame reader for WebSerial.
 * Decouples per-frame timeouts from ReadableStreamDefaultReader locks so
 * timeouts never leak stream locks and port.close() always succeeds cleanly.
 */
class SlipTransport {
  constructor(port) {
    this.port = port;
    this.reader = null;
    this.writer = null;
    this.frames = [];
    this.waiter = null;
    this.pumpDone = null;
    this.closed = false;
    this.pumpError = null;
  }

  start() {
    this.writer = this.port.writable.getWriter();
    this.reader = this.port.readable.getReader();
    this.pumpDone = this._pump();
  }

  async _pump() {
    let inFrame = false;
    let escaping = false;
    let cur = [];

    try {
      while (!this.closed) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (!value) continue;

        for (let i = 0; i < value.length; i++) {
          const b = value[i];
          if (!inFrame) {
            if (b === SLIP_END) {
              inFrame = true;
              escaping = false;
              cur = [];
            }
            continue;
          }

          if (escaping) {
            escaping = false;
            if (b === SLIP_ESC_END) {
              cur.push(SLIP_END);
            } else if (b === SLIP_ESC_ESC) {
              cur.push(SLIP_ESC);
            } else {
              inFrame = false;
              cur = [];
            }
            continue;
          }

          if (b === SLIP_END) {
            if (cur.length > 0) {
              this._pushFrame(new Uint8Array(cur));
              cur = [];
            }
          } else if (b === SLIP_ESC) {
            escaping = true;
          } else {
            cur.push(b);
          }
        }
      }
    } catch (err) {
      if (!this.closed) {
        this.pumpError = err;
        if (this.waiter) {
          const { reject, timer } = this.waiter;
          clearTimeout(timer);
          this.waiter = null;
          reject(err);
        }
      }
    }
  }

  _pushFrame(frame) {
    if (this.waiter) {
      const { resolve, timer } = this.waiter;
      clearTimeout(timer);
      this.waiter = null;
      resolve(frame);
    } else {
      this.frames.push(frame);
    }
  }

  flushFrames() {
    this.frames.length = 0;
  }

  async writeFrame(payload) {
    const encoded = slipEncode(payload);
    await this.writer.write(encoded);
  }

  readFrame(timeoutMs) {
    if (this.frames.length > 0) {
      return Promise.resolve(this.frames.shift());
    }
    if (this.pumpError) {
      return Promise.reject(this.pumpError);
    }
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.waiter) {
          this.waiter = null;
          reject(
            makeLoaderError("ROM_TIMEOUT", `Timed out waiting for ROM response (${timeoutMs} ms).`, {
              timeoutMs,
            })
          );
        }
      }, timeoutMs);
      this.waiter = { resolve, reject, timer };
    });
  }

  async stop() {
    this.closed = true;
    if (this.waiter) {
      const { reject, timer } = this.waiter;
      clearTimeout(timer);
      this.waiter = null;
      reject(new Error("Transport closed"));
    }
    if (this.reader) {
      try {
        await this.reader.cancel();
      } catch {
        /* ignore cancel error */
      }
      try {
        await this.pumpDone;
      } catch {
        /* ignore pump exit error */
      }
      try {
        this.reader.releaseLock();
      } catch {
        /* ignore */
      }
      this.reader = null;
    }
    if (this.writer) {
      try {
        this.writer.releaseLock();
      } catch {
        /* ignore */
      }
      this.writer = null;
    }
  }
}

/**
 * ESP32-C6 / ESP32-S3 USB-Serial-JTAG bootloader reset sequence matching
 * esptool's USBJTAGSerialReset (including Windows usbser.sys flush quirk).
 */
async function usbJtagBootloaderReset(port) {
  await port.setSignals({ requestToSend: false, dataTerminalReady: false });
  await sleep(100);
  await port.setSignals({ dataTerminalReady: true, requestToSend: false });
  await sleep(100);
  await port.setSignals({ requestToSend: true });
  await port.setSignals({ dataTerminalReady: false });
  await port.setSignals({ requestToSend: true });
  await sleep(100);
  await port.setSignals({ dataTerminalReady: false, requestToSend: false });
  await sleep(120);
}

async function romCommand(transport, op, data = new Uint8Array(0), chk = 0, timeoutMs = 1500) {
  if (op !== null) {
    const pkt = buildRomCommandPacket(op, data, chk);
    await transport.writeFrame(pkt);
  }

  const deadline = performance.now() + timeoutMs;
  for (let tries = 0; tries < 64; tries++) {
    const remaining = Math.max(10, Math.ceil(deadline - performance.now()));
    const frame = await transport.readFrame(remaining);
    if (frame.length < 8) continue;

    const view = new DataView(frame.buffer, frame.byteOffset, frame.byteLength);
    const resp = frame[0];
    const opRet = frame[1];
    const lenRet = view.getUint16(2, true);
    const val = view.getUint32(4, true);

    if (resp !== 0x01) continue;
    const payload = frame.subarray(8, Math.min(frame.length, 8 + lenRet));
    if (op === null || opRet === op) {
      return { val, data: payload };
    }
  }
  throw new Error(`No matching ROM response for opcode 0x${op.toString(16)}.`);
}

async function romCheckCommand(transport, desc, op, data, chk = 0, respDataLen = 0, timeoutMs = 2000) {
  const { val, data: resp } = await romCommand(transport, op, data, chk, timeoutMs);
  if (resp.length < respDataLen + 2) {
    const code = resp.length >= 2 ? `0x${resp[0].toString(16)}/0x${resp[1].toString(16)}` : "short";
    throw new Error(`Failed to ${desc} (status ${code}).`);
  }
  const statusByte = resp[respDataLen];
  const errByte = resp[respDataLen + 1];
  if (statusByte !== 0) {
    throw makeLoaderError(
      "ROM_STATUS_ERROR",
      `Failed to ${desc}: ROM returned status=0x${statusByte.toString(16)}, err=0x${errByte.toString(16)}.`,
      { desc, statusByte, errByte }
    );
  }
  return respDataLen > 0 ? resp.subarray(0, respDataLen) : val;
}

async function romReadReg(transport, addr) {
  const payload = new Uint8Array(4);
  new DataView(payload.buffer).setUint32(0, addr >>> 0, true);
  return romCheckCommand(transport, `read reg ${hex32(addr)}`, OP_READ_REG, payload);
}

async function romWriteReg(transport, addr, value, mask = 0xffffffff, delayUs = 0) {
  const payload = new Uint8Array(16);
  const dv = new DataView(payload.buffer);
  dv.setUint32(0, addr >>> 0, true);
  dv.setUint32(4, value >>> 0, true);
  dv.setUint32(8, mask >>> 0, true);
  dv.setUint32(12, delayUs >>> 0, true);
  await romCheckCommand(transport, `write reg ${hex32(addr)}`, OP_WRITE_REG, payload);
}

/**
 * ESP32-S3 USB-Serial-JTAG ROM errata workaround (matches esptool ESP32S3ROM):
 * disable volatile RTC WDT and enable SWD auto-feed so neither resets the SoC
 * mid-transfer during load-ram.
 */
async function disableEsp32S3Watchdogs(transport) {
  await romWriteReg(transport, S3_RTC_CNTL_WDTWPROTECT_REG, S3_RTC_CNTL_WDT_WKEY);
  await romWriteReg(transport, S3_RTC_CNTL_WDTCONFIG0_REG, 0);
  await romWriteReg(transport, S3_RTC_CNTL_WDTWPROTECT_REG, 0);

  await romWriteReg(transport, S3_RTC_CNTL_SWD_WPROTECT_REG, S3_RTC_CNTL_SWD_WKEY);
  const swdConf = await romReadReg(transport, S3_RTC_CNTL_SWD_CONF_REG);
  await romWriteReg(
    transport,
    S3_RTC_CNTL_SWD_CONF_REG,
    (swdConf | S3_RTC_CNTL_SWD_AUTO_FEED_EN) >>> 0
  );
  await romWriteReg(transport, S3_RTC_CNTL_SWD_WPROTECT_REG, 0);
}

async function romSync(transport, attempts = 5) {
  const syncPayload = new Uint8Array(36);
  syncPayload[0] = 0x07;
  syncPayload[1] = 0x07;
  syncPayload[2] = 0x12;
  syncPayload[3] = 0x20;
  syncPayload.fill(0x55, 4);

  for (let i = 0; i < attempts; i++) {
    transport.flushFrames();
    try {
      await romCommand(transport, OP_SYNC, syncPayload, 0, 220);
      for (let j = 0; j < 7; j++) {
        try {
          await romCommand(transport, null, new Uint8Array(0), 0, 80);
        } catch {
          break;
        }
      }
      transport.flushFrames();
      return true;
    } catch {
      await sleep(50);
    }
  }
  return false;
}

/**
 * Load a validated ESP32-C6 or ESP32-S3 RAM-only image onto a WebSerial port and execute it.
 *
 * @param {SerialPort} port WebSerial port selected by user
 * @param {ArrayBuffer|Uint8Array} imageBuffer RAM-only firmware.bin
 * @param {object} [options]
 * @param {number|null} [options.expectedChipId=null] Expected chip_id (13=ESP32-C6, 9=ESP32-S3)
 * @param {boolean} [options.skipReset=false] Skip USB-JTAG auto-reset if already in ROM DL mode
 * @param {(msg: string) => void} [options.onLog]
 * @param {(p: {stage: string, chipName: string, sentBytes: number, totalBytes: number, percent: number | null}) => void} [options.onProgress]
 */
export async function loadEspRamImage(port, imageBuffer, options = {}) {
  const {
    expectedChipId = null,
    skipReset = false,
    onLog = () => {},
    onProgress = () => {},
  } = options;

  onProgress({
    stage: "validating",
    chipName: getChipProfile(expectedChipId)?.name || "ESP32",
    sentBytes: 0,
    totalBytes: 0,
    percent: null,
  });

  const image = await parseAndValidateRamImage(imageBuffer, { expectedChipId });
  const profile = getChipProfile(image.chipId);

  onLog(
    `Validated ${image.chipName} RAM image: ${image.fileSize} B, ${image.segments.length} segments ` +
      `(${image.totalPayloadBytes} B RAM), entry=${hex32(image.entrypoint)}`
  );

  onProgress({
    stage: "opening",
    chipName: image.chipName,
    sentBytes: 0,
    totalBytes: image.totalPayloadBytes,
    percent: null,
  });
  await port.open({ baudRate: 115200 });

  const transport = new SlipTransport(port);
  transport.start();

  try {
    /* 1. Try syncing immediately in case board is already in ROM download mode */
    onProgress({
      stage: "connecting",
      chipName: image.chipName,
      sentBytes: 0,
      totalBytes: image.totalPayloadBytes,
      percent: null,
    });
    let synced = await romSync(transport, 2);

    if (!synced && !skipReset) {
      for (let attempt = 1; attempt <= 2 && !synced; attempt++) {
        onLog(`Sending USB-Serial-JTAG bootloader reset (attempt ${attempt}/2)…`);
        await usbJtagBootloaderReset(port);
        transport.flushFrames();
        synced = await romSync(transport, 6);
      }
    } else if (!synced && skipReset) {
      synced = await romSync(transport, 6);
    }

    if (!synced) {
      throw makeLoaderError(
        "SYNC_FAILED",
        `Could not sync with ${image.chipName} ROM bootloader. ` +
          "If the bridge is already running (USB reset is disabled), press the physical RESET button once, " +
          "wait 1 second, and try again — or hold BOOT/G0 while resetting to enter download mode.",
        { chipName: image.chipName, chipId: image.chipId }
      );
    }
    onLog(`Synced with ${image.chipName} ROM bootloader.`);

    /* 2. Verify connected target silicon matches the validated image chip_id */
    const secInfo = await romCheckCommand(
      transport,
      "read chip security info",
      OP_GET_SECURITY_INFO,
      new Uint8Array(0),
      0,
      20,
      1500
    );
    const secView = new DataView(secInfo.buffer, secInfo.byteOffset, secInfo.byteLength);
    const detectedChipId = secView.getUint32(12, true);
    if (detectedChipId !== image.chipId) {
      const detectedProfile = getChipProfile(detectedChipId);
      throw makeLoaderError(
        "TARGET_CHIP_MISMATCH",
        `Refusing to load: connected chip is ${detectedProfile ? detectedProfile.name : `ID ${detectedChipId}`} ` +
          `(chip_id=${detectedChipId}), expected ${image.chipName} (chip_id=${image.chipId}).`,
        {
          detectedChipId,
          detectedChipName: detectedProfile?.name || null,
          expectedChipId: image.chipId,
          expectedChipName: image.chipName,
        }
      );
    }
    onLog(`Verified target silicon: ${image.chipName} (chip_id=${detectedChipId}).`);

    /* 2b. On ESP32-S3, disable volatile RTC WDT & auto-feed SWD over USJ */
    if (profile.disableWatchdogs) {
      await disableEsp32S3Watchdogs(transport);
      onLog("Disabled volatile ESP32-S3 RTC WDT & enabled SWD auto-feed.");
    }

    /* 3. Stream RAM segments via MEM_BEGIN / MEM_DATA */
    let sentBytes = 0;
    const t0 = performance.now();

    for (let s = 0; s < image.segments.length; s++) {
      const seg = image.segments[s];
      const numBlocks = Math.ceil(seg.length / RAM_BLOCK_SIZE);
      onLog(
        `Loading segment ${s + 1}/${image.segments.length}: ` +
          `${seg.length} B -> ${hex32(seg.addr)} (${numBlocks} blocks)`
      );

      const beginPayload = new Uint8Array(16);
      const beginView = new DataView(beginPayload.buffer);
      beginView.setUint32(0, seg.length, true);
      beginView.setUint32(4, numBlocks, true);
      beginView.setUint32(8, RAM_BLOCK_SIZE, true);
      beginView.setUint32(12, seg.addr, true);

      await romCheckCommand(transport, "start RAM segment (MEM_BEGIN)", OP_MEM_BEGIN, beginPayload);

      for (let seq = 0; seq < numBlocks; seq++) {
        const start = seq * RAM_BLOCK_SIZE;
        const end = Math.min(seg.length, start + RAM_BLOCK_SIZE);
        const chunk = seg.data.subarray(start, end);

        const dataPayload = new Uint8Array(16 + chunk.length);
        const dataView = new DataView(dataPayload.buffer);
        dataView.setUint32(0, chunk.length, true);
        dataView.setUint32(4, seq, true);
        dataView.setUint32(8, 0, true);
        dataView.setUint32(12, 0, true);
        dataPayload.set(chunk, 16);

        await romCheckCommand(
          transport,
          `write RAM block ${seq + 1}/${numBlocks}`,
          OP_MEM_DATA,
          dataPayload,
          espChecksum(chunk)
        );

        sentBytes += chunk.length;
        const percent = Math.min(100, Math.round((sentBytes / image.totalPayloadBytes) * 100));
        onProgress({
          stage: "transferring",
          chipName: image.chipName,
          sentBytes,
          totalBytes: image.totalPayloadBytes,
          percent,
        });
      }
    }

    const elapsedSec = Math.max(0.01, (performance.now() - t0) / 1000);
    onLog(
      `Loaded ${image.totalPayloadBytes} B into ${image.chipName} RAM in ${elapsedSec.toFixed(2)} s ` +
        `(${(image.totalPayloadBytes / 1024 / elapsedSec).toFixed(1)} KB/s).`
    );

    /* 4. Jump to RAM entrypoint via MEM_END (no_entry=0 -> execute!) */
    onProgress({
      stage: "starting",
      chipName: image.chipName,
      sentBytes: image.totalPayloadBytes,
      totalBytes: image.totalPayloadBytes,
      percent: 100,
    });

    const endPayload = new Uint8Array(8);
    const endView = new DataView(endPayload.buffer);
    endView.setUint32(0, 0, true); /* 0 = execute entrypoint */
    endView.setUint32(4, image.entrypoint, true);

    try {
      await romCheckCommand(transport, "execute RAM image (MEM_END)", OP_MEM_END, endPayload, 0, 0, 250);
    } catch {
      /* Expected: firmware starts executing in RAM immediately and silences/switches USB. */
    }
    onLog(`Executed entrypoint ${hex32(image.entrypoint)}.`);

    /* Margin for early CORE init / USB handoff before releasing WebSerial */
    await sleep(120);
    return image;
  } finally {
    await transport.stop();
    try {
      await port.close();
      onLog("Released serial port cleanly — ready for GnssToolKit3 or any serial app.");
    } catch {
      /* Port may already be detached (normal on ESP32-S3 USB-OTG re-enumeration) */
      onLog("Serial port detached cleanly.");
    }
  }
}

/* Backwards-compatible wrapper for ESP32-C6 callers */
export function loadEsp32C6RamImage(port, imageBuffer, options = {}) {
  return loadEspRamImage(port, imageBuffer, { ...options, expectedChipId: ESP32C6_CHIP_ID });
}
