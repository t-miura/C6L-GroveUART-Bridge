/**
 * Localization & per-device documentation dictionary for ESP32 Flashless UART Bridge.
 * Default language: Japanese ("ja"), with live toggle to English ("en").
 */

const LANG_STORAGE_KEY = "esp32-flashless-bridge-lang";
const LEGACY_LANG_STORAGE_KEY = "m5-ram-bridge-lang";
const DEVICE_STORAGE_KEY = "esp32-flashless-bridge-device";
const LEGACY_DEVICE_STORAGE_KEY = "m5-ram-bridge-device";

export const SUPPORTED_LANGS = Object.freeze(["ja", "en"]);
export const DEFAULT_LANG = "ja";

export const DEVICE_IDS = Object.freeze(["c6l", "cardputer_adv", "tlora_pager", "t_deck_plus"]);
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
    lcdPreview: Object.freeze({
      modifier: "",
      sub: "CAP LORA-1262 G13/G15",
      baud: "115200",
      tx: "TX □ G13>",
      rx: "RX □ G15<",
      foot: "G0:LCD  RST:EXIT",
    }),
  }),
  tlora_pager: Object.freeze({
    id: "tlora_pager",
    chipId: 9,
    chipName: "ESP32-S3",
    pioEnv: "tlora_pager_ram",
    displayKind: "lcd",
    lcdPreview: Object.freeze({
      modifier: "lcd-preview--wide",
      sub: "MIA-M10Q GNSS G12/G4",
      baud: "38400",
      tx: "TX □ G12>",
      rx: "RX □ G4<",
      foot: "BTN/WHEEL:LCD  RST:EXIT",
    }),
  }),
  t_deck_plus: Object.freeze({
    id: "t_deck_plus",
    chipId: 9,
    chipName: "ESP32-S3",
    pioEnv: "t_deck_plus_ram",
    displayKind: "lcd",
    lcdPreview: Object.freeze({
      modifier: "lcd-preview--tall",
      sub: "T-DECK PLUS G43/G44",
      baud: "38400",
      tx: "TX □ G43>",
      rx: "RX □ G44<",
      foot: "TRACKBALL:LCD  RST:EXIT",
    }),
  }),
});

export const TRANSLATIONS = {
  ja: {
    meta: {
      title: "ESP32 Flashless UART Bridge — Web ローダー",
      description:
        "M5Stack Unit C6L・Cardputer ADV、LILYGO T-LoRa Pager・T-Deck Plus を Flash・eFuse 無改変で RAM 起動の USB-UART ブリッジに変える WebSerial ローダー。",
    },
    text: {
      eyebrow: "ESP32 Flashless UART Bridge · ESP32-C6 / ESP32-S3",
      h1: "ESP32 Flashless UART Bridge",
      subtitle:
        "対応する ESP32-C6 / ESP32-S3 デバイス（M5Stack / LILYGO）の Flash・eFuse を一切書き換えず、一時的にマルチボーレート対応の USB-UART ブリッジとして RAM 起動します。Chrome / Edge だけで内蔵・外部 GNSS モジュールの直接確認（LoRa-Device-GNSS-Inspector、u-center 2 等）や AT6668 の更新（GnssToolKit3）が行えます。",
      badgeSram: "100% RAM 動作",
      badgeNoFlash: "Flash・eFuse 無改変",
      badgeNoReset: "USB リセット無効化",
      badgeBaud: "マルチボーレート (300–4M bps)",
      step1Heading: "使用するデバイスを選択",
      c6lCardDesc: "Grove ポート（G4 / G5）の外部 GNSS 等",
      c6lCardMeta: '0.66" OLED · 同一 COM ポート · 115200',
      cpadvCardDesc: "Cap LoRa-1262 内蔵 GNSS（G13 / G15）",
      cpadvCardMeta: '1.14" カラー LCD · 新規 COM ポート · 115200',
      pagerCardDesc: "内蔵 GNSS（G12 / G4 · u-blox MIA-M10Q）",
      pagerCardMeta: '2.33" カラー LCD · 新規 COM ポート · 38400',
      tdeckCardDesc: "内蔵 GNSS（G43 / G44 · M10 / L76K）",
      tdeckCardMeta: '2.8" カラー LCD · 新規 COM ポート · 38400',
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
        "ESP32 Flashless UART Bridge · ESP32-C6 / ESP32-S3 純粋 RAM ローダー · 外部依存ゼロ · Flash・eFuse への書き込みは一切行いません。",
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
          "<strong>GnssToolKit3</strong>・<strong>LoRa-Device-GNSS-Inspector</strong>（または任意のシリアルツール）を開き、<strong>同じ COM ポート</strong>・<code>115200 8N1</code> で接続してください。通信中のボーレート変更は自動追従し、ポートを開閉しても C6L は<strong>リセットされません</strong>。",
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
        summaryGuide: "Unit C6L: GNSS ツール（GnssToolKit3 / GNSS Inspector）クイックガイド",
        guideSteps: [
          "GNSS モジュール（M5Stack Unit GPS v1.1 など）を Unit C6L の Grove ポートに接続し、Unit C6L を USB-C で PC に接続します。",
          "C6L の COM ポートを使用中のシリアルモニターや Meshtastic アプリがあれば閉じます。",
          "<strong>Unit C6L に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒待ち、緑色の完了バナーが表示され、OLED に <code>RAM 8N1</code> / <code>115200</code> が出たら準備完了です。",
          "<strong>GnssToolKit3</strong>（AT6668 の <code>.ubf</code> 更新等）や <strong>LoRa-Device-GNSS-Inspector</strong> を起動し、同じ COM ポート・<code>115200</code> bps で接続します。",
          "完了後は、本体の物理 <strong>RESET</strong> ボタンを押すか USB-C を抜き差しすると、元の Flash ファームウェアが起動します。",
        ],
        summaryTrouble: "Unit C6L: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>すでにブリッジが動作中の場合：</strong> ブリッジ動作中は USB（DTR/RTS）経由のリセットを意図的に無効化しているため、再度ロードボタンを押しても自動リセットできません。本体の物理 <strong>RESET</strong> ボタンを 1 回押して通常の Flash ファームウェアへ戻し、1 秒待ってからもう一度実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> Unit C6L 側面の <strong>BOOT</strong> ボタンを押しながら USB-C を接続（または BOOT を押しながら RESET を短押し）し、<em>自動リセットをスキップ</em> にチェックを入れてから実行してください。",
          "<strong>Windows でポートを開けない場合：</strong> 同じ COM ポートを使用している GNSS ツール・シリアルモニター・Meshtastic アプリ、または他の WebSerial タブを閉じてください。",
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
          "数秒で PC に専用 USB CDC ポート（<em>Cardputer ADV UART Bridge</em> / <code>303A:4001</code>）が再列挙されます。<strong>GnssToolKit3</strong> や <strong>LoRa-Device-GNSS-Inspector</strong> を開き、<strong>新しく現れた COM ポート</strong>・<code>115200 8N1</code> で接続してください（OS 標準ドライバで認識し、ポート開閉でリセットされません）。",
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
          "フレームバッファを持たない 1 ライン描画（静的バッファ 480 B）により、内蔵 240×135 カラー LCD を表示しながら十分な空き SRAM を確保しています。本体の <strong>G0</strong> ボタンで LCD のバックライト／表示をオン／オフできます。SX1262 と RF スイッチ（<code>PI4IOE5V6408 P0</code>）は停止状態に保つため、GNSS 操作中に LoRa 電波は一切出ません。",
        summaryGuide: "Cardputer ADV: AT6668（GnssToolKit3 / GNSS Inspector）クイックガイド",
        guideSteps: [
          "Cap LoRa-1262 を Cardputer ADV 背面の 14 ピン拡張端子にしっかり装着し、Cardputer ADV を USB-C で PC に接続します。",
          "Cardputer ADV の COM ポートを使用中のアプリがあれば閉じます。",
          "<strong>Cardputer ADV に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒で LCD に <code>RAM 8N1</code> / <code>115200</code> が表示され、PC 側で <strong>新しい COM ポート</strong>（<em>Cardputer ADV UART Bridge</em>、<code>303A:4001</code>）が認識されます。",
          "<strong>GnssToolKit3</strong>（<code>.ubf</code> 更新）や <strong>LoRa-Device-GNSS-Inspector</strong> を起動し、新しく現れた COM ポート・<code>115200</code> bps で接続します。",
          "完了後は、Cardputer ADV 本体の物理 <strong>RST</strong> ボタンを押すと、手つかずの元の Flash ファームウェアへ戻ります。",
        ],
        summaryTrouble: "Cardputer ADV: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>起動後に前の COM ポートが消えた場合：</strong> 正常動作です。ブリッジ起動時に USB-Serial-JTAG（<code>303A:1001</code>）から専用 USB-OTG CDC-ACM（<code>303A:4001</code>）へ切り替わるため、新しく表示された COM ポートを選択してください。",
          "<strong>すでにブリッジが動作中の場合：</strong> USB-OTG ブリッジ動作中は <code>303A:1001</code> が無効になっているため、再度ロードする前に本体の物理 <strong>RST</strong> ボタンを 1 回押して通常起動へ戻してから再実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> 本体の <strong>G0</strong> ボタンを押しながら <strong>RST</strong> ボタンを短押し（または G0 を押しながら電源 ON）して ROM ダウンロードモードに入り、<em>自動リセットをスキップ</em> にチェックを入れて実行してください。",
          "<strong>AT6668 から NMEA がすぐ流れてこない場合：</strong> 直前に動作していたファームウェア（Plai など）が GNSS モジュールをスリープ状態にしている場合があります。コマンド送信（<code>$PCAS06,0*1B</code> 等）を行うとスリープから復帰します。",
          "<strong>USB-C を抜いても元に戻らない場合：</strong> 内蔵バッテリーの電源スイッチが ON のままです。物理 <strong>RST</strong> ボタンを押すか、電源スイッチを一度 OFF → ON にしてください。",
        ],
      },
      tlora_pager: {
        shortName: "T-LoRa Pager",
        loadBtn: "T-LoRa Pager に接続して RAM に起動",
        noteHtml:
          "<strong>LILYGO T-LoRa Pager について：</strong> 起動時に <code>XL9555</code> 経由で内蔵 u-blox <strong>MIA-M10Q</strong> の電源（<code>GPS_EN</code>）とリセット解除（<code>GPS_RST</code>）を自動実行し、USB-OTG CDC-ACM（<code>303A:4001</code> / <em>T-LoRa Pager UART Bridge</em>）へ切り替えます。起動後に <strong>新しい COM ポート</strong> が現れます（初期ボーレート <code>38400</code> bps）。",
        statusReady:
          "準備完了。LILYGO T-LoRa Pager を USB-C で接続し、上のボタンをクリックしてください。",
        successHeading:
          "T-LoRa Pager でブリッジが起動しました — 新しい USB CDC ポートへ接続してください",
        successSteps: [
          "T-LoRa Pager の 2.33 インチカラー LCD に <code>RAM 8N1</code>・<code>38400</code>・<code>MIA-M10Q GNSS BRIDGE G12/G4</code> が表示されていることを確認してください。",
          "数秒で PC に専用 USB CDC ポート（<em>T-LoRa Pager UART Bridge</em> / <code>303A:4001</code>）が列挙されます。<strong>LoRa-Device-GNSS-Inspector</strong>、<strong>u-center 2</strong>、<strong>PyGPSClient</strong> などのツールで <strong>新しく現れた COM ポート</strong>（既定 <code>38400 8N1</code>）へ接続し、UBX（<code>MON-VER</code> / L1S <code>RXM-SFRBX</code>）や NMEA を直接確認できます。",
          "作業が終わったら、T-LoRa Pager 本体の物理 <strong>RST</strong> ボタンを押して元の Flash ファームウェア（Meshtastic 等）へ戻してください（内蔵バッテリー駆動時は USB-C を抜いただけでは再起動しません）。",
        ],
        summaryWiring: "LILYGO T-LoRa Pager: 内蔵 GNSS・周辺ピン割り当て（G12 / G4）",
        wiringCaption: "LILYGO T-LoRa Pager (ESP32-S3) ↔ u-blox MIA-M10Q + XL9555",
        wiringHead: ["信号名", "T-LoRa Pager ピン", "ブリッジ側の役割", "オンボード接続先"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 12 (G12)</code>", "UART1 TX（ホスト → GNSS）", "MIA-M10Q <code>RX</code>"],
          ["GNSS RX", "<code>GPIO 4 (G4)</code>", "UART1 RX（GNSS → ホスト）", "MIA-M10Q <code>TX</code>"],
          ["GNSS 電源/RST", "<code>XL9555 (0x20) P4 / P7</code>", "起動時に自動通電 &amp; リセット解除", "<code>GPS_EN</code> / <code>GPS_RST</code> (I2C G3/G2)"],
          ["LoRa / 共有 SPI", "<code>G36 (CS) / G47 (RST)</code>", "CS=HIGH・RST=LOW で無線停止（SD/NFC 隔離）", "SX1262/LR1121 · SD (G21) · NFC (G39)"],
          ["LCD / 操作", "<code>ST7796 (G34–G38, G42)</code>", "960 B 行バッファ描画 · BOOT(G0)/ホイール押下(G7)で画面切替", "内蔵 2.33&quot; IPS LCD (480×222 · AW9364)"],
        ],
        wiringNote:
          "<code>XL9555</code>（<code>0x20</code>、I2C <code>SDA=3 / SCL=2</code>）により、スピーカー・ハプティック・キーボードバックライトをオフにしつつ GNSS 電源（<code>GPS_EN</code>）とリセット（<code>GPS_RST</code>）を確実に有効化します。LoRa 無線はリセット状態（<code>G47=LOW</code>）に保つため電波は出ません。ホイール押下（<code>G7</code>）または <strong>BOOT</strong> ボタン（<code>G0</code>）で LCD をオン／オフできます。",
        summaryGuide: "LILYGO T-LoRa Pager: GNSS 直接確認（GNSS Inspector / u-center 2）ガイド",
        guideSteps: [
          "LILYGO T-LoRa Pager をデータ通信対応の USB-C ケーブルで PC に接続します。",
          "T-LoRa Pager の COM ポートを使用中のアプリ（Meshtastic CLI / シリアルモニター等）があれば閉じます。",
          "<strong>T-LoRa Pager に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒で LCD に <code>RAM 8N1</code> / <code>38400</code> が表示され、PC 側で <strong>新しい COM ポート</strong>（<em>T-LoRa Pager UART Bridge</em>、<code>303A:4001</code>）が認識されます。",
          "<strong>LoRa-Device-GNSS-Inspector</strong>、<strong>u-center 2</strong>、<strong>PyGPSClient</strong>、またはシリアル端末で新しく現れた COM ポート（既定 <code>38400</code> bps、ボーレート変更にも自動追従）を開き、<code>UBX-MON-VER</code> 応答や NMEA / QZSS L1S 受信状況を確認します。",
          "完了後は、本体の物理 <strong>RST</strong> ボタンを押すと手つかずの元の Flash ファームウェアへ戻ります。",
        ],
        summaryTrouble: "LILYGO T-LoRa Pager: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>起動後に前の COM ポートが消えた場合：</strong> 正常動作です。ブリッジ起動時に <code>303A:1001</code> から専用 USB-OTG CDC-ACM（<code>303A:4001</code> / <em>T-LoRa Pager UART Bridge</em>）へ切り替わるため、新しく表示された COM ポートを選択してください。",
          "<strong>すでにブリッジが動作中の場合：</strong> USB-OTG ブリッジ動作中は <code>303A:1001</code> が無効になっているため、再度ロードする前に本体の物理 <strong>RST</strong> ボタンを 1 回押して通常起動へ戻してから再実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> 本体の <strong>BOOT</strong> ボタン（<code>G0</code>）を押しながら <strong>RST</strong> ボタンを短押しして ROM ダウンロードモードに入り、<em>自動リセットをスキップ</em> にチェックを入れて実行してください。",
          "<strong>USB-C を抜いても元に戻らない場合：</strong> 内蔵バッテリーで動作継続しています。本体の物理 <strong>RST</strong> ボタンを押して通常の Flash ファームウェアへ戻してください。",
        ],
      },
      t_deck_plus: {
        shortName: "T-Deck Plus",
        loadBtn: "T-Deck Plus に接続して RAM に起動",
        noteHtml:
          "<strong>LILYGO T-Deck Plus の GNSS ロット判別について：</strong> T-Deck Plus は製造ロットにより <strong>u-blox MIA-M10Q（38400 bps・L1S 対応）</strong> または <strong>Quectel L76K / AT6558R（9600 bps・L1S 非対応）</strong> が搭載されています。本ブリッジは <code>GPIO 10</code> 周辺電源を自動で有効化し、<code>303A:4001</code>（<em>T-Deck Plus UART Bridge</em>）経由でホスト側のボーレート変更（38400 / 9600 等）に自動追従して GNSS へ直接接続します。",
        statusReady:
          "準備完了。LILYGO T-Deck Plus の電源を ON にして USB-C で接続し、上のボタンをクリックしてください。",
        successHeading:
          "T-Deck Plus でブリッジが起動しました — 新しい USB CDC ポートへ接続してください",
        successSteps: [
          "T-Deck Plus の 2.8 インチカラー LCD に <code>RAM 8N1</code>・<code>38400</code>・<code>T-DECK PLUS GNSS G43/G44</code> が表示されていることを確認してください。",
          "数秒で PC に専用 USB CDC ポート（<em>T-Deck Plus UART Bridge</em> / <code>303A:4001</code>）が列挙されます。<strong>LoRa-Device-GNSS-Inspector</strong>、<strong>u-center 2</strong>、<strong>PyGPSClient</strong> 等で <strong>新しく現れた COM ポート</strong> に接続してください（u-blox M10 は <code>38400</code> bps、L76K は <code>9600</code> bps に自動追従します）。",
          "作業が終わったら、T-Deck Plus 側面の物理 <strong>RESET</strong> ボタンを押す（または電源スイッチを OFF → ON にする）と、手つかずの元の Flash ファームウェア（Meshtastic 等）へ戻ります。",
        ],
        summaryWiring: "LILYGO T-Deck Plus: 内蔵 GNSS・周辺ピン割り当て（G43 / G44）",
        wiringCaption: "LILYGO T-Deck Plus (ESP32-S3) ↔ 内蔵 GNSS (MIA-M10Q / L76K) + ST7789V",
        wiringHead: ["信号名", "T-Deck Plus ピン", "ブリッジ側の役割", "オンボード接続先"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 43 (G43)</code>", "UART1 TX（ホスト → GNSS）", "内蔵 GNSS <code>RX</code>"],
          ["GNSS RX", "<code>GPIO 44 (G44)</code>", "UART1 RX（GNSS → ホスト）", "内蔵 GNSS <code>TX</code>"],
          ["周辺電源", "<code>GPIO 10</code>", "起動時に HIGH 固定で周辺電源を有効化", "TFT・BL・GNSS・SD・トラックボール電源"],
          ["LoRa / 共有 SPI", "<code>G9 (CS) / G17 (RST)</code>", "CS=HIGH・RST=LOW で SX1262 停止（SD 隔離）", "SX1262 · MicroSD (<code>G39</code>)"],
          ["LCD / 操作", "<code>ST7789 (G11–G12, G40–G42)</code>", "640 B 行バッファ描画 · トラックボール押下(G0)で画面切替", "内蔵 2.8&quot; IPS LCD (320×240 · AW9364)"],
        ],
        wiringNote:
          "ESP32-S3 の <code>GPIO 43 / 44</code>（既定の UART0 ピン）からコンソール出力を完全無効化したうえで <code>UART1</code> に割り当てているため、透過的なバイナリ通信（UBX 等）が可能です。<strong>トラックボール押し込み（<code>G0</code>）</strong> で LCD の表示／バックライトをオン／オフできます。SX1262 はリセット状態（<code>G17=LOW</code>）に保つため電波は出ません。",
        summaryGuide: "LILYGO T-Deck Plus: GNSS 直接判別（GNSS Inspector / u-center 2）ガイド",
        guideSteps: [
          "LILYGO T-Deck Plus の電源スイッチを ON にし、USB-C ケーブルで PC に接続します。",
          "T-Deck Plus の COM ポートを使用中のアプリがあれば閉じます。",
          "<strong>T-Deck Plus に接続して RAM に起動</strong> をクリックし、<em>USB JTAG/serial debug unit</em>（Espressif <code>303A:1001</code>）を選択します。",
          "約 2 秒で LCD に <code>RAM 8N1</code> / <code>38400</code> が表示され、PC 側で <strong>新しい COM ポート</strong>（<em>T-Deck Plus UART Bridge</em>、<code>303A:4001</code>）が認識されます。",
          "<strong>LoRa-Device-GNSS-Inspector</strong> を実行する（または <strong>u-center 2</strong>・<strong>PyGPSClient</strong> 等で <code>38400</code> bps / <code>9600</code> bps を試す）ことで、搭載 GNSS チップ（u-blox MIA-M10Q か Quectel L76K か）と L1S 対応有無を直接確認できます。",
          "完了後は、側面の物理 <strong>RESET</strong> ボタンを押すか電源スイッチを OFF → ON にすると、元の Flash ファームウェアが起動します。",
        ],
        summaryTrouble: "LILYGO T-Deck Plus: トラブルシューティング・手動ダウンロードモード",
        troubleItems: [
          "<strong>起動後に前の COM ポートが消えた場合：</strong> 正常動作です。ブリッジ起動時に <code>303A:1001</code> から専用 USB-OTG CDC-ACM（<code>303A:4001</code> / <em>T-Deck Plus UART Bridge</em>）へ切り替わるため、新しく表示された COM ポートを選択してください。",
          "<strong>初期表示 38400 bps で ERR! が点滅する場合：</strong> 搭載 GNSS が Quectel L76K（既定 <code>9600</code> bps）の場合、38400 bps のままではフレーミングエラーが出ます。PC 側ツールから <code>9600</code> bps で接続すれば自動的に 9600 bps へ切り替わり、エラー表示も即座に消去されます。",
          "<strong>すでにブリッジが動作中の場合：</strong> USB-OTG ブリッジ動作中は <code>303A:1001</code> が無効になっているため、再度ロードする前に側面の物理 <strong>RESET</strong> ボタンを 1 回押して通常起動へ戻してから再実行してください。",
          "<strong>自動リセットに失敗する場合：</strong> <strong>トラックボールを押し込んだまま（<code>G0</code>）</strong> 側面の <strong>RESET</strong> ボタンを短押し（またはトラックボールを押しながら電源スイッチ ON）して ROM ダウンロードモードに入り、<em>自動リセットをスキップ</em> にチェックを入れて実行してください。",
          "<strong>USB-C を抜いても元に戻らない場合：</strong> 内蔵バッテリーの電源スイッチが ON のままです。物理 <strong>RESET</strong> ボタンを押すか、電源スイッチを一度 OFF → ON にしてください。",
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
              "それでも失敗する場合は、BOOT / G0（T-Deck はトラックボール）を押しながらリセットしてダウンロードモードに入り、「自動リセットをスキップ」を有効にしてお試しください。"
            );
          case "TARGET_CHIP_MISMATCH":
            return `安全のため中止しました：接続先のチップは ${d.detectedChipName || `ID ${d.detectedChipId}`}（chip_id=${d.detectedChipId}）ですが、ステップ 1 では ${d.expectedChipName} が選択されています。正しいデバイスを選択してください。`;
          case "ROM_TIMEOUT":
            return `ROM ブートローダーからの応答がタイムアウトしました（${d.timeoutMs} ms）。USB ケーブルや接続状態を確認してください。`;
          case "ROM_STATUS_ERROR":
            return `ROM ブートローダーがエラーを返しました（status=0x${(d.statusByte ?? 0).toString(16)}, err=0x${(d.errByte ?? 0).toString(16)}）。`;
          default:
            if (err?.name === "NetworkError" || err?.name === "InvalidStateError") {
              return `シリアルポートを開けませんでした（他のアプリが使用中の可能性があります）。GNSS ツール、シリアルモニター、Meshtastic アプリ等を閉じてから再試行してください。（${err.message}）`;
            }
            return err?.message || "不明なエラーが発生しました。";
        }
      },
    },
  },

  en: {
    meta: {
      title: "ESP32 Flashless UART Bridge — Web Loader",
      description:
        "Zero-dependency WebSerial RAM loader for M5Stack Unit C6L / Cardputer ADV and LILYGO T-LoRa Pager / T-Deck Plus: run a multi-baud USB-UART bridge in SRAM with zero flash or eFuse writes.",
    },
    text: {
      eyebrow: "ESP32 Flashless UART Bridge · ESP32-C6 / ESP32-S3",
      h1: "ESP32 Flashless UART Bridge",
      subtitle:
        "Temporarily turn supported ESP32-C6 / ESP32-S3 boards (M5Stack / LILYGO) into a multi-baud USB-UART bridge straight from Chrome or Edge — running 100% in internal RAM with zero CLI tools and zero writes to flash or eFuses. Ideal for direct GNSS inspection (LoRa-Device-GNSS-Inspector, u-center 2, PyGPSClient) and AT6668 updates (GnssToolKit3).",
      badgeSram: "Runs 100% in RAM",
      badgeNoFlash: "Zero Flash / eFuse Writes",
      badgeNoReset: "USB-Reset Immune",
      badgeBaud: "Multi-Baud (300–4M bps)",
      step1Heading: "Select your device",
      c6lCardDesc: "External Grove port (G4 / G5) — e.g. Unit GPS",
      c6lCardMeta: '0.66" OLED · Same COM port · 115200',
      cpadvCardDesc: "Cap LoRa-1262 built-in GNSS (G13 / G15)",
      cpadvCardMeta: '1.14" Color LCD · New COM port · 115200',
      pagerCardDesc: "Built-in GNSS (G12 / G4 · u-blox MIA-M10Q)",
      pagerCardMeta: '2.33" Color LCD · New COM port · 38400',
      tdeckCardDesc: "Built-in GNSS (G43 / G44 · M10 / L76K)",
      tdeckCardMeta: '2.8" Color LCD · New COM port · 38400',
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
        "ESP32 Flashless UART Bridge · Pure ESP32-C6 / ESP32-S3 RAM loader · Zero external dependencies · Flash & eFuse are never touched.",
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
          "Open <strong>GnssToolKit3</strong>, <strong>LoRa-Device-GNSS-Inspector</strong>, or any serial tool on the <strong>same COM port</strong> at <code>115200 8N1</code>. Baud switches work automatically, and closing/reopening the port will <strong>not</strong> reset the C6L.",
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
        summaryGuide: "Unit C6L: GNSS Tools (GnssToolKit3 / GNSS Inspector) Quick Guide",
        guideSteps: [
          "Plug your GNSS module (e.g. M5Stack Unit GPS v1.1) into the Unit C6L's Grove port, then connect Unit C6L to your PC via USB-C.",
          "Close any serial monitor or Meshtastic app currently holding the C6L's COM port.",
          "Click <strong>Connect &amp; Load Unit C6L into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the green banner appears and the OLED shows <code>RAM 8N1</code> / <code>115200</code>.",
          "Open <strong>GnssToolKit3</strong> (for AT6668 <code>.ubf</code> updates) or <strong>LoRa-Device-GNSS-Inspector</strong> on the same COM port at <code>115200</code> bps.",
          "After finishing, press the physical <strong>RESET</strong> button or replug USB-C to restore your flashed firmware.",
        ],
        summaryTrouble: "Unit C6L: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Already running the bridge?</strong> Because USB DTR/RTS reset is intentionally disabled while the bridge runs, clicking Load again cannot auto-reset the C6L. Press the physical <strong>RESET</strong> button once (returning to normal flash firmware), wait 1 second, then click Load again.",
          "<strong>Auto-reset still fails?</strong> Hold the Unit C6L's side <strong>BOOT</strong> button while plugging in USB-C (or hold BOOT while tapping RESET), check <em>Skip auto-reset</em>, and click Load.",
          "<strong>Port busy on Windows?</strong> Close any GNSS tool, serial monitor, Meshtastic app, or other browser tabs using WebSerial on the same COM port.",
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
          "Within 1–2 seconds a dedicated USB CDC serial port (<em>Cardputer ADV UART Bridge</em>, <code>303A:4001</code>) appears automatically with built-in OS drivers. Open <strong>GnssToolKit3</strong> or <strong>LoRa-Device-GNSS-Inspector</strong> on that <strong>new COM port</strong> at <code>115200 8N1</code> — baud switches work automatically and closing/reopening the port never resets the device.",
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
          "The built-in 240×135 color ST7789V2 LCD renders directly via a 480-byte scanline buffer (zero framebuffer). Press the <strong>G0</strong> button to sleep/wake the LCD (deferred automatically during serial bursts). The SX1262 radio and RF switch (<code>PI4IOE5V6408 P0</code>) remain isolated and off.",
        summaryGuide: "Cardputer ADV: AT6668 (GnssToolKit3 / GNSS Inspector) Quick Guide",
        guideSteps: [
          "Seat the Cap LoRa-1262 onto the Cardputer ADV rear 14-pin EXT header and connect Cardputer ADV to your PC via USB-C.",
          "Close any serial monitor or app currently using the Cardputer ADV's COM port.",
          "Click <strong>Connect &amp; Load Cardputer ADV into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the LCD shows <code>RAM 8N1</code> / <code>115200</code> and the new COM port (<em>Cardputer ADV UART Bridge</em>, <code>303A:4001</code>) enumerates.",
          "Open <strong>GnssToolKit3</strong> (<code>.ubf</code> updates) or <strong>LoRa-Device-GNSS-Inspector</strong> on the newly appeared COM port at <code>115200</code> bps.",
          "When done, press the physical <strong>RST</strong> button to boot back into your untouched flash firmware.",
        ],
        summaryTrouble: "Cardputer ADV: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Old COM port disappeared after loading?</strong> That is expected: Cardputer ADV switches from USB-Serial-JTAG (<code>303A:1001</code>) to dedicated USB-OTG CDC-ACM (<code>303A:4001</code>) when the bridge starts. Pick the newly appeared COM port.",
          "<strong>Already running the bridge?</strong> Because USB-OTG CDC replaces <code>303A:1001</code> while the bridge runs, press the physical <strong>RST</strong> button once to return to normal flash firmware before loading again.",
          "<strong>Auto-reset fails?</strong> Hold the <strong>G0</strong> button while tapping <strong>RST</strong> (or hold G0 while switching power ON) to enter ROM download mode, check <em>Skip auto-reset</em>, and click Load.",
          "<strong>No NMEA sentences immediately on connect?</strong> Firmware previously running on the Cardputer ADV (such as Plai) may have put the AT6668 GNSS chip into standby sleep. Sending any command (e.g. <code>$PCAS06,0*1B</code>) wakes it immediately.",
          "<strong>Unplugging USB-C didn't exit bridge mode?</strong> If the battery switch is ON, the Cardputer ADV stays powered from its internal battery. Press the physical <strong>RST</strong> button or toggle the power switch OFF → ON.",
        ],
      },
      tlora_pager: {
        shortName: "T-LoRa Pager",
        loadBtn: "Connect & Load T-LoRa Pager into RAM",
        noteHtml:
          "<strong>LILYGO T-LoRa Pager note:</strong> On startup, the bridge powers on the onboard u-blox <strong>MIA-M10Q</strong> and releases its reset via <code>XL9555</code> (<code>GPS_EN</code> / <code>GPS_RST</code>), then switches USB to native USB-OTG CDC-ACM (<code>303A:4001</code>, <em>T-LoRa Pager UART Bridge</em>). Connect your GNSS tool to the <strong>newly enumerated COM port</strong> (default <code>38400 8N1</code>).",
        statusReady: "Ready. Connect LILYGO T-LoRa Pager via USB-C and click above.",
        successHeading:
          "T-LoRa Pager bridge is running in RAM — connect to the new USB CDC port",
        successSteps: [
          "Confirm your T-LoRa Pager 2.33&quot; color LCD shows <code>RAM 8N1</code>, <code>38400</code>, and <code>MIA-M10Q GNSS BRIDGE G12/G4</code>.",
          "Within 1–2 seconds a dedicated USB CDC serial port (<em>T-LoRa Pager UART Bridge</em>, <code>303A:4001</code>) enumerates with built-in OS drivers. Open <strong>LoRa-Device-GNSS-Inspector</strong>, <strong>u-center 2</strong>, <strong>PyGPSClient</strong>, or any serial terminal on that <strong>new COM port</strong> at <code>38400 8N1</code> to inspect UBX (<code>MON-VER</code> / L1S <code>RXM-SFRBX</code>) and NMEA directly.",
          "When finished, press the physical <strong>RST</strong> button on the T-LoRa Pager to boot right back into your untouched flash firmware (e.g. Meshtastic).",
        ],
        summaryWiring: "LILYGO T-LoRa Pager: Onboard GNSS & Peripheral Pinout (G12 / G4)",
        wiringCaption: "LILYGO T-LoRa Pager (ESP32-S3) ↔ u-blox MIA-M10Q + XL9555",
        wiringHead: ["Signal", "T-LoRa Pager Pin", "Bridge Role", "Onboard Target"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 12 (G12)</code>", "UART1 TX (Host → GNSS)", "MIA-M10Q <code>RX</code>"],
          ["GNSS RX", "<code>GPIO 4 (G4)</code>", "UART1 RX (GNSS → Host)", "MIA-M10Q <code>TX</code>"],
          ["GNSS Power/RST", "<code>XL9555 (0x20) P4 / P7</code>", "Auto-powers rail &amp; releases reset at boot", "<code>GPS_EN</code> / <code>GPS_RST</code> (I2C G3/G2)"],
          ["LoRa / Shared SPI", "<code>G36 (CS) / G47 (RST)</code>", "CS=HIGH, RST=LOW holds radio off (SD/NFC deselected)", "SX1262/LR1121 · SD (G21) · NFC (G39)"],
          ["LCD / Controls", "<code>ST7796 (G34–G38, G42)</code>", "960 B scanline renderer · BOOT(G0) / wheel press(G7) toggles LCD", 'Built-in 2.33" IPS LCD (480×222 · AW9364)'],
        ],
        wiringNote:
          "Via the onboard <code>XL9555</code> (<code>0x20</code> on I2C <code>SDA=3, SCL=2</code>), the bridge powers on the MIA-M10Q (<code>GPS_EN</code>) and cleanly releases <code>GPS_RST</code> while keeping speaker amp, haptics, and keyboard backlight off. The LoRa transceiver is held in hardware reset (<code>G47=LOW</code>) so no RF is emitted. Press the rotary wheel (<code>G7</code>) or <strong>BOOT</strong> button (<code>G0</code>) to toggle the LCD.",
        summaryGuide: "LILYGO T-LoRa Pager: Direct GNSS Inspection (GNSS Inspector / u-center 2) Guide",
        guideSteps: [
          "Connect your LILYGO T-LoRa Pager to your PC using a data-capable USB-C cable.",
          "Close any serial monitor or Meshtastic app currently holding the Pager's COM port.",
          "Click <strong>Connect &amp; Load T-LoRa Pager into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the LCD shows <code>RAM 8N1</code> / <code>38400</code> and the new COM port (<em>T-LoRa Pager UART Bridge</em>, <code>303A:4001</code>) enumerates.",
          "Open <strong>LoRa-Device-GNSS-Inspector</strong>, <strong>u-center 2</strong>, or <strong>PyGPSClient</strong> on the new COM port (default <code>38400</code> bps; dynamically tracks host baud changes) to inspect <code>UBX-MON-VER</code>, NMEA, and QZSS L1S capability directly.",
          "When done, press the physical <strong>RST</strong> button to return to your untouched flash firmware.",
        ],
        summaryTrouble: "LILYGO T-LoRa Pager: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Old COM port disappeared after loading?</strong> That is expected: the bridge switches from USB-Serial-JTAG (<code>303A:1001</code>) to dedicated USB-OTG CDC-ACM (<code>303A:4001</code>, <em>T-LoRa Pager UART Bridge</em>). Select the newly appeared COM port.",
          "<strong>Already running the bridge?</strong> Because USB-OTG CDC replaces <code>303A:1001</code> while the bridge runs, press the physical <strong>RST</strong> button once to return to normal flash firmware before loading again.",
          "<strong>Auto-reset fails?</strong> Hold the <strong>BOOT</strong> button (<code>G0</code>) while tapping <strong>RST</strong> to enter ROM download mode, check <em>Skip auto-reset</em>, and click Load.",
          "<strong>Unplugging USB-C didn't exit bridge mode?</strong> The Pager stays powered from its internal battery. Press the physical <strong>RST</strong> button to boot back into your flash firmware.",
        ],
      },
      t_deck_plus: {
        shortName: "T-Deck Plus",
        loadBtn: "Connect & Load T-Deck Plus into RAM",
        noteHtml:
          "<strong>LILYGO T-Deck Plus GNSS lot detection:</strong> Depending on production batch, T-Deck Plus ships with either a <strong>u-blox MIA-M10Q (38400 bps, QZSS L1S capable)</strong> or a <strong>Quectel L76K / AT6558R (9600 bps, no L1S)</strong>. This bridge enables the <code>GPIO 10</code> peripheral rail automatically and exposes the GNSS over <code>303A:4001</code> (<em>T-Deck Plus UART Bridge</em>) with automatic multi-baud switching (38400 / 9600 / etc.).",
        statusReady: "Ready. Power ON LILYGO T-Deck Plus, connect USB-C, and click above.",
        successHeading:
          "T-Deck Plus bridge is running in RAM — connect to the new USB CDC port",
        successSteps: [
          "Confirm your T-Deck Plus 2.8&quot; color LCD shows <code>RAM 8N1</code>, <code>38400</code>, and <code>T-DECK PLUS GNSS G43/G44</code>.",
          "Within 1–2 seconds a dedicated USB CDC serial port (<em>T-Deck Plus UART Bridge</em>, <code>303A:4001</code>) enumerates with built-in OS drivers. Open <strong>LoRa-Device-GNSS-Inspector</strong>, <strong>u-center 2</strong>, or <strong>PyGPSClient</strong> on that <strong>new COM port</strong> (u-blox M10 uses <code>38400</code> bps; L76K uses <code>9600</code> bps — baud changes follow automatically).",
          "When finished, press the side physical <strong>RESET</strong> button (or toggle the power switch OFF → ON) to return to your untouched flash firmware (e.g. Meshtastic).",
        ],
        summaryWiring: "LILYGO T-Deck Plus: Onboard GNSS & Peripheral Pinout (G43 / G44)",
        wiringCaption: "LILYGO T-Deck Plus (ESP32-S3) ↔ Onboard GNSS (MIA-M10Q / L76K) + ST7789V",
        wiringHead: ["Signal", "T-Deck Plus Pin", "Bridge Role", "Onboard Target"],
        wiringRows: [
          ["GNSS TX", "<code>GPIO 43 (G43)</code>", "UART1 TX (Host → GNSS)", "Onboard GNSS <code>RX</code>"],
          ["GNSS RX", "<code>GPIO 44 (G44)</code>", "UART1 RX (GNSS → Host)", "Onboard GNSS <code>TX</code>"],
          ["Peripheral PWR", "<code>GPIO 10</code>", "Driven HIGH at boot to power rails", "TFT · Backlight · GNSS · SD · Trackball"],
          ["LoRa / Shared SPI", "<code>G9 (CS) / G17 (RST)</code>", "CS=HIGH, RST=LOW holds SX1262 off (SD deselected)", "SX1262 · MicroSD (<code>G39</code>)"],
          ["LCD / Button", "<code>ST7789 (G11–G12, G40–G42)</code>", "640 B scanline renderer · Trackball click(G0) toggles LCD", 'Built-in 2.8" IPS LCD (320×240 · AW9364)'],
        ],
        wiringNote:
          "<code>GPIO 43 / 44</code> (the default ESP32-S3 UART0 pins) have all console logs disabled and are cleanly routed to <code>UART1</code> for transparent binary (UBX) and NMEA passthrough. Press the <strong>trackball button (<code>G0</code>)</strong> to toggle the LCD on/off. The SX1262 radio stays held in reset (<code>G17=LOW</code>) with zero RF output.",
        summaryGuide: "LILYGO T-Deck Plus: Direct GNSS Inspection (GNSS Inspector / u-center 2) Guide",
        guideSteps: [
          "Switch ON your LILYGO T-Deck Plus and connect it to your PC via USB-C.",
          "Close any serial monitor or Meshtastic app currently holding the T-Deck's COM port.",
          "Click <strong>Connect &amp; Load T-Deck Plus into RAM</strong> and pick <em>USB JTAG/serial debug unit</em> (Espressif <code>303A:1001</code>).",
          "Wait ~2 seconds until the LCD shows <code>RAM 8N1</code> / <code>38400</code> and the new COM port (<em>T-Deck Plus UART Bridge</em>, <code>303A:4001</code>) enumerates.",
          "Run <strong>LoRa-Device-GNSS-Inspector</strong> (or open <strong>u-center 2</strong> / <strong>PyGPSClient</strong> at <code>38400</code> bps for M10 or <code>9600</code> bps for L76K) on the new COM port to verify the exact GNSS module and QZSS L1S capability.",
          "When done, press the physical <strong>RESET</strong> button (or flip the power switch OFF → ON) to boot back into your untouched flash firmware.",
        ],
        summaryTrouble: "LILYGO T-Deck Plus: Troubleshooting & Manual Download Mode",
        troubleItems: [
          "<strong>Old COM port disappeared after loading?</strong> That is expected: the bridge switches from USB-Serial-JTAG (<code>303A:1001</code>) to dedicated USB-OTG CDC-ACM (<code>303A:4001</code>, <em>T-Deck Plus UART Bridge</em>). Select the newly appeared COM port.",
          "<strong>Flashing ERR! badge at boot (38400 bps)?</strong> If your T-Deck Plus has a Quectel L76K module (default <code>9600</code> bps), 38400 bps will see framing errors until your host app opens the port at <code>9600</code> bps — the bridge switches immediately and clears the indicator.",
          "<strong>Already running the bridge?</strong> Because USB-OTG CDC replaces <code>303A:1001</code> while the bridge runs, press the physical <strong>RESET</strong> button once to return to normal flash firmware before loading again.",
          "<strong>Auto-reset fails?</strong> Hold the <strong>trackball button (<code>G0</code>)</strong> pressed while tapping the side <strong>RESET</strong> button (or while flipping the power switch ON) to enter ROM download mode, check <em>Skip auto-reset</em>, and click Load.",
          "<strong>Unplugging USB-C didn't exit bridge mode?</strong> If the battery switch is ON, the T-Deck Plus remains powered by its battery. Press the physical <strong>RESET</strong> button or toggle the power switch OFF → ON.",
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
          return `Could not open serial port (it may be busy in another app). Close any GNSS tool, serial monitor, or Meshtastic app and try again. (${err.message})`;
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
    const saved =
      window.localStorage.getItem(LANG_STORAGE_KEY) ||
      window.localStorage.getItem(LEGACY_LANG_STORAGE_KEY);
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
    const saved =
      window.localStorage.getItem(DEVICE_STORAGE_KEY) ||
      window.localStorage.getItem(LEGACY_DEVICE_STORAGE_KEY);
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
