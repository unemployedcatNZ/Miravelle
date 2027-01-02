"""Alegreya Sans draws its figures old style: 3 and 9 hang below the line and 1 is a small I. That's lovely in a book and
muddling in "1/10". The font has figures as tall as capitals too, but only programs that ask for its 'lnum' feature get
them. This writes a copy of the font in which they're the ordinary figures.

    python lining_figures.py in.ttf out.ttf"""

import struct
import sys


def u16(d, at):
    return struct.unpack_from(">H", d, at)[0]


def u32(d, at):
    return struct.unpack_from(">I", d, at)[0]


def coverage(d, at):
    kind, count = u16(d, at), u16(d, at + 2)
    if kind == 1:
        return [u16(d, at + 4 + 2 * i) for i in range(count)]
    return [g for i in range(count) for g in range(u16(d, at + 4 + 6 * i), u16(d, at + 6 + 6 * i) + 1)]


def substitutions(d, tag):
    """What a feature swaps, glyph for glyph."""
    features, lookups, swaps = u16(d, 6), u16(d, 8), {}
    for i in range(u16(d, features)):
        record = features + 2 + 6 * i
        if d[record:record + 4] != tag:
            continue
        feature = features + u16(d, record + 4)
        for k in range(u16(d, feature + 2)):
            lookup = lookups + u16(d, lookups + 2 + 2 * u16(d, feature + 4 + 2 * k))
            for s in range(u16(d, lookup + 4)):
                kind, sub = u16(d, lookup), lookup + u16(d, lookup + 6 + 2 * s)
                if kind == 7:
                    kind, sub = u16(d, sub + 2), sub + u32(d, sub + 4)
                if kind != 1:
                    continue
                glyphs = coverage(d, sub + u16(d, sub + 2))
                if u16(d, sub) == 1:
                    swaps.update((g, (g + u16(d, sub + 4)) & 0xFFFF) for g in glyphs)
                else:
                    swaps.update((g, u16(d, sub + 6 + 2 * n)) for n, g in enumerate(glyphs))
    return swaps


def characters(d):
    """Character to glyph, from the font's Windows Unicode table."""
    for i in range(u16(d, 2)):
        platform, encoding, at = struct.unpack_from(">HHI", d, 4 + 8 * i)
        if platform != 3 or encoding != 1 or u16(d, at) != 4:
            continue
        n, found = u16(d, at + 6) // 2, {}
        for s in range(n):
            end, start = u16(d, at + 14 + 2 * s), u16(d, at + 16 + 2 * n + 2 * s)
            delta, where = u16(d, at + 16 + 4 * n + 2 * s), at + 16 + 6 * n + 2 * s
            for c in range(start, min(end, 0xFFFE) + 1):
                glyph = u16(d, where + u16(d, where) + 2 * (c - start)) if u16(d, where) else c
                if glyph or not u16(d, where):
                    found[c] = (glyph + delta) & 0xFFFF
        return found
    raise SystemExit("No Unicode table in this font")


def main(source, target):
    font = open(source, "rb").read()
    tables = {}
    for i in range(u16(font, 4)):
        tag, _, at, size = struct.unpack_from(">4sIII", font, 12 + 16 * i)
        tables[tag] = font[at:at + size]
    swaps, chars = substitutions(tables[b"GSUB"], b"lnum"), characters(tables[b"cmap"])
    changed = [c for c in range(0x30, 0x3A) if chars[c] in swaps]
    for c in changed:
        chars[c] = swaps[chars[c]]
    groups = b"".join(struct.pack(">III", c, c, g) for c, g in sorted(chars.items()))
    tables[b"cmap"] = (struct.pack(">HHHHI", 0, 1, 3, 10, 12) +
                       struct.pack(">HHIII", 12, 0, 16 + len(groups), 0, len(chars)) + groups)
    head, body, at = font[:12], b"", 12 + 16 * len(tables)
    for tag, data in sorted(tables.items()):
        padded = data + b"\0" * (-len(data) % 4)
        total = sum(struct.unpack(f">{len(padded) // 4}I", padded)) & 0xFFFFFFFF
        head += struct.pack(">4sIII", tag, total, at + len(body), len(data))
        body += padded
    open(target, "wb").write(head + body)
    print(target, len(changed), "figures changed")


if __name__ == "__main__":
    main(*sys.argv[1:3])
