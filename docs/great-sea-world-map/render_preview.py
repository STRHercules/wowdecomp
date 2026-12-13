"""World map preview from the terrain actually installed: every sea's server grids (G:/RetroportWork/great-sea/preview/
maps), the continents' grids (map-drawing/grids) and the Retail places' grids, hill-shaded like map-drawing/draw.py.
Global tiles gx 2..169, gy -35..90 (mod-seamless-ocean frame), 40 px a tile.
  python render_preview.py <out.png> [--legend]
"""
import collections
import csv
import json
import os
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, r"R:\Users\Zach\Documents\GitHub\EsteriaWoW\modules\mod-seamless-ocean\tools")
import make_ocean_maps as mo  # noqa: E402
from make_places import ALL, rects  # noqa: E402

OUT, LEGEND, TEMPLATE = sys.argv[1], "--legend" in sys.argv, "--template" in sys.argv
P, X0, Y0, W, H = 40, mo.WEST, mo.TOP, mo.WRAP, mo.HEIGHT
SEAMAPS, CONT = r"G:/RetroportWork/great-sea/preview/maps", r"G:/housing-build/seamless-islands/map-drawing/grids"
SEAS = {s.map_id: s for s in mo.SEAS}
SERVER3 = r"G:/RetroportWork/great-sea/server3"


def grid(path):
    """Heights (40x40), wet mask (40x40) and area IDs (16x16) of a server .map grid."""
    b = open(path, "rb").read()
    ao = struct.unpack_from("<I", b, 12)[0]
    afl, ga = struct.unpack_from("<HH", b, ao + 4)
    A = np.full((16, 16), ga, "u4") if afl & 1 else np.frombuffer(b, "<u2", 256, ao + 8).reshape(16, 16).astype("u4")
    ho = struct.unpack_from("<I", b, 20)[0]
    f, lo, hi = struct.unpack_from("<Iff", b, ho + 4)
    if f & 1: V = np.full((129, 129), lo, "f4")
    elif f & 2: V = lo + np.frombuffer(b, "<u2", 129 * 129, ho + 16).reshape(129, 129) * ((hi - lo) / 65535)
    elif f & 4: V = lo + np.frombuffer(b, "u1", 129 * 129, ho + 16).reshape(129, 129) * ((hi - lo) / 255)
    else: V = np.frombuffer(b, "<f4", 129 * 129, ho + 16).reshape(129, 129)
    Z = np.asarray(Image.fromarray(np.ascontiguousarray(V[:128, :128], "f4")).resize((P, P), Image.BOX))
    wet = np.zeros((P, P), bool)
    lq = struct.unpack_from("<I", b, 28)[0]
    if lq:
        fl, lf, _ty, ox, oy, ww, hh, lev = struct.unpack_from("<BBH4Bf", b, lq + 4); o = lq + 16
        h = np.full((16, 16), lf != 0) if fl & 1 else np.frombuffer(b, "u1", 256, o + 512).reshape(16, 16) != 0
        if not fl & 1: o += 768
        lv = np.full((129, 129), -9999., "f4")
        if fl & 2: lv[:] = lev
        else: lv[oy:oy + hh, ox:ox + ww] = np.frombuffer(b, "<f4", ww * hh, o).reshape(hh, ww)
        k = np.arange(P) * 128 // P + 1
        wet = h[k // 8][:, k // 8] & (lv[k][:, k] > -900) & (Z < lv[k][:, k])
    return Z, wet, A


place = np.zeros((H, W), bool)  # tiles under a Retail place
for _n, _w, gx, gy, w, h, dx, dy, tiles in ALL:
    for x0, y0, x1, y1 in rects(gx, gy, w, h, dx, dy, tiles):
        for x in range(x0 + dx, x1 + dx + 1):
            for y in range(y0 + dy, y1 + dy + 1):
                place[(y - Y0) % H, (x - X0) % W] = True

Z = np.full((H * P, W * P), -300, "f4"); WET = np.zeros(Z.shape, bool); AREA = np.zeros((H * 16, W * 16), "u4")
for j in range(H):
    for i in range(W):
        gx, gy = i + X0, j + Y0
        s = SEAS[mo.owner(gx, gy)]; lx, ly = mo.target_tile(SEAS[1462], s, (gx, gy))
        path = f"{SEAMAPS}/{s.map_id}{ly:02d}{lx:02d}.map"
        if not os.path.exists(path) and s.parent_id is not None:
            path = f"{CONT}/{s.parent_id:03d}{ly:02d}{lx:02d}.map"
        if os.path.exists(path):
            q = np.s_[j * P:j * P + P, i * P:i * P + P]; Z[q], WET[q], AREA[j * 16:j * 16 + 16, i * 16:i * 16 + 16] = grid(path)



def retail_areas():
    """Retail area IDs of every place tile, from the Retail root ADTs on T: (cached; the server grids and the client's
    prepared tiles both drop them)."""
    cache = Path(__file__).with_name("retail_areas.json")
    if cache.exists():
        return {tuple(map(int, k.split(","))): v for k, v in json.loads(cache.read_text()).items()}
    sys.path.insert(0, r"C:\Users\Zach\.claude\skills\wow-retroport\scripts\bundle\vendor")
    from wotlkconv.casc import CascStorage
    st = CascStorage.open(r"T:\World of Warcraft", product="wow"); out = {}
    def chunks(b):
        o = 0
        while o + 8 <= len(b):
            n = struct.unpack_from("<I", b, o + 4)[0]; yield b[o:o + 4], o + 8, n; o += 8 + n
    for _n, wdt, gx, gy, w, h, dx, dy, tiles in ALL:
        maid = next(b[o:o + n] for b in [st.read_file_id(wdt)] for t, o, n in chunks(b) if t == b"DIAM")
        for x0, y0, x1, y1 in rects(gx, gy, w, h, dx, dy, tiles):
            for x in range(x0, x1 + 1):
                for y in range(y0, y1 + 1):
                    root = struct.unpack_from("<I", maid, (y * 64 + x) * 32)[0]
                    if not root: continue
                    a = [0] * 256; b = st.read_file_id(root)
                    for t, o, n in chunks(b):
                        if t == b"KNCM":
                            ix, iy = struct.unpack_from("<II", b, o + 4); a[iy * 16 + ix] = struct.unpack_from("<I", b, o + 0x34)[0]
                    out[(x + dx, y + dy)] = a
    cache.write_text(json.dumps({f"{k[0]},{k[1]}": v for k, v in out.items()}))
    return out


for (gx, gy), a in retail_areas().items():
    j, i = (gy - Y0) % H, (gx - X0) % W
    AREA[j * 16:j * 16 + 16, i * 16:i * 16 + 16] = np.array(a, "u4").reshape(16, 16)

land = (Z > 0) & ~WET
if "--mask" in sys.argv: np.save(OUT.replace(".png", "-land.npy"), land[::4, ::4]); raise SystemExit  # 10 px a tile
retail = np.kron(place, np.ones((P, P), bool)) & land
base = np.zeros(Z.shape + (3,), "f4")
# Only the coastal shelf shades: deeper water is one colour, so Retail seabed meeting generated ocean leaves no squares.
d = np.clip(-Z, 0, 60) / 60; base[:] = np.array([40, 84, 112]) * (1 - d[..., None] * .62)
STOCK, RETAIL = (150, 158, 132), (214, 156, 104)
base[land] = STOCK; base[retail] = RETAIL
dy_, dx_ = np.gradient(Z, 1600 / 3 / P); s = np.clip(1 - (dx_ + dy_) * .55, .45, 1.5); s = np.where(land, s, 1 + (s - 1) * .25)
hi = np.where(land, np.clip(Z / 1400, 0, .28), 0); base = base * s[..., None]; base += (255 - base) * hi[..., None]
INK, HALO = (226, 214, 196), (12, 20, 26)
if TEMPLATE:  # line art for redrawing the map to scale: paper, pale land, black shoreline, dark names
    # Outer shoreline only: close rivers and inlets narrower than ~80 yd, then fill every water body the sea can't reach.
    m = Image.fromarray((land * 255).astype("u1")).filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.MinFilter(13))
    sea = Image.fromarray(np.where(np.asarray(m) > 0, 0, 1).astype("u1")).copy(); ImageDraw.floodfill(sea, (0, 0), 2)
    solid = np.asarray(sea) != 2
    lab = Image.fromarray((solid * 255).astype("u1")).filter(ImageFilter.MinFilter(5)).filter(ImageFilter.MaxFilter(5))
    solid = np.asarray(lab) > 0  # drops specks under ~5 px (~65 yd)
    base = np.where(solid[..., None], np.float32(232), np.float32(255)) * np.ones(3, "f4")
    m = Image.fromarray((solid * 255).astype("u1"))
    shore = (np.asarray(m.filter(ImageFilter.MaxFilter(5))) > 0) & (np.asarray(m.filter(ImageFilter.MinFilter(5))) == 0)
    base[shore] = 0; INK, HALO = (60, 40, 30), (255, 255, 255)
I = Image.fromarray(np.clip(base, 0, 255).astype("u1")); D = ImageDraw.Draw(I)
F = lambda size, b=True: ImageFont.truetype("C:/Windows/Fonts/" + ("segoeuib.ttf" if b else "segoeui.ttf"), size)
T = lambda gx, gy: (((gx - X0) % W) * P, (gy - Y0) * P)


BOXES = []  # every label drawn, so island labels can stay clear of them


def text(gx, gy, t, size, col, bold=True):
    x, y = T(gx, gy); half = D.multiline_textbbox((0, 0), t, font=F(size, bold), anchor="mm")[2] + 12
    x = min(max(x, half), W * P - half)
    BOXES.append(D.multiline_textbbox((x, y), t, font=F(size, bold), anchor="mm", spacing=0))
    D.multiline_text((x, y), t, font=F(size, bold), fill=col, anchor="mm", align="center", spacing=0,
                     stroke_width=max(3, size // 9), stroke_fill=HALO)


CREAM, ISLE, SEA = (255, 244, 214), (236, 236, 228), (128, 170, 194)
for t, x, y in (("KALIMDOR", 34.5, 8), ("NORTHREND", 50, -20.5), ("EASTERN KINGDOMS", 137, 13.2)):
    text(x, y, t, 80, INK if TEMPLATE else CREAM)
for name, _w, gx, gy, w, h, *_ in ALL:
    big = w * h > 150
    text(gx + w / 2, gy + h / 2 if big else gy - 0.8, name, 64 if big else 36, INK if TEMPLATE else CREAM if big else ISLE)
for t, x, y in (("Fading Island", 162.5, 1.2), ("Azzarfaire", 164.5, 28.2), ("Experience Island", 162, 37.3),
                ("Risen Depths", 164.5, 45.2), ("City of Karma", 154.5, 59.2)):
    text(x, y, t, 36, INK if TEMPLATE else ISLE)
ISLANDS = ((156, 2, 13, 12), (160, 29, 9, 8), (160, 38, 4, 3), (160, 46, 9, 9), (154, 60, 1, 1))  # our five, hand-labelled


def names():
    """Area ID -> name: ours (client AreaTable, then OpenAzeroth's), and Retail's (wago AreaTable)."""
    md = "G:/housing-build/seamless-islands/map-drawing"
    ours = {int(k): v[2] for k, v in json.load(open(f"{md}/dbc.json"))["area"].items()}
    b = open("G:/EsteriaTransfers/Kalibros-OpenAzeroth-20261031/metadata/dbc/AreaTable.dbc", "rb").read()
    n, fc, rs, _ss = struct.unpack_from("<4I", b, 4); st = b[20 + n * rs:]
    for i in range(n):
        r = struct.unpack_from(f"<{fc}I", b, 20 + i * rs)
        ours.setdefault(r[0], st[r[11]:st.find(b"\0", r[11])].decode("utf8", "replace"))
    retail = {int(r["ID"]): r["AreaName_lang"] for r in csv.DictReader(open("G:/garrison-build/ref/wago_AreaTable.csv", encoding="utf8"))}
    return ours, retail


def label_islands():
    """Every landmass not already named gets the name of the area most of its ground belongs to."""
    ours, retail = names()
    cells = np.asarray(Image.fromarray((land * 255).astype("u1")).resize((W * 16, H * 16), Image.BOX)) > 127
    placec = np.kron(place, np.ones((16, 16), bool))
    def grow(m):
        g = m.copy(); g[1:] |= m[:-1]; g[:-1] |= m[1:]; g[:, 1:] |= m[:, :-1]; g[:, :-1] |= m[:, 1:]; return g
    # Land within ~130 yd of our land is one landmass, so rivers and lakes don't split a continent; Retail land merges
    # only across ~65 yd, so the narrow straits between its islands still separate them.
    near = grow(grow(cells & ~placec)) | grow(cells & placec)
    water = Image.fromarray(np.where(cells, 0, 1).astype("u1")).copy()  # the open sea: water that reaches the map's corner
    ImageDraw.floodfill(water, (0, 0), 2); ocean = np.asarray(water) == 2
    seen = ~near; comps = []
    for y0, x0 in zip(*np.nonzero(near)):
        if seen[y0, x0]: continue
        q = collections.deque([(y0, x0)]); seen[y0, x0] = True; pts = []
        while q:
            y, x = q.popleft(); pts.append((y, x))
            for yy, xx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if 0 <= yy < cells.shape[0] and 0 <= xx < cells.shape[1] and not seen[yy, xx]:
                    seen[yy, xx] = True; q.append((yy, xx))
        pts = np.array(pts); own = cells[pts[:, 0], pts[:, 1]]
        if own.any() and ocean[pts[~own, 0], pts[~own, 1]].any():  # lake islands are part of their land: not labelled
            comps.append(pts[own])
    comps.sort(key=len, reverse=True)
    named = set(range(3))  # the three continents
    for _n, _w, gx, gy, w, h, *_ in ALL:  # each place's main landmass carries the place's own label
        for k, c in enumerate(comps):
            cx, cy = c[:, 1] / 16 + X0, c[:, 0] / 16 + Y0
            if ((cx >= gx) & (cx < gx + w) & (cy >= gy) & (cy < gy + h)).any(): named.add(k); break
    for gx, gy, w, h in ISLANDS:  # every piece of our hand-labelled islands
        for k, c in enumerate(comps):
            cx, cy = c[:, 1] / 16 + X0, c[:, 0] / 16 + Y0
            if ((cx >= gx) & (cx < gx + w) & (cy >= gy) & (cy < gy + h)).any(): named.add(k)
    placenames = {p[0] for p in ALL}
    kept, skipped = {}, []
    for k, c in enumerate(comps):
        if k in named or len(c) < 40: continue
        ids = collections.Counter(AREA[c[:, 0], c[:, 1]].tolist()).most_common()
        isretail = placec[c[:, 0], c[:, 1]].mean() > .5
        name = next((t for a, _ in ids if a and (t := (retail.get(a) or ours.get(a)) if isretail else (ours.get(a) or retail.get(a)))), None)
        if name and "Sea" in name: name = "unnamed isle"  # the game files it under the sea itself
        if not name or name in placenames: continue
        cy, cx = c[:, 0].mean() / 16 + Y0, c[:, 1].mean() / 16 + X0
        if any(abs(cx - x) < 4 and abs(cy - y) < 4 for x, y in kept.get(name, [])): continue
        kept.setdefault(name, []).append((cx, cy))
        top, bottom = c[:, 0].min() / 16 + Y0, c[:, 0].max() / 16 + Y0
        left, right = c[:, 1].min() / 16 + X0, c[:, 1].max() / 16 + X0
        font = F(30)
        spots = [(cx, top - 0.45), (cx, bottom + 0.45), (right + 0.2, cy), (left - 0.2, cy),
                 (right + 0.2, top - 0.3), (left - 0.2, top - 0.3), (right + 0.2, bottom + 0.3), (left - 0.2, bottom + 0.3),
                 (cx, top - 1.1), (cx, bottom + 1.1)]
        for gx, gy in spots:
            x, y = T(gx, gy)
            anchor = "lm" if gx > right else "rm" if gx < left else "mm"
            box = D.textbbox((x, y), name, font=font, anchor=anchor)
            if box[0] >= 0 and box[2] <= W * P and not any(box[0] < b[2] and b[0] < box[2] and box[1] < b[3] and b[1] < box[3] for b in BOXES):
                break
        else:  # nowhere clear: leave it unlabelled rather than print over another name
            kept[name].pop(); skipped.append(name); continue
        BOXES.append(box)
        D.text((x, y), name, font=font, fill=INK, anchor=anchor, stroke_width=4, stroke_fill=HALO)
    print(sum(len(v) for v in kept.values()), "islands labelled; no room for:", skipped)


label_islands()
for t, x, y in (("The Great Sea", 58, 34.5), ("Northern Sea", 44, -2)):
    D.text(T(x, y), t, font=F(50, False), fill=SEA, anchor="mm")

if LEGEND:
    x, y = T(4, 70); D.rounded_rectangle([x - 30, y - 30, x + 1430, y + 610], 24, fill=(7, 14, 19))
    D.text((x, y), "Azeroth and the Great Sea", font=F(76), fill=CREAM); y += 108
    D.text((x, y), "Preview, 13 Dec 2026: drawn from the installed terrain", font=F(40, False), fill=(170, 196, 210)); y += 80
    for col, t in ((STOCK, "Our world: original zones and our islands"), (RETAIL, "Retail landmasses, loaded natively (18)"),
                   ((40, 84, 112), "Sea, lighter over the coastal shelf")):
        D.rounded_rectangle([x, y + 6, x + 56, y + 50], 8, fill=col); D.text((x + 78, y), t, font=F(42, False), fill=ISLE); y += 66
    D.multiline_text((x, y + 14), "Every edge wraps: sail off one side to arrive on the opposite one.\n"
                     "Underground and undersea zones are separate maps, not shown.\n40 px = 1 tile (533 yd).",
                     font=F(36, False), fill=(170, 196, 210), spacing=8)
    for gx, t, a in ((X0 + 0.3, "< wraps to the east edge", "lm"), (X0 + W - 0.3, "wraps to the west edge >", "rm")):
        D.text((((gx - X0)) * P, (17 - Y0) * P), t, font=F(40), fill=(170, 196, 210), anchor=a)
    for gy, t in ((Y0 + 0.4, "North edge wraps to the south edge"), (Y0 + H - 0.4, "South edge wraps to the north edge")):
        D.text((W * P / 2, (gy - Y0) * P), t, font=F(40), fill=(170, 196, 210), anchor="mm")

if TEMPLATE:  # also the in-game texture size: 4096x3072 is 16x12 blocks of 256
    I.resize((4096, 3072), Image.LANCZOS).save(OUT.replace(".png", "-4096.png"), optimize=True)
I.save(OUT); I.resize((I.width // 2, I.height // 2), Image.LANCZOS).save(OUT.replace(".png", "-half.png"), optimize=True)
print(OUT, I.size, f"{retail.sum() / (P * P):.0f} tiles of Retail land")
