#!/usr/bin/env python3
# ==============================================================================
# Project: 2-Chip EPROM-Only 4-in-1 Mini Game Machine
# File:    generate_4in1_rom_v0.01.py
# Version: 0.01
# Author:  yas / EPROM-Only Project
# Change History:
#   - v0.01: Initial release. Generates 32KB binary image for 27C256 EPROM.
#            Implements 4-in-1 hardware FSM games:
#              Mode 1 (SW2=H, SW1=H): Timing Stop (Cyclone style)
#              Mode 2 (SW2=H, SW1=L): 1D Ping-Pong (2-Player Rally)
#              Mode 3 (SW2=L, SW1=H): Decelerating Roulette
#              Mode 4 (SW2=L, SW1=L): Knight Rider LED Demo
#            Includes automatic recovery from invalid/power-on states.
# ==============================================================================

OUTPUT_FILENAME = "eprom_4in1_game_v0.01.bin"
ROM_SIZE = 32768  # 27C256 (32KB)


def get_single_led_pos(leds):
    """Returns 0-4 if exactly one LED is lit, otherwise -1."""
    for i in range(5):
        if leds == (1 << i):
            return i
    return -1


def pack_state(leds, sub):
    """Packs 5-bit LED output (Q0-Q4) and 3-bit internal state (Q5-Q7) into 1 byte."""
    return ((sub & 0x07) << 5) | (leds & 0x1F)


def mode_timing_stop(leds, sub, btn1):
    """Mode 1 (SW2=H, SW1=H): Timing Stop Game."""
    # Win animation (sub 2..5)
    if sub == 2:
        return pack_state(0x00, 3)
    if sub == 3:
        return pack_state(0x1F, 4)
    if sub == 4:
        return pack_state(0x00, 5)
    if sub == 5:
        return pack_state(1 << 0, 0)

    # Lose animation (sub 6..7)
    if sub == 6:
        return pack_state(0x00, 7)
    if sub == 7:
        return pack_state(1 << 0, 0)

    # Normal play (sub 0: right, sub 1: left)
    pos = get_single_led_pos(leds)
    if pos == -1:
        return pack_state(1 << 0, 0)

    if btn1:
        if pos == 2:
            return pack_state(0x1F, 2)  # Center hit -> Win
        else:
            return pack_state(0x11, 6)  # Missed -> Lose

    if sub == 0:
        if pos < 4:
            return pack_state(1 << (pos + 1), 0)
        else:
            return pack_state(1 << 3, 1)
    else:
        if pos > 0:
            return pack_state(1 << (pos - 1), 1)
        else:
            return pack_state(1 << 1, 0)


def mode_ping_pong(leds, sub, btn1, btn2):
    """Mode 2 (SW2=H, SW1=L): 1D 2-Player Ping-Pong."""
    # Player 1 Win animation (sub 2..4)
    if sub == 2:
        return pack_state(0x00, 3)
    if sub == 3:
        return pack_state(0x03, 4)
    if sub == 4:
        return pack_state(1 << 0, 0)

    # Player 2 Win animation (sub 5..7)
    if sub == 5:
        return pack_state(0x00, 6)
    if sub == 6:
        return pack_state(0x18, 7)
    if sub == 7:
        return pack_state(1 << 4, 1)

    # Normal rally (sub 0: moving to P2/LED4, sub 1: moving to P1/LED0)
    pos = get_single_led_pos(leds)
    if pos == -1:
        return pack_state(1 << 2, 0)

    if sub == 0:
        if pos < 4:
            return pack_state(1 << (pos + 1), 0)
        else:
            if btn2:
                return pack_state(1 << 3, 1)  # P2 hit
            else:
                return pack_state(0x03, 2)    # P2 miss -> P1 wins
    else:
        if pos > 0:
            return pack_state(1 << (pos - 1), 1)
        else:
            if btn1:
                return pack_state(1 << 1, 0)  # P1 hit
            else:
                return pack_state(0x18, 5)    # P1 miss -> P2 wins


def mode_roulette(leds, sub, btn1):
    """Mode 3 (SW2=L, SW1=H): Decelerating Roulette."""
    pos = get_single_led_pos(leds)
    if pos == -1:
        return pack_state(1 << 0, 7)

    # Hold BTN1 to spin at full speed
    if btn1:
        return pack_state(1 << ((pos + 1) % 5), 0)

    # Release BTN1 to decelerate and stop
    if sub == 0:
        return pack_state(1 << ((pos + 1) % 5), 1)
    elif sub == 1:
        return pack_state(1 << pos, 2)
    elif sub == 2:
        return pack_state(1 << ((pos + 1) % 5), 3)
    elif sub == 3:
        return pack_state(1 << pos, 4)
    elif sub == 4:
        return pack_state(1 << pos, 5)
    elif sub == 5:
        return pack_state(1 << ((pos + 1) % 5), 6)
    elif sub == 6:
        return pack_state(1 << pos, 7)
    else:
        return pack_state(1 << pos, 7)  # Stopped


def mode_led_demo(leds, sub):
    """Mode 4 (SW2=L, SW1=L): Knight Rider LED Demo."""
    pos = get_single_led_pos(leds)
    if pos == -1:
        return pack_state(1 << 0, 0)

    if sub == 0:
        if pos < 4:
            return pack_state(1 << (pos + 1), 0)
        else:
            return pack_state(1 << 3, 1)
    else:
        if pos > 0:
            return pack_state(1 << (pos - 1), 1)
        else:
            return pack_state(1 << 1, 0)


def generate_rom():
    rom = bytearray(ROM_SIZE)

    for addr in range(ROM_SIZE):
        leds = addr & 0x1F
        sub = (addr >> 5) & 0x07

        # Active-LOW inputs (10k pull-up, pressed/ON = LOW)
        btn1 = ((addr >> 8) & 1) == 0
        btn2 = ((addr >> 9) & 1) == 0
        sw1 = (addr >> 10) & 1
        sw2 = (addr >> 11) & 1
        mode = (sw2 << 1) | sw1

        if mode == 3:    # SW2=H, SW1=H
            next_state = mode_timing_stop(leds, sub, btn1)
        elif mode == 2:  # SW2=H, SW1=L
            next_state = mode_ping_pong(leds, sub, btn1, btn2)
        elif mode == 1:  # SW2=L, SW1=H
            next_state = mode_roulette(leds, sub, btn1)
        else:            # SW2=L, SW1=L
            next_state = mode_led_demo(leds, sub)

        rom[addr] = next_state

    with open(OUTPUT_FILENAME, "wb") as f:
        f.write(rom)

    print(f"Generated {OUTPUT_FILENAME} ({len(rom)} bytes)")


if __name__ == "__main__":
    generate_rom()