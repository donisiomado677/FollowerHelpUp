"""Draws the glow texture of Follower Help Up: a soft gradient, clear at the
top and deepening to a colour at the bottom, which an effect shader runs over
an actor. One per colour, as 32-bit DDS with mipmaps, into
assets/Textures/FollowerHelpUp/. Our own drawing: nothing is read from the game.

    python -I tools/make_glow_textures.py
"""
import os
import struct

SIZE = 256
# Where the gradient begins, as a share of the height, and its strongest alpha.
START = 0.25
MAX_ALPHA = 228

COLOURS = {
    'GlowGold.dds': (0x8C, 0x6C, 0x12),  # gold
}


def row(y, base):
    """One row's colour and alpha, as BGRA bytes."""
    t = (y / (SIZE - 1) - START) / (1.0 - START)
    if t <= 0.0:
        return bytes((0, 0, 0, 0))
    t = min(t, 1.0)
    shade = 0.7 + 0.3 * t
    r, g, b = (min(255, round(c * shade)) for c in base)
    return bytes((b, g, r, round(MAX_ALPHA * t)))


def image(base):
    return [[row(y, base)] * SIZE for y in range(SIZE)]


def half(pixels):
    """The next mipmap: each pixel the mean of four."""
    n = len(pixels) // 2
    out = []
    for y in range(n):
        line = []
        for x in range(n):
            quad = (pixels[2 * y][2 * x], pixels[2 * y][2 * x + 1],
                    pixels[2 * y + 1][2 * x], pixels[2 * y + 1][2 * x + 1])
            line.append(bytes(round(sum(p[i] for p in quad) / 4) for i in range(4)))
        out.append(line)
    return out


def dds(levels):
    header = struct.pack(
        '<4sIIIIIII44x' 'II4sIIIII' 'IIII4x',
        b'DDS ', 124,
        0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x20000,  # caps, height, width, pitch, pixel format, mipmap count
        SIZE, SIZE, SIZE * 4, 0, len(levels),
        32, 0x41, b'\0\0\0\0', 32, 0x00FF0000, 0x0000FF00, 0x000000FF,  # RGB with alpha, 32 bits
        0xFF000000, 0x1000 | 0x400000 | 0x8, 0, 0, 0)                    # alpha mask; texture, mipmap, complex
    body = b''.join(b''.join(b''.join(line) for line in level) for level in levels)
    return header + body


def main():
    out = os.path.join(os.path.dirname(__file__), '..', 'assets', 'Textures', 'FollowerHelpUp')
    os.makedirs(out, exist_ok=True)
    for name, base in COLOURS.items():
        levels = [image(base)]
        while len(levels[-1]) > 1:
            levels.append(half(levels[-1]))
        path = os.path.join(out, name)
        with open(path, 'wb') as f:
            f.write(dds(levels))
        print(path, os.path.getsize(path))


if __name__ == '__main__':
    main()
