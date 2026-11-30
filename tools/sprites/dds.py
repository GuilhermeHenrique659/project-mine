"""Minimal DDS reader (stdlib only): DXT1, DXT3, DXT5 and uncompressed RGB(A) with bit
masks, top mip level only. read_dds(path) -> (width, height, pixels) where pixels is a flat
list of (r, g, b, a) tuples, row by row from the top."""
import struct


def _rgb565(c):
    return ((c >> 11 & 31) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)


def _colour_block(block, dxt1):
    c0, c1, bits = struct.unpack("<HHI", block)
    a, b = _rgb565(c0), _rgb565(c1)
    if c0 > c1 or not dxt1:
        palette = [a + (255,), b + (255,),
                   tuple((2 * x + y) // 3 for x, y in zip(a, b)) + (255,),
                   tuple((x + 2 * y) // 3 for x, y in zip(a, b)) + (255,)]
    else:
        palette = [a + (255,), b + (255,),
                   tuple((x + y) // 2 for x, y in zip(a, b)) + (255,), (0, 0, 0, 0)]
    return [palette[bits >> (2 * i) & 3] for i in range(16)]


def _alpha_dxt3(block):
    (bits,) = struct.unpack("<Q", block)
    return [(bits >> (4 * i) & 15) * 17 for i in range(16)]


def _alpha_dxt5(block):
    a0, a1 = block[0], block[1]
    bits = int.from_bytes(block[2:8], "little")
    if a0 > a1:
        palette = [a0, a1] + [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)]
    else:
        palette = [a0, a1] + [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)] + [0, 255]
    return [palette[bits >> (3 * i) & 7] for i in range(16)]


def _mask_channel(value, mask):
    if not mask:
        return 255
    shift = (mask & -mask).bit_length() - 1
    top = mask >> shift
    return ((value & mask) >> shift) * 255 // top


def read_dds(path):
    with open(path, "rb") as file:
        data = file.read()
    if data[:4] != b"DDS ":
        raise ValueError(f"{path}: not a DDS file")
    height, width = struct.unpack("<II", data[12:20])
    pf_flags, fourcc, bit_count = struct.unpack("<I4sI", data[80:92])
    masks = struct.unpack("<IIII", data[92:108])
    pos = 128
    pixels = [(0, 0, 0, 0)] * (width * height)

    if pf_flags & 0x4:  # compressed
        kind = fourcc.decode("ascii", "replace")
        if kind not in ("DXT1", "DXT3", "DXT5"):
            raise ValueError(f"{path}: unsupported format {kind}")
        size = 8 if kind == "DXT1" else 16
        for by in range((height + 3) // 4):
            for bx in range((width + 3) // 4):
                block = data[pos:pos + size]
                pos += size
                if kind == "DXT1":
                    texels = _colour_block(block, True)
                else:
                    colours = _colour_block(block[8:], False)
                    alphas = _alpha_dxt3(block[:8]) if kind == "DXT3" else _alpha_dxt5(block[:8])
                    texels = [c[:3] + (a,) for c, a in zip(colours, alphas)]
                for i, texel in enumerate(texels):
                    x, y = bx * 4 + i % 4, by * 4 + i // 4
                    if x < width and y < height:
                        pixels[y * width + x] = texel
        return width, height, pixels

    step = bit_count // 8
    has_alpha = pf_flags & 0x1
    pitch = width * step  # rows of uncompressed DDS are tightly packed per the header
    for y in range(height):
        row = pos + y * pitch
        for x in range(width):
            value = int.from_bytes(data[row + x * step:row + (x + 1) * step], "little")
            pixels[y * width + x] = (_mask_channel(value, masks[0]), _mask_channel(value, masks[1]),
                                     _mask_channel(value, masks[2]),
                                     _mask_channel(value, masks[3]) if has_alpha else 255)
    return width, height, pixels
