<!--
================================================================================
Project: 2チップ EPROMオンリー 4-in-1 ミニゲーム機
File:    README_JP.md
Version: 0.03
Author:  yas / EPROM-Only Project
Change History:
  - v0.01: Initial release for GitHub repository publication. Documents the
           no-MCU 4-in-1 mini game machine with two hardware builds:
           (1) Standard edition (EPROM_4IN1_GAME: 27C256 + 74HC574) and
           (2) Built-in clock stacked edition (27C256_GAL22V10_GAME:
               27C256 + GAL22V10D-25LP with VR speed control), plus ROM
               generation via make_rom.py, game modes, build steps, and notes.
  - v0.02: Fixed outer Markdown fence escaping so nested code blocks
           (file tree and python command) stay inside a single copyable block
           with all sections intact through the end of the file.
  - v0.03: Renamed to README_JP.md with link back to English README.md. Added
           description of cartridge-style EPROM swapping on the top-layer
           socket (space-saving stacked design) and a section highlighting that
           make_rom.py can be freely modified to build custom state machines.
================================================================================
-->

# 2チップ EPROMオンリー 4-in-1 ミニゲーム機

[English documentation is available here (README.md)](./README.md)

マイコン（CPU）を一切使わず、**UV-EPROM（27C256）とロジックIC 1個だけ**で動作するステートマシン型の 4-in-1 ミニゲーム機です。  
ゲームロジックをすべてルックアップテーブルとして EPROM に書き込み、出力データを 8bit ラッチでアドレス（`A0`〜`A7`）へフィードバックするだけで 4 種類のゲームが動作します。

---

## 特徴

- **マイコン不使用**：状態遷移をすべて 27C256（32KB EPROM）に格納
- **1つのROMデータで4種類のゲームを収録**：スイッチ2本（`SW1` / `SW2`）で切り替え
- **カセット感覚のROM差し替え＆自由な改造**：上段ソケットに `27C256` を配置する2段重ね構造により、省スペースかつカセットのように簡単にROMを差し替え可能。付属の `make_rom.py` を自由に書き換えて、同じハードウェアのままオリジナルのステートマシンを動かせます
- **2つのハードウェア構成を用意**：
  1. **標準版（`EPROM_4IN1_GAME`）**：汎用ロジックIC（`74HC574` / `74HCT574`）＋外部クロックで作るシンプル構成
  2. **内蔵クロック・2段重ね版（`27C256_GAL22V10_GAME`）**：`GAL22V10D-25LP` にラッチとRC発振回路をまとめ、27C256 のソケット下に180度逆向きで隠して実装する究極の2チップ構成（速度調整ボリューム付き）

---

## 自分だけのステートマシンを作る

2段重ね構成で `27C256` を上段のソケットに配置しているのは、基板スペースを節約するためだけではありません。EPROM を**差し替え可能なプログラムカセット**として扱えるようにするためです。

- 付属の **`make_rom.py`** は、32KB の状態遷移テーブル全体を生成する Python スクリプトです。
- `make_rom.py` を自由に改造・書き換えて、オリジナルゲーム、LEDアニメーション、シーケンサーなど、自分だけのステートマシンを設計できます。
- 作成したバイナリを別の `27C256` に書き込み、上段ソケットへ差し替えるだけで、ハードウェアを一切変更せずにそのまま動作します。

---

## 4-in-1 ゲームモード一覧

`SW2`（`A11` / 23番ピン）と `SW1`（`A10` / 21番ピン）の組み合わせでゲームを切り替えます（各入力は 10kΩ プルアップ、ON で GND に落ちる負論理）。

| SW2 (`A11`) | SW1 (`A10`) | ゲームモード | 操作方法 |
| :---: | :---: | :--- | :--- |
| OFF | OFF | **1. タイミングストップ** | 中央（`LED2`）に光が来たタイミングで `BTN1` を押す |
| OFF | ON | **2. 1次元ピンポン（2P）** | 両端に来たタイミングで `BTN1`（`LED0`）/ `BTN2`（`LED4`）を押して打ち返す |
| ON | OFF | **3. 減速ルーレット** | `BTN1` 長押しで回転、離すと徐々に減速して停止 |
| ON | ON | **4. ナイトライダーLEDデモ** | 自動往復デモ（ボタン操作不要） |

---

## 2つの構成の比較

| 項目 | 標準版 (`EPROM_4IN1_GAME`) | 内蔵クロック・2段重ね版 (`27C256_GAL22V10_GAME`) |
| :--- | :--- | :--- |
| **使用IC** | `27C256` ＋ `74HC574`（または `74HCT574`） | `27C256` ＋ `GAL22V10D-25LP`（24ピン細身DIP） |
| **ROMデータ** | 共通（`eprom_4in1_game_v0.01.bin`） | 共通（`eprom_4in1_game_v0.01.bin`） |
| **クロック源** | 外部クロック（10〜15Hz） | GAL内蔵の2ゲートRC発振回路（外部クロックIC不要） |
| **速度調整** | 外部クロック側で調整 | ボリューム（VR: 2k〜5kΩ）＋保護抵抗（470Ω）で調整 |
| **LED制限抵抗** | 470Ω 推奨（1kΩ でも動作可） | **1kΩ**（GAL出力電流保護のため） |
| **外観・実装** | 2ICを並べて配置 | 27C256の下にGALを隠して実装（省スペース＆上段ソケットでROM差し替え容易） |

---

## ファイル構成

```text
.
├── README.md                                          # 英語版ドキュメント
├── README_JP.md                                       # 日本語版ドキュメント (本ファイル)
├── make_rom.py                                        # 27C256用 32KB ROMデータ生成スクリプト
├── EPROM_4IN1_GAME/                                   # 標準版 (27C256 + 74HC574)
│   ├── eprom_4in1_game_v0.01.bin                      # 27C256 書き込み用バイナリ (32KB)
│   └── schematic_27c256_74hc574_jp_v0.02.svg          # 実体配線図 (日本語版)
└── 27C256_GAL22V10_GAME/                              # 内蔵クロック・2段重ね版 (27C256 + GAL22V10D)
    ├── gal22v10_latch_osc_v0.01.pld                   # GAL22V10D用 WinCUPL ソースコード
    ├── gal22v10_latch_osc_v0.01.jed                   # GAL22V10D 書き込み用 JEDEC ファイル
    ├── schematic_27c256_gal22v10_sidebyside_jp_v0.01.svg  # 実体配線図 1/2 (横並び・テスト用)
    └── schematic_27c256_gal22v10_stacked_jp_v0.02.svg     # 実装配置図 2/2 (2段重ね・VR付き)
```

---

## 主な部品リスト（共通＋構成別）

### 共通部品
- UV-EPROM：`27C256`（28ピン DIP / 32KB） × 1
- LED（`LED0`〜`LED4`） × 5
- タクトスイッチ（`BTN1`, `BTN2`） × 2
- 切替スイッチ（`SW1`, `SW2`：スライドスイッチまたはDIPスイッチ） × 2
- プルアップ抵抗：`10kΩ` × 4
- パスコン：積層セラミックコンデンサ `0.1µF` × 2
- 電源：`+5V`

### 標準版（`EPROM_4IN1_GAME`）の追加部品
- 8bit D-FF ラッチ：`74HC574` または `74HCT574`（20ピン DIP） × 1
- LED制限抵抗：`470Ω` × 5（`1kΩ` でも可）
- 外部クロック源（10〜15Hz の矩形波）

### 内蔵クロック・2段重ね版（`27C256_GAL22V10_GAME`）の追加部品
- PLD：`GAL22V10D-25LP`（Lattice製・24ピン細身DIP） × 1
- LED制限抵抗：`1kΩ` × 5
- 発振用コンデンサ：**無極性** `22µF`〜`47µF`（積層セラミック等） × 1
- 発振用保護抵抗：`470Ω` × 1（VRと直列）
- 速度調整ボリューム（VR / 半固定抵抗）：`2kΩ`〜`5kΩ` × 1
- 発振用入力抵抗（`Rs`）：`1kΩ` × 1
- 28ピン丸ピンICソケット（オープンフレーム型・高さ確保のため2段重ね） × 2

---

## 書き込み・製作手順

### 1. EPROMデータの生成と書き込み（両構成共通）
1. Python で `make_rom.py` を実行し、32KB の ROM バイナリ（`eprom_4in1_game_v0.01.bin`）を生成します。
   ```bash
   python make_rom.py
   ```
2. ROM ライターを使い、生成したバイナリを `27C256` の先頭アドレス（`0x0000`）から書き込みます。

### 2. GAL22V10D のコンパイルと書き込み（内蔵クロック版のみ）
1. `27C256_GAL22V10_GAME/gal22v10_latch_osc_v0.01.pld` を WinCUPL でコンパイルし、`.jed` ファイルを生成します（デバイス指定：`g22v10`）。
2. ROM / PLD ライターで `GAL22V10D-25LP` に `.jed` ファイルを書き込みます。

### 3. 組み立てと動作確認
- **標準版**：`EPROM_4IN1_GAME/schematic_27c256_74hc574_jp_v0.02.svg` に従って配線し、`+5V` と 10〜15Hz のクロックを入力します。
- **内蔵クロック・2段重ね版**：
  1. 先に図面 `1/2`（横並び・テスト用）でブレッドボード上に仮組みし、VR の速度変化と全 4 ゲームの動作を確認します。
  2. 動作確認後、図面 `2/2`（2段重ね・実装配置図）に従って、ユニバーサル基板に `GAL22V10D` を**切り欠き下（180度逆向き）**で直付けし、その上に丸ピンソケット 2 段重ねで `27C256` を**切り欠き上**で実装します。

---

## 製作時の注意点

- **27C256 の電源と未使用ピン**：`1番（VPP）`・`28番（VCC）` は `+5V` へ接続します。未使用の `A12`・`A13`・`A14` および `/CE`・`/OE` はすべて `GND` へ落とします。
- **74HC574 の選定（標準版）**：必ずエッジトリガ型の `74HC574` または `74HCT574` を使用してください（`74HC573` は透過型ラッチのため使用不可）。`1番（/OE）= GND`、`11番（CLK）= クロック入力` です。
- **GAL22V10D の向き（内蔵クロック版）**：`27C256` は切り欠き上、`GAL22V10D` は**180度逆向き（切り欠き下）**です。これにより `A7〜A0 ⇔ Q7〜Q0` や `DQ7〜DQ6 ⇔ D7〜D6` の計 10 本を最短直結できます。
- **内蔵RC発振回路の部品選定（内蔵クロック版）**：
  - コンデンサは充放電で極性が反転するため、必ず**無極性タイプ**（`22〜47µF` の積層セラミック等）を使用してください。
  - Lattice 製 GAL22V10D は内部プルアップを持つため、VR に `10kΩ` 以上を使うと発振が停止しやすくなります。**`2kΩ`〜`5kΩ`** の VR を使用し、最小（0Ω）時の出力保護として **`470Ω` の固定抵抗を必ず直列**に入れてください。
  - `GAL22V10D` の未使用入力ピン（`11番`・`13番`）は必ず `GND` へ接続してください。