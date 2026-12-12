import {
  ESP32C6_USB_FILTER,
  hex32,
  loadEsp32C6RamImage,
  parseAndValidateRamImage,
} from "./esp32c6_ram_loader.js";
import {
  applyStaticTranslations,
  detectInitialLang,
  getBundle,
  saveLang,
} from "./i18n.js";

const els = {
  compatAlert: document.getElementById("compat-alert"),
  fwName: document.getElementById("fw-name"),
  fwDetails: document.getElementById("fw-details"),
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
  logDetails: document.getElementById("log-details"),
  logOutput: document.getElementById("log-output"),
  copyLogBtn: document.getElementById("copy-log-btn"),
  langButtons: document.querySelectorAll(".lang-switch__btn"),
};

let currentLang = detectInitialLang();
let bundledBuffer = null;
let bundledManifest = null;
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
  let text = dyn.statusReady;
  switch (statusState.kind) {
    case "ready":
      text = dyn.statusReady;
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
      text = dyn.statusDone;
      break;
    case "failed":
      text = dyn.statusFailed;
      break;
    case "stage":
      text = dyn.stageText(statusState.stage, statusState.sentBytes, statusState.totalBytes);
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

function renderFirmwareMeta() {
  const dyn = t().dynamic;
  if (fwStatusKind === "ready" && activeInfo) {
    const label = activeCustomFileName
      ? dyn.fwCustomLabel(activeCustomFileName)
      : `${bundledManifest.name} v${bundledManifest.version} (${bundledManifest.git_rev})`;
    const segSummary = activeInfo.segments
      .map((s) => `${hex32(s.addr)} (${(s.length / 1024).toFixed(1)} KB)`)
      .join(" + ");
    const shortHash = activeInfo.fileSha256 ? activeInfo.fileSha256.slice(0, 12) : "n/a";

    els.fwName.textContent = label;
    els.fwDetails.textContent = dyn.fwDetails(
      (activeInfo.fileSize / 1024).toFixed(1),
      segSummary,
      shortHash
    );
    els.resetBinBtn.hidden = !activeCustomFileName || !bundledBuffer;
    return;
  }

  if (fwStatusKind === "file-protocol") {
    els.fwName.textContent = dyn.fwFileProtocolTitle;
    els.fwDetails.textContent = dyn.fwFileProtocolDetails;
  } else if (fwStatusKind === "fetch-error") {
    els.fwName.textContent = dyn.fwFetchErrTitle;
    els.fwDetails.textContent = dyn.fwFetchErrDetails;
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
  renderFirmwareMeta();
  renderStatus();
  renderError();
}

async function applyImageBuffer(buffer, customFileName) {
  const info = await parseAndValidateRamImage(buffer);
  activeBuffer = buffer;
  activeInfo = info;
  activeCustomFileName = customFileName;
  fwStatusKind = "ready";
  lastError = null;

  renderFirmwareMeta();
  renderError();

  const shortHash = info.fileSha256 ? info.fileSha256.slice(0, 12) : "n/a";
  const logLabel = customFileName
    ? `custom:${customFileName}`
    : `${bundledManifest.name} v${bundledManifest.version} (${bundledManifest.git_rev})`;
  appendLog(`Ready: ${logLabel} (${info.fileSize} B, sha256=${shortHash})`);
  updateButtonState();
}

async function loadBundledFirmware() {
  if (location.protocol === "file:") {
    fwStatusKind = "file-protocol";
    renderFirmwareMeta();
    updateButtonState();
    return;
  }

  try {
    const manifestResp = await fetch("firmware/manifest.json", { cache: "no-cache" });
    if (!manifestResp.ok) {
      throw new Error(`HTTP ${manifestResp.status} fetching firmware/manifest.json`);
    }
    bundledManifest = await manifestResp.json();

    const binResp = await fetch(bundledManifest.file, { cache: "no-cache" });
    if (!binResp.ok) {
      throw new Error(`HTTP ${binResp.status} fetching ${bundledManifest.file}`);
    }
    bundledBuffer = await binResp.arrayBuffer();

    await applyImageBuffer(bundledBuffer, null);
  } catch (err) {
    fwStatusKind = "fetch-error";
    renderFirmwareMeta();
    appendLog(`Bundled firmware fetch error: ${err.message}`);
    updateButtonState();
  }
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
  if (!bundledBuffer || !bundledManifest) return;
  els.customBin.value = "";
  await applyImageBuffer(bundledBuffer, null);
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
    const reqOpts = els.optAllPorts.checked ? {} : { filters: [ESP32C6_USB_FILTER] };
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

  busy = true;
  updateButtonState();
  logLines = [];
  const logLabel = activeCustomFileName
    ? `custom:${activeCustomFileName}`
    : `${bundledManifest.name} v${bundledManifest.version} (${bundledManifest.git_rev})`;
  appendLog(`Starting RAM load (${logLabel})…`);

  try {
    await loadEsp32C6RamImage(port, activeBuffer, {
      skipReset: els.optSkipReset.checked,
      onLog: appendLog,
      onProgress: ({ stage, sentBytes, totalBytes, percent }) =>
        setStatusState({ kind: "stage", stage, sentBytes, totalBytes, percent }),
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

setLanguage(currentLang, false);
loadBundledFirmware();
