"""Draws the Miravelle logo and writes it out as the app's icon files.

    python scripts/make_logo.py

Writes client/resources/miravelle.ico (every size Windows asks for, built into Miravelle.exe) and
assets/icon/miravelle.bmp (the window's own icon, loaded at start-up). Plain Python, nothing to install.

The emblem: a night-blue disc in a gold ring, with a pale gold crescent moon cradling a four-pointed star,
and a few small stars about it.
"""

import math
import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def smooth(edge0, edge1, x):
    t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3 - 2 * t)


GOLD = (0.86, 0.69, 0.33)
GOLD_LIGHT = (0.98, 0.88, 0.58)
GOLD_DARK = (0.55, 0.38, 0.14)
MOON = (0.96, 0.89, 0.70)
NIGHT_TOP = (0.17, 0.23, 0.42)
NIGHT_BOTTOM = (0.06, 0.08, 0.17)


def star(x, y, cx, cy, size):
    """Inside a four-pointed star (an astroid) centred on (cx, cy)?"""
    dx, dy = abs(x - cx) / size, abs(y - cy) / size
    return math.sqrt(dx) + math.sqrt(dy) <= 1.0


def colour(x, y):
    """The logo's colour and coverage at (x, y), in -1..1 with y downward. Returns (r, g, b, a)."""
    r = math.hypot(x, y)
    if r > 0.97:
        return (0, 0, 0, 0)
    # The gold ring, lit from the top left.
    if r > 0.84:
        light = 0.5 + 0.5 * (-(x + y) / max(r, 1e-6)) * 0.7
        band = 1.0 - abs((r - 0.905) / 0.065)
        c = mix(GOLD_DARK, GOLD_LIGHT, max(0.0, min(1.0, light * 0.8 + band * 0.35)))
        return (*c, 1.0)
    # A thin dark line inside the ring.
    if r > 0.81:
        return (*mix(GOLD_DARK, (0.1, 0.08, 0.05), 0.5), 1.0)
    # The night sky, lighter toward the top, with a soft glow behind the moon.
    c = mix(NIGHT_TOP, NIGHT_BOTTOM, (y + 0.8) / 1.6)
    glow = math.exp(-((x + 0.05) ** 2 + (y + 0.02) ** 2) / 0.18) * 0.22
    c = mix(c, (0.45, 0.5, 0.72), glow)
    # The crescent: a disc with a smaller one taken out of its upper right.
    in_moon = math.hypot(x + 0.1, y - 0.02) < 0.52 and math.hypot(x - 0.12, y + 0.14) > 0.43
    if in_moon:
        shade = smooth(-0.6, 0.5, -(x + 0.1) - (y - 0.02))
        return (*mix(mix(MOON, GOLD, 0.35), MOON, shade), 1.0)
    # The star, in the moon's arms; and small ones about the sky.
    if star(x, y, 0.2, -0.12, 0.27):
        return (*GOLD_LIGHT, 1.0)
    for sx, sy, size in ((-0.42, -0.46, 0.08), (0.5, 0.32, 0.07), (-0.2, 0.6, 0.05), (0.44, -0.52, 0.05)):
        if star(x, y, sx, sy, size):
            return (*mix(GOLD_LIGHT, MOON, 0.5), 1.0)
    return (*c, 1.0)


def render(size):
    """size x size RGBA bytes, top row first, smoothed by taking several samples a pixel."""
    samples = 4 if size <= 64 else 3
    pixels = bytearray()
    for py in range(size):
        for px in range(size):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(samples):
                for sx in range(samples):
                    x = ((px + (sx + 0.5) / samples) / size) * 2 - 1
                    y = ((py + (sy + 0.5) / samples) / size) * 2 - 1
                    r, g, b, a = colour(x, y)
                    acc[0] += r * a
                    acc[1] += g * a
                    acc[2] += b * a
                    acc[3] += a
            n = samples * samples
            a = acc[3] / n
            if a > 0:
                rgb = [min(255, round(acc[i] / acc[3] * 255)) for i in range(3)]
            else:
                rgb = [0, 0, 0]
            pixels += bytes(rgb + [round(a * 255)])
    return bytes(pixels)


def png(size, rgba):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    rows = b"".join(b"\x00" + rgba[y * size * 4:(y + 1) * size * 4] for y in range(size))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def ico(images):
    header = struct.pack("<HHH", 0, 1, len(images))
    entries, data = b"", b""
    offset = 6 + 16 * len(images)
    for size, blob in images:
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(blob), offset)
        data += blob
        offset += len(blob)
    return header + entries + data


def bmp(size, rgba):
    """A 32-bit BMP with alpha (BITMAPV4HEADER), which SDL_LoadBMP reads."""
    rows = b"".join(
        b"".join(bytes((rgba[i + 2], rgba[i + 1], rgba[i], rgba[i + 3])) for i in range((y * size) * 4, (y + 1) * size * 4, 4))
        for y in reversed(range(size)))
    info = struct.pack("<IiiHHIIiiII", 108, size, size, 1, 32, 3, len(rows), 2835, 2835, 0, 0)
    info += struct.pack("<IIII", 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)  # masks: R, G, B, A
    info += struct.pack("<I", 0x73524742) + b"\x00" * 36 + b"\x00" * 12  # sRGB, unused endpoints and gamma
    header = struct.pack("<2sIHHI", b"BM", 14 + len(info) + len(rows), 0, 0, 14 + len(info))
    return header + info + rows


def main():
    images = []
    for size in (16, 24, 32, 48, 64, 128, 256):
        images.append((size, png(size, render(size))))
        print(f"drew {size}x{size}")
    os.makedirs(os.path.join(ROOT, "client", "resources"), exist_ok=True)
    with open(os.path.join(ROOT, "client", "resources", "miravelle.ico"), "wb") as f:
        f.write(ico(images))
    os.makedirs(os.path.join(ROOT, "assets", "icon"), exist_ok=True)
    with open(os.path.join(ROOT, "assets", "icon", "miravelle.bmp"), "wb") as f:
        f.write(bmp(128, render(128)))
    with open(os.path.join(ROOT, "assets", "icon", "miravelle.png"), "wb") as f:
        f.write(dict(images)[256])
    print("wrote client/resources/miravelle.ico, assets/icon/miravelle.bmp and assets/icon/miravelle.png")


if __name__ == "__main__":
    main()
