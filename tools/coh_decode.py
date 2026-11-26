"""Offline extraction of COH native modules from original, validated inputs.

The running game still executes its original BIOS decoder. These host helpers
only prepare guarded native implementations for the bytes that decoder installs.
The CAT702 transform follows src/cat702.c (MAME, smf, BSD-3-Clause).
"""
import struct


def cat702_bytes(data, key):
    if len(key) != 8:
        raise ValueError('CAT702 key must contain eight bytes')
    def substitute(value, coefficients):
        result = 0
        for bit in range(8):
            if value & (1 << bit):
                result ^= coefficients[bit]
        return result
    transforms = [list(key)]
    for row in range(1, 8):
        coefficients = []
        for bit in range(8):
            value = transforms[row - 1][(bit - 1) & 7]
            value = ((value << 1) | (((value >> 7) ^ (value >> 6)) & 1)) & 255
            if bit == 7:
                value ^= coefficients[0]
            coefficients.append(value)
        transforms.append(coefficients)
    state = 0xfc
    output = bytearray()
    for value in data:
        state = substitute(state, (255, 254, 252, 248, 240, 224, 192, 127))
        response = 0
        for bit in range(8):
            response |= ((state >> bit) & 1) << bit
            if not (value & (1 << bit)):
                state = substitute(state, transforms[bit])
        output.append(response)
    return output


def decode_kernel(bios, key):
    # Original BFC06090 calls BFC0509C with ROM BFC30000, RAM A0000500.
    if len(bios) != 0x80000:
        raise ValueError('COH-3002C requires its complete original BIOS')
    offset = 0x30000
    width, columns, rows = struct.unpack_from('<HBB', bios, offset)
    size = struct.unpack_from('<I', bios, offset + 8)[0]
    if not (0 < width <= 1024 and width * columns * rows <= size <= len(bios) - offset - 12):
        raise ValueError('Invalid COH kernel geometry')
    seeds = bytearray(bios[offset + 4:offset + 8])
    state = bytearray(width + 1)
    cursor = 0
    for index in range(width):
        state[index] = bios[0xbb60 + cursor]
        if cursor >= 41:
            cursor = 0
        cursor += 1
    state[0] = (state[0] + seeds[0]) & 255
    for seed in seeds:
        index = seed % width
        state[index] = (state[index] + index) & 255
    output = bytearray(bios[offset + 12:offset + 12 + size])
    # Firmware randomizes redundant serial requests. Each select resets the
    # chip, so only the ordered data columns and their key updates affect bytes.
    for column in range(columns):
        mask = cat702_bytes(state, key)
        for row in range(rows):
            start = width * columns * row + width * column
            for index in range(width):
                output[start + index] = (output[start + index] - mask[index + 1]) & 255
        for index in range(width + 1):
            state[index] = (state[index] + mask[index]) & 255
        for index, seed in enumerate(seeds):
            slot = seed % width
            state[slot] = (state[slot] + slot) & 255
            seeds[index] = (seeds[index] + slot) & 255
    return bytes(output)


def decode_boot_driver(program, motherboard_key, game_key):
    # Installed COH B0:63 uses 19D0/27B4/28E8 to decode the ROM header,
    # then 1D24/2C24 to install the executable. All offsets come from it.
    if len(program) < 0xc0 or program[3] != 0:
        raise ValueError('Unsupported Capcom boot-header format')
    state = bytearray(b'\0SONY')
    mask = bytearray()
    for offset in range(0, 64, 4):
        mask.extend(cat702_bytes(state, motherboard_key)[1:5])
        quotient, remainder = divmod(offset, 255)
        for index, addition in enumerate((remainder, 1 - remainder, quotient + 3, 21 - remainder, quotient + 5)):
            state[index] = (state[index] + addition) & 255
    header = bytearray((value - key) & 255 for value, key in zip(program[0x40:0x80], mask))
    for value in reversed(mask):
        slot = value & 63
        header[10], header[slot] = header[slot], header[10]
    mask = cat702_bytes(program[0x80:0xc0], game_key)
    for value in reversed(mask[1:61]):
        slot = 4 + value % 60
        header[24], header[slot] = header[slot], header[24]
    for index in range(60):
        header[index + 4] = (header[index + 4] - mask[index + 1]) & 255
    width = struct.unpack_from('<I', header, 8)[0]
    start = struct.unpack_from('<I', header, 16)[0] - 0x1f000000
    size, destination = struct.unpack_from('<2I', header, 20)
    if not (64 <= width <= 65536 and width % 4 == 0 and 0 <= start <= len(program)
            and 0 < size <= len(program) - start and size % width == 0):
        raise ValueError('Invalid decoded boot-driver geometry')
    boundaries = [0]
    for offset in (52, 56):
        value = struct.unpack_from('<I', header, offset)[0]
        boundaries.extend((value >> 16, value & 65535))
    boundaries.append(width)
    if any(not 0 <= low < high <= width for low, high in zip(boundaries, boundaries[1:])):
        raise ValueError('Invalid boot-driver key segments')
    seeds = bytearray(header[4:8])
    state = bytearray()
    for offset in range(0, width, 4):
        state.extend(seeds)
        quotient, remainder = divmod(offset, 255)
        for index, addition in enumerate((remainder + 5, 1 - remainder, quotient + 3, 21 - remainder)):
            seeds[index] = (seeds[index] + addition) & 255
    mask = bytearray(width)
    for low, high in zip(boundaries, boundaries[1:]):
        mask[low:high] = cat702_bytes(state[low:high], game_key)
        mask[low] &= 252
    output = bytearray(program[start:start + size])
    for base in range(0, size, width):
        block = output[base:base + width]
        for fixed in (40, None, 9):
            if fixed is None:
                for index in range(width):
                    block[index] = (block[index] - mask[index]) & 255
            else:
                for index in range(width - 2, -1, -2):
                    slot = struct.unpack_from('<H', mask, index)[0] % (width - 1)
                    block[fixed], block[slot] = block[slot], block[fixed]
        output[base:base + width] = block
    return bytes(output), destination
