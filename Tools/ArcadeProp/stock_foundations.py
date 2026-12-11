"""Foundation outlines for the stock (retail WMO) houses, so they get the same stone skirt as the GLB houses.

    python stock_foundations.py <exterior.tsv> <retail decoded cache dir> <out_dir>

Every `base` piece in mod-esteria-housing's exterior.tsv is a retail WMO the client loads as retail\\<fdid>.wmo. The
retail source answers every retail\\ name, so its outline can't sit beside it; Extensions/Foundation looks for
World\\Esteria\\Houses\\Retail\\<fdid>.foundation instead. Geometry comes from the client's decoded retail cache
(Data\\Retail\\Cache\\Retail\\<build>\\decoded\\2\\strict\\id-<fdid>.bin): a base the client never loaded is skipped and
named, so load it once in game and run this again.
"""
import os
import struct
import sys

import numpy as np

from build import FOUNDATION_TEXTURE, footprint

FLOOR = 0.5   # the outline is the house below this height: its plinth, porch and steps
TOP = -0.05   # retail floors sit at z 0; the skirt starts just under it, so flat ground gets no wall
PAD = 1       # cells (0.2 yd) outside the house: retail plinths reach a yard underground, a skirt on them would hide inside


def chunks(data):
    at = 0
    while at + 8 <= len(data):
        size = struct.unpack_from("<I", data, at + 4)[0]
        yield data[at:at + 4][::-1].decode("latin1"), data[at + 8:at + 8 + size]
        at += 8 + size


def vertices(cache, fdid):
    def load(file_id):
        path = os.path.join(cache, f"id-{file_id}.bin")
        return open(path, "rb").read()[16:] if os.path.exists(path) else None  # 16-byte cache header
    root = load(fdid)
    if root is None:
        return None
    c = dict(chunks(root))
    groups = struct.unpack_from("<I", c["MOHD"], 4)[0]
    out = []
    for group in struct.unpack_from(f"<{groups}I", c["GFID"]):
        data = load(group)
        if data is None:
            return None
        sub = dict(chunks(dict(chunks(data))["MOGP"][0x44:]))
        out.append(np.frombuffer(sub["MOVT"], "<f4").reshape(-1, 3)[np.frombuffer(sub["MOVI"], "<u2").reshape(-1, 3)])
    return np.vstack(out)  # triangles, (n, 3 corners, xyz)


def surface_points(tris, spacing=0.1):
    """Points over every triangle a `spacing` apart: a floor is a few big triangles, its corners alone outline nothing."""
    out = [tris.reshape(-1, 3)]
    for a, b, c in tris:
        n = int(max(np.linalg.norm(b - a), np.linalg.norm(c - a), np.linalg.norm(c - b)) / spacing)
        if n < 2:
            continue
        i, j = np.mgrid[0:n + 1, 0:n + 1]
        keep = i + j <= n
        u, v = i[keep, None] / n, j[keep, None] / n
        out.append(a + u * (b - a) + v * (c - a))
    return np.vstack(out)


def main(tsv, cache, out_dir):
    bases = sorted({int(row[3]) for row in (line.rstrip("\n").split("\t") for line in open(tsv, encoding="utf-8"))
                    if len(row) > 3 and row[2] == "base"})
    missing = []
    for fdid in bases:
        tris = vertices(cache, fdid)
        if tris is None:
            missing.append(fdid)
            continue
        ring = footprint(surface_points(tris[tris[:, :, 2].min(1) < FLOOR]), base=FLOOR, pad=PAD)
        text = f"texture {FOUNDATION_TEXTURE}\ntop {TOP}\n" + "".join(f"{x:.3f} {y:.3f}\n" for x, y in ring)
        with open(os.path.join(out_dir, f"{fdid}.foundation"), "w", newline="\r\n") as f:
            f.write(text)
        print(fdid, len(ring), "points")
    if missing:
        print("not in the cache (load once in game, then rerun):", *missing)


if __name__ == "__main__":
    main(*sys.argv[1:4])
