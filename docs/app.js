import {
  ESP_USB_JTAG_FILTER,
  hex32,
  loadEspRamImage,
  parseAndValidateRamImage,
} from "./esp_ram_loader.js?v=0.3.0";
import {
  DEVICE_SPECS,
  applyStaticTranslations,
  detectInitialDevice,
  detectInitialLang,
  getBundle,
  saveDevice,
  saveLang,
} from "./i18n.js?v=0.3.0";

const HAS_SELECTOR_SUPPORTED =
  typeof CSS !== "undefined" && typeof CSS.supports === "function"
    ? CSS.supports("selector(:has(*))")
    : true;

const els = {
  compatAlert: document.getElementById("compat-alert"),
  deviceRadios: document.querySelectorAll('input[name="device"]'),
  fwName: document.getElementById("fw-name"),
  fwDetails: document.getElementById("fw-details"),
  previewC6l: document.getElementById("preview-c6l"),
  previewLcd: document.getElementById("preview-lcd"),
  previewLcdSub: document.getElementById("preview-lcd-sub"),
  previewLcdBaud: document.getElementById("preview-lcd-baud"),
  previewLcdTx: document.getElementById("preview-lcd-tx"),
  previewLcdRx: document.getElementById("preview-lcd-rx"),
  previewLcdFoot: document.getElementById("preview-lcd-foot"),
  deviceNote: document.getElementById("device-note"),
  loadBtn: document.getElementById("load-btn"),
  optAllPorts: document.getElementById("opt-all-ports"),
  optSkipReset: document.getElementById("opt-skip-reset"),
  customBin: document.getElementById("custom-bin"),
  resetBinBtn: document.getElementById("reset-bin-btn"),
  statusText: document.getElementById("status-text"),
  progressPct: document.getElementById("progress-pct"),
  progress: document.getElementById("load-progress"),
  errorAlert: document.getElementById("error-alert"),
  errorMsg: document.getElementById("error-msg"),
  successAlert: document.getElementById("success-alert"),
  successHeading: document.getElementById("success-heading"),
  successSteps: document.getElementById("success-steps"),
  summaryWiring: document.getElementById("summary-wiring"),
  wiringCaption: document.getElementById("wiring-caption"),
  wiringHead: document.getElementById("wiring-head"),
  wiringBody: document.getElementById("wiring-body"),
  wiringNote: document.getElementById("wiring-note"),
  summaryGuide: document.getElementById("summary-guide"),
  guideSteps: document.getElementById("guide-steps"),
  summaryTrouble: document.getElementById("summary-trouble"),
  troubleList: document.getElementById("trouble-list"),
  logDetails: document.getElementById("log-details"),
  logOutput: document.getElementById("log-output"),
  copyLogBtn: document.getElementById("copy-log-btn"),
  langButtons: document.querySelectorAll(".lang-switch__btn"),
};

let currentLang = detectInitialLang();
let currentDevice = detectInitialDevice();

/* Per-device cached bundled firmware: { [deviceId]: { manifest, buffer, info } } */
let manifestData = null;
const bundledCache = {};
let manifestFetchError = false;

let activeBuffer = null;
let activeInfo = null;
let activeCustomFileName = null;
let fwStatusKind = "loading"; /* loading | ready | file-protocol | fetch-error */
let statusState = { kind: "ready", percent: 0 };
let lastError = null;
let busy = false;
let logLines = [];
let copyResetTimer = null;

function t() {
  return getBundle(currentLang);
}

function devSpec() {
  return DEVICE_SPECS[currentDevice] || DEVICE_SPECS.c6l;
}

function devCopy() {
  return t().devices[currentDevice] || t().devices.c6l;
}

function timestamp() {
  const now = new Date();
  return now.toTimeString().slice(0, 8);
}

function appendLog(msg) {
  logLines.push(`[${timestamp()}] ${msg}`);
  els.logOutput.textContent = logLines.join("\n");
  els.logOutput.parentElement.scrollTop = els.logOutput.parentElement.scrollHeight;
}

function renderStatus() {
  const dyn = t().dynamic;
  const copy = devCopy();
  let text = copy.statusReady;
  switch (statusState.kind) {
    case "ready":
      text = copy.statusReady;
      break;
    case "custom-ready":
      text = dyn.statusCustomReady;
      break;
    case "restored":
      text = dyn.statusRestored;
      break;
    case "cancelled":
      text = dyn.statusCancelled;
      break;
    case "done":
      text = dyn.statusDone(copy.shortName);
      break;
    case "failed":
      text = dyn.statusFailed;
      break;
    case "stage":
      text = dyn.stageText(
        statusState.stage,
        statusState.chipName || devSpec().chipName,
        statusState.sentBytes,
        statusState.totalBytes
      );
      break;
  }

  els.statusText.textContent = text;
  if (statusState.percent === null) {
    els.progress.removeAttribute("value");
    els.progressPct.textContent = "…";
  } else {
    els.progress.value = statusState.percent;
    els.progressPct.textContent = `${statusState.percent}%`;
  }
}

function setStatusState(nextState) {
  statusState = nextState;
  renderStatus();
}

function renderDeviceContent() {
  const copy = devCopy();
  const spec = devSpec();

  for (const radio of els.deviceRadios) {
    const selected = radio.value === currentDevice;
    radio.checked = selected;
    if (!HAS_SELECTOR_SUPPORTED) {
      radio.closest(".device-card")?.classList.toggle("is-selected", selected);
    }
  }

  els.previewC6l.hidden = spec.displayKind !== "oled";
  els.previewLcd.hidden = spec.displayKind !== "lcd";
  if (spec.displayKind === "lcd" && spec.lcdPreview) {
    els.previewLcd.className = spec.lcdPreview.modifier
      ? `lcd-preview ${spec.lcdPreview.modifier}`
      : "lcd-preview";
    els.previewLcdSub.textContent = spec.lcdPreview.sub;
    els.previewLcdBaud.textContent = spec.lcdPreview.baud;
    els.previewLcdTx.textContent = spec.lcdPreview.tx;
    els.previewLcdRx.textContent = spec.lcdPreview.rx;
    els.previewLcdFoot.textContent = spec.lcdPreview.foot;
  }

  if (copy.noteHtml) {
    els.deviceNote.innerHTML = copy.noteHtml;
    els.deviceNote.hidden = false;
  } else {
    els.deviceNote.innerHTML = "";
    els.deviceNote.hidden = true;
  }

  els.loadBtn.textContent = copy.loadBtn;

  /* Success banner copy */
  els.successHeading.textContent = copy.successHeading;
  els.successSteps.innerHTML = copy.successSteps.map((s) => `<li>${s}</li>`).join("");

  /* Wiring table */
  els.summaryWiring.textContent = copy.summaryWiring;
  els.wiringCaption.textContent = copy.wiringCaption;
  els.wiringHead.innerHTML = copy.wiringHead
    .map((h) => `<th scope="col">${h}</th>`)
    .join("");
  els.wiringBody.innerHTML = copy.wiringRows
    .map(
      (row) =>
        `<tr><th scope="row">${row[0]}</th>` +
        row
          .slice(1)
          .map((cell) => `<td>${cell}</td>`)
          .join("") +
        `</tr>`
    )
    .join("");
  els.wiringNote.innerHTML = copy.wiringNote;

  /* Quick guide */
  els.summaryGuide.textContent = copy.summaryGuide;
  els.guideSteps.innerHTML = copy.guideSteps.map((s) => `<li>${s}</li>`).join("");

  /* Troubleshooting */
  els.summaryTrouble.textContent = copy.summaryTrouble;
  els.troubleList.innerHTML = copy.troubleItems.map((s) => `<li>${s}</li>`).join("");
}

function renderFirmwareMeta() {
  const dyn = t().dynamic;
  const spec = devSpec();
  const cached = bundledCache[currentDevice];

  if (fwStatusKind === "ready" && activeInfo) {
    const label = activeCustomFileName
      ? dyn.fwCustomLabel(activeCustomFileName)
      : `${cached.manifest.name} v${cached.manifest.version} (${cached.manifest.git_rev})`;
    const segSummary = activeInfo.segments
      .map((s) => `${hex32(s.addr)} (${(s.length / 1024).toFixed(1)} KB)`)
      .join(" + ");
    const shortHash = activeInfo.fileSha256 ? activeInfo.fileSha256.slice(0, 12) : "n/a";

    els.fwName.textContent = label;
    els.fwDetails.textContent = dyn.fwDetails(
      activeInfo.chipName,
      (activeInfo.fileSize / 1024).toFixed(1),
      segSummary,
      shortHash
    );
    els.resetBinBtn.hidden = !activeCustomFileName || !cached?.buffer;
    return;
  }

  if (fwStatusKind === "file-protocol") {
    els.fwName.textContent = dyn.fwFileProtocolTitle;
    els.fwDetails.textContent = dyn.fwFileProtocolDetails;
  } else if (fwStatusKind === "fetch-error") {
    els.fwName.textContent = dyn.fwFetchErrTitle;
    els.fwDetails.textContent = dyn.fwFetchErrDetails(spec.pioEnv);
  } else {
    els.fwName.textContent = dyn.fwLoadingTitle;
    els.fwDetails.textContent = dyn.fwLoadingDetails;
  }
  els.resetBinBtn.hidden = true;
}

function showCompatibilityStatus() {
  const html = t().html;
  if (!window.isSecureContext && location.protocol === "file:") {
    els.compatAlert.innerHTML = html.compatFileProtocol;
    els.compatAlert.hidden = false;
    return false;
  }
  if (!("serial" in navigator)) {
    els.compatAlert.innerHTML = html.compatNoWebSerial;
    els.compatAlert.hidden = false;
    return false;
  }
  els.compatAlert.hidden = true;
  return true;
}

function renderError() {
  if (!lastError) {
    els.errorAlert.hidden = true;
    return;
  }
  els.errorMsg.textContent = t().dynamic.formatError(lastError);
  els.errorAlert.hidden = false;
}

function updateButtonState() {
  const webSerialOk = "serial" in navigator && window.isSecureContext;
  els.loadBtn.disabled = busy || !webSerialOk || !activeBuffer;
  for (const radio of els.deviceRadios) {
    radio.disabled = busy;
  }
}

function setLanguage(lang, persist = false) {
  currentLang = lang;
  if (persist) {
    saveLang(lang);
  }
  if (copyResetTimer) {
    clearTimeout(copyResetTimer);
    copyResetTimer = null;
  }
  applyStaticTranslations(currentLang);
  showCompatibilityStatus();
  renderDeviceContent();
  renderFirmwareMeta();
  renderStatus();
  renderError();
}

async function applyImageBuffer(buffer, customFileName, prevalidatedInfo = null) {
  const targetDevice = currentDevice;
  const spec = devSpec();
  const info =
    prevalidatedInfo || (await parseAndValidateRamImage(buffer, { expectedChipId: spec.chipId }));
  if (currentDevice !== targetDevice) return;

  activeBuffer = buffer;
  activeInfo = info;
  activeCustomFileName = customFileName;
  fwStatusKind = "ready";
  lastError = null;

  renderFirmwareMeta();
  renderError();

  const shortHash = info.fileSha256 ? info.fileSha256.slice(0, 12) : "n/a";
  const cached = bundledCache[currentDevice];
  const logLabel = customFileName
    ? `custom:${customFileName}`
    : `${cached?.manifest?.name || spec.chipName} v${cached?.manifest?.version || ""} (${cached?.manifest?.git_rev || ""})`;
  appendLog(`Ready [${spec.chipName}]: ${logLabel} (${info.fileSize} B, sha256=${shortHash})`);
  updateButtonState();
}

async function ensureManifest() {
  if (manifestData) return manifestData;
  const resp = await fetch("firmware/manifest.json", { cache: "no-cache" });
  if (!resp.ok) {
    throw new Error(`HTTP ${resp.status} fetching firmware/manifest.json`);
  }
  manifestData = await resp.json();
  return manifestData;
}

async function loadBundledForCurrentDevice() {
  const targetDevice = currentDevice;
  const spec = DEVICE_SPECS[targetDevice];

  activeBuffer = null;
  activeInfo = null;
  activeCustomFileName = null;
  els.customBin.value = "";
  lastError = null;
  els.successAlert.hidden = true;
  renderError();

  if (location.protocol === "file:") {
    fwStatusKind = "file-protocol";
    renderFirmwareMeta();
    updateButtonState();
    return;
  }

  if (bundledCache[targetDevice]?.buffer) {
    await applyImageBuffer(bundledCache[targetDevice].buffer, null, bundledCache[targetDevice].info);
    if (currentDevice === targetDevice) {
      setStatusState({ kind: "ready", percent: 0 });
    }
    return;
  }

  fwStatusKind = "loading";
  renderFirmwareMeta();
  updateButtonState();

  try {
    const manifest = await ensureManifest();
    const entry = manifest.devices?.[targetDevice] || (targetDevice === "c6l" ? manifest : null);
    if (!entry || !entry.file) {
      throw new Error(`No manifest entry for device '${targetDevice}'`);
    }

    const binResp = await fetch(entry.file, { cache: "no-cache" });
    if (!binResp.ok) {
      throw new Error(`HTTP ${binResp.status} fetching ${entry.file}`);
    }
    const buffer = await binResp.arrayBuffer();
    const info = await parseAndValidateRamImage(buffer, { expectedChipId: spec.chipId });

    bundledCache[targetDevice] = { manifest: entry, buffer, info };

    if (currentDevice === targetDevice) {
      await applyImageBuffer(buffer, null, info);
      if (currentDevice === targetDevice) {
        setStatusState({ kind: "ready", percent: 0 });
      }
    }
  } catch (err) {
    manifestFetchError = true;
    if (currentDevice === targetDevice) {
      fwStatusKind = "fetch-error";
      renderFirmwareMeta();
      appendLog(`Bundled firmware fetch error (${targetDevice}): ${err.message}`);
      updateButtonState();
    }
  }
}

async function selectDevice(deviceId, persist = true) {
  if (busy || !(deviceId in DEVICE_SPECS)) return;
  currentDevice = deviceId;
  if (persist) {
    saveDevice(deviceId);
  }
  renderDeviceContent();
  setStatusState({ kind: "ready", percent: 0 });
  await loadBundledForCurrentDevice();
}

for (const radio of els.deviceRadios) {
  radio.addEventListener("change", () => {
    if (radio.checked && radio.value !== currentDevice) {
      selectDevice(radio.value, true);
    }
  });
}

for (const btn of els.langButtons) {
  btn.addEventListener("click", () => {
    const nextLang = btn.dataset.lang;
    if (nextLang && nextLang !== currentLang) {
      setLanguage(nextLang, true);
    }
  });
}

els.customBin.addEventListener("change", async () => {
  const file = els.customBin.files?.[0];
  if (!file) return;
  try {
    const buf = await file.arrayBuffer();
    await applyImageBuffer(buf, file.name);
    setStatusState({ kind: "custom-ready", percent: 0 });
  } catch (err) {
    lastError = err;
    renderError();
    els.successAlert.hidden = true;
    appendLog(`Rejected custom file ${file.name}: ${err.message}`);
    els.customBin.value = "";
  }
});

els.resetBinBtn.addEventListener("click", async () => {
  const cached = bundledCache[currentDevice];
  if (!cached?.buffer) return;
  els.customBin.value = "";
  await applyImageBuffer(cached.buffer, null, cached.info);
  setStatusState({ kind: "restored", percent: 0 });
});

els.copyLogBtn.addEventListener("click", async () => {
  try {
    await navigator.clipboard.writeText(logLines.join("\n"));
    els.copyLogBtn.textContent = t().dynamic.copiedBtn;
    if (copyResetTimer) clearTimeout(copyResetTimer);
    copyResetTimer = setTimeout(() => {
      els.copyLogBtn.textContent = t().text.copyLogBtn;
      copyResetTimer = null;
    }, 1400);
  } catch {
    appendLog("Clipboard copy not permitted by browser.");
  }
});

els.loadBtn.addEventListener("click", async () => {
  if (busy || !activeBuffer) return;

  lastError = null;
  renderError();
  els.successAlert.hidden = true;

  let port;
  try {
    const reqOpts = els.optAllPorts.checked ? {} : { filters: [ESP_USB_JTAG_FILTER] };
    port = await navigator.serial.requestPort(reqOpts);
  } catch (err) {
    if (err.name === "NotFoundError") {
      setStatusState({ kind: "cancelled", percent: 0 });
      return;
    }
    lastError = err;
    renderError();
    return;
  }

  const spec = devSpec();
  const cached = bundledCache[currentDevice];
  busy = true;
  updateButtonState();
  logLines = [];
  const logLabel = activeCustomFileName
    ? `custom:${activeCustomFileName}`
    : `${cached.manifest.name} v${cached.manifest.version} (${cached.manifest.git_rev})`;
  appendLog(`Starting ${spec.chipName} RAM load (${logLabel})…`);

  try {
    await loadEspRamImage(port, activeBuffer, {
      expectedChipId: spec.chipId,
      skipReset: els.optSkipReset.checked,
      onLog: appendLog,
      onProgress: ({ stage, chipName, sentBytes, totalBytes, percent }) =>
        setStatusState({ kind: "stage", stage, chipName, sentBytes, totalBytes, percent }),
    });

    setStatusState({ kind: "done", percent: 100 });
    els.successAlert.hidden = false;
  } catch (err) {
    setStatusState({ kind: "failed", percent: 0 });
    lastError = err;
    renderError();
    els.logDetails.open = true;
    appendLog(`ERROR: ${err.message}`);
  } finally {
    busy = false;
    updateButtonState();
  }
});

/* Initial render */
setLanguage(currentLang, false);
loadBundledForCurrentDevice();
void manifestFetchError;
