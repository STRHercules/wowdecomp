"""Draws Azeroth Plex's UI icons as anti-aliased 32-bit TGAs (white glyphs, tinted in Lua).

Each icon is drawn at 4x and downsampled, then written in the layout the client's TGA loader
reads (uncompressed, bottom-left origin, 8 alpha bits). Run: python make_icons.py
"""
import math
import os
import struct

from PIL import Image, ImageDraw

SIZE = 128
SS = 4
S = SIZE * SS
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Textures")
WHITE = (255, 255, 255, 255)
ORANGE = (229, 160, 13, 255)
INK = (18, 13, 3, 255)


def canvas():
    image = Image.new("RGBA", (S, S), (255, 255, 255, 0))
    return image, ImageDraw.Draw(image)


def p(x, y):
    return (x * SS, y * SS)


def rounded_triangle(draw, points, radius, fill):
    # A polygon with its corners replaced by arcs: offset inward, then grow by the radius.
    cx = sum(x for x, _ in points) / 3
    cy = sum(y for _, y in points) / 3
    inner = []
    for x, y in points:
        dx, dy = cx - x, cy - y
        length = math.hypot(dx, dy)
        inner.append((x + dx / length * radius * 2, y + dy / length * radius * 2))
    draw.polygon([p(x, y) for x, y in inner], fill=fill)
    for i in range(3):
        a, b = inner[i], inner[(i + 1) % 3]
        draw.line([p(*a), p(*b)], fill=fill, width=int(radius * 2 * SS))
        draw.ellipse([p(a[0] - radius, a[1] - radius), p(a[0] + radius, a[1] + radius)], fill=fill)


def bar(draw, x0, y0, x1, y1, radius, fill=WHITE):
    draw.rounded_rectangle([p(x0, y0), p(x1, y1)], radius=radius * SS, fill=fill)


def save(name, image):
    image = image.resize((SIZE, SIZE), Image.LANCZOS)
    width, height = image.size
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32, 8)
    rows = []
    for y in range(height - 1, -1, -1):
        row = bytearray()
        for x in range(width):
            r, g, b, a = image.getpixel((x, y))
            row += bytes((b, g, r, a))
        rows.append(bytes(row))
    with open(os.path.join(OUT, name + ".tga"), "wb") as f:
        f.write(header + b"".join(rows))


def play():
    image, draw = canvas()
    rounded_triangle(draw, [(38, 24), (38, 104), (106, 64)], 7, WHITE)
    return image


def pause():
    image, draw = canvas()
    bar(draw, 34, 26, 56, 102, 7)
    bar(draw, 72, 26, 94, 102, 7)
    return image


def next_track(mirror=False):
    image, draw = canvas()
    rounded_triangle(draw, [(28, 28), (28, 100), (86, 64)], 6, WHITE)
    bar(draw, 88, 28, 102, 100, 5)
    return image.transpose(Image.FLIP_LEFT_RIGHT) if mirror else image


def stop():
    image, draw = canvas()
    bar(draw, 32, 32, 96, 96, 12)
    return image


def circle():
    image, draw = canvas()
    draw.ellipse([p(2, 2), p(126, 126)], fill=WHITE)
    return image


def logo():
    image, draw = canvas()
    bar(draw, 4, 4, 124, 124, 26, ORANGE)
    # Plex's chevron, in ink, a little right of centre
    draw.polygon([p(44, 26), p(70, 26), p(94, 64), p(70, 102), p(44, 102), p(68, 64)], fill=INK)
    return image


def list_view():
    image, draw = canvas()
    for y in (32, 64, 96):
        draw.ellipse([p(18, y - 7), p(32, y + 7)], fill=WHITE)
        bar(draw, 42, y - 6, 110, y + 6, 6)
    return image


def compact_view():
    image, draw = canvas()
    for y in (26, 50, 74, 98):
        bar(draw, 18, y - 5, 110, y + 5, 5)
    return image


def grid_view():
    image, draw = canvas()
    for x in (18, 70):
        for y in (18, 70):
            bar(draw, x, y, x + 40, y + 40, 8)
    return image


def speaker():
    image, draw = canvas()
    draw.polygon([p(18, 48), p(38, 48), p(64, 24), p(64, 104), p(38, 80), p(18, 80)], fill=WHITE)
    for r, w in ((22, 9), (40, 9)):
        draw.arc([p(64 - r, 64 - r), p(64 + r, 64 + r)], -50, 50, fill=WHITE, width=w * SS)
    return image


def close():
    image, draw = canvas()
    for a, b in (((34, 34), (94, 94)), ((94, 34), (34, 94))):
        draw.line([p(*a), p(*b)], fill=WHITE, width=12 * SS)
        for x, y in (a, b):
            draw.ellipse([p(x - 6, y - 6), p(x + 6, y + 6)], fill=WHITE)
    return image


def minimize():
    image, draw = canvas()
    bar(draw, 30, 58, 98, 70, 6)
    return image


def expand():
    image, draw = canvas()
    draw.rounded_rectangle([p(30, 30), p(98, 98)], radius=10 * SS, outline=WHITE, width=11 * SS)
    return image


def queue():
    image, draw = canvas()
    for y in (30, 54, 78):
        bar(draw, 16, y - 5, 80, y + 5, 5)
    rounded_triangle(draw, [(88, 70), (88, 110), (118, 90)], 4, WHITE)
    return image


def strip():
    image, draw = canvas()
    bar(draw, 16, 54, 112, 74, 8)
    draw.polygon([p(64, 20), p(86, 42), p(42, 42)], fill=WHITE)
    return image


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    icons = {
        "Play": play(), "Pause": pause(), "Next": next_track(), "Prev": next_track(True), "Stop": stop(),
        "Circle": circle(), "Logo": logo(), "ViewList": list_view(), "ViewCompact": compact_view(),
        "ViewGrid": grid_view(), "Speaker": speaker(), "Close": close(), "Minimize": minimize(),
        "Expand": expand(), "Queue": queue(), "Strip": strip(),
    }
    for name, image in icons.items():
        save(name, image)
    print("wrote", len(icons), "icons to", os.path.normpath(OUT))
