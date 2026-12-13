/**
 * Localization & per-device documentation dictionary for M5Stack RAM UART Bridge.
 * Default language: Japanese ("ja"), with live toggle to English ("en").
 */

const LANG_STORAGE_KEY = "m5-ram-bridge-lang";
const DEVICE_STORAGE_KEY = "m5-ram-bridge-device";

export const SUPPORTED_LANGS = Object.freeze(["ja", "en"]);
export const DEFAULT_LANG = "ja";

export const DEVICE_IDS = Object.freeze(["c6l", "cardputer_adv"]);
export const DEFAULT_DEVICE = "c6l";

export const DEVICE_SPECS = Object.freeze({
  c6l: Object.freeze({
    id: "c6l",
    chipId: 13,
    chipName: "ESP32-C6",
    pioEnv: "c6l_ram",
    displayKind: "oled",
  }),
  cardputer_adv: Object.freeze({
    id: "cardputer_adv",
    chipId: 9,
    chipName: "ESP32-S3",
    pioEnv: "cardputer_adv_ram",
    displayKind: "lcd",
  }),
});

export const TRANSLATIONS = {
  ja: {
    meta: {
      title: "M5Stack RAM UART Bridge — Web ローダー",
      description:
        "M5Stack Unit C6L (ESP32-C6) および Cardputer ADV + Cap LoRa-1262 (ESP32-S3) を Flash・eFuse 無改変で RAM 起動の USB-UART ブリッジに変える WebSerial ローダー。",
    },
    text: {
      eyebrow: "M5Stack RAM UART Bridge · Unit C6L / Cardputer ADV",
      h1: "M5Stack RAM UART ブリッジ",
      subtitle:
        "M5Stack Unit C6L や Cardputer ADV（Cap LoRa-1262）の Flash・eFuse を一切書き換えず、一時的にマルチボーレート対応の USB-UART 変換器として RAM 起動します。Chrome / Edge だけで AT6668 GNSS モジュールの更新（GnssToolKit3）やシリアル設定が行えます。",
      badgeSram: "100% RAM 動作",
      badgeNoFlash: "Flash・eFuse 無改変",
      badgeNoReset: "USB リセット無効化",
      badgeBaud: "マルチボーレート (300–4M bps)",
      step1Heading: "使用するデバイスを選択",
      c6lCardDesc: "Grove ポート（G4 / G5）接続の Unit GPS v1.1 等をブリッジ",
      c6lCardMeta: '0.66" OLED 表示 · 同一 COM ポート継続',
      cpadvCardDesc: "背面 14 ピン拡張の Cap LoRa-1262 内蔵 GNSS（G13 / G15）をブリッジ",
      cpadvCardMeta: '1.14" カラー LCD 表示 · 専用 USB CDC ポートへ切替',
      step2Heading: "ブリッジを RAM に読み込む",
      optAllPorts: "すべてのシリアルポートを表示（フィルタ解除）",
      optSkipReset: "自動リセットをスキップ（すでにダウンロードモードの場合）",
      resetBinBtn: "同梱イメージに戻す",
      progressLabel: "読み込み進捗",
      errorHeading: "読み込みに失敗しました",
      accordionAriaLabel: "リファレンスとトラブルシューティング",
      summaryLog: "詳細転送ログ",
      logLabel: "ROM ローダーイベント（RAM 専用コマンドのみ使用 · Flash/eFuse 書込なし）",
      copyLogBtn: "ログをコピー",
      footer:
        "M5Stack RAM UART Bridge · ESP32-C6 / ESP32-S3 純粋 RAM ローダー · 外部依存ゼロ · Flash・eFuse への書き込みは一切行いません。",
    },
    html: {
      customBinLabel: "ローカルの <code>.bin</code> ファイルで上書き（任意）:",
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
        "CLI から <code>esptool --chip esp32c6|esp32s3 --no-stub load-ram firmware.bin</code> で読み込んでください。</p>",
    },
    devices: {
      c6l: {
        shortName: "Unit C6L",
        loadBtn: "Unit C6L に接続して RAM に起動",
        noteHtml: "",
        statusReady: "準備完了。Unit C6L を USB-C で接続し、上のボタンをクリックしてください。",
        successHeading: "Unit C6L でブリッジが起動しました — COM ポートを解放済みです",
        successSteps: [
          "Unit C6L の OLED に <code>RAM 8N1</code> と <code>115200</code> が表示されていることを確認してください。",
          "<strong>GnssToolKit3</strong>（または任意のシリアルツール）を開き、<strong>同じ COM ポート</strong>・<code>115200 8N1</code> で接続してください。更新中のボーレート変更は自動追従し、Windows でポートを開閉しても C6L は<strong>リセットされません</strong>。",
          "作業が終わったら、本体の物理 <strong>RESET</strong> ボタンを押す（または USB-C を抜き差しする）だけで、手つかずの Flash 内ファームウェア（Meshtastic など）に戻ります。",
        ],
        summaryWiring: "Unit C6L: Grove PORT.A / PORT.X 配線表（G4 / G5）",
        wiringCaption: "M5Stack Unit C6L (SKU: U202) HY2.0-4P Grove ピン割り当て",
        wiringHead: ["配線色", "Unit C6L ピン", "ブリッジ側の役割", "Unit GPS v1.1 (AT6668)"],
        wiringRows: [
          ["黒", "<code>GND</code>", "グラウンド", "<code>GND</code>"],
          ["赤", "<code>5V</code>", "5V 電源", "<code>5V</code>"],
          ["黄", "<code>GPIO 5 (G5)</code>", "UART1 TX（ホスト → Grove）", "<code>UART_RX</code>"],
          ["白", "<code>GPIO 4 (G4)</code>", "UART1 RX（Grove → ホスト）", "<code>UART_TX</code>"],
        ],
        wiringNote:
          "<code>GPIO 6</code> は内蔵 0.66 インチ OLED の SPI CS に接続されており、Grove ポートには出ていません。前面ユーザーボタン（<code>PI4IO P0</code>）は OLED 画面のオン／オフ切り替え専用です（焼き付き防止のため低輝度で動作し、通信中の切り替えは自動的に遅延されます）。",
        summaryGuide: "Unit C6L: Windows + GnssToolKit3 (AT6668) クイックガイド",
        guideSteps: [
          "GNSS モジュール（M5Stack Unit GPS v1.1 など）を Unit C6L の Grove ポートに接続し、Unit C6L を USB-C で PC に接続します。",
          "C6L の COM ポートを使用中のシリアルモニターや Meshtastic アプリがあれば閉じます。",
          "<strong>Unit C6L に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒待ち、緑色の完了バナーが表示され、OLED に <code>RAM 8N1</code> / <code>115200</code> が出たら準備完了です。",
          "<strong>GnssToolKit3</strong> を起動し、同じ COM ポート・<code>115200</code> bps で接続して、ファームウェア更新（<code>.ubf</code>）や各種設定を実行します。",
          "完了後は、本体の物理 <strong>RESET</strong> ボタンを押すか USB-C を抜き差しすると、元の Flash ファームウェアが起動します。",
        ],
        summaryTrouble: "Unit C6L: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>すでにブリッジが動作中の場合：</strong> ブリッジ動作中は USB（DTR/RTS）経由のリセットを意図的に無効化しているため、再度ロードボタンを押しても自動リセットできません。本体の物理 <strong>RESET</strong> ボタンを 1 回押して通常の Flash ファームウェアへ戻し、1 秒待ってからもう一度実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> Unit C6L 側面の <strong>BOOT</strong> ボタンを押しながら USB-C を接続（または BOOT を押しながら RESET を短押し）し、<em>自動リセットをスキップ</em> にチェックを入れてから実行してください。",
          "<strong>Windows でポートを開けない場合：</strong> 同じ COM ポートを使用している GnssToolKit3・Arduino IDE・Tera Term・PuTTY、または他の WebSerial タブを閉じてください。",
        ],
      },
      cardputer_adv: {
        shortName: "Cardputer ADV",
        loadBtn: "Cardputer ADV に接続して RAM に起動",
        noteHtml:
          "<strong>Cardputer ADV の USB 動作について：</strong> 起動時に USB-Serial-JTAG（<code>303A:1001</code>）から内蔵 USB-OTG CDC-ACM（<code>303A:4001</code> / <em>Cardputer ADV UART Bridge</em>）へ自動切替します。これにより ESP32-S3 でもマルチボーレート追従と DTR/RTS リセット無効化を両立しています（起動後に <strong>新しい COM ポート</strong> が現れます）。",
        statusReady:
          "準備完了。Cap LoRa-1262 を装着した Cardputer ADV を USB-C で接続し、上のボタンをクリックしてください。",
        successHeading:
          "Cardputer ADV でブリッジが起動しました — 新しい USB CDC ポートへ接続してください",
        successSteps: [
          "Cardputer ADV の 1.14 インチカラー LCD に <code>RAM 8N1</code> と <code>115200</code>、および <code>CAP LORA-1262 GNSS G13/G15</code> が表示されていることを確認してください。",
          "数秒で PC に専用 USB CDC ポート（<em>Cardputer ADV UART Bridge</em> / <code>303A:4001</code>）が再列挙されます。<strong>GnssToolKit3</strong> を開き、<strong>新しく現れた COM ポート</strong>・<code>115200 8N1</code> で接続してください（Windows でも標準ドライバで自動認識し、ポート開閉でリセットされません）。",
          "作業が終わったら、Cardputer ADV 本体の物理 <strong>RST</strong> ボタンを押して元の Flash ファームウェア（Meshtastic や Plai 等）へ戻してください（内蔵バッテリーの電源スイッチが ON の場合、USB-C を抜いただけでは再起動しません）。",
        ],
        summaryWiring: "Cardputer ADV + Cap LoRa-1262: 背面 14 ピン拡張ピン割り当て",
        wiringCaption: "Cardputer ADV (Stamp-S3A / ESP32-S3) ↔ Cap LoRa-1262 (AT6668 + SX1262)",
        wiringHead: ["信号名", "Cardputer ADV ピン", "ブリッジ側の役割", "Cap LoRa-1262 側"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 13 (G13)</code>", "UART1 TX（ホスト → GNSS）", "<code>GPS_RX</code> (AT6668)"],
          ["GNSS RX", "<code>GPIO 15 (G15)</code>", "UART1 RX（GNSS → ホスト）", "<code>GPS_TX</code> (AT6668)"],
          ["LoRa 隔離", "<code>G5 (CS) / G3 (RST)</code>", "CS=HIGH・RST=LOW で SX1262 停止", "SX1262 + <code>PI4IO P0</code>=LOW"],
          ["LCD / 操作", "<code>ST7789 (G33–G38) / G0</code>", "480 B 行バッファ描画 · G0 で LCD オン/オフ", "内蔵 1.14&quot; IPS LCD (240×135)"],
        ],
        wiringNote:
          "フレームバッファを持たない 1 ライン描画（静的バッファ 480 B）により、内蔵 240×135 カラー LCD を表示しながら約 176 KB の空き SRAM を確保しています。本体の <strong>G0</strong> ボタンで LCD のバックライト／表示をオン／オフできます（通信中の切り替えは自動遅延されます）。SX1262 と RF スイッチ（<code>PI4IOE5V6408 P0</code>）は停止状態に保つため、GNSS 更新中に LoRa 電波は一切出ません。",
        summaryGuide: "Cardputer ADV: Windows + GnssToolKit3 (AT6668) クイックガイド",
        guideSteps: [
          "Cap LoRa-1262 を Cardputer ADV 背面の 14 ピン拡張端子にしっかり装着し、Cardputer ADV を USB-C で PC に接続します。",
          "Cardputer ADV の COM ポートを使用中のアプリがあれば閉じます。",
          "<strong>Cardputer ADV に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒で LCD に <code>RAM 8N1</code> / <code>115200</code> が表示され、PC 側で <strong>新しい COM ポート</strong>（<em>Cardputer ADV UART Bridge</em>、<code>303A:4001</code>）が認識されます。",
          "<strong>GnssToolKit3</strong> を起動し、新しく現れた COM ポート・<code>115200</code> bps で接続して、AT6668 ファームウェア更新（<code>.ubf</code>）や設定変更を実行します。",
          "完了後は、Cardputer ADV 本体の物理 <strong>RST</strong> ボタンを押すと、手つかずの元の Flash ファームウェアへ戻ります。",
        ],
        summaryTrouble: "Cardputer ADV: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>起動後に前の COM ポートが消えた場合：</strong> 正常動作です。Cardputer ADV はブリッジ起動時に USB-Serial-JTAG（<code>303A:1001</code>）から専用 USB-OTG CDC-ACM（<code>303A:4001</code>）へ切り替わるため、デバイスマネージャーや GnssToolKit3 で新しく表示された COM ポートを選択してください。",
          "<strong>すでにブリッジが動作中の場合：</strong> USB-OTG ブリッジ動作中は <code>303A:1001</code> が無効になっているため、再度ロードする前に本体の物理 <strong>RST</strong> ボタンを 1 回押して通常起動へ戻してから再実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> 本体の <strong>G0</strong> ボタンを押しながら <strong>RST</strong> ボタンを短押し（または G0 を押しながら電源 ON）して ROM ダウンロードモードに入り、<em>自動リセットをスキップ</em> にチェックを入れて実行してください。",
          "<strong>AT6668 から NMEA がすぐ流れてこない場合：</strong> 直前に動作していたファームウェア（Plai など）が GNSS モジュールをスリープ状態にしている場合があります。GnssToolKit3 で接続してコマンド送信（または <code>$PCAS06,0*1B</code> などの送信）を行うとスリープから復帰します。",
          "<strong>USB-C を抜いても元に戻らない場合：</strong> 内蔵バッテリーの電源スイッチが ON のままです。物理 <strong>RST</strong> ボタンを押すか、電源スイッチを一度 OFF → ON にしてください。",
        ],
      },
    },
    dynamic: {
      fwLoadingTitle: "同梱 RAM イメージを読み込み中…",
      fwLoadingDetails: "firmware/manifest.json を確認中…",
      fwFileProtocolTitle: "file:// では同梱イメージを自動取得できません",
      fwFileProtocolDetails:
        "docs/ を HTTPS または localhost 経由で開くか、下からローカルの .bin を選択してください。",
      fwFetchErrTitle: "同梱 RAM イメージを読み込めませんでした",
      fwFetchErrDetails: (pioEnv) =>
        `下からローカルの .pio/build/${pioEnv}/firmware.bin を選択してください。`,
      fwCustomLabel: (name) => `ローカルファイル: ${name}`,
      fwDetails: (chip, kb, segSummary, shortHash) =>
        `${chip} · ${kb} KB · 100% RAM [${segSummary}] · sha256:${shortHash}`,
      statusCustomReady: "ローカル RAM イメージの検証が完了しました。",
      statusRestored: "同梱 RAM イメージに戻しました。",
      statusCancelled: "ポート選択がキャンセルされました。",
      statusDone: (deviceName) =>
        `完了しました！${deviceName} でブリッジが RAM 起動し、WebSerial ポートを解放しました。`,
      statusFailed: "読み込みに失敗しました — 下の詳細を確認してください。",
      copiedBtn: "コピーしました",
      stageText(stage, chipName, sentBytes, totalBytes) {
        switch (stage) {
          case "validating":
            return `${chipName} 用 RAM 専用ファームウェアを検証中…`;
          case "opening":
            return "シリアルポートを開いています…";
          case "connecting":
            return `${chipName} ROM ブートローダーへ接続中…`;
          case "transferring":
            return `${chipName} 内蔵 RAM へ転送中 (${(sentBytes / 1024).toFixed(1)} / ${(totalBytes / 1024).toFixed(1)} KB)…`;
          case "starting":
            return "RAM 上でブリッジを起動し、シリアルポートを解放しています…";
          default:
            return "処理中…";
        }
      },
      formatError(err) {
        const d = err?.details || {};
        switch (err?.code) {
          case "IMAGE_TOO_SMALL":
            return `ファイルサイズが小さすぎます（${d.size} バイト）。正しい RAM 専用バイナリを選択してください。`;
          case "INVALID_MAGIC":
            return `ESP イメージのマジックバイトが不正です（0x${(d.magic ?? 0).toString(16)}、期待値 0xe9）。`;
          case "UNSUPPORTED_CHIP_ID":
            return `非対応のチップ ID（${d.chipId}）です。ESP32-C6 (13) または ESP32-S3 (9) 用イメージのみ読み込み可能です。`;
          case "IMAGE_CHIP_MISMATCH":
            return `選択中のデバイス（${d.expectedChipName}）と異なるイメージ（${d.chipName} 用）です。ステップ 1 のデバイス選択を確認してください。`;
          case "INVALID_SEGMENT_COUNT":
            return `セグメント数が不正です（${d.segCount}）。`;
          case "ENTRYPOINT_OUT_OF_RAM":
            return `安全のため拒否しました：エントリポイント（${d.entrypoint}）が ${d.chipName || "対象チップ"} の実行可能 RAM 範囲外です。`;
          case "TRUNCATED_HEADER":
          case "TRUNCATED_PAYLOAD":
          case "TRUNCATED_FOOTER":
          case "TRUNCATED_SHA256":
            return "ファームウェアファイルが途中で途切れています（破損している可能性があります）。";
          case "NON_RAM_SEGMENT":
            return `安全のため拒否しました：Flash 向けイメージは読み込めません（セグメント ${d.index}: ${d.start}..${d.end} は ${d.chipName || "対象チップ"} の内蔵 RAM 範囲外です）。`;
          case "CHECKSUM_MISMATCH":
            return `イメージの XOR チェックサムが一致しません（記録値 0x${(d.stored ?? 0).toString(16)} / 計算値 0x${(d.computed ?? 0).toString(16)}）。`;
          case "SHA256_MISMATCH":
            return "イメージの SHA-256 検証ダイジェストが一致しません。ファイルが破損しています。";
          case "SYNC_FAILED":
            return (
              `${d.chipName || "ESP32"} ROM ブートローダーと同期できませんでした。` +
              "すでにブリッジが動作中の場合は USB リセットが無効化されているため、" +
              "本体の物理 RESET / RST ボタンを 1 回押して 1 秒待ってから再試行してください。" +
              "それでも失敗する場合は、BOOT / G0 ボタンを押しながらリセットしてダウンロードモードに入り、「自動リセットをスキップ」を有効にしてお試しください。"
            );
          case "TARGET_CHIP_MISMATCH":
            return `安全のため中止しました：接続先のチップは ${d.detectedChipName || `ID ${d.detectedChipId}`}（chip_id=${d.detectedChipId}）ですが、ステップ 1 では ${d.expectedChipName} が選択されています。正しいデバイスを選択してください。`;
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
      title: "M5Stack RAM UART Bridge — Web Loader",
      description:
        "Zero-dependency WebSerial RAM loader for M5Stack Unit C6L (ESP32-C6) and Cardputer ADV + Cap LoRa-1262 (ESP32-S3): run a multi-baud USB-UART bridge in SRAM with zero flash or eFuse writes.",
    },
    text: {
      eyebrow: "M5Stack RAM UART Bridge · Unit C6L / Cardputer ADV",
      h1: "M5Stack RAM UART Bridge",
      subtitle:
        "Temporarily turn your Unit C6L or Cardputer ADV (Cap LoRa-1262) into a multi-baud USB-UART bridge straight from Chrome or Edge — running 100% in internal RAM for AT6668 GNSS updates (GnssToolKit3) with zero CLI tools and zero writes to flash or eFuses.",
      badgeSram: "Runs 100% in RAM",
      badgeNoFlash: "Zero Flash / eFuse Writes",
      badgeNoReset: "USB-Reset Immune",
      badgeBaud: "Multi-Baud (300–4M bps)",
      step1Heading: "Select your device",
      c6lCardDesc: "Bridges external Grove PORT.A/X (G4 / G5) devices like Unit GPS v1.1",
      c6lCardMeta: '0.66" OLED status · keeps same COM port',
      cpadvCardDesc: "Bridges rear 14-pin Cap LoRa-1262 built-in GNSS (G13 / G15)",
      cpadvCardMeta: '1.14" Color LCD status · switches to USB CDC port',
      step2Heading: "Load bridge into RAM",
      optAllPorts: "Show all serial ports (unfiltered)",
      optSkipReset: "Skip auto-reset (already in download mode)",
      resetBinBtn: "Use bundled image",
      progressLabel: "Load progress",
      errorHeading: "Load failed",
      accordionAriaLabel: "Reference and troubleshooting",
      summaryLog: "Technical Transfer Log",
      logLabel: "ROM loader events (RAM-only opcodes · zero flash/eFuse writes)",
      copyLogBtn: "Copy log",
      footer:
        "M5Stack RAM UART Bridge · Pure ESP32-C6 / ESP32-S3 RAM loader · Zero external dependencies · Flash & eFuse are never touched.",
    },
    html: {
      customBinLabel: "Optional local <code>.bin</code> override:",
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
        "or load via CLI with <code>esptool --chip esp32c6|esp32s3 --no-stub load-ram firmware.bin</code>.</p>",
    },
    devices: {
      c6l: {
        shortName: "Unit C6L",
        loadBtn: "Connect & Load Unit C6L into RAM",
        noteHtml: "",
        statusReady: "Ready. Connect Unit C6L via USB-C and click above.",
        successHeading: "Unit C6L bridge is running in RAM — COM port released",
        successSteps: [
          "Confirm your Unit C6L OLED shows <code>RAM 8N1</code> and <code>115200</code>.",
          "Open <strong>GnssToolKit3</strong> (or any serial tool) on the <strong>same COM port</strong> at <code>115200 8N1</code>. Baud switches during firmware updates work automatically, and closing/reopening the port on Windows will <strong>not</strong> reset the C6L.",
          "When finished, press the physical <strong>RESET</strong> button (or unplug/replug USB-C) to boot straight back into your untouched flash firmware (e.g. Meshtastic).",
        ],
        summaryWiring: "Unit C6L: Grove PORT.A / PORT.X Wiring (G4 & G5)",
        wiringCaption: "M5Stack Unit C6L (SKU: U202) HY2.0-4P Grove pin mapping",
        wiringHead: ["Wire", "Unit C6L Pin", "Bridge Role", "Unit GPS v1.1 (AT6668)"],
        wiringRows: [
          ["Black", "<code>GND</code>", "Ground", "<code>GND</code>"],
          ["Red", "<code>5V</code>", "5V Power", "<code>5V</code>"],
          ["Yellow", "<code>GPIO 5 (G5)</code>", "UART1 TX (Host → Grove)", "<code>UART_RX</code>"],
          ["White", "<code>GPIO 4 (G4)</code>", "UART1 RX (Grove → Host)", "<code>UART_TX</code>"],
        ],
        wiringNote:
          "<code>GPIO 6</code> is wired internally to the 0.66&quot; OLED Chip Select and is not on the Grove port. The front User Button (<code>PI4IO P0</code>) toggles the OLED display on/off (low burn-in-safe brightness; screen changes defer automatically during active serial bursts and never reset the device).",
        summaryGuide: "Unit C6L: Windows + GnssToolKit3 (AT6668) Quick Guide",
        guideSteps: [
          "Plug your GNSS module (e.g. M5Stack Unit GPS v1.1) into the Unit C6L's Grove port, then connect Unit C6L to your PC via USB-C.",
          "Close any serial monitor or Meshtastic app currently holding the C6L's COM port.",
          "Click <strong>Connect &amp; Load Unit C6L into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the green banner appears and the OLED shows <code>RAM 8N1</code> / <code>115200</code>.",
          "Open <strong>GnssToolKit3</strong>, select the same COM port at <code>115200</code> bps, and run your firmware update (<code>.ubf</code>) or settings changes.",
          "After finishing, press the physical <strong>RESET</strong> button or replug USB-C to restore your flashed firmware.",
        ],
        summaryTrouble: "Unit C6L: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Already running the bridge?</strong> Because USB DTR/RTS reset is intentionally disabled while the bridge runs, clicking Load again cannot auto-reset the C6L. Press the physical <strong>RESET</strong> button once (returning to normal flash firmware), wait 1 second, then click Load again.",
          "<strong>Auto-reset still fails?</strong> Hold the Unit C6L's side <strong>BOOT</strong> button while plugging in USB-C (or hold BOOT while tapping RESET), check <em>Skip auto-reset</em>, and click Load.",
          "<strong>Port busy on Windows?</strong> Close GnssToolKit3, Arduino IDE, PuTTY, or other browser tabs using WebSerial on the same COM port.",
        ],
      },
      cardputer_adv: {
        shortName: "Cardputer ADV",
        loadBtn: "Connect & Load Cardputer ADV into RAM",
        noteHtml:
          "<strong>Cardputer ADV USB note:</strong> On startup, the bridge switches the internal USB PHY from USB-Serial-JTAG (<code>303A:1001</code>) to native USB-OTG CDC-ACM (<code>303A:4001</code>, <em>Cardputer ADV UART Bridge</em>). This gives ESP32-S3 full multi-baud support and total DTR/RTS reset immunity — open the <strong>newly enumerated COM port</strong> after loading.",
        statusReady:
          "Ready. Attach Cap LoRa-1262 to Cardputer ADV, connect USB-C, and click above.",
        successHeading:
          "Cardputer ADV bridge is running in RAM — connect to the new USB CDC port",
        successSteps: [
          "Confirm your Cardputer ADV 1.14&quot; color LCD shows <code>RAM 8N1</code>, <code>115200</code>, and <code>CAP LORA-1262 GNSS G13/G15</code>.",
          "Within 1–2 seconds a dedicated USB CDC serial port (<em>Cardputer ADV UART Bridge</em>, <code>303A:4001</code>) appears automatically with built-in OS drivers. Open <strong>GnssToolKit3</strong> on that <strong>new COM port</strong> at <code>115200 8N1</code> — baud switches work automatically and closing/reopening the port never resets the device.",
          "When finished, press the physical <strong>RST</strong> button on the Cardputer ADV to return to your untouched flash firmware (note: if the battery power switch is ON, unplugging USB-C alone does not reboot it).",
        ],
        summaryWiring: "Cardputer ADV + Cap LoRa-1262: Rear 14-Pin EXT Pinout",
        wiringCaption: "Cardputer ADV (Stamp-S3A / ESP32-S3) ↔ Cap LoRa-1262 (AT6668 + SX1262)",
        wiringHead: ["Signal", "Cardputer ADV Pin", "Bridge Role", "Cap LoRa-1262"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 13 (G13)</code>", "UART1 TX (Host → GNSS)", "<code>GPS_RX</code> (AT6668)"],
          ["GNSS RX", "<code>GPIO 15 (G15)</code>", "UART1 RX (GNSS → Host)", "<code>GPS_TX</code> (AT6668)"],
          ["LoRa Isolate", "<code>G5 (CS) / G3 (RST)</code>", "CS=HIGH, RST=LOW holds SX1262 off", "SX1262 + <code>PI4IO P0</code>=LOW"],
          ["LCD / Button", "<code>ST7789 (G33–G38) / G0</code>", "480 B scanline renderer · G0 toggles LCD", 'Built-in 1.14" IPS LCD (240×135)'],
        ],
        wiringNote:
          "The built-in 240×135 color ST7789V2 LCD renders directly via a 480-byte scanline buffer (no 64 KB framebuffer), leaving ~176 KB of internal SRAM free. Press the <strong>G0</strong> button to sleep/wake the LCD (deferred automatically during serial bursts). The SX1262 radio and RF switch (<code>PI4IOE5V6408 P0</code>) remain isolated and off.",
        summaryGuide: "Cardputer ADV: Windows + GnssToolKit3 (AT6668) Quick Guide",
        guideSteps: [
          "Seat the Cap LoRa-1262 onto the Cardputer ADV rear 14-pin EXT header and connect Cardputer ADV to your PC via USB-C.",
          "Close any serial monitor or app currently using the Cardputer ADV's COM port.",
          "Click <strong>Connect &amp; Load Cardputer ADV into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the LCD shows <code>RAM 8N1</code> / <code>115200</code> and the new COM port (<em>Cardputer ADV UART Bridge</em>, <code>303A:4001</code>) enumerates.",
          "Open <strong>GnssToolKit3</strong>, select the newly appeared COM port at <code>115200</code> bps, and run your AT6668 firmware update (<code>.ubf</code>) or configuration changes.",
          "When done, press the physical <strong>RST</strong> button to boot back into your untouched flash firmware.",
        ],
        summaryTrouble: "Cardputer ADV: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Old COM port disappeared after loading?</strong> That is expected: Cardputer ADV switches from USB-Serial-JTAG (<code>303A:1001</code>) to dedicated USB-OTG CDC-ACM (<code>303A:4001</code>) when the bridge starts. Pick the newly appeared COM port in GnssToolKit3.",
          "<strong>Already running the bridge?</strong> Because USB-OTG CDC replaces <code>303A:1001</code> while the bridge runs, press the physical <strong>RST</strong> button once to return to normal flash firmware before loading again.",
          "<strong>Auto-reset fails?</strong> Hold the <strong>G0</strong> button while tapping <strong>RST</strong> (or hold G0 while switching power ON) to enter ROM download mode, check <em>Skip auto-reset</em>, and click Load.",
          "<strong>No NMEA sentences immediately on connect?</strong> Firmware previously running on the Cardputer ADV (such as Plai) may have put the AT6668 GNSS chip into standby sleep. Opening GnssToolKit3 or sending any command (e.g. <code>$PCAS06,0*1B</code>) wakes it immediately.",
          "<strong>Unplugging USB-C didn't exit bridge mode?</strong> If the battery switch is ON, the Cardputer ADV stays powered from its internal battery. Press the physical <strong>RST</strong> button or toggle the power switch OFF → ON.",
        ],
      },
    },
    dynamic: {
      fwLoadingTitle: "Loading bundled RAM image…",
      fwLoadingDetails: "Checking firmware/manifest.json…",
      fwFileProtocolTitle: "Bundled fetch unavailable on file://",
      fwFileProtocolDetails:
        "Serve docs/ over HTTPS or localhost, or select a local .bin below.",
      fwFetchErrTitle: "Could not load bundled RAM image",
      fwFetchErrDetails: (pioEnv) =>
        `Choose a local .pio/build/${pioEnv}/firmware.bin below.`,
      fwCustomLabel: (name) => `Custom file: ${name}`,
      fwDetails: (chip, kb, segSummary, shortHash) =>
        `${chip} · ${kb} KB · 100% RAM [${segSummary}] · sha256:${shortHash}`,
      statusCustomReady: "Custom RAM image validated and ready.",
      statusRestored: "Restored bundled RAM image.",
      statusCancelled: "Port selection cancelled.",
      statusDone: (deviceName) =>
        `Done! ${deviceName} bridge is running in RAM and WebSerial port is released.`,
      statusFailed: "Load failed — see details below.",
      copiedBtn: "Copied",
      stageText(stage, chipName, sentBytes, totalBytes) {
        switch (stage) {
          case "validating":
            return `Validating ${chipName} RAM-only firmware image…`;
          case "opening":
            return "Opening serial port…";
          case "connecting":
            return `Connecting to ${chipName} ROM bootloader…`;
          case "transferring":
            return `Loading into ${chipName} RAM (${(sentBytes / 1024).toFixed(1)} / ${(totalBytes / 1024).toFixed(1)} KB)…`;
          case "starting":
            return "Starting bridge in RAM and releasing serial port…";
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
    const saved = window.localStorage.getItem(LANG_STORAGE_KEY);
    if (SUPPORTED_LANGS.includes(saved)) {
      return saved;
    }
  } catch {
    /* ignore */
  }
  return DEFAULT_LANG;
}

export function saveLang(lang) {
  try {
    window.localStorage.setItem(LANG_STORAGE_KEY, lang);
  } catch {
    /* ignore */
  }
}

export function detectInitialDevice() {
  const params = new URLSearchParams(window.location.search);
  const queryDev = params.get("device");
  if (DEVICE_IDS.includes(queryDev)) {
    return queryDev;
  }
  try {
    const saved = window.localStorage.getItem(DEVICE_STORAGE_KEY);
    if (DEVICE_IDS.includes(saved)) {
      return saved;
    }
  } catch {
    /* ignore */
  }
  return DEFAULT_DEVICE;
}

export function saveDevice(deviceId) {
  try {
    window.localStorage.setItem(DEVICE_STORAGE_KEY, deviceId);
  } catch {
    /* ignore */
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
