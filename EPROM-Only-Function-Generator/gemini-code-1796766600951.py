# ==============================================================================
# 27C4002 Standalone Function Generator ROM Data Generator (2-Phase Gray Code)
# Version: 1.00
# Change History:
#   v1.00 - Initial release. Generates 512KB (256K x 16-bit, Little-Endian)
#           ROM binary for 27C4002 with 8 waveforms and 2-phase Gray code
#           self-feedback state machine, including simulation verification.
# ==============================================================================

import math
import struct

# 27C4002: 256K words x 16-bit = 524,288 bytes (512 KB)
# Address bits:
# A0..A7  (8 bits): Current state S (Gray code)
# A8      (1 bit) : Clock (CLK)
# A9..A11 (3 bits): Waveform select (0..7)
# A12..A17(6 bits): Mirrored (same data repeated 64 times so floating/tied high/low all work)

# 1. Generate 8-bit Gray code sequence
gray = [i ^ (i >> 1) for i in range(256)]

# Verify Gray code properties
assert len(set(gray)) == 256
for i in range(256):
    g_curr = gray[i]
    g_next = gray[(i + 1) % 256]
    diff = g_curr ^ g_next
    assert bin(diff).count('1') == 1, f"Not 1-bit transition at {i}"

# 2. Generate 8 waveforms (256 samples each, 0..255)
def get_waveforms():
    waves = []
    # 0: Sine
    w0 = [int(round(127.5 + 127.5 * math.sin(2.0 * math.pi * i / 256.0))) for i in range(256)]
    waves.append(("Sine", w0))
    
    # 1: Triangle
    w1 = [i * 2 if i < 128 else (255 - i) * 2 + 1 for i in range(256)]
    waves.append(("Triangle", w1))
    
    # 2: Sawtooth (rising)
    w2 = [i for i in range(256)]
    waves.append(("Sawtooth", w2))
    
    # 3: Reverse Sawtooth (falling)
    w3 = [255 - i for i in range(256)]
    waves.append(("Rev Sawtooth", w3))
    
    # 4: Square (50%)
    w4 = [255 if i < 128 else 0 for i in range(256)]
    waves.append(("Square 50%", w4))
    
    # 5: Pulse (25%)
    w5 = [255 if i < 64 else 0 for i in range(256)]
    waves.append(("Pulse 25%", w5))
    
    # 6: Staircase (8 steps)
    w6 = [int(round((i // 32) * 255.0 / 7.0)) for i in range(256)]
    waves.append(("Staircase 8-step", w6))
    
    # 7: Half-wave rectified sine
    w7 = [int(round(255.0 * math.sin(2.0 * math.pi * i / 256.0))) if i < 128 else 0 for i in range(256)]
    waves.append(("Half-wave Sine", w7))
    
    for name, w in waves:
        assert len(w) == 256
        assert min(w) >= 0 and max(w) <= 255
    return waves

waves = get_waveforms()

# 3. Build 4K-word (8KB) block for the 8 waveforms (A0..A11)
# Word address within block = (wave_idx << 9) | (clk << 8) | state
block_words = [0] * (8 * 2 * 256)

for wave_idx, (name, w_data) in enumerate(waves):
    for i in range(256):
        s_curr = gray[i]
        i_next = (i + 1) % 256
        s_next = gray[i_next]
        
        if i % 2 == 0:
            # Even step: stable on CLK=0, advances on CLK=1
            # CLK=0
            addr0 = (wave_idx << 9) | (0 << 8) | s_curr
            word0 = (w_data[i] << 8) | s_curr
            block_words[addr0] = word0
            
            # CLK=1
            addr1 = (wave_idx << 9) | (1 << 8) | s_curr
            word1 = (w_data[i_next] << 8) | s_next
            block_words[addr1] = word1
        else:
            # Odd step: stable on CLK=1, advances on CLK=0
            # CLK=1
            addr1 = (wave_idx << 9) | (1 << 8) | s_curr
            word1 = (w_data[i] << 8) | s_curr
            block_words[addr1] = word1
            
            # CLK=0
            addr0 = (wave_idx << 9) | (0 << 8) | s_curr
            word0 = (w_data[i_next] << 8) | s_next
            block_words[addr0] = word0

# 4. Simulate state machine for verification
for wave_idx in range(8):
    state = 0 # G(0)
    clk = 0
    visited = []
    for step in range(256):
        # settle at current clk
        for _ in range(5):
            addr = (wave_idx << 9) | (clk << 8) | state
            word = block_words[addr]
            state = word & 0xFF
            dac = (word >> 8) & 0xFF
        visited.append((state, dac))
        clk ^= 1
    assert len(set(s for s, _ in visited)) == 256, "Did not visit all 256 states!"
    assert visited[0][0] == gray[0]
    assert [d for _, d in visited] == waves[wave_idx][1], f"DAC mismatch on wave {wave_idx}"

# 5. Pack as Little-Endian and mirror 64 times to fill 512KB (256K words)
block_bytes = struct.pack(f'<{len(block_words)}H', *block_words)
full_rom = block_bytes * 64
assert len(full_rom) == 524288

filename = "27C4002_FG_8waves.bin"
with open(filename, "wb") as f:
    f.write(full_rom)

print(f"Generated {filename}: {len(full_rom)} bytes ({len(full_rom)//1024} KB)")
print("Simulation verification PASSED for all 8 waveforms.")