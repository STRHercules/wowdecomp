"""Draws the Esteria banner plates into Addons/EsteriaWanted: WildernessPlate, WantedPlate, ThiefPlate and BountyPlate.
Each is a dark plate with a gold frame, coloured gems and a crest. Pass a folder to also save PNG previews."""
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image

W, H, SS = 1024, 256, 3
OUT = Path(__file__).resolve().parents[2] / "Addons" / "EsteriaWanted"
CX, PLATE_Y, CREST_Y = W / 2, 152, 50
GOLD_DARK, GOLD, GOLD_LIGHT = np.array([[62, 40, 14], [176, 128, 54], [255, 228, 150]]) / 255

ys, xs = np.mgrid[0:H * SS, 0:W * SS].astype(np.float32)
xs, ys = (xs + 0.5) / SS, (ys + 0.5) / SS
canvas = np.zeros((H * SS, W * SS, 4), np.float32)  # premultiplied
INK = (0.03, 0.02, 0.02)


def polygon(points):
    """Signed distance to a convex clockwise polygon, positive inside."""
    d = np.full(xs.shape, 1e9, np.float32)
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        length = np.hypot(bx - ax, by - ay)
        d = np.minimum(d, ((bx - ax) * (ys - ay) - (by - ay) * (xs - ax)) / length)
    return d


def cover(d):
    return np.clip(d * SS + 0.5, 0, 1)


def paint(color, alpha):
    alpha = np.asarray(alpha, np.float32)[..., None]
    canvas[..., :3] = canvas[..., :3] * (1 - alpha) + np.asarray(color, np.float32) * alpha
    canvas[..., 3:] = canvas[..., 3:] * (1 - alpha) + alpha


def metal(d, width):
    """A rounded gold band just inside the edge of d, lit from above."""
    gy, gx = np.gradient(d)
    slope = np.clip((d / width - 0.5) * 2, -1, 1)
    light = np.clip(0.5 + 0.5 * (-slope * -gy * SS * 0.9 - slope * -gx * SS * 0.25), 0, 1)[..., None]
    color = np.where(light < 0.5, GOLD_DARK + (GOLD - GOLD_DARK) * light * 2, GOLD + (GOLD_LIGHT - GOLD) * (light * 2 - 1))
    paint((0, 0, 0), np.exp(-np.maximum(-d, 0) / 5) * 0.55 * (d < 0))
    paint(color, cover(d) * cover(width - d))


def diamond(x, y, rx, ry):
    return polygon([(x, y - ry), (x + rx, y), (x, y + ry), (x - rx, y)])


def ellipse(x, y, rx, ry):
    """Close enough to a distance for small round shapes; x and y are from the crest centre."""
    return (1 - np.hypot((xs - CX - x) / rx, (ys - CREST_Y - y) / ry)) * min(rx, ry)


def crest_polygon(*points):
    return polygon([(CX + x, CREST_Y + y) for x, y in points])


def gem(x, y, rx, ry, frame, color):
    d = diamond(x, y, rx, ry)
    paint((0.05, 0.01, 0.01), cover(d))
    core = diamond(x, y, rx - frame, ry - frame)
    facet = np.clip(0.55 - (ys - y) / ry * 0.6 - (xs - x) / rx * 0.35, 0.12, 1)[..., None]
    paint(np.array(color) * facet, cover(core))
    metal(d, frame)


def sword(angle):
    """One sword through the crest centre, drawn in its own rotated space."""
    global xs, ys
    old = xs, ys
    dx, dy = xs - CX, ys - CREST_Y
    xs, ys = dx * np.cos(angle) + dy * np.sin(angle), -dx * np.sin(angle) + dy * np.cos(angle)
    blade = polygon([(0, -40), (4.6, -32), (4.6, 17), (-4.6, 17), (-4.6, -32)])
    paint((0.03, 0.02, 0.02), cover(blade + 2.2))
    paint(np.where((xs < 0)[..., None], [0.93, 0.93, 0.90], [0.55, 0.56, 0.58]), cover(blade))
    for box, color in (((-12, 16, 12, 21), GOLD), ((-2.6, 21, 2.6, 32), GOLD_DARK * 1.4), ((-4.4, 31, 4.4, 38), GOLD)):
        x0, y0, x1, y1 = box
        d = polygon([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
        paint((0.03, 0.02, 0.02), cover(d + 2))
        paint(color, cover(d))
    xs, ys = old


def swords():
    sword(np.pi / 4)
    sword(-np.pi / 4)


def skull():
    bone = np.maximum(ellipse(0, -7, 24, 21), crest_polygon((-13, 6), (13, 6), (11, 26), (-11, 26)))
    paint(INK, cover(bone + 2.4))
    shade = np.clip(0.80 - (ys - CREST_Y) / 90 - (xs - CX) / 110, 0.4, 1)[..., None]
    paint(np.array([1.0, 0.96, 0.86]) * shade, cover(bone))
    for hole in (ellipse(-9.5, -3, 6.6, 7.2), ellipse(9.5, -3, 6.6, 7.2), crest_polygon((0, 4), (4, 12), (-4, 12))):
        paint((0.16, 0.02, 0.02), cover(hole))
    for x in (-5.5, 0, 5.5):
        paint((0.16, 0.05, 0.04), cover(crest_polygon((x - 0.9, 17), (x + 0.9, 17), (x + 0.9, 26), (x - 0.9, 26))))


def coin(x, y, r):
    d = ellipse(x, y, r, r)
    paint(INK, cover(d + 2.2))
    shade = np.clip(0.62 - (ys - CREST_Y - y) / r * 0.3 - (xs - CX - x) / r * 0.2, 0, 1)[..., None]
    paint(GOLD + (GOLD_LIGHT - GOLD) * shade, cover(d))
    paint(GOLD_DARK * 1.6, cover(d - r * 0.2) * cover(r * 0.32 - d))


def coins():
    for x, y in ((-13, 10), (13, 10), (0, -11)):
        coin(x, y, 16)


def bag():
    sack = np.maximum(ellipse(0, 9, 23, 19), crest_polygon((-6, -14), (6, -14), (15, 2), (-15, 2)))
    mouth = crest_polygon((-13, -28), (13, -28), (5, -13), (-5, -13))
    paint(INK, cover(np.maximum(sack, mouth) + 2.4))
    shade = np.clip(0.75 - (ys - CREST_Y - 6) / 70 - (xs - CX) / 60, 0.3, 1)[..., None]
    paint(np.array([0.80, 0.56, 0.34]) * shade, cover(sack))
    paint(np.array([0.92, 0.66, 0.42]) * shade, cover(mouth))
    paint(GOLD_LIGHT * 0.9, cover(crest_polygon((-9, -15), (9, -15), (9, -10), (-9, -10))))
    coin(0, 9, 9)


def draw(crest, gem_color, ember_color, disc_color, disc_glow):
    canvas[:] = 0
    # Hairlines that run out past the plate and fade away.
    reach = np.clip((np.abs(xs - CX) - 440) / 66, 0, 1)
    paint(GOLD, cover(1.4 - np.abs(ys - PLATE_Y)) * (1 - reach) * (np.abs(xs - CX) > 430))

    half, tip, tall = 398, 440, 66
    plate = polygon([(CX - half, PLATE_Y - tall), (CX + half, PLATE_Y - tall), (CX + tip, PLATE_Y),
                     (CX + half, PLATE_Y + tall), (CX - half, PLATE_Y + tall), (CX - tip, PLATE_Y)])
    down = (ys - PLATE_Y + tall) / (2 * tall)
    ember = np.exp(-((xs - CX) / 260) ** 2) * np.clip(down, 0, 1) ** 2
    base = np.stack([0.085 - 0.04 * down, 0.070 - 0.035 * down, 0.072 - 0.032 * down], -1)
    fill = base + ember[..., None] * np.array(ember_color)
    paint(np.clip(fill, 0, 1), cover(plate) * 0.93)
    metal(plate, 6)
    paint(GOLD * 0.62, cover(plate - 12) * cover(13.6 - plate) * 0.9)

    for side in (-1, 1):
        gem(CX + side * tip, PLATE_Y, 15, 21, 4, gem_color)

    disc = 45 - np.hypot(xs - CX, ys - CREST_Y)
    glow = np.clip(1 - np.hypot(xs - CX, ys - CREST_Y + 4) / 46, 0, 1)[..., None]
    paint(np.array(disc_color) + glow * np.array(disc_glow), cover(disc))
    metal(disc, 6)
    crest()


def blp(image):
    blob = bytearray(1172)
    struct.pack_into("<4sI4BII", blob, 0, b"BLP2", 1, 3, 8, 8, 1, *image.size)
    for mip in range(16):
        data = image.tobytes("raw", "BGRA")
        struct.pack_into("<I", blob, 20 + 4 * mip, len(blob))
        struct.pack_into("<I", blob, 84 + 4 * mip, len(data))
        blob.extend(data)
        if image.size == (1, 1):
            break
        image = image.resize((max(1, image.width // 2), max(1, image.height // 2)), Image.Resampling.BOX)
    return bytes(blob)


PLATES = {
    "WildernessPlate": (swords, (1.0, 0.24, 0.10), (0.20, 0.035, 0.012), (0.10, 0.025, 0.02), (0.42, 0.07, 0.03)),
    "WantedPlate": (skull, (0.95, 0.06, 0.10), (0.26, 0.008, 0.018), (0.11, 0.012, 0.018), (0.50, 0.02, 0.04)),
    "ThiefPlate": (bag, (0.62, 0.30, 1.0), (0.12, 0.03, 0.24), (0.05, 0.02, 0.10), (0.25, 0.09, 0.48)),
    "BountyPlate": (coins, (1.0, 0.68, 0.12), (0.22, 0.12, 0.012), (0.10, 0.05, 0.01), (0.40, 0.22, 0.03)),
}
for name, look in PLATES.items():
    draw(*look)
    small = canvas.reshape(H, SS, W, SS, 4).mean((1, 3))
    small[..., :3] /= np.maximum(small[..., 3:], 1e-4)
    plate = Image.fromarray(np.uint8(np.clip(small, 0, 1) * 255 + 0.5), "RGBA")
    (OUT / f"{name}.blp").write_bytes(blp(plate))
    if len(sys.argv) > 1:
        plate.save(Path(sys.argv[1]) / f"{name}.png")
