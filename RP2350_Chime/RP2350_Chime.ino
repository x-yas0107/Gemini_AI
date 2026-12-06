/*
 * ============================================================================
 * Project Name : RP2350_Chime
 * File Name    : RP2350_Chime.ino
 * Version      : v0.07
 * Target Board : SpotPear RP2350-LCD-0.85 (RP2350A / GC9107 128x128 IPS)
 * Environment  : Arduino IDE (arduino-pico core)
 * DAC          : PCM5102A (I2S: BCK=GP0, LCK=GP1, DIN=GP2, SCK=GND)
 * ----------------------------------------------------------------------------
 * Change History:
 *   v0.07 (2026-12-06)
 *     - SDカード(FAT32)ルート直下のWAVファイル自動リスト化(最大32件)を実装
 *     - メニューに 7.SD FILE を追加 (半角英数字・最大18文字表示、エンコーダー選択)
 *     - 6.SOURCE = SD WAV 時に選択中のWAVファイル(16bit/44.1kHz ステレオ・モノラル両対応)を
 *       リアルタイム再生する機能を追加 (レベルメーター/FFT表示・ESC停止・音量調整対応)
 *     - ホーム画面に選択中WAVファイル名を表示、3秒長押し保存(SAVE)に選択状態を保存
 *   v0.06 (2026-12-06)
 *     - ロータリーエンコーダー(GP3/GP8)の読み取りを割り込み処理(attachInterrupt)へ変更
 *       (LCD描画中の回転取りこぼし・誤動作を解消)
 *   v0.05 (2026-12-06)
 *     - 学校チャイム(SCHOOL_MELODY)の第1フレーズ音階を修正
 *       (A5-G5-F5-C5 -> F5-A5-G5-C5: ファ・ラ・ソ・ド)
 *   v0.04 (2026-12-06)
 *     - 6.SOURCE に SCHOOL (学校のチャイム: ウェストミンスターの鐘 4フレーズ) を追加
 *       (0:PINPON / 1:SCHOOL / 2:SD WAV)
 *     - 同時発音数を 2ボイス -> 4ボイス へ拡張し、学校チャイムの余韻重ね鳴りに対応
 *     - ホーム画面に現在の音源モード (SCHOOL / SD WAV) を表示
 *   v0.03 (2026-12-06)
 *     - 外部コネクタ(H1/H2)実配線に合わせて操作系GPIO割付を変更
 *       (ENC_B:GP8, ENC_SW:GP9, FUNC:GP10, ESC:GP11, START:GP26)
 *     - GC9107液晶の色反転および赤青入替を修正 (MADCTL:0x00, INVOFF:0x20)
 *   v0.02 (2026-12-06)
 *     - Arduino IDEのプロトタイプ自動生成によるコンパイルエラー対策として
 *       Voice構造体定義をファイル上部へ移動
 *   v0.01 (2026-12-06)
 *     - 初版作成
 *     - デュアルコア構成実装 (Core0: LCD/UI/EEPROM/SD, Core1: I2S音声合成/解析)
 *     - PCM5102A向け 高純度サイン波2ボイス重ね鳴りピンポン音源実装
 *     - ピン長さ / ポン長さ / 音程 / 余韻 / メーター切替 / 音源切替(SD拡張枠) 実装
 *     - GC9107 0.85インチLCD 直接SPI1フレームバッファ描画実装 (外部ライブラリ不要)
 *     - 鳴動中リアルタイム レベルメーター & 8バンド簡易FFT表示実装
 *     - チャタリング対策(50ms) & SAVE画面3秒長押し安全フラッシュ保存実装
 * ============================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <I2S.h>
#include <EEPROM.h>
#include <SD.h>
#include <math.h>
#include <string.h>

// ============================================================================
// ピン定義 (H1/H2コネクタ実仕様準拠)
// ============================================================================
// DAC (PCM5102A) -> H1 (1-3番)
constexpr uint8_t PIN_I2S_BCK   = 0;   // GP0  (H1-1) -> BCK (LRCKは自動でGP1)
constexpr uint8_t PIN_I2S_LCK   = 1;   // GP1  (H1-2) -> LCK
constexpr uint8_t PIN_I2S_DIN   = 2;   // GP2  (H1-3) -> DIN

// 操作系 (すべて内部プルアップ / GND接続) -> H1 (4-8番), H2 (6番)
constexpr uint8_t PIN_ENC_A     = 3;   // GP3  (H1-4) -> ロータリーエンコーダー A相
constexpr uint8_t PIN_ENC_B     = 8;   // GP8  (H1-5) -> ロータリーエンコーダー B相
constexpr uint8_t PIN_ENC_SW    = 9;   // GP9  (H1-6) -> エンコーダー押下 (決定 / 3秒保存)
constexpr uint8_t PIN_SW_FUNC   = 10;  // GP10 (H1-7) -> SW1 (FUNC: メニュー開閉)
constexpr uint8_t PIN_SW_ESC    = 11;  // GP11 (H1-8) -> SW2 (ESC: 戻る / キャンセル)
constexpr uint8_t PIN_SW_START  = 26;  // GP26 (H2-6) -> スタートSW (チャイム鳴動専用)

// 内蔵LCD (GC9107 / SPI1)
constexpr uint8_t PIN_LCD_DC    = 12;  // GP12 -> SPI1_RX (DC)
constexpr uint8_t PIN_LCD_CS    = 13;  // GP13 -> SPI1_CSn (CS)
constexpr uint8_t PIN_LCD_SCK   = 14;  // GP14 -> SPI1_SCK (SCL)
constexpr uint8_t PIN_LCD_SDA   = 15;  // GP15 -> SPI1_TX (SDA)

// 内蔵MicroSD (SPI0)
constexpr uint8_t PIN_SD_MISO   = 16;  // GP16 -> SPI0_RX
constexpr uint8_t PIN_SD_CS     = 17;  // GP17 -> SPI0_CSn
constexpr uint8_t PIN_SD_SCK    = 18;  // GP18 -> SPI0_SCK
constexpr uint8_t PIN_SD_MOSI   = 19;  // GP19 -> SPI0_TX

// ============================================================================
// 定数・設定構造体
// ============================================================================
constexpr uint32_t SAMPLE_RATE     = 44100;
constexpr uint16_t LCD_W           = 128;
constexpr uint16_t LCD_H           = 128;
constexpr uint32_t DEBOUNCE_MS     = 50;
constexpr uint32_t SAVE_HOLD_MS    = 3000;
constexpr uint32_t SETTINGS_MAGIC  = 0x52503232; // "RP22" (v0.07)
constexpr uint8_t  MAX_VOICES      = 4;
constexpr uint8_t  SOURCE_COUNT    = 3; // 0:PINPON, 1:SCHOOL, 2:SD WAV
constexpr uint8_t  MAX_WAV_FILES   = 32;
constexpr uint8_t  MAX_WAV_NAME    = 32;

// RGB565 カラー定義
constexpr uint16_t COL_BLACK   = 0x0000;
constexpr uint16_t COL_WHITE   = 0xFFFF;
constexpr uint16_t COL_CYAN    = 0x07FF;
constexpr uint16_t COL_BLUE    = 0x001F;
constexpr uint16_t COL_NAVY    = 0x000F;
constexpr uint16_t COL_GREEN   = 0x07E0;
constexpr uint16_t COL_YELLOW  = 0xFFE0;
constexpr uint16_t COL_ORANGE  = 0xFD20;
constexpr uint16_t COL_RED     = 0xF800;
constexpr uint16_t COL_GRAY    = 0x4208;
constexpr uint16_t COL_DGRAY   = 0x2104;

// 音程プリセット (ピン周波数Hz, ポン周波数Hz, 学校チャイム用ピッチ倍率)
struct PitchPreset {
  const char* name;
  float pinFreq;
  float ponFreq;
  float schoolScale;
};

constexpr uint8_t PITCH_PRESET_COUNT = 4;
const PitchPreset PITCH_PRESETS[PITCH_PRESET_COUNT] = {
  { "CLASSIC", 659.25f, 523.25f, 1.000f }, // E5 -> C5 (定番)
  { "HIGH",    783.99f, 659.25f, 1.122f }, // G5 -> E5 (明るめ / +2半音)
  { "CLEAR",   880.00f, 698.46f, 1.260f }, // A5 -> F5 (澄んだ高音 / +4半音)
  { "SOFT",    587.33f, 440.00f, 0.891f }  // D5 -> A4 (落ち着いた音 / -2半音)
};

// 学校のチャイム (ウェストミンスターの鐘: Fメジャー 4フレーズ 16音)
struct ChimeNote {
  float    freqHz;      // 基準周波数
  uint16_t stepMs;      // 次の音までの間隔(ms)
  uint16_t decayBaseMs; // この音の基準減衰時間(ms)
};

constexpr uint8_t SCHOOL_NOTE_COUNT = 16;
const ChimeNote SCHOOL_MELODY[SCHOOL_NOTE_COUNT] = {
  // フレーズ1: キーン コーン カーン コーン (F5 - A5 - G5 - C5)
  { 698.46f,  680, 1100 },
  { 880.00f,  680, 1100 },
  { 783.99f,  680, 1100 },
  { 523.25f, 1450, 2100 },
  // フレーズ2: キーン コーン カーン コーン (F5 - G5 - A5 - F5)
  { 698.46f,  680, 1100 },
  { 783.99f,  680, 1100 },
  { 880.00f,  680, 1100 },
  { 698.46f, 1450, 2100 },
  // フレーズ3: キーン コーン カーン コーン (A5 - F5 - G5 - C5)
  { 880.00f,  680, 1100 },
  { 698.46f,  680, 1100 },
  { 783.99f,  680, 1100 },
  { 523.25f, 1450, 2100 },
  // フレーズ4: キーン コーン カーン コーン (C5 - G5 - A5 - F5)
  { 523.25f,  680, 1100 },
  { 783.99f,  680, 1100 },
  { 880.00f,  680, 1100 },
  { 698.46f, 2200, 2800 }
};

// フラッシュ保存対象の設定構造体
struct ChimeSettings {
  uint32_t magic;
  uint16_t pinLenMs;     // ピンの長さ (150 - 1500 ms)
  uint16_t ponLenMs;     // ポンの長さ (300 - 3000 ms)
  uint8_t  pitchIndex;   // 音程プリセット (0 - 3)
  uint8_t  decayLevel;   // 余韻の伸び (1 - 10)
  uint8_t  meterMode;    // 0: LEVEL METER, 1: FFT SPECTRUM
  uint8_t  soundSource;  // 0: PINPON, 1: SCHOOL, 2: SD WAV
  uint8_t  wavIndex;     // 選択中のSD WAVファイル番号 (0 - MAX_WAV_FILES-1)
  uint8_t  volumePct;    // 音量 (10 - 100 %)
  uint16_t checksum;
};

// 音声合成用ボイス構造体 (プロトタイプ自動生成対策のため上部へ配置)
struct Voice {
  bool     active;
  float    phase;
  float    phaseInc;
  float    phaseInc2;  // 極めて澄んだベル感を出す微小な2倍音
  float    phase2;
  float    env;
  float    decayCoeff;
  uint32_t sampleCount;
  uint32_t attackSamples;
};

// WAVファイル再生用情報構造体
struct WavPlayerState {
  File     file;
  bool     active;
  uint16_t channels;       // 1:モノラル, 2:ステレオ
  uint32_t sampleRate;
  uint16_t bitsPerSample;
  uint32_t remainingBytes;
};

ChimeSettings g_settings;
ChimeSettings g_backupSettings;

// SDカード状態・ファイル一覧 (Core0初期化後に確定、以降はCore1から読み取り専用)
bool          g_sdAvailable = false;
volatile bool g_sdReady     = false;
uint8_t       g_wavCount    = 0;
char          g_wavFiles[MAX_WAV_FILES][MAX_WAV_NAME];

// ============================================================================
// コア間共有変数 (Core0 <-> Core1)
// ============================================================================
volatile bool     g_triggerChime   = false;
volatile bool     g_stopChime      = false;
volatile bool     g_isPlaying      = false;
volatile float    g_visLevelL      = 0.0f;
volatile float    g_visLevelR      = 0.0f;
volatile float    g_visPeak        = 0.0f;
volatile uint8_t  g_fftBands[8]    = {0};
volatile uint8_t  g_activeStage    = 0; // 0:Idle, 1:PIN, 2:PON, 3:SCHOOL, 4:SD WAV

// ============================================================================
// UI・メニュー状態管理
// ============================================================================
enum UiState : uint8_t {
  UI_HOME = 0,
  UI_MENU = 1,
  UI_EDIT = 2,
  UI_SAVE = 3
};

enum MenuItem : uint8_t {
  MENU_PIN_LEN = 0,
  MENU_PON_LEN,
  MENU_PITCH,
  MENU_DECAY,
  MENU_METER,
  MENU_SOURCE,
  MENU_SD_FILE,
  MENU_VOLUME,
  MENU_SAVE,
  MENU_COUNT
};

const char* MENU_LABELS[MENU_COUNT] = {
  "1.PIN LEN",
  "2.PON LEN",
  "3.PITCH",
  "4.DECAY",
  "5.METER",
  "6.SOURCE",
  "7.SD FILE",
  "8.VOLUME",
  "9.SAVE [3s]"
};

UiState  g_uiState         = UI_HOME;
uint8_t  g_menuCursor      = 0;
bool     g_saveArmed       = false;
bool     g_saveCompleted   = false;
uint32_t g_savePressStart  = 0;
uint32_t g_saveNoticeUntil = 0;

// ============================================================================
// ボタン・エンコーダー管理 (チャタリング対策 50ms / 割り込み読み取り)
// ============================================================================
struct DebouncedButton {
  uint8_t  pin;
  bool     stableState;
  bool     lastRawState;
  uint32_t lastChangeMs;
  bool     fellFlag;
  bool     roseFlag;

  void begin(uint8_t p) {
    pin = p;
    pinMode(pin, INPUT_PULLUP);
    stableState  = (digitalRead(pin) == LOW);
    lastRawState = stableState;
    lastChangeMs = millis();
    fellFlag     = false;
    roseFlag     = false;
  }

  void update() {
    fellFlag = false;
    roseFlag = false;
    bool raw = (digitalRead(pin) == LOW);
    uint32_t now = millis();
    if (raw != lastRawState) {
      lastRawState = raw;
      lastChangeMs = now;
    }
    if ((now - lastChangeMs) >= DEBOUNCE_MS) {
      if (raw != stableState) {
        stableState = raw;
        if (stableState) fellFlag = true;
        else             roseFlag = true;
      }
    }
  }

  bool isPressed() const { return stableState; }
  bool wasPressed() const { return fellFlag; }
  bool wasReleased() const { return roseFlag; }
};

DebouncedButton btnEncSw;
DebouncedButton btnFunc;
DebouncedButton btnEsc;
DebouncedButton btnStart;

// ロータリーエンコーダー割り込み状態管理
volatile int8_t  g_encAccum = 0;
volatile uint8_t g_encPrev  = 0;
volatile int16_t g_encSteps = 0;
const int8_t ENC_TABLE[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

void encoderISR() {
  uint8_t curr = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  if (curr != g_encPrev) {
    uint8_t idx = (g_encPrev << 2) | curr;
    g_encAccum += ENC_TABLE[idx];
    g_encPrev = curr;
    if (g_encAccum >= 4) {
      g_encAccum = 0;
      g_encSteps++;
    } else if (g_encAccum <= -4) {
      g_encAccum = 0;
      g_encSteps--;
    }
  }
}

void initEncoder() {
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  g_encPrev = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), encoderISR, CHANGE);
}

int8_t readEncoderStep() {
  int8_t step = 0;
  noInterrupts();
  if (g_encSteps > 0) {
    g_encSteps--;
    step = 1;
  } else if (g_encSteps < 0) {
    g_encSteps++;
    step = -1;
  }
  interrupts();
  return step;
}

// ============================================================================
// SDカード WAVファイル一覧スキャン (起動時Core0実行)
// ============================================================================
bool isWavExtension(const char* name) {
  size_t len = strlen(name);
  if (len < 5) return false;
  const char* ext = name + len - 4;
  return (ext[0] == '.') &&
         (ext[1] == 'w' || ext[1] == 'W') &&
         (ext[2] == 'a' || ext[2] == 'A') &&
         (ext[3] == 'v' || ext[3] == 'V');
}

void scanSdWavFiles() {
  g_wavCount = 0;
  if (!g_sdAvailable) return;

  File root = SD.open("/");
  if (!root) return;

  while (g_wavCount < MAX_WAV_FILES) {
    File entry = root.openNextFile();
    if (!entry) break;

    if (!entry.isDirectory()) {
      const char* rawName = entry.name();
      if (rawName && rawName[0] == '/') rawName++; // 先頭スラッシュ除去
      // 隠しファイル(._等)を除外し、.WAV拡張子のみ登録
      if (rawName && rawName[0] != '.' && isWavExtension(rawName)) {
        strncpy(g_wavFiles[g_wavCount], rawName, MAX_WAV_NAME - 1);
        g_wavFiles[g_wavCount][MAX_WAV_NAME - 1] = '\0';
        g_wavCount++;
      }
    }
    entry.close();
  }
  root.close();

  // ファイル名を昇順ソート
  for (uint8_t i = 0; i + 1 < g_wavCount; i++) {
    for (uint8_t j = i + 1; j < g_wavCount; j++) {
      if (strcasecmp(g_wavFiles[i], g_wavFiles[j]) > 0) {
        char tmp[MAX_WAV_NAME];
        strcpy(tmp, g_wavFiles[i]);
        strcpy(g_wavFiles[i], g_wavFiles[j]);
        strcpy(g_wavFiles[j], tmp);
      }
    }
  }
}

// ============================================================================
// 設定デフォルト・チェックサム・EEPROM読み書き
// ============================================================================
uint16_t calcChecksum(const ChimeSettings& s) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(&s);
  uint16_t sum = 0;
  size_t len = sizeof(ChimeSettings) - sizeof(uint16_t);
  for (size_t i = 0; i < len; i++) {
    sum = (uint16_t)((sum * 31) + p[i]);
  }
  return sum;
}

void setDefaultSettings(ChimeSettings& s) {
  s.magic       = SETTINGS_MAGIC;
  s.pinLenMs    = 450;
  s.ponLenMs    = 1400;
  s.pitchIndex  = 0;
  s.decayLevel  = 6;
  s.meterMode   = 0;
  s.soundSource = 0;
  s.wavIndex    = 0;
  s.volumePct   = 80;
  s.checksum    = calcChecksum(s);
}

void loadSettings() {
  EEPROM.begin(256);
  ChimeSettings tmp;
  EEPROM.get(0, tmp);
  if (tmp.magic == SETTINGS_MAGIC && tmp.checksum == calcChecksum(tmp)) {
    // 範囲チェック
    tmp.pinLenMs    = constrain(tmp.pinLenMs, 150, 1500);
    tmp.ponLenMs    = constrain(tmp.ponLenMs, 300, 3000);
    tmp.pitchIndex  = (tmp.pitchIndex < PITCH_PRESET_COUNT) ? tmp.pitchIndex : 0;
    tmp.decayLevel  = constrain(tmp.decayLevel, 1, 10);
    tmp.meterMode   = (tmp.meterMode <= 1) ? tmp.meterMode : 0;
    tmp.soundSource = (tmp.soundSource < SOURCE_COUNT) ? tmp.soundSource : 0;
    tmp.wavIndex    = (tmp.wavIndex < MAX_WAV_FILES) ? tmp.wavIndex : 0;
    tmp.volumePct   = constrain(tmp.volumePct, 10, 100);
    g_settings = tmp;
  } else {
    setDefaultSettings(g_settings);
  }
}

void saveSettingsToFlash() {
  // 安全のため再生停止を要求してからフラッシュ書き込み
  g_stopChime = true;
  delay(20);

  g_settings.magic    = SETTINGS_MAGIC;
  g_settings.checksum = calcChecksum(g_settings);
  EEPROM.put(0, g_settings);
  EEPROM.commit();
}

// ============================================================================
// GC9107 0.85インチLCD 直接SPI1ドライバ + フレームバッファ
// ============================================================================
uint16_t g_fb[LCD_W * LCD_H];

// 5x7 基本ASCIIフォント (0x20 - 0x5F)
const uint8_t FONT5X7[][5] = {
  {0x00,0x00,0x00,0x00,0x00}, // ' '
  {0x00,0x00,0x5F,0x00,0x00}, // '!'
  {0x00,0x07,0x00,0x07,0x00}, // '"'
  {0x14,0x7F,0x14,0x7F,0x14}, // '#'
  {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
  {0x23,0x13,0x08,0x64,0x62}, // '%'
  {0x36,0x49,0x55,0x22,0x50}, // '&'
  {0x00,0x05,0x03,0x00,0x00}, // apostrophe
  {0x00,0x1C,0x22,0x41,0x00}, // '('
  {0x00,0x41,0x22,0x1C,0x00}, // ')'
  {0x14,0x08,0x3E,0x08,0x14}, // '*'
  {0x08,0x08,0x3E,0x08,0x08}, // '+'
  {0x00,0x50,0x30,0x00,0x00}, // ','
  {0x08,0x08,0x08,0x08,0x08}, // '-'
  {0x00,0x60,0x60,0x00,0x00}, // '.'
  {0x20,0x10,0x08,0x04,0x02}, // '/'
  {0x3E,0x51,0x49,0x45,0x3E}, // '0'
  {0x00,0x42,0x7F,0x40,0x00}, // '1'
  {0x42,0x61,0x51,0x49,0x46}, // '2'
  {0x21,0x41,0x45,0x4B,0x31}, // '3'
  {0x18,0x14,0x12,0x7F,0x10}, // '4'
  {0x27,0x45,0x45,0x45,0x39}, // '5'
  {0x3C,0x4A,0x49,0x49,0x30}, // '6'
  {0x01,0x71,0x09,0x05,0x03}, // '7'
  {0x36,0x49,0x49,0x49,0x36}, // '8'
  {0x06,0x49,0x49,0x29,0x1E}, // '9'
  {0x00,0x36,0x36,0x00,0x00}, // ':'
  {0x00,0x56,0x36,0x00,0x00}, // ';'
  {0x08,0x14,0x22,0x41,0x00}, // '<'
  {0x14,0x14,0x14,0x14,0x14}, // '='
  {0x00,0x41,0x22,0x14,0x08}, // '>'
  {0x02,0x01,0x51,0x09,0x06}, // '?'
  {0x32,0x49,0x79,0x41,0x3E}, // '@'
  {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
  {0x7F,0x49,0x49,0x49,0x36}, // 'B'
  {0x3E,0x41,0x41,0x41,0x22}, // 'C'
  {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
  {0x7F,0x49,0x49,0x49,0x41}, // 'E'
  {0x7F,0x09,0x09,0x09,0x01}, // 'F'
  {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
  {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
  {0x00,0x41,0x7F,0x41,0x00}, // 'I'
  {0x20,0x40,0x41,0x3F,0x01}, // 'J'
  {0x7F,0x08,0x14,0x22,0x41}, // 'K'
  {0x7F,0x40,0x40,0x40,0x40}, // 'L'
  {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
  {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
  {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
  {0x7F,0x09,0x09,0x09,0x06}, // 'P'
  {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
  {0x7F,0x09,0x19,0x29,0x46}, // 'R'
  {0x46,0x49,0x49,0x49,0x31}, // 'S'
  {0x01,0x01,0x7F,0x01,0x01}, // 'T'
  {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
  {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
  {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
  {0x63,0x14,0x08,0x14,0x63}, // 'X'
  {0x07,0x08,0x70,0x08,0x07}, // 'Y'
  {0x61,0x51,0x49,0x45,0x43}, // 'Z'
  {0x00,0x7F,0x41,0x41,0x00}, // '['
  {0x02,0x04,0x08,0x10,0x20}, // backslash
  {0x00,0x41,0x41,0x7F,0x00}, // ']'
  {0x04,0x02,0x01,0x02,0x04}, // '^'
  {0x40,0x40,0x40,0x40,0x40}  // '_'
};

static inline uint16_t swap16(uint16_t v) {
  return (uint16_t)((v >> 8) | (v << 8));
}

void lcdCmd(uint8_t cmd) {
  digitalWrite(PIN_LCD_DC, LOW);
  digitalWrite(PIN_LCD_CS, LOW);
  SPI1.transfer(cmd);
  digitalWrite(PIN_LCD_CS, HIGH);
}

void lcdData(uint8_t data) {
  digitalWrite(PIN_LCD_DC, HIGH);
  digitalWrite(PIN_LCD_CS, LOW);
  SPI1.transfer(data);
  digitalWrite(PIN_LCD_CS, HIGH);
}

void lcdInit() {
  pinMode(PIN_LCD_DC, OUTPUT);
  pinMode(PIN_LCD_CS, OUTPUT);
  digitalWrite(PIN_LCD_CS, HIGH);

  SPI1.setSCK(PIN_LCD_SCK);
  SPI1.setTX(PIN_LCD_SDA);
  SPI1.begin();
  SPI1.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));

  delay(50);
  lcdCmd(0x01); // Software Reset
  delay(120);

  lcdCmd(0xFE);
  lcdCmd(0xEF);

  lcdCmd(0xB0); lcdData(0xC0);
  lcdCmd(0xB1); lcdData(0x80);
  lcdCmd(0xB2); lcdData(0x27);
  lcdCmd(0xB3); lcdData(0x13);
  lcdCmd(0xB6); lcdData(0x19);
  lcdCmd(0xB7); lcdData(0x05);
  lcdCmd(0xAC); lcdData(0xC8);
  lcdCmd(0xAB); lcdData(0x0F);

  lcdCmd(0x3A); lcdData(0x05); // 16-bit RGB565
  lcdCmd(0x36); lcdData(0x00); // MADCTL (RGB)

  lcdCmd(0xB4); lcdData(0x04);
  lcdCmd(0xA8); lcdData(0x08);
  lcdCmd(0xB8); lcdData(0x08);
  lcdCmd(0xEA); lcdData(0x02);
  lcdCmd(0xE8); lcdData(0x2A);
  lcdCmd(0xE9); lcdData(0x47);
  lcdCmd(0xE7); lcdData(0x5F);

  lcdCmd(0xC6); lcdData(0x21);
  lcdCmd(0xC7); lcdData(0x15);

  lcdCmd(0xF0);
  const uint8_t g1[14] = {0x1D,0x38,0x09,0x4D,0x92,0x2F,0x35,0x52,0x1E,0x0C,0x04,0x12,0x14,0x1F};
  for (int i = 0; i < 14; i++) lcdData(g1[i]);

  lcdCmd(0xF1);
  const uint8_t g2[14] = {0x16,0x40,0x1C,0x54,0xA9,0x2D,0x2E,0x56,0x10,0x0D,0x0C,0x1A,0x14,0x1E};
  for (int i = 0; i < 14; i++) lcdData(g2[i]);

  lcdCmd(0x20); // Display Inversion Off (黒背景・通常色)
  lcdCmd(0x11); // Sleep Out
  delay(120);
  lcdCmd(0x29); // Display On
  delay(20);
}

void lcdFlush() {
  // 0.85inch GC9107 (128x128) 表示領域設定
  lcdCmd(0x2A);
  lcdData(0x00); lcdData(0x00);
  lcdData(0x00); lcdData(LCD_W - 1);

  lcdCmd(0x2B);
  lcdData(0x00); lcdData(0x00);
  lcdData(0x00); lcdData(LCD_H - 1);

  lcdCmd(0x2C);
  digitalWrite(PIN_LCD_DC, HIGH);
  digitalWrite(PIN_LCD_CS, LOW);
  SPI1.transfer(reinterpret_cast<uint8_t*>(g_fb), sizeof(g_fb));
  digitalWrite(PIN_LCD_CS, HIGH);
}

// ============================================================================
// フレームバッファ基本描画関数
// ============================================================================
void fbClear(uint16_t color) {
  uint16_t sc = swap16(color);
  for (uint32_t i = 0; i < LCD_W * LCD_H; i++) {
    g_fb[i] = sc;
  }
}

void fbPixel(int x, int y, uint16_t color) {
  if (x < 0 || x >= LCD_W || y < 0 || y >= LCD_H) return;
  g_fb[y * LCD_W + x] = swap16(color);
}

void fbFillRect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  int x0 = max(0, x);
  int y0 = max(0, y);
  int x1 = min((int)LCD_W, x + w);
  int y1 = min((int)LCD_H, y + h);
  uint16_t sc = swap16(color);
  for (int yy = y0; yy < y1; yy++) {
    uint16_t* row = &g_fb[yy * LCD_W];
    for (int xx = x0; xx < x1; xx++) {
      row[xx] = sc;
    }
  }
}

void fbDrawRect(int x, int y, int w, int h, uint16_t color) {
  fbFillRect(x, y, w, 1, color);
  fbFillRect(x, y + h - 1, w, 1, color);
  fbFillRect(x, y, 1, h, color);
  fbFillRect(x + w - 1, y, 1, h, color);
}

void fbDrawChar(int x, int y, char c, uint16_t fg, uint8_t scale) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  if (c < 0x20 || c > 0x5F) c = ' ';
  const uint8_t* glyph = FONT5X7[c - 0x20];
  for (int col = 0; col < 5; col++) {
    uint8_t bits = glyph[col];
    for (int row = 0; row < 7; row++) {
      if (bits & (1 << row)) {
        fbFillRect(x + col * scale, y + row * scale, scale, scale, fg);
      }
    }
  }
}

void fbDrawText(int x, int y, const char* str, uint16_t fg, uint8_t scale = 1) {
  int cx = x;
  while (*str) {
    fbDrawChar(cx, y, *str, fg, scale);
    cx += 6 * scale;
    str++;
  }
}

void fbDrawTextClipped(int x, int y, const char* str, uint16_t fg, uint8_t maxChars, uint8_t scale = 1) {
  int cx = x;
  uint8_t count = 0;
  while (*str && count < maxChars) {
    fbDrawChar(cx, y, *str, fg, scale);
    cx += 6 * scale;
    str++;
    count++;
  }
}

// ============================================================================
// Core 1: I2S高音質4ボイス合成 & SD WAV再生 & リアルタイム音響解析エンジン
// ============================================================================
I2S g_i2s(OUTPUT);

Voice          g_voices[MAX_VOICES];
WavPlayerState g_wav = { File(), false, 2, 44100, 16, 0 };

// 8バンド簡易スペクトラム解析用 (Goertzel法: 低負荷・高精度)
constexpr float FFT_CENTER_FREQS[8] = {
  350.0f, 440.0f, 523.25f, 659.25f, 783.99f, 880.0f, 1174.66f, 1567.98f
};
float g_goertzelCoeff[8];

void initSpectrumAnalyzer() {
  for (int b = 0; b < 8; b++) {
    float omega = 2.0f * (float)M_PI * FFT_CENTER_FREQS[b] / (float)SAMPLE_RATE;
    g_goertzelCoeff[b] = 2.0f * cosf(omega);
  }
}

void clearAllVoices() {
  for (int i = 0; i < MAX_VOICES; i++) {
    g_voices[i].active = false;
    g_voices[i].env    = 0.0f;
  }
}

void stopWavPlayback() {
  if (g_wav.active) {
    g_wav.file.close();
    g_wav.active         = false;
    g_wav.remainingBytes = 0;
  }
}

// WAVファイル(16bit PCM)を開き、dataチャンク先頭へシーク
bool startWavPlayback(const char* filename) {
  stopWavPlayback();
  if (!g_sdReady || !g_sdAvailable || !filename || filename[0] == '\0') {
    return false;
  }

  char path[MAX_WAV_NAME + 2];
  snprintf(path, sizeof(path), "/%s", filename);
  File f = SD.open(path, FILE_READ);
  if (!f) return false;

  uint8_t riff[12];
  if (f.read(riff, 12) != 12 ||
      memcmp(riff, "RIFF", 4) != 0 ||
      memcmp(riff + 8, "WAVE", 4) != 0) {
    f.close();
    return false;
  }

  bool     foundFmt      = false;
  bool     foundData     = false;
  uint16_t audioFormat   = 0;
  uint16_t numChannels   = 0;
  uint32_t sampleRate    = 0;
  uint16_t bitsPerSample = 0;
  uint32_t dataSize      = 0;

  while (f.available() >= 8) {
    uint8_t hdr[8];
    if (f.read(hdr, 8) != 8) break;
    uint32_t chunkSize = (uint32_t)hdr[4] |
                         ((uint32_t)hdr[5] << 8) |
                         ((uint32_t)hdr[6] << 16) |
                         ((uint32_t)hdr[7] << 24);

    if (memcmp(hdr, "fmt ", 4) == 0) {
      if (chunkSize < 16) break;
      uint8_t fmt[16];
      if (f.read(fmt, 16) != 16) break;
      audioFormat   = (uint16_t)(fmt[0] | (fmt[1] << 8));
      numChannels   = (uint16_t)(fmt[2] | (fmt[3] << 8));
      sampleRate    = (uint32_t)fmt[4] | ((uint32_t)fmt[5] << 8) |
                      ((uint32_t)fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
      bitsPerSample = (uint16_t)(fmt[14] | (fmt[15] << 8));
      if (chunkSize > 16) {
        f.seek(f.position() + (chunkSize - 16));
      }
      foundFmt = true;
    } else if (memcmp(hdr, "data", 4) == 0) {
      dataSize  = chunkSize;
      foundData = true;
      break;
    } else {
      // 未対応チャンク(LIST/JUNK等)をスキップ (偶数バイト境界補正)
      uint32_t skip = chunkSize + (chunkSize & 1);
      f.seek(f.position() + skip);
    }
  }

  // 非圧縮PCM(1)・16bit・モノラル/ステレオのみ再生許可
  if (!foundFmt || !foundData || audioFormat != 1 ||
      bitsPerSample != 16 || (numChannels != 1 && numChannels != 2) ||
      dataSize == 0) {
    f.close();
    return false;
  }

  g_wav.file           = f;
  g_wav.active         = true;
  g_wav.channels       = numChannels;
  g_wav.sampleRate     = sampleRate;
  g_wav.bitsPerSample  = bitsPerSample;
  g_wav.remainingBytes = dataSize;
  return true;
}

void triggerVoice(Voice& v, float freqHz, uint16_t durationMs, uint8_t decayLevel) {
  v.active        = true;
  v.phase         = 0.0f;
  v.phase2        = 0.0f;
  v.phaseInc      = 2.0f * (float)M_PI * freqHz / (float)SAMPLE_RATE;
  v.phaseInc2     = 2.0f * (float)M_PI * (freqHz * 2.0f) / (float)SAMPLE_RATE;
  v.env           = 1.0f;
  v.sampleCount   = 0;
  v.attackSamples = (SAMPLE_RATE * 4) / 1000; // 4ms滑らか立ち上がり (クリック音ゼロ)

  // 長さと余韻レベルから指数減衰係数を算出
  float tauSec = ((float)durationMs / 1000.0f) * (0.28f + 0.06f * (float)decayLevel);
  if (tauSec < 0.08f) tauSec = 0.08f;
  v.decayCoeff = expf(-1.0f / (tauSec * (float)SAMPLE_RATE));
}

// 空きボイスまたは最も減衰したボイスを割り当てて発音
void playNoteOnPool(float freqHz, uint16_t durationMs, uint8_t decayLevel) {
  int slot = 0;
  float minEnv = 2.0f;
  for (int i = 0; i < MAX_VOICES; i++) {
    if (!g_voices[i].active) {
      slot = i;
      break;
    }
    if (g_voices[i].env < minEnv) {
      minEnv = g_voices[i].env;
      slot = i;
    }
  }
  triggerVoice(g_voices[slot], freqHz, durationMs, decayLevel);
}

bool anyVoiceActive() {
  for (int i = 0; i < MAX_VOICES; i++) {
    if (g_voices[i].active) return true;
  }
  return false;
}

float renderVoice(Voice& v) {
  if (!v.active) return 0.0f;

  // 滑らかなアタックエンベロープ
  float attackGain = 1.0f;
  if (v.sampleCount < v.attackSamples) {
    attackGain = (float)v.sampleCount / (float)v.attackSamples;
  }

  // 純粋サイン波(96%) + 微小2倍音(4%: 立ち上がりの澄んだ金属感のみ)
  float s1 = sinf(v.phase);
  float s2 = sinf(v.phase2) * (v.env * v.env); // 倍音は素早く消え純粋な余韻へ
  float out = (s1 * 0.96f + s2 * 0.04f) * v.env * attackGain;

  v.phase += v.phaseInc;
  if (v.phase >= 2.0f * (float)M_PI) v.phase -= 2.0f * (float)M_PI;

  v.phase2 += v.phaseInc2;
  if (v.phase2 >= 2.0f * (float)M_PI) v.phase2 -= 2.0f * (float)M_PI;

  v.env *= v.decayCoeff;
  v.sampleCount++;

  if (v.env < 0.00025f) {
    v.active = false;
    v.env = 0.0f;
  }
  return out;
}

void setup1() {
  clearAllVoices();
  initSpectrumAnalyzer();

  g_i2s.setBCLK(PIN_I2S_BCK); // GP0=BCK, GP1=LRCK
  g_i2s.setDATA(PIN_I2S_DIN); // GP2=DIN
  g_i2s.setBitsPerSample(16);
  g_i2s.setBuffers(4, 128, 0);
  g_i2s.begin(SAMPLE_RATE);
}

void loop1() {
  // シーケンサ状態 (0:Idle, 1:PINPON, 2:SCHOOL)
  static uint8_t  seqMode         = 0;
  static uint8_t  seqIndex        = 0;
  static uint32_t seqDelaySamples = 0;
  static uint32_t seqSampleTimer  = 0;

  // 停止要求チェック
  if (g_stopChime) {
    g_stopChime   = false;
    clearAllVoices();
    stopWavPlayback();
    seqMode       = 0;
    seqIndex      = 0;
    g_isPlaying   = false;
    g_activeStage = 0;
  }

  // 鳴動トリガーチェック
  if (g_triggerChime) {
    g_triggerChime = false;
    clearAllVoices();
    stopWavPlayback();
    seqMode = 0;

    const PitchPreset& p = PITCH_PRESETS[g_settings.pitchIndex];

    if (g_settings.soundSource == 2) {
      // SD WAV 再生開始
      if (g_sdReady && g_sdAvailable && g_wavCount > 0) {
        uint8_t idx = (g_settings.wavIndex < g_wavCount) ? g_settings.wavIndex : 0;
        if (startWavPlayback(g_wavFiles[idx])) {
          g_isPlaying   = true;
          g_activeStage = 4; // SD WAV
        }
      }
    } else if (g_settings.soundSource == 1) {
      // 学校チャイム (ウェストミンスターの鐘) 開始
      seqMode         = 2;
      seqIndex        = 0;
      const ChimeNote& n = SCHOOL_MELODY[0];
      playNoteOnPool(n.freqHz * p.schoolScale, n.decayBaseMs, g_settings.decayLevel);
      seqDelaySamples = (uint32_t)n.stepMs * (SAMPLE_RATE / 1000);
      seqSampleTimer  = 0;
      g_isPlaying     = true;
      g_activeStage   = 3; // SCHOOL
    } else {
      // ピンポン開始
      seqMode         = 1;
      seqIndex        = 0;
      playNoteOnPool(p.pinFreq, g_settings.pinLenMs, g_settings.decayLevel);
      seqDelaySamples = (uint32_t)g_settings.pinLenMs * (SAMPLE_RATE / 1000);
      seqSampleTimer  = 0;
      g_isPlaying     = true;
      g_activeStage   = 1; // PIN
    }
  }

  // 1ブロック (128サンプル ≒ 2.9ms) まとめて生成＆解析
  constexpr int BLOCK_SIZE = 128;
  float sumSqL = 0.0f;
  float sumSqR = 0.0f;
  float q1[8]  = {0};
  float q2[8]  = {0};
  float volPct = (float)g_settings.volumePct / 100.0f;

  if (g_wav.active) {
    // SDカードWAVストリーミング再生
    static int16_t wavBuf[BLOCK_SIZE * 2];
    uint32_t bytesPerFrame = g_wav.channels * 2;
    uint32_t wantBytes     = BLOCK_SIZE * bytesPerFrame;
    if (wantBytes > g_wav.remainingBytes) {
      wantBytes = g_wav.remainingBytes;
    }

    int gotBytes = 0;
    if (wantBytes > 0) {
      gotBytes = g_wav.file.read(reinterpret_cast<uint8_t*>(wavBuf), wantBytes);
      if (gotBytes < 0) gotBytes = 0;
    }

    int gotFrames = gotBytes / (int)bytesPerFrame;
    if ((uint32_t)gotBytes >= g_wav.remainingBytes || gotFrames == 0) {
      g_wav.remainingBytes = 0;
    } else {
      g_wav.remainingBytes -= (uint32_t)gotBytes;
    }

    for (int i = 0; i < BLOCK_SIZE; i++) {
      int16_t rawL = 0;
      int16_t rawR = 0;
      if (i < gotFrames) {
        if (g_wav.channels == 2) {
          rawL = wavBuf[i * 2];
          rawR = wavBuf[i * 2 + 1];
        } else {
          rawL = wavBuf[i];
          rawR = rawL;
        }
      }

      int16_t outL = (int16_t)((float)rawL * volPct);
      int16_t outR = (int16_t)((float)rawR * volPct);
      g_i2s.write16(outL, outR);

      float fL = (float)outL / 32768.0f;
      float fR = (float)outR / 32768.0f;
      float fM = (fL + fR) * 0.5f;
      sumSqL += fL * fL;
      sumSqR += fR * fR;

      for (int b = 0; b < 8; b++) {
        float q0 = g_goertzelCoeff[b] * q1[b] - q2[b] + fM;
        q2[b] = q1[b];
        q1[b] = q0;
      }
    }

    if (g_wav.remainingBytes == 0 || gotFrames < BLOCK_SIZE) {
      stopWavPlayback();
    }
  } else {
    // 内蔵シンセ (ピンポン / 学校チャイム)
    float volScale = volPct * 28000.0f;

    for (int i = 0; i < BLOCK_SIZE; i++) {
      // シーケンサ進行
      if (seqMode == 1) {
        // ピンポン: ポン発音タイミング待ち
        seqSampleTimer++;
        if (seqSampleTimer >= seqDelaySamples) {
          seqMode = 0;
          const PitchPreset& p = PITCH_PRESETS[g_settings.pitchIndex];
          playNoteOnPool(p.ponFreq, g_settings.ponLenMs, g_settings.decayLevel);
          g_activeStage = 2; // PON
        }
      } else if (seqMode == 2) {
        // 学校チャイム: 次の音へ進行
        seqSampleTimer++;
        if (seqSampleTimer >= seqDelaySamples) {
          seqIndex++;
          if (seqIndex < SCHOOL_NOTE_COUNT) {
            const PitchPreset& p = PITCH_PRESETS[g_settings.pitchIndex];
            const ChimeNote& n = SCHOOL_MELODY[seqIndex];
            playNoteOnPool(n.freqHz * p.schoolScale, n.decayBaseMs, g_settings.decayLevel);
            seqDelaySamples = (uint32_t)n.stepMs * (SAMPLE_RATE / 1000);
            seqSampleTimer  = 0;
          } else {
            seqMode = 0;
          }
        }
      }

      float mix = 0.0f;
      for (int v = 0; v < MAX_VOICES; v++) {
        if (g_voices[v].active) {
          mix += renderVoice(g_voices[v]);
        }
      }
      mix *= 0.55f;

      // ソフトクリッピング保護
      if (mix > 0.98f)  mix = 0.98f;
      if (mix < -0.98f) mix = -0.98f;

      int16_t pcm = (int16_t)(mix * volScale);
      g_i2s.write16(pcm, pcm);

      sumSqL += mix * mix;
      sumSqR += mix * mix;

      // 簡易8バンドGoertzel更新
      for (int b = 0; b < 8; b++) {
        float q0 = g_goertzelCoeff[b] * q1[b] - q2[b] + mix;
        q2[b] = q1[b];
        q1[b] = q0;
      }
    }
  }

  // 鳴動状態更新
  if (seqMode == 0 && !anyVoiceActive() && !g_wav.active) {
    g_isPlaying   = false;
    g_activeStage = 0;
  }

  // ビジュアライザ用レベル更新
  float rmsL   = sqrtf(sumSqL / (float)BLOCK_SIZE);
  float rmsR   = sqrtf(sumSqR / (float)BLOCK_SIZE);
  float levelL = constrain(rmsL * 2.4f, 0.0f, 1.0f);
  float levelR = constrain(rmsR * 2.4f, 0.0f, 1.0f);
  g_visLevelL  = g_visLevelL * 0.65f + levelL * 0.35f;
  g_visLevelR  = g_visLevelR * 0.65f + levelR * 0.35f;

  float levelMax = max(levelL, levelR);
  if (levelMax > g_visPeak) {
    g_visPeak = levelMax;
  } else {
    g_visPeak *= 0.97f;
  }

  // 8バンドFFT出力更新 (0 - 100)
  for (int b = 0; b < 8; b++) {
    float mag2 = q1[b] * q1[b] + q2[b] * q2[b] - q1[b] * q2[b] * g_goertzelCoeff[b];
    if (mag2 < 0.0f) mag2 = 0.0f;
    float mag = sqrtf(mag2) / (float)(BLOCK_SIZE / 2);
    float scaled = constrain(mag * 130.0f, 0.0f, 100.0f);
    uint8_t prev = g_fftBands[b];
    g_fftBands[b] = (uint8_t)(prev * 0.55f + scaled * 0.45f);
  }
}

// ============================================================================
// Core 0: UI処理 & 画面描画
// ============================================================================
void adjustCurrentSetting(int8_t step) {
  switch (g_menuCursor) {
    case MENU_PIN_LEN:
      g_settings.pinLenMs = (uint16_t)constrain((int)g_settings.pinLenMs + step * 25, 150, 1500);
      break;
    case MENU_PON_LEN:
      g_settings.ponLenMs = (uint16_t)constrain((int)g_settings.ponLenMs + step * 50, 300, 3000);
      break;
    case MENU_PITCH: {
      int v = (int)g_settings.pitchIndex + step;
      if (v < 0) v = PITCH_PRESET_COUNT - 1;
      if (v >= PITCH_PRESET_COUNT) v = 0;
      g_settings.pitchIndex = (uint8_t)v;
      break;
    }
    case MENU_DECAY:
      g_settings.decayLevel = (uint8_t)constrain((int)g_settings.decayLevel + step, 1, 10);
      break;
    case MENU_METER:
      g_settings.meterMode = (g_settings.meterMode == 0) ? 1 : 0;
      break;
    case MENU_SOURCE: {
      int v = (int)g_settings.soundSource + step;
      if (v < 0) v = SOURCE_COUNT - 1;
      if (v >= SOURCE_COUNT) v = 0;
      g_settings.soundSource = (uint8_t)v;
      break;
    }
    case MENU_SD_FILE:
      if (g_wavCount > 0) {
        int v = (int)g_settings.wavIndex + step;
        if (v < 0) v = g_wavCount - 1;
        if (v >= g_wavCount) v = 0;
        g_settings.wavIndex = (uint8_t)v;
      }
      break;
    case MENU_VOLUME:
      g_settings.volumePct = (uint8_t)constrain((int)g_settings.volumePct + step * 5, 10, 100);
      break;
    default:
      break;
  }
}

void formatMenuValue(uint8_t idx, char* buf, size_t len) {
  switch (idx) {
    case MENU_PIN_LEN: snprintf(buf, len, "%uMS", g_settings.pinLenMs); break;
    case MENU_PON_LEN: snprintf(buf, len, "%uMS", g_settings.ponLenMs); break;
    case MENU_PITCH:   snprintf(buf, len, "%s", PITCH_PRESETS[g_settings.pitchIndex].name); break;
    case MENU_DECAY:   snprintf(buf, len, "LV %u", g_settings.decayLevel); break;
    case MENU_METER:   snprintf(buf, len, "%s", g_settings.meterMode == 0 ? "LEVEL" : "FFT"); break;
    case MENU_SOURCE:
      if (g_settings.soundSource == 0)      snprintf(buf, len, "PINPON");
      else if (g_settings.soundSource == 1) snprintf(buf, len, "SCHOOL");
      else                                  snprintf(buf, len, "%s", g_sdAvailable ? "SD WAV" : "NO SD");
      break;
    case MENU_SD_FILE:
      if (!g_sdAvailable) {
        snprintf(buf, len, "NO SD");
      } else if (g_wavCount == 0) {
        snprintf(buf, len, "NO FILE");
      } else {
        uint8_t fi = (g_settings.wavIndex < g_wavCount) ? g_settings.wavIndex : 0;
        // メニュー一覧用: 最大9文字表示
        snprintf(buf, len, "%.9s", g_wavFiles[fi]);
      }
      break;
    case MENU_VOLUME:  snprintf(buf, len, "%u%%", g_settings.volumePct); break;
    case MENU_SAVE:    snprintf(buf, len, "HOLD 3S"); break;
    default:           buf[0] = '\0'; break;
  }
}

void handleUiInput() {
  btnEncSw.update();
  btnFunc.update();
  btnEsc.update();
  btnStart.update();
  int8_t encStep = readEncoderStep();

  // スタートSWはどの画面からでもチャイム鳴動
  if (btnStart.wasPressed()) {
    g_triggerChime = true;
  }

  switch (g_uiState) {
    case UI_HOME:
      if (btnFunc.wasPressed()) {
        g_uiState = UI_MENU;
      } else if (btnEsc.wasPressed()) {
        g_stopChime = true;
      }
      break;

    case UI_MENU:
      if (encStep != 0) {
        int next = (int)g_menuCursor + encStep;
        if (next < 0) next = MENU_COUNT - 1;
        if (next >= MENU_COUNT) next = 0;
        g_menuCursor = (uint8_t)next;
      }
      if (btnEncSw.wasPressed()) {
        if (g_menuCursor == MENU_SAVE) {
          g_uiState       = UI_SAVE;
          g_saveArmed     = false; // 一度離すまで安全ロック
          g_saveCompleted = false;
        } else {
          g_backupSettings = g_settings;
          g_uiState        = UI_EDIT;
        }
      } else if (btnFunc.wasPressed() || btnEsc.wasPressed()) {
        g_uiState = UI_HOME;
      }
      break;

    case UI_EDIT:
      if (encStep != 0) {
        adjustCurrentSetting(encStep);
      }
      if (btnEncSw.wasPressed()) {
        // 決定（メモリ上へ反映）
        g_uiState = UI_MENU;
      } else if (btnEsc.wasPressed()) {
        // 変更キャンセル
        g_settings = g_backupSettings;
        g_uiState  = UI_MENU;
      } else if (btnFunc.wasPressed()) {
        // 編集中にFUNCで試し鳴らし
        g_triggerChime = true;
      }
      break;

    case UI_SAVE:
      if (btnEsc.wasPressed() || btnFunc.wasPressed()) {
        g_uiState = UI_MENU;
        break;
      }
      // 安全設計: SAVE画面遷移後に一度ボタンが離されてから長押しを有効化
      if (!g_saveArmed) {
        if (!btnEncSw.isPressed()) {
          g_saveArmed = true;
        }
      } else if (!g_saveCompleted) {
        if (btnEncSw.wasPressed()) {
          g_savePressStart = millis();
        }
        if (btnEncSw.isPressed() && g_savePressStart > 0) {
          uint32_t held = millis() - g_savePressStart;
          if (held >= SAVE_HOLD_MS) {
            saveSettingsToFlash();
            g_saveCompleted   = true;
            g_saveNoticeUntil = millis() + 1500;
          }
        } else {
          g_savePressStart = 0;
        }
      } else {
        if (millis() > g_saveNoticeUntil) {
          g_uiState = UI_MENU;
        }
      }
      break;
  }
}

void drawVisualizerScreen() {
  fbClear(COL_BLACK);

  // ヘッダー
  fbFillRect(0, 0, LCD_W, 18, COL_NAVY);
  if (g_activeStage == 1) {
    fbDrawText(6, 5, "PLAYING: PIN", COL_CYAN, 1);
  } else if (g_activeStage == 2) {
    fbDrawText(6, 5, "PLAYING: PON", COL_YELLOW, 1);
  } else if (g_activeStage == 3) {
    fbDrawText(6, 5, "SCHOOL CHIME", COL_GREEN, 1);
  } else if (g_activeStage == 4 && g_wavCount > 0) {
    uint8_t fi = (g_settings.wavIndex < g_wavCount) ? g_settings.wavIndex : 0;
    fbDrawTextClipped(6, 5, g_wavFiles[fi], COL_ORANGE, 18, 1);
  } else {
    fbDrawText(6, 5, "PLAYING...", COL_WHITE, 1);
  }

  if (g_settings.meterMode == 0) {
    // モード0: ステレオ レベルメーター + ピークホールド
    fbDrawText(6, 26, "LEVEL METER", COL_GRAY, 1);

    int barMaxW = 104;
    int barX    = 18;
    int lvWL    = (int)(g_visLevelL * barMaxW);
    int lvWR    = (int)(g_visLevelR * barMaxW);
    int pkX     = barX + (int)(g_visPeak * barMaxW);

    for (int ch = 0; ch < 2; ch++) {
      int y   = 46 + ch * 30;
      int lvW = (ch == 0) ? lvWL : lvWR;
      fbDrawText(4, y + 6, ch == 0 ? "L" : "R", COL_WHITE, 1);
      fbDrawRect(barX - 1, y - 1, barMaxW + 2, 20, COL_GRAY);

      // セグメント描画 (緑 -> 黄 -> 赤)
      for (int seg = 0; seg < 20; seg++) {
        int sx = barX + seg * 5 + 1;
        int sw = 4;
        if ((seg * 5) < lvW) {
          uint16_t col = COL_GREEN;
          if (seg >= 16)      col = COL_RED;
          else if (seg >= 12) col = COL_YELLOW;
          fbFillRect(sx, y + 1, sw, 16, col);
        } else {
          fbFillRect(sx, y + 1, sw, 16, COL_DGRAY);
        }
      }
      // ピークライン
      if (pkX > barX + 2) {
        fbFillRect(min(pkX, barX + barMaxW - 2), y + 1, 2, 16, COL_WHITE);
      }
    }
  } else {
    // モード1: 8バンド 簡易FFTスペクトラム
    fbDrawText(6, 24, "FFT SPECTRUM", COL_CYAN, 1);
    int baseY = 110;
    int maxH  = 72;
    for (int b = 0; b < 8; b++) {
      int bx = 8 + b * 14;
      int bh = (g_fftBands[b] * maxH) / 100;
      if (bh > maxH) bh = maxH;
      fbFillRect(bx, baseY - maxH, 11, maxH, COL_DGRAY);
      for (int y = 0; y < bh; y += 3) {
        uint16_t col = COL_CYAN;
        if (y > 52)      col = COL_RED;
        else if (y > 36) col = COL_YELLOW;
        else if (y > 18) col = COL_GREEN;
        fbFillRect(bx + 1, baseY - y - 2, 9, 2, col);
      }
    }
  }

  fbDrawText(6, 116, "ESC:STOP", COL_GRAY, 1);
}

void drawHomeScreen() {
  fbClear(COL_BLACK);

  // ヘッダー
  fbFillRect(0, 0, LCD_W, 20, COL_NAVY);
  fbDrawText(6, 6, "RP2350 CHIME", COL_CYAN, 1);

  char buf[24];
  if (g_settings.soundSource == 0) {
    snprintf(buf, sizeof(buf), "PIN : %4u MS", g_settings.pinLenMs);
    fbDrawText(8, 30, buf, COL_WHITE, 1);

    snprintf(buf, sizeof(buf), "PON : %4u MS", g_settings.ponLenMs);
    fbDrawText(8, 44, buf, COL_WHITE, 1);
  } else if (g_settings.soundSource == 1) {
    fbDrawText(8, 30, "MODE: SCHOOL", COL_CYAN, 1);

    snprintf(buf, sizeof(buf), "DEC : LV %u", g_settings.decayLevel);
    fbDrawText(8, 44, buf, COL_WHITE, 1);
  } else {
    snprintf(buf, sizeof(buf), "MODE: %s", g_sdAvailable ? "SD WAV" : "NO SD");
    fbDrawText(8, 30, buf, COL_ORANGE, 1);

    if (!g_sdAvailable) {
      fbDrawText(8, 44, "NO SD CARD", COL_RED, 1);
    } else if (g_wavCount == 0) {
      fbDrawText(8, 44, "NO WAV FILE", COL_RED, 1);
    } else {
      uint8_t fi = (g_settings.wavIndex < g_wavCount) ? g_settings.wavIndex : 0;
      fbDrawTextClipped(8, 44, g_wavFiles[fi], COL_YELLOW, 18, 1);
    }
  }

  snprintf(buf, sizeof(buf), "TONE: %s", PITCH_PRESETS[g_settings.pitchIndex].name);
  fbDrawText(8, 58, buf, COL_YELLOW, 1);

  snprintf(buf, sizeof(buf), "VIS : %s", g_settings.meterMode == 0 ? "LEVEL" : "FFT");
  fbDrawText(8, 72, buf, COL_GREEN, 1);

  snprintf(buf, sizeof(buf), "VOL : %3u%%", g_settings.volumePct);
  fbDrawText(8, 86, buf, COL_WHITE, 1);

  fbFillRect(0, 106, LCD_W, 22, COL_DGRAY);
  fbDrawText(6, 110, "START:PLAY", COL_CYAN, 1);
  fbDrawText(72, 110, "FN:MENU", COL_WHITE, 1);
}

void drawMenuScreen() {
  fbClear(COL_BLACK);
  fbFillRect(0, 0, LCD_W, 18, COL_NAVY);
  fbDrawText(6, 5, "SETTINGS MENU", COL_YELLOW, 1);

  // 画面内に5行表示 (スクロール追従)
  int startIdx = (int)g_menuCursor - 2;
  if (startIdx < 0) startIdx = 0;
  if (startIdx > (int)MENU_COUNT - 5) startIdx = (int)MENU_COUNT - 5;

  char valBuf[16];
  for (int row = 0; row < 5; row++) {
    int idx = startIdx + row;
    if (idx >= MENU_COUNT) break;
    int y = 24 + row * 18;
    bool sel = (idx == g_menuCursor);
    if (sel) {
      fbFillRect(2, y - 2, LCD_W - 4, 15, COL_BLUE);
    }
    fbDrawText(6, y + 1, MENU_LABELS[idx], sel ? COL_WHITE : COL_GRAY, 1);

    formatMenuValue((uint8_t)idx, valBuf, sizeof(valBuf));
    int vx = LCD_W - (int)strlen(valBuf) * 6 - 6;
    fbDrawText(vx, y + 1, valBuf, sel ? COL_YELLOW : COL_CYAN, 1);
  }

  fbDrawText(4, 116, "PUSH:EDIT ESC:EXIT", COL_GRAY, 1);
}

void drawEditScreen() {
  fbClear(COL_BLACK);
  fbFillRect(0, 0, LCD_W, 18, COL_BLUE);
  fbDrawText(6, 5, MENU_LABELS[g_menuCursor], COL_WHITE, 1);

  if (g_menuCursor == MENU_SD_FILE) {
    // SDファイル選択は最大18文字をそのまま表示
    if (!g_sdAvailable) {
      fbDrawText(34, 50, "NO SD", COL_RED, 2);
    } else if (g_wavCount == 0) {
      fbDrawText(22, 50, "NO FILE", COL_RED, 2);
    } else {
      uint8_t fi = (g_settings.wavIndex < g_wavCount) ? g_settings.wavIndex : 0;
      char idxBuf[20];
      snprintf(idxBuf, sizeof(idxBuf), "FILE %u / %u", fi + 1, g_wavCount);
      fbDrawText(8, 34, idxBuf, COL_CYAN, 1);

      fbFillRect(4, 52, LCD_W - 8, 18, COL_DGRAY);
      fbDrawTextClipped(8, 57, g_wavFiles[fi], COL_YELLOW, 18, 1);
    }
  } else {
    char valBuf[20];
    formatMenuValue(g_menuCursor, valBuf, sizeof(valBuf));

    // 中央に大きく数値を表示
    int lenPx = (int)strlen(valBuf) * 12;
    int vx = max(4, (LCD_W - lenPx) / 2);
    fbDrawText(vx, 48, valBuf, COL_YELLOW, 2);
  }

  fbDrawText(6, 94,  "ROT:CHG  FN:TEST", COL_CYAN, 1);
  fbDrawText(6, 110, "PUSH:OK  ESC:CAN", COL_GRAY, 1);
}

void drawSaveScreen() {
  fbClear(COL_BLACK);
  fbFillRect(0, 0, LCD_W, 18, COL_RED);
  fbDrawText(6, 5, "SAVE TO FLASH", COL_WHITE, 1);

  if (g_saveCompleted) {
    fbDrawText(22, 54, "SAVED OK!", COL_GREEN, 2);
    return;
  }

  fbDrawText(8, 34, "HOLD ENC SW 3 SEC", COL_YELLOW, 1);

  float ratio = 0.0f;
  if (g_saveArmed && btnEncSw.isPressed() && g_savePressStart > 0) {
    uint32_t held = millis() - g_savePressStart;
    ratio = constrain((float)held / (float)SAVE_HOLD_MS, 0.0f, 1.0f);
  }

  int barX = 12, barY = 58, barW = 104, barH = 18;
  fbDrawRect(barX, barY, barW, barH, COL_WHITE);
  int fillW = (int)((barW - 4) * ratio);
  if (fillW > 0) {
    fbFillRect(barX + 2, barY + 2, fillW, barH - 4, COL_GREEN);
  }

  if (!g_saveArmed) {
    fbDrawText(10, 88, "RELEASE SW FIRST", COL_ORANGE, 1);
  } else {
    char buf[20];
    snprintf(buf, sizeof(buf), "PROGRESS: %3d%%", (int)(ratio * 100.0f));
    fbDrawText(16, 88, buf, COL_CYAN, 1);
  }
  fbDrawText(18, 112, "ESC: CANCEL", COL_GRAY, 1);
}

void setup() {
  loadSettings();

  initEncoder();
  btnEncSw.begin(PIN_ENC_SW);
  btnFunc.begin(PIN_SW_FUNC);
  btnEsc.begin(PIN_SW_ESC);
  btnStart.begin(PIN_SW_START);

  // SDカード初期化 & WAVファイル一覧スキャン
  SPI.setRX(PIN_SD_MISO);
  SPI.setCS(PIN_SD_CS);
  SPI.setSCK(PIN_SD_SCK);
  SPI.setTX(PIN_SD_MOSI);
  g_sdAvailable = SD.begin(PIN_SD_CS, SPI);
  if (g_sdAvailable) {
    scanSdWavFiles();
    if (g_wavCount > 0 && g_settings.wavIndex >= g_wavCount) {
      g_settings.wavIndex = 0;
    }
  }
  g_sdReady = true;

  lcdInit();
  fbClear(COL_BLACK);
  lcdFlush();
}

void loop() {
  handleUiInput();

  static uint32_t lastDrawMs = 0;
  uint32_t now = millis();
  if (now - lastDrawMs >= 33) { // 約30fps
    lastDrawMs = now;

    if (g_uiState == UI_HOME && g_isPlaying) {
      drawVisualizerScreen();
    } else if (g_uiState == UI_HOME) {
      drawHomeScreen();
    } else if (g_uiState == UI_MENU) {
      drawMenuScreen();
    } else if (g_uiState == UI_EDIT) {
      drawEditScreen();
    } else if (g_uiState == UI_SAVE) {
      drawSaveScreen();
    }
    lcdFlush();
  }
}
