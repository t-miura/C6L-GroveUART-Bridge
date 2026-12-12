/**
 * Localization dictionary & helpers for C6L-GroveUART-Bridge Web RAM Loader.
 * Default language: Japanese ("ja"), with live toggle to English ("en").
 */

const STORAGE_KEY = "c6l-bridge-lang";

export const SUPPORTED_LANGS = Object.freeze(["ja", "en"]);
export const DEFAULT_LANG = "ja";

export const TRANSLATIONS = {
  ja: {
    meta: {
      title: "C6L-GroveUART-Bridge — Web RAM ローダー",
      description:
        "M5Stack Unit C6L (ESP32-C6) を Flash・eFuse 無改変で RAM 起動の USB-UART ブリッジに変える WebSerial ローダー。Unit GPS v1.1 (AT6668) や GnssToolKit3 の更新に最適。",
    },
    text: {
      h1: "Grove UART ブリッジ — Web RAM ローダー",
      subtitle:
        "M5Stack Unit C6L を一時的にマルチボーレート対応の USB-UART 変換器として動作させます。Flash や eFuse を一切書き換えずに、Chrome / Edge からそのまま Grove 機器（Unit GPS v1.1 / AT6668 + GnssToolKit3 など）の更新や設定が行えます。",
      badgeSram: "100% SRAM 動作",
      badgeNoFlash: "Flash・eFuse 無改変",
      badgeNoReset: "USB リセット無効化",
      badgeBaud: "マルチボーレート (300–4M bps)",
      loaderHeading: "ブリッジを RAM に読み込む",
      loadBtn: "接続して RAM にブリッジを起動",
      optAllPorts: "すべてのシリアルポートを表示（フィルタ解除）",
      optSkipReset: "自動リセットをスキップ（すでにダウンロードモードの場合）",
      resetBinBtn: "同梱イメージに戻す",
      progressLabel: "読み込み進捗",
      errorHeading: "読み込みに失敗しました",
      successHeading: "ブリッジが RAM 上で起動しました — COM ポートを解放済みです",
      accordionAriaLabel: "リファレンスとトラブルシューティング",
      summaryWiring: "Grove PORT.A / PORT.X 配線表（G4 / G5）",
      wiringCaption: "M5Stack Unit C6L (SKU: U202) HY2.0-4P Grove ピン割り当て",
      thWire: "配線色",
      thPin: "Unit C6L ピン",
      thRole: "ブリッジ側の役割",
      thGps: "Unit GPS v1.1 (AT6668)",
      wireBlack: "黒",
      roleGnd: "グラウンド",
      wireRed: "赤",
      role5v: "5V 電源",
      wireYellow: "黄",
      roleTx: "UART1 TX（ホスト → Grove）",
      wireWhite: "白",
      roleRx: "UART1 RX（Grove → ホスト）",
      summaryGuide: "Windows + GnssToolKit3 (AT6668) クイックガイド",
      summaryTrouble: "トラブルシューティング・手動ダウンロードモード",
      summaryLog: "詳細転送ログ",
      logLabel:
        "ROM ローダーイベント（RAM 専用コマンドのみ使用: SYNC, GET_SECURITY_INFO, MEM_BEGIN/DATA/END）",
      copyLogBtn: "ログをコピー",
      footer:
        "C6L-GroveUART-Bridge · ESP32-C6 純粋 SRAM ローダー · 外部依存ゼロ · Flash・eFuse への書き込みは一切行いません。",
    },
    html: {
      customBinLabel: "ローカルの <code>.bin</code> ファイルで上書き（任意）:",
      successStep1:
        "Unit C6L の OLED に <code>RAM 8N1</code> と <code>115200</code> が表示されていることを確認してください。",
      successStep2:
        "<strong>GnssToolKit3</strong>（または任意のシリアルツール）を開き、<strong>同じ COM ポート</strong>・<code>115200 8N1</code> で接続してください。ファームウェア更新中のボーレート変更は自動追従し、Windows でポートを開閉しても C6L は<strong>リセットされません</strong>。",
      successStep3:
        "作業が終わったら、本体の物理 <strong>RESET</strong> ボタンを押す（または USB-C を抜き差しする）だけで、手つかずの Flash 内ファームウェア（Meshtastic など）に戻ります。",
      wiringNote:
        "<code>GPIO 6</code> は内蔵 0.66 インチ OLED の SPI CS に接続されており、Grove ポートには出ていません。前面ユーザーボタン（<code>PI4IO P0</code>）は OLED 画面のオン／オフ切り替え専用です（焼き付き防止のため低輝度で動作し、通信中の切り替えは自動的に遅延されます）。",
      guideStep1:
        "GNSS モジュール（M5Stack Unit GPS v1.1 など）を Unit C6L の Grove ポートに接続し、Unit C6L を USB-C で PC に接続します。",
      guideStep2:
        "C6L の COM ポートを使用中のシリアルモニターや Meshtastic アプリがあれば閉じます。",
      guideStep3:
        "<strong>接続して RAM にブリッジを起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
      guideStep4:
        "約 2 秒待ち、緑色の完了バナーが表示され、OLED に <code>RAM 8N1</code> / <code>115200</code> が出たら準備完了です。",
      guideStep5:
        "<strong>GnssToolKit3</strong> を起動し、同じ COM ポート・<code>115200</code> bps で接続して、ファームウェア更新（<code>.ubf</code>）や各種設定を実行します。",
      guideStep6:
        "完了後は、本体の物理 <strong>RESET</strong> ボタンを押すか USB-C を抜き差しすると、元の Flash ファームウェアが起動します。",
      troubleRunning:
        "<strong>すでにブリッジが動作中の場合：</strong> ブリッジ動作中は USB（DTR/RTS）経由のリセットを意図的に無効化しているため、再度ロードボタンを押しても自動リセットできません。本体の物理 <strong>RESET</strong> ボタンを 1 回押して通常の Flash ファームウェアへ戻し、1 秒待ってからもう一度実行してください。",
      troubleBoot:
        "<strong>自動リセットに失敗する場合：</strong> Unit C6L 側面の <strong>BOOT</strong> ボタンを押しながら USB-C を接続（または BOOT を押しながら RESET を短押し）し、<em>自動リセットをスキップ</em> にチェックを入れてから実行してください。",
      troubleBusy:
        "<strong>Windows でポートを開けない場合：</strong> 同じ COM ポートを使用している GnssToolKit3・Arduino IDE・Tera Term・PuTTY、または他の WebSerial タブを閉じてください。",
      compatFileProtocol:
        "<h2>WebSerial にはローカルサーバーまたは HTTPS が必要です</h2>" +
        "<p>ブラウザは <code>file://</code> ページでは WebSerial API を無効化します。" +
        "<code>docs/</code> を GitHub Pages（HTTPS）で公開するか、ローカルで " +
        "<code>python -m http.server 8000 --directory docs</code> を実行し、" +
        "Chrome または Edge で <code>http://localhost:8000</code> を開いてください。</p>",
      compatNoWebSerial:
        "<h2>WebSerial 対応ブラウザが必要です</h2>" +
        "<p>このブラウザは WebSerial API に対応していません。デスクトップ版の " +
        "<strong>Google Chrome</strong> または <strong>Microsoft Edge</strong> で開くか、" +
        "CLI から <code>esptool --chip esp32c6 --no-stub load-ram firmware.bin</code> で読み込んでください。</p>",
    },
    dynamic: {
      fwLoadingTitle: "同梱 RAM イメージを読み込み中…",
      fwLoadingDetails: "firmware/manifest.json を確認中…",
      fwFileProtocolTitle: "file:// では同梱イメージを自動取得できません",
      fwFileProtocolDetails:
        "docs/ を HTTPS または localhost 経由で開くか、下からローカルの .bin を選択してください。",
      fwFetchErrTitle: "同梱 RAM イメージを読み込めませんでした",
      fwFetchErrDetails: "下からローカルの .pio/build/c6l_ram/firmware.bin を選択してください。",
      fwCustomLabel: (name) => `ローカルファイル: ${name}`,
      fwDetails: (kb, segSummary, shortHash) =>
        `ESP32-C6 · ${kb} KB · 100% SRAM [${segSummary}] · sha256:${shortHash}`,
      statusReady: "準備完了。Unit C6L を USB-C で接続し、上のボタンをクリックしてください。",
      statusCustomReady: "ローカル RAM イメージの検証が完了しました。",
      statusRestored: "同梱 RAM イメージに戻しました。",
      statusCancelled: "ポート選択がキャンセルされました。",
      statusDone: "完了しました！ブリッジが RAM 上で起動し、COM ポートを解放しました。",
      statusFailed: "読み込みに失敗しました — 下の詳細を確認してください。",
      copiedBtn: "コピーしました",
      stageText(stage, sentBytes, totalBytes) {
        switch (stage) {
          case "validating":
            return "RAM 専用ファームウェアイメージを検証中…";
          case "opening":
            return "シリアルポートを開いています…";
          case "connecting":
            return "ESP32-C6 ROM ブートローダーへ接続中…";
          case "transferring":
            return `ESP32-C6 SRAM へ転送中 (${(sentBytes / 1024).toFixed(1)} / ${(totalBytes / 1024).toFixed(1)} KB)…`;
          case "starting":
            return "RAM 上でブリッジを起動し、COM ポートを解放しています…";
          default:
            return "処理中…";
        }
      },
      formatError(err) {
        const d = err?.details || {};
        switch (err?.code) {
          case "IMAGE_TOO_SMALL":
            return `ファイルサイズが小さすぎます（${d.size} バイト）。正しい ESP32-C6 RAM バイナリを選択してください。`;
          case "INVALID_MAGIC":
            return `ESP イメージのマジックバイトが不正です（0x${(d.magic ?? 0).toString(16)}、期待値 0xe9）。`;
          case "UNSUPPORTED_CHIP_ID":
            return `非対応のチップ ID（${d.chipId}）です。ESP32-C6（ID: ${d.expectedChipId}）用イメージのみ読み込み可能です。`;
          case "INVALID_SEGMENT_COUNT":
            return `セグメント数が不正です（${d.segCount}）。`;
          case "ENTRYPOINT_OUT_OF_RAM":
            return `安全のため拒否しました：エントリポイント（${d.entrypoint}）が ESP32-C6 内蔵 RAM 範囲外です。`;
          case "TRUNCATED_HEADER":
          case "TRUNCATED_PAYLOAD":
          case "TRUNCATED_FOOTER":
          case "TRUNCATED_SHA256":
            return `ファームウェアファイルが途中で途切れています（破損している可能性があります）。`;
          case "NON_RAM_SEGMENT":
            return `安全のため拒否しました：Flash 向けイメージは読み込めません（セグメント ${d.index}: ${d.start}..${d.end} は内蔵 RAM 範囲外です）。c6l_ram 用バイナリを選択してください。`;
          case "CHECKSUM_MISMATCH":
            return `イメージの XOR チェックサムが一致しません（記録値 0x${(d.stored ?? 0).toString(16)} / 計算値 0x${(d.computed ?? 0).toString(16)}）。`;
          case "SHA256_MISMATCH":
            return "イメージの SHA-256 検証ダイジェストが一致しません。ファイルが破損しています。";
          case "SYNC_FAILED":
            return (
              "ESP32-C6 ROM ブートローダーと同期できませんでした。" +
              "すでにブリッジが動作中の場合は USB リセットが意図的に無効化されているため、" +
              "本体の物理 RESET ボタンを 1 回押して 1 秒待ってから再試行してください。" +
              "それでも失敗する場合は、側面の BOOT ボタンを押しながら USB を接続し「自動リセットをスキップ」を有効にしてお試しください。"
            );
          case "TARGET_CHIP_MISMATCH":
            return `安全のため中止しました：接続先のチップ ID は ${d.detectedChipId} です（ESP32-C6 = ${d.expectedChipId} のみ対応）。`;
          case "ROM_TIMEOUT":
            return `ROM ブートローダーからの応答がタイムアウトしました（${d.timeoutMs} ms）。USB ケーブルや接続状態を確認してください。`;
          case "ROM_STATUS_ERROR":
            return `ROM ブートローダーがエラーを返しました（status=0x${(d.statusByte ?? 0).toString(16)}, err=0x${(d.errByte ?? 0).toString(16)}）。`;
          default:
            if (err?.name === "NetworkError" || err?.name === "InvalidStateError") {
              return `シリアルポートを開けませんでした（他のアプリが使用中の可能性があります）。GnssToolKit3 やシリアルモニターを閉じてから再試行してください。（${err.message}）`;
            }
            return err?.message || "不明なエラーが発生しました。";
        }
      },
    },
  },

  en: {
    meta: {
      title: "C6L-GroveUART-Bridge — Web RAM Loader",
      description:
        "Zero-dependency WebSerial RAM loader for M5Stack Unit C6L (ESP32-C6): run a multi-baud USB-UART Grove bridge in SRAM with zero flash or eFuse writes.",
    },
    text: {
      h1: "Grove UART Bridge — RAM Web Loader",
      subtitle:
        "Temporarily turn your Unit C6L into a multi-baud USB-UART converter for Grove devices (such as Unit GPS v1.1 / AT6668 with GnssToolKit3) — straight from Chrome or Edge, with zero command-line tools and zero writes to flash or eFuses.",
      badgeSram: "Runs 100% in SRAM",
      badgeNoFlash: "Zero Flash / eFuse Writes",
      badgeNoReset: "USB-Reset Locked Out",
      badgeBaud: "Multi-Baud (300–4M bps)",
      loaderHeading: "Load Bridge into RAM",
      loadBtn: "Connect & Load Bridge into RAM",
      optAllPorts: "Show all serial ports (unfiltered)",
      optSkipReset: "Skip auto-reset (already in download mode)",
      resetBinBtn: "Use bundled image",
      progressLabel: "Load progress",
      errorHeading: "Load failed",
      successHeading: "Bridge is running in RAM — COM port released",
      accordionAriaLabel: "Reference and troubleshooting",
      summaryWiring: "Grove PORT.A / PORT.X Wiring (G4 & G5)",
      wiringCaption: "M5Stack Unit C6L (SKU: U202) HY2.0-4P Grove pin mapping",
      thWire: "Wire",
      thPin: "Unit C6L Pin",
      thRole: "Bridge Role",
      thGps: "Unit GPS v1.1 (AT6668)",
      wireBlack: "Black",
      roleGnd: "Ground",
      wireRed: "Red",
      role5v: "5V Power",
      wireYellow: "Yellow",
      roleTx: "UART1 TX (Host → Grove)",
      wireWhite: "White",
      roleRx: "UART1 RX (Grove → Host)",
      summaryGuide: "Windows + GnssToolKit3 (AT6668) Quick Guide",
      summaryTrouble: "Troubleshooting & Manual Download Mode",
      summaryLog: "Technical Transfer Log",
      logLabel:
        "ROM loader events (RAM-only opcodes: SYNC, GET_SECURITY_INFO, MEM_BEGIN/DATA/END)",
      copyLogBtn: "Copy log",
      footer:
        "C6L-GroveUART-Bridge · Pure ESP32-C6 SRAM loader · Zero external dependencies · Flash & eFuse are never touched.",
    },
    html: {
      customBinLabel: "Optional local <code>.bin</code> override:",
      successStep1:
        "Confirm your Unit C6L OLED shows <code>RAM 8N1</code> and <code>115200</code>.",
      successStep2:
        "Open <strong>GnssToolKit3</strong> (or any serial tool) on the <strong>same COM port</strong> at <code>115200 8N1</code>. Baud switches during firmware updates work automatically, and closing/reopening the port on Windows will <strong>not</strong> reset the C6L.",
      successStep3:
        "When finished, press the physical <strong>RESET</strong> button (or unplug/replug USB-C) to boot straight back into your untouched flash firmware (e.g. Meshtastic).",
      wiringNote:
        "<code>GPIO 6</code> is wired internally to the 0.66&quot; OLED Chip Select and is not on the Grove port. The front User Button (<code>PI4IO P0</code>) toggles the OLED display on/off (low burn-in-safe brightness; screen changes defer automatically during active serial bursts and never reset the device).",
      guideStep1:
        "Plug your GNSS module (e.g. M5Stack Unit GPS v1.1) into the Unit C6L's Grove port, then connect Unit C6L to your PC via USB-C.",
      guideStep2:
        "Close any serial monitor or Meshtastic app currently holding the C6L's COM port.",
      guideStep3:
        "Click <strong>Connect &amp; Load Bridge into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
      guideStep4:
        "Wait ~2 seconds until the green banner appears and the OLED shows <code>RAM 8N1</code> / <code>115200</code>.",
      guideStep5:
        "Open <strong>GnssToolKit3</strong>, select the same COM port at <code>115200</code> bps, and run your firmware update (<code>.ubf</code>) or settings changes.",
      guideStep6:
        "After finishing, press the physical <strong>RESET</strong> button or replug USB-C to restore your flashed firmware.",
      troubleRunning:
        "<strong>Already running the bridge?</strong> Because USB DTR/RTS reset is intentionally disabled while the bridge runs, clicking Load again cannot auto-reset the C6L. Press the physical <strong>RESET</strong> button once (returning to normal flash firmware), wait 1 second, then click Load again.",
      troubleBoot:
        "<strong>Auto-reset still fails?</strong> Hold the Unit C6L's side <strong>BOOT</strong> button while plugging in USB-C (or hold BOOT while tapping RESET), check <em>Skip auto-reset</em>, and click Load.",
      troubleBusy:
        "<strong>Port busy on Windows?</strong> Close GnssToolKit3, Arduino IDE, PuTTY, or other browser tabs using WebSerial on the same COM port.",
      compatFileProtocol:
        "<h2>Local server or HTTPS required for WebSerial</h2>" +
        "<p>Browsers disable the WebSerial API on <code>file://</code> pages. " +
        "Host <code>docs/</code> on GitHub Pages (HTTPS) or run locally via " +
        "<code>python -m http.server 8000 --directory docs</code> and open " +
        "<code>http://localhost:8000</code> in Chrome or Edge.</p>",
      compatNoWebSerial:
        "<h2>WebSerial browser required</h2>" +
        "<p>This browser does not support WebSerial. Please open this page in " +
        "<strong>Google Chrome</strong> or <strong>Microsoft Edge</strong> on desktop, " +
        "or load via CLI with <code>esptool --chip esp32c6 --no-stub load-ram firmware.bin</code>.</p>",
    },
    dynamic: {
      fwLoadingTitle: "Loading bundled RAM image…",
      fwLoadingDetails: "Checking firmware/manifest.json…",
      fwFileProtocolTitle: "Bundled fetch unavailable on file://",
      fwFileProtocolDetails:
        "Serve docs/ over HTTPS or localhost, or select a local .bin below.",
      fwFetchErrTitle: "Could not load bundled RAM image",
      fwFetchErrDetails: "Choose a local .pio/build/c6l_ram/firmware.bin below.",
      fwCustomLabel: (name) => `Custom file: ${name}`,
      fwDetails: (kb, segSummary, shortHash) =>
        `ESP32-C6 · ${kb} KB · 100% SRAM [${segSummary}] · sha256:${shortHash}`,
      statusReady: "Ready. Connect Unit C6L via USB-C and click above.",
      statusCustomReady: "Custom RAM image validated and ready.",
      statusRestored: "Restored bundled RAM image.",
      statusCancelled: "Port selection cancelled.",
      statusDone: "Done! Bridge is running in RAM and COM port is released.",
      statusFailed: "Load failed — see details below.",
      copiedBtn: "Copied",
      stageText(stage, sentBytes, totalBytes) {
        switch (stage) {
          case "validating":
            return "Validating RAM-only firmware image…";
          case "opening":
            return "Opening serial port…";
          case "connecting":
            return "Connecting to ESP32-C6 ROM bootloader…";
          case "transferring":
            return `Loading into ESP32-C6 SRAM (${(sentBytes / 1024).toFixed(1)} / ${(totalBytes / 1024).toFixed(1)} KB)…`;
          case "starting":
            return "Starting bridge in RAM and releasing COM port…";
          default:
            return "Working…";
        }
      },
      formatError(err) {
        if (err?.name === "NetworkError" || err?.name === "InvalidStateError") {
          return `Could not open serial port (it may be busy in another app). Close GnssToolKit3 or any serial monitor and try again. (${err.message})`;
        }
        return err?.message || "Unknown error.";
      },
    },
  },
};

export function detectInitialLang() {
  const params = new URLSearchParams(window.location.search);
  const queryLang = params.get("lang");
  if (SUPPORTED_LANGS.includes(queryLang)) {
    return queryLang;
  }
  try {
    const saved = window.localStorage.getItem(STORAGE_KEY);
    if (SUPPORTED_LANGS.includes(saved)) {
      return saved;
    }
  } catch {
    /* localStorage may be blocked in restricted contexts */
  }
  return DEFAULT_LANG;
}

export function saveLang(lang) {
  try {
    window.localStorage.setItem(STORAGE_KEY, lang);
  } catch {
    /* ignore storage failures */
  }
}

export function getBundle(lang) {
  return TRANSLATIONS[lang] || TRANSLATIONS[DEFAULT_LANG];
}

export function applyStaticTranslations(lang) {
  const t = getBundle(lang);
  document.documentElement.lang = lang;
  document.title = t.meta.title;

  const metaDesc = document.querySelector('meta[name="description"]');
  if (metaDesc) {
    metaDesc.setAttribute("content", t.meta.description);
  }

  for (const el of document.querySelectorAll("[data-i18n]")) {
    const key = el.dataset.i18n;
    if (key in t.text) {
      el.textContent = t.text[key];
    }
  }

  for (const el of document.querySelectorAll("[data-i18n-html]")) {
    const key = el.dataset.i18nHtml;
    if (key in t.html) {
      el.innerHTML = t.html[key];
    }
  }

  for (const el of document.querySelectorAll("[data-i18n-aria-label]")) {
    const key = el.dataset.i18nAriaLabel;
    if (key in t.text) {
      el.setAttribute("aria-label", t.text[key]);
    }
  }

  for (const btn of document.querySelectorAll(".lang-switch__btn")) {
    btn.setAttribute("aria-pressed", String(btn.dataset.lang === lang));
  }
}
