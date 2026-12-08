# 27C4002 Standalone Function Generator (2-Phase Gray Code)
# 27C4002 単体ファンクションジェネレータ（2相グレイコード方式）

*(Japanese description follows below / 日本語の説明は下部にあります)*

---

## English

### Overview
A standalone 8-waveform function generator built with **a single 27C4002 (256K x 16-bit) EPROM** and an external clock input—**no external counter IC, no latch/flip-flop IC, and no microcontroller required.**

* **IC:** M27C4002 (DIP-40, 256K x 16-bit EPROM)
* **Output Resolution:** 8-bit (via R-2R ladder DAC)
* **Waveforms:** 8 selectable waveforms (Sine, Triangle, Sawtooth, Reverse Sawtooth, Square 50%, Pulse 25%, 8-Step Staircase, Half-Wave Rectified Sine)
* **Output Frequency:** `Clock Frequency / 128` (e.g., 128 kHz clock -> 1 kHz output)
* **Practical Clock Limit:** Up to ~1 MHz (depends on EPROM access time)

### How It Works (Why It Doesn't Run Away / Glitch)
Normally, feeding an EPROM's data outputs directly back into its address inputs causes immediate malfunction or runaway due to propagation delay skew when multiple bits change simultaneously (e.g., `0111` -> `1000`).

This project solves that using a **2-Phase Gray Code State Machine**:
1. **Gray Code Counting (1-bit transition):** The lower 8 bits (`Q0-Q7`) are fed back to `A0-A7`. Because an 8-bit Gray code sequence changes **only 1 bit per step**, intermediate glitch states are avoided.
2. **2-Phase Master-Slave Locking:** The clock input (`A8`) locks the state on each half-cycle:
   * **Even steps:** Stable at `CLK = 0` (outputs itself). Advances by 1 bit to the next odd step when `CLK = 1`.
   * **Odd steps:** Stable at `CLK = 1` (outputs itself). Advances by 1 bit to the next even step when `CLK = 0`.
3. **Double-Edge Stepping:** Because it advances on both rising and falling edges, 256 steps take **128 clock cycles** per waveform period.
4. **Simultaneous DAC Output:** The upper 8 bits (`Q8-Q15`) output the corresponding 8-bit waveform sample directly to an R-2R ladder DAC.

### FAQ
* **Q: Why include RC filters on the feedback lines if you use Gray code?**
  * **A:** Even with Gray code, EPROM internal switching noise or breadboard/wiring parasitics can occasionally cause tiny glitches. The RC filters (470 Ohm - 1k Ohm + 47pF - 100pF) act as an extra safety margin for stable operation. Depending on your wiring and EPROM speed, it may also work without them.
* **Q: Will it start up properly from a random power-on state?**
  * **A:** Yes. All 256 states form a single closed loop, so regardless of the initial state at power-on, it immediately locks into the sequence once clock pulses are applied.
* **Q: My programmer writes swapped bytes / It doesn't work after flashing.**
  * **A:** The `.bin` file is **Little-Endian** (`Q0-Q7` = low byte, `Q8-Q15` = high byte), formatted for standard programmers like **TL866 / T48 (Xgpro)**. If your programmer uses Big-Endian for 16-bit EPROMs, enable **Byte Swap** in your programmer software.

### Pinout (27C4002 DIP-40)
* **VCC (Pin 40), VPP (Pin 1):** `+5V` (place a 0.1uF decoupling capacitor close to Pin 40)
* **VSS (Pins 11, 30), /E (Pin 2), /G (Pin 20):** `GND`
* **Q0-Q7 (Pins 19-12) -> A0-A7 (Pins 21-28):** Self-feedback lines (via RC filters)
* **A8 (Pin 29):** `CLK IN` (0-5V square wave)
* **A9, A10, A11 (Pins 31, 32, 33):** Waveform select switches (with 10k Ohm pull-down resistors)
* **A12-A17 (Pins 34-39):** Tie to `GND` (the 8KB waveform block is mirrored 64 times across the full 512KB ROM)
* **Q8-Q15 (Pins 10-3):** To 8-bit R-2R Ladder DAC (`Q8` = LSB, `Q15` = MSB)

### Waveform Selection Table
| A11 (Pin 33) | A10 (Pin 32) | A9 (Pin 31) | Output Waveform |
| :---: | :---: | :---: | :--- |
| L | L | L | Sine |
| L | L | H | Triangle |
| L | H | L | Sawtooth (Rising) |
| L | H | H | Reverse Sawtooth (Falling) |
| H | L | L | Square (50% Duty) |
| H | L | H | Pulse (25% Duty) |
| H | H | L | Staircase (8-Step) |
| H | H | H | Half-Wave Rectified Sine |

### Simple R-2R Ladder DAC (Single Resistor Value)
You can build the 8-bit R-2R DAC using **25 identical 10k Ohm resistors** (any value from 4.7k Ohm to 22k Ohm works):
* Use **1 resistor** for `R` (7 resistors between stages).
* Use **2 resistors in series** for `2R` (8 pairs for `Q8-Q15`, plus 1 pair from the `Q8` node to `GND`).
* Take the analog output (`Vout`) from the `Q15` (MSB) node.

---

## 日本語

### 概要
**27C4002（256K x 16bit EPROM）1個とクロック入力だけ**で動く8波形ファンクションジェネレータです。**外部のカウンタIC、ラッチ（D-FF）、マイコンは一切不要**です。

* **使用IC：** M27C4002（DIP-40）
* **出力分解能：** 8ビット（R-2RラダーDAC）
* **収録波形：** 8種類（正弦波、三角波、ノコギリ波、逆ノコギリ波、矩形波50%、パルス波25%、8段階段波、半波整流）
* **出力周波数：** `クロック周波数 / 128`（例：128kHz入力 -> 1kHz出力）
* **実用クロック上限：** 目安として約1MHzまで（EPROMのアクセスタイムに依存）

### 動作原理（なぜ暴走しないのか）
通常、ROMの出力をそのままアドレスに戻すと、複数ビットが同時に切り替わる瞬間（例：`0111` -> `1000`）の遅延差で別のアドレスを一瞬踏んでしまい暴走します。

本回路では**2相グレイコード・ステートマシン**を使うことでこれを解決しています。
1. **グレイコード（1ビット変化）：** 下位8ビット（`Q0-Q7`）を `A0-A7` へ帰還。次のステップへ進む際に必ず1ビットしか変化しないため、中間状態による暴走を防ぎます。
2. **2相ロック（マスタースレーブ動作）：** クロック（`A8`）のHigh/Lowで状態を保持・進行させます。
   * **偶数ステップ：** `CLK=0` で自分自身を保持、`CLK=1` で次の奇数ステップへ1ビット変化。
   * **奇数ステップ：** `CLK=1` で自分自身を保持、`CLK=0` で次の偶数ステップへ1ビット変化。
3. **両エッジ動作：** クロックの立ち上がり・立ち下がりの両方で進むため、256ステップ＝**128クロックで1周期**となります。
4. **波形データ出力：** 上位8ビット（`Q8-Q15`）から各ステップに対応する波形データをR-2R DACへ出力します。

### よくある質問（FAQ）
* **Q：グレイコードを使っているのに、なぜRCフィルタを入れているのですか？**
  * **A：** グレイコードでもEPROM内部のスイッチングノイズや配線の影響で微小なグリッチが出ることがあるため、安定動作のための安全マージンとして入れています（環境によっては無くても動く場合があります）。
* **Q：電源投入時に変な番地から始まって止まりませんか？**
  * **A：** 256状態すべてが1つの輪になっているため、どの状態から始まってもクロックを入れれば正常に回り出します。
* **Q：書き込んだのに動きません。**
  * **A：** バイナリファイルは **TL866 / T48（Xgpro）** 向けの**リトルエンディアン**（下位バイト＝Q0-Q7、上位バイト＝Q8-Q15）です。別のライタで前後が逆になる場合は、書き込みソフトの**Byte Swap（バイトスワップ）**機能を使って書き込んでください。

### 波形切替表（A11・A10・A9）
| A11 (33番) | A10 (32番) | A9 (31番) | 出力波形 |
| :---: | :---: | :---: | :--- |
| L | L | L | 正弦波 |
| L | L | H | 三角波 |
| L | H | L | ノコギリ波（立ち上がり） |
| L | H | H | 逆ノコギリ波（立ち下がり） |
| H | L | L | 矩形波（Duty 50%） |
| H | L | H | パルス波（Duty 25%） |
| H | H | L | 階段波（8段） |
| H | H | H | 半波整流 |

### R-2RラダーDACについて
**同じ値の抵抗（10k Ohm推奨）x 25本**だけで組めます。1本を `R`、2本直列を `2R` として使用してください。