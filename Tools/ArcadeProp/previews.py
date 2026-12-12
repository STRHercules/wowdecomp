"""The World Home window's 3D tiles for the house styles build.py doesn't make them for: the stock (retail WMO) houses,
put together from mod-esteria-housing's exterior.tsv, and the .glb houses, thinned out in Blender.

    python previews.py <exterior.tsv> <decoded cache dir>[;<more dirs>] <blender.exe> <out_dir> [<slug>=<house.glb> ...]

Decoded cache: see stock_foundations.py; a further dir may hold original files as <fdid>.wmo/.blp (RetailAssetProbe
--extract-batch). install.py takes the result as previews=<out_dir>.
"""
import io
import json
import math
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from build import PROPS, preview, wow_axes
from stock_foundations import chunks


def stock(rows, load):
    """One style's pieces -> positions, normals, UVs, [(texture, triangles)], pictures, looks."""
    V, N, UV, faces, textures, looks, count, doors = [], [], [], {}, {}, [], 0, 0
    for row in rows:
        if row["role"] == "door_hook":
            doors += 1
            if doors > 1:  # a house is built with one of its front doors
                continue
        root = dict(chunks(load(int(row["fdid"]))))
        materials = []
        for i in range(len(root["MOMT"]) // 64):
            flags, shader, blend, first, _, _, second = struct.unpack_from("<7I", root["MOMT"], 64 * i)
            texture = second if (shader == 23 or not first) and second else first  # as Engine/Source/Retail/RetailWmo.cpp
            materials.append((texture, (flags & 4, min(blend, 1))))  # two-sided; cut out or solid
        turn = math.radians(float(row["rot_deg"]))
        spin = np.array([[math.cos(turn), math.sin(turn), 0], [-math.sin(turn), math.cos(turn), 0], [0, 0, 1]])
        for group in struct.unpack_from(f"<{struct.unpack_from('<I', root['MOHD'], 4)[0]}I", root["GFID"]):
            parts = {}
            for name, data in chunks(dict(chunks(load(group)))["MOGP"][0x44:]):
                parts.setdefault(name, data)  # the first MOTV is the diffuse's
            at = np.array([float(row[k]) for k in "xyz"])
            V.append(np.frombuffer(parts["MOVT"], "<f4").reshape(-1, 3) @ spin + at)
            N.append(np.frombuffer(parts["MONR"], "<f4").reshape(-1, 3) @ spin)
            UV.append(np.frombuffer(parts["MOTV"], "<f4").reshape(-1, 2))
            index = np.frombuffer(parts["MOVI"], "<u2").astype(np.int64)
            for b in range(len(parts["MOBA"]) // 24):
                large, start, size, _, _, kind, small = struct.unpack_from("<HIHHHBB", parts["MOBA"], 24 * b + 10)
                key = materials[large if kind & 2 else small]
                if not key[0]:
                    continue
                if key not in textures:
                    textures[key] = len(looks)
                    looks.append(key[1])
                faces.setdefault(textures[key], []).append(index[start:start + size].reshape(-1, 3) + count)
            count += len(V[-1])
    pictures = []
    for texture, (_, blend) in textures:
        picture = Image.open(io.BytesIO(load(texture))).convert("RGBA")
        if not blend:  # its alpha is a blend height, not a cut-out; resizing with it would blacken the colour
            picture = picture.convert("RGB")
        pictures.append(picture.resize((256, 256), Image.LANCZOS))
    return np.concatenate(V), np.concatenate(N), np.concatenate(UV), [(t, np.concatenate(f)) for t, f in sorted(faces.items())], pictures, looks


def glb(source, blender, out):
    dump, png = out / f"{source.stem}.json", out / f"{source.stem}.png"
    if not dump.exists():
        subprocess.run([blender, "-b", "--factory-startup", "--python", str(Path(__file__).with_name("export_blender.py")), "--",
                        str(source), str(dump), str(png), "24000", "1024"], check=True, capture_output=True)
    d = json.loads(dump.read_text())
    V = wow_axes(np.array(d["vertices"]))
    V[:, 2] -= V[:, 2].min()  # preview() cuts off what is under zero
    return (V, wow_axes(np.array(d["normals"])), np.array(d["uvs"], np.float32),
            [(0, np.array(d["indices"]).reshape(-1, 3))], [Image.open(png).resize((512, 512), Image.LANCZOS)], [(0, 0)])


def main(tsv, caches, blender, out, *glbs):
    out = Path(out)
    (out / "work").mkdir(parents=True, exist_ok=True)

    def load(fdid):
        for cache in map(Path, caches.split(";")):
            if (cache / f"id-{fdid}.bin").exists():
                return (cache / f"id-{fdid}.bin").read_bytes()[16:]  # 16-byte cache header
            for ending in ("wmo", "blp"):
                if (cache / f"{fdid}.{ending}").exists():
                    return (cache / f"{fdid}.{ending}").read_bytes()
        raise SystemExit(f"{fdid}: not in the cache; load the house once in game, or extract it")

    styles = {}
    header, *lines = (line.rstrip("\n").split("\t") for line in open(tsv, encoding="utf-8"))
    for row in (dict(zip(header, line)) for line in lines):
        if row["role"] != "front_door":
            styles.setdefault(int(row["style"]), []).append(row)
    files = {}
    for style, rows in styles.items():
        files |= preview(style, *stock(rows, load))
        print(style, rows[0]["name"])
    for slug, source in (a.split("=", 1) for a in glbs):
        files |= preview(PROPS[slug]["style"], *glb(Path(source), blender, out / "work"))
        print(PROPS[slug]["style"], slug)
    for name, data in files.items():
        path = out / "patch-root" / name.replace("\\", "/")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    (out / "files.json").write_text(json.dumps({n: (out.resolve() / "patch-root" / n.replace("\\", "/")).as_posix() for n in files}))
    print(len(files), "files,", sum(map(len, files.values())) >> 20, "MB")


if __name__ == "__main__":
    main(*sys.argv[1:])
