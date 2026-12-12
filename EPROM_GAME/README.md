<!--
================================================================================
Project: 2-Chip EPROM-Only 4-in-1 Mini Game Machine
File:    README.md
Version: 0.02
Author:  yas / EPROM-Only Project
Change History:
  - v0.01: Initial English release as main GitHub README. Mirrors the full
           Japanese documentation (README_JP.md v0.02) and adds a language link
           at the top. Documents both hardware builds (Standard 74HC574 edition
           and Built-in Clock Stacked GAL22V10D edition with VR speed control),
           4-in-1 game modes, file layout, BOM, programming steps, and notes.
  - v0.02: Added description of cartridge-style EPROM swapping on the top-layer
           socket (space-saving stacked design) and highlighted that make_rom.py
           can be freely modified to build and run custom finite-state machines.
================================================================================
-->

# 2-Chip EPROM-Only 4-in-1 Mini Game Machine

[日本語版ドキュメントはこちら (README_JP.md)](./README_JP.md)

A finite-state-machine **4-in-1 mini game console** built with **no microcontroller (no CPU)**—running on just a **UV-EPROM (`27C256`) and a single logic IC**.  
All game logic is stored inside the EPROM as lookup tables; feeding the EPROM's 8-bit output back into its lower address lines (`A0`–`A7`) through an 8-bit latch drives all four games.

---

## Features

- **Zero Microcontroller**: All state transitions live inside a single `27C256` (32KB UV-EPROM)
- **4 Games in One ROM Image**: Instantly switchable via two switches (`SW1` / `SW2`)
- **Cartridge-Style ROM Swapping & Hackable Logic**: Placing the `27C256` in the top socket saves board space while letting you swap EPROMs like game cartridges—modify `make_rom.py` freely to create and run your own custom state machines on the exact same hardware
- **Two Hardware Editions Included**:
  1. **Standard Edition (`EPROM_4IN1_GAME`)**: Simple breadboard/PCB build using a standard `74HC574` / `74HCT574` latch + external clock
  2. **Built-in Clock Stacked Edition (`27C256_GAL22V10_GAME`)**: Combines the 8-bit latch and an RC clock oscillator inside a single `GAL22V10D-25LP`, hidden 180° rotated directly beneath the `27C256` socket for a true 2-chip build with variable speed control (VR)

---

## Create Your Own State Machine

Putting the `27C256` on the upper socket in the stacked build is not just for saving space—it turns the EPROM into an easily swappable **program cartridge**.

- The included **`make_rom.py`** script generates the complete 32KB state-transition table.
- Feel free to edit or rewrite `make_rom.py` to design your own games, LED animations, sequencers, or custom finite-state machines.
- Burn your custom binary onto another `27C256`, drop it into the top socket, and run it immediately with zero hardware changes.

---

## 4-in-1 Game Modes

Select the active game with `SW2` (`A11` / Pin 23) and `SW1` (`A10` / Pin 21). All button and switch inputs use `10kΩ` pull-ups and are active-low (ON = `GND`).

| SW2 (`A11`) | SW1 (`A10`) | Game Mode | How to Play |
| :---: | :---: | :--- | :--- |
| OFF | OFF | **1. Timing Stop** | Press `BTN1` right when the light hits the center (`LED2`) |
| OFF | ON | **2. 1D Ping-Pong (2P)** | Press `BTN1` (`LED0`) or `BTN2` (`LED4`) at either end to rally back |
| ON | OFF | **3. Decelerating Roulette** | Hold `BTN1` to spin, then release to gradually slow down and stop |
| ON | ON | **4. Knight Rider LED Demo** | Automatic back-and-forth sweep demo (no button input needed) |

---

## Comparison of the Two Builds

| Feature | Standard Edition (`EPROM_4IN1_GAME`) | Built-in Clock Stacked Edition (`27C256_GAL22V10_GAME`) |
| :--- | :--- | :--- |
| **ICs Used** | `27C256` + `74HC574` (or `74HCT574`) | `27C256` + `GAL22V10D-25LP` (24-pin slim DIP) |
| **ROM Binary** | Shared (`eprom_4in1_game_v0.01.bin`) | Shared (`eprom_4in1_game_v0.01.bin`) |
| **Clock Source** | External clock (10–15Hz) | GAL built-in 2-gate RC oscillator (no external clock IC required) |
| **Speed Control** | Adjusted on external clock source | Potentiometer / trimmer (`VR`: 2k–5kΩ) + series protection resistor (`470Ω`) |
| **LED Resistors** | `470Ω` recommended (`1kΩ` also works) | **`1kΩ`** (protects GAL output current) |
| **Layout / Look** | Two ICs placed side-by-side | GAL hidden beneath the `27C256` (compact footprint with easy top-socket ROM swapping) |

---

## Repository Structure

```text
.
├── README.md                                          # English documentation (this file)
├── README_JP.md                                       # Japanese documentation
├── make_rom.py                                        # 32KB ROM image generator for 27C256
├── EPROM_4IN1_GAME/                                   # Standard Edition (27C256 + 74HC574)
│   ├── eprom_4in1_game_v0.01.bin                      # 32KB EPROM binary for 27C256
│   └── schematic_27c256_74hc574_jp_v0.02.svg          # Wiring schematic (Japanese)
└── 27C256_GAL22V10_GAME/                              # Built-in Clock Stacked Edition (27C256 + GAL22V10D)
    ├── gal22v10_latch_osc_v0.01.pld                   # WinCUPL source for GAL22V10D
    ├── gal22v10_latch_osc_v0.01.jed                   # Compiled JEDEC file for GAL22V10D
    ├── schematic_27c256_gal22v10_sidebyside_jp_v0.01.svg  # Schematic 1/2 (Side-by-side breadboard test)
    └── schematic_27c256_gal22v10_stacked_jp_v0.02.svg     # Layout 2/2 (Stacked perfboard with VR)
```

---

## Parts List (Common + Edition-Specific)

### Common Parts
- UV-EPROM: `27C256` (28-pin DIP / 32KB) × 1
- LEDs (`LED0`–`LED4`) × 5
- Tactile pushbuttons (`BTN1`, `BTN2`) × 2
- Mode switches (`SW1`, `SW2`: slide switches or DIP switch) × 2
- Pull-up resistors: `10kΩ` × 4
- Decoupling capacitors: `0.1µF` multilayer ceramic × 2
- Power supply: `+5V`

### Additional Parts — Standard Edition (`EPROM_4IN1_GAME`)
- 8-bit D flip-flop latch: `74HC574` or `74HCT574` (20-pin DIP) × 1
- LED current-limiting resistors: `470Ω` × 5 (`1kΩ` also works)
- External clock generator (10–15Hz square wave)

### Additional Parts — Built-in Clock Stacked Edition (`27C256_GAL22V10_GAME`)
- PLD: `GAL22V10D-25LP` (Lattice, 24-pin slim DIP) × 1
- LED current-limiting resistors: `1kΩ` × 5
- Oscillator capacitor: **Non-polarized** `22µF`–`47µF` (multilayer ceramic, etc.) × 1
- Oscillator protection resistor: `470Ω` × 1 (wired in series with VR)
- Speed-control potentiometer / trimmer (`VR`): `2kΩ`–`5kΩ` × 1
- Oscillator input resistor (`Rs`): `1kΩ` × 1
- 28-pin machined round-pin IC sockets (open-frame type, stacked 2 high for vertical clearance) × 2

---

## Programming & Build Steps

### 1. Generate and Program the EPROM (Both Editions)
1. Run `make_rom.py` with Python to generate the 32KB ROM binary (`eprom_4in1_game_v0.01.bin`):
   ```bash
   python make_rom.py
   ```
2. Use an EPROM programmer to burn the binary onto a `27C256` starting at address `0x0000`.

### 2. Compile and Program the GAL22V10D (Built-in Clock Edition Only)
1. Compile `27C256_GAL22V10_GAME/gal22v10_latch_osc_v0.01.pld` in WinCUPL (target device: `g22v10`) to generate the `.jed` file.
2. Program the `.jed` file into the `GAL22V10D-25LP` using a compatible PLD/EPROM programmer.

### 3. Assembly and Testing
- **Standard Edition**: Follow `EPROM_4IN1_GAME/schematic_27c256_74hc574_jp_v0.02.svg`, apply `+5V`, and feed a 10–15Hz clock signal.
- **Built-in Clock Stacked Edition**:
  1. First assemble on a breadboard using Sheet `1/2` (side-by-side test schematic) to confirm the VR speed range and test all 4 games.
  2. Once verified, assemble on a 2.54mm perfboard following Sheet `2/2` (stacked layout): solder the `GAL22V10D` directly to the board **notch down (rotated 180°)**, then mount the `27C256` **notch up** above it on two stacked round-pin sockets.

---

## Important Build Notes

- **`27C256` Power & Unused Pins**: Connect Pin 1 (`VPP`) and Pin 28 (`VCC`) to `+5V`. Tie unused address pins (`A12`, `A13`, `A14`) as well as `/CE` and `/OE` to `GND`.
- **Latch IC Selection (Standard Edition)**: Use an edge-triggered `74HC574` or `74HCT574` (do **not** use a `74HC573`, which is a transparent latch). Connect Pin 1 (`/OE`) to `GND` and Pin 11 (`CLK`) to the clock input.
- **`GAL22V10D` Orientation (Built-in Clock Edition)**: The `27C256` sits **notch up**, while the `GAL22V10D` sits **180° rotated (notch down)**. This aligns 10 direct short-bridge links (`A7–A0 ⇔ Q7–Q0` and `DQ7–DQ6 ⇔ D7–D6`) with zero wire crossings.
- **Built-in RC Oscillator Components (Built-in Clock Edition)**:
  - Because voltage polarity reverses across the timing capacitor during oscillation, always use a **non-polarized capacitor** (`22–47µF` multilayer ceramic, etc.).
  - Lattice `GAL22V10D` inputs feature internal pull-ups, which can stall oscillation if resistance is too high (`10kΩ` or above). Use a **`2kΩ`–`5kΩ` VR** and always place the **`470Ω` protection resistor in series** so Pin 22 (`OSC1`) is protected when the VR is turned to 0Ω.
  - Tie the unused `GAL22V10D` input pins (Pin 11 and Pin 13) to `GND`.