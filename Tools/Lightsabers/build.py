"""Builds the lightsabers from the 3.3.5a "Light Saber" model pack: one model per colour, icons, client rows and SQL.

    python build.py <folder with Saber.m2> <new staging folder> [--client "G:/3.3.5a - Dev"]

Writes into the staging folder only: client/ (archive, item registry, RetailCasc.ini), world.sql, rollback.sql, icons.png.
The pack's blade is one flat white mesh, so a colour is two M2 colour tracks: the blade core and a glow card added here.
The card sits on a bone that turns around the blade to face the camera. Animated sabers loop those tracks.
"""
import argparse
import hashlib
import io
import shutil
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "CosmeticsPack"), str(HERE.parents[2] / "EsteriaWoW/tools"),
                str(HERE.parents[2] / "EsteriaWoW/tools/maps_import")]
import stage  # noqa: E402  (registry merge)
import lib  # noqa: E402  (StormLib)
from backpack_icons import blp_bytes  # noqa: E402
from sabers import FIRST, SABERS  # noqa: E402

WEAPONS = "Item\\ObjectComponents\\Weapon\\"
ARCHIVE = "Patch-" + "Z" * 34 + "EsteriaLightsabers.MPQ"
TEMPLATE = 44096  # Battleworn Thrash Blade: the heirloom one-hand sword, so the sabers level with their owner
VERTS, HILT, BLADE = 4166, 3984, 182
X0, X1, PAD, RADIUS = 0.2, 1.4944, 0.13, 0.0193  # blade ends on the model's X axis, glow reach and blade radius (yards)
NONE = 0xFFFF


def colours(text):
    return [tuple(int(c[i:i + 2], 16) / 255 for i in (0, 2, 4)) for c in text.split()]


def looks(saber):
    """(core keys, glow keys, loop length or 0)"""
    glow = colours(saber[4])
    core = colours(saber[3]) if saber[3] else [tuple(.72 + .28 * v for v in c) for c in glow]
    assert len(core) == len(glow) and (len(glow) > 1) == (len(saber) > 5), saber[0]
    return core, glow, saber[5] if len(saber) > 5 else 0


def model(source, core, glow, loop):
    d = bytearray(source)
    assert d[:8] == b"MD20" + struct.pack("<I", 264)
    head = lambda o: struct.unpack_from("<2I", d, o)  # noqa: E731

    def add(offset, count, payload):
        d.extend(b"\0" * (-len(d) % 16))
        struct.pack_into("<2I", d, offset, count, len(d))
        d.extend(payload)

    def data(payload):
        d.extend(b"\0" * (-len(d) % 4))
        d.extend(payload)
        return len(d) - len(payload)

    # Four glow vertices go in front of the vertex array, over the bones and key bone lookup, which move to the end.
    count, bones = head(0x2C)
    assert head(0x3C) == (VERTS, 1489) and (count, bones, *head(0x34)) == (12, 429, 1, 1486)
    billboard = struct.pack("<iIHHI", -1, 0x10, NONE, 0, 0) + struct.pack("<HHIIII", 0, NONE, 0, 0, 0, 0) * 3
    billboard += struct.pack("<3f", (X0 + X1) / 2, 0, 0)
    moved, keys = bytes(d[bones:bones + 88 * count]), bytes(d[1486:1488])
    first = 1489 - 4 * 48
    for i, (x, y, u, v) in enumerate([(X0 - PAD, -PAD, 0, 0), (X1 + PAD, -PAD, 1, 0), (X1 + PAD, PAD, 1, 1), (X0 - PAD, PAD, 0, 1)]):
        struct.pack_into("<3f4B4B3f4f", d, first + 48 * i, x, y, 0, 255, 0, 0, 0, count, 0, 0, 0, 0, 0, 1, u, v, u, v)
    struct.pack_into("<2I", d, 0x3C, VERTS + 4, first)
    add(0x2C, count + 1, moved + billboard)
    add(0x34, 1, keys)

    loops, at = head(0x14)
    lengths = struct.unpack_from(f"<{loops}I", d, at)
    add(0x14, loops + 1, struct.pack(f"<{loops + 1}I", *lengths, max(loop, 1)))

    def track(values, fmt):
        """One looping key per colour, back to the first at the end; a single key stands still."""
        moving = len(values) > 1
        values = values + values[:1] if moving else values
        times = [round(loop * i / (len(values) - 1)) for i in range(len(values))] if moving else [0]
        t = data(struct.pack("<2I", len(times), data(struct.pack(f"<{len(times)}I", *times))))
        k = data(struct.pack("<2I", len(values), data(b"".join(struct.pack(fmt, *v) for v in values))))
        return struct.pack("<HHIIII", moving, loops if moving else NONE, 1, t, 1, k)

    add(0x48, 2, b"".join(track(c, "<3f") + track([(32767,)], "<h") for c in (core, glow)))
    names = [WEAPONS + n + ".blp\0" for n in ("esteria_saber_core", "esteria_saber_hilt", "esteria_saber_glow")]
    wrap = (0, 3, 0)
    add(0x50, 3, b"".join(struct.pack("<4I", 0, wrap[i], len(n), data(n.encode())) for i, n in enumerate(names)))
    # Materials: the pack's hilt; unlit two-sided core; unlit two-sided additive glow that writes no depth
    add(0x70, 3, struct.pack("<6H", *struct.unpack_from("<2H", d, head(0x70)[1]), 0x05, 0, 0x15, 4))
    add(0x78, 3, struct.pack("<3H", 0, 0, count))
    box = struct.pack("<7f", -.19, -PAD, -PAD, X1 + PAD, PAD, PAD, X1 + PAD)
    d[0xA0:0xA0 + 28] = box  # the pack's box is inside out
    d[head(0x1C)[1] + 0x20:head(0x1C)[1] + 0x3C] = box
    struct.pack_into("<2I", d, 0x128, 0, 0)  # flare particles: their colours cannot follow a loop, the glow replaces them
    return bytes(d)


def skin(source):
    (nv, ov, ni, oi, nb, ob, ns, os_, _, _), most = struct.unpack_from("<10I", source, 4), struct.unpack_from("<I", source, 44)[0]
    assert (nv, ns) == (VERTS, 2)
    vertices = np.concatenate([np.frombuffer(source, "<u2", nv, ov) + 4, np.arange(4)]).astype("<u2")
    indices = np.concatenate([np.frombuffer(source, "<u2", ni, oi), nv + np.array([0, 1, 2, 0, 2, 3])]).astype("<u2")
    middle = ((X0 + X1) / 2, 0, 0)
    glow = struct.pack("<10H7f", 0, 0, nv, 4, ni, 6, 1, 2, 1, 12, *middle, *middle, (X1 - X0) / 2 + PAD)
    batch = lambda section, colour, texture: struct.pack("<2B11H", 16, 0, 0, section, section, colour, section, 0, 1, texture, 0, 0, 0)  # noqa: E731
    parts = [(nv + 4, vertices.tobytes()), (ni + 6, indices.tobytes()), (nb + 4, source[ob:ob + 4 * nb] + bytes(16)),
             (3, source[os_:os_ + 96] + glow), (3, batch(0, NONE, 1) + batch(1, 0, 0) + batch(2, 1, 2))]
    out, body = b"SKIN", b""
    for n, payload in parts:
        out += struct.pack("<2I", n, 48 + len(body))
        body += payload + b"\0" * (-len(payload) % 16)
    return out + struct.pack("<I", most) + body


def glow_texture():
    """White, with the light falling off around a capsule the size of the blade."""
    w, h = 512, 64
    x = np.linspace(X0 - PAD, X1 + PAD, w)[None, :]
    y = np.linspace(-PAD, PAD, h)[:, None]
    away = np.hypot(np.maximum(np.maximum(X0 - x, x - X1 + RADIUS), 0), y)
    t = np.clip((away - RADIUS * .8) / (PAD - RADIUS * .8), 0, 1)
    alpha = (.95 * np.exp(-5 * t) + .05) * (1 - t) ** 1.5
    pixels = np.full((h, w, 4), 255, np.uint8)
    pixels[..., 3] = np.round(alpha * 255)
    return Image.fromarray(pixels, "RGBA")


def png(image):
    out = io.BytesIO()
    image.save(out, "PNG")
    out.seek(0)
    return out


def hilt_picture(m2, sk, texture, size):
    """The pack's own hilt seen from the side, one flat shaded polygon per triangle: (picture, pixels per yard)."""
    v = np.array([struct.unpack_from("<3f8B3f4f", m2, 1489 + 48 * i) for i in range(VERTS)])
    nv, ov, ni, oi = struct.unpack_from("<4I", sk, 4)
    tri = np.frombuffer(sk, "<u2", nv, ov)[np.frombuffer(sk, "<u2", 12756, oi).reshape(-1, 3)]
    rgb = np.asarray(texture.convert("RGB").resize((512, 512), Image.Resampling.BOX), float)
    scale = size / 1.95
    picture = Image.new("RGBA", (size, size))
    draw = ImageDraw.Draw(picture)
    for t in tri[np.argsort(v[tri][:, :, 1].mean(1))]:
        p, uv = v[t][:, :3], v[t][:, 14:16].mean(0) % 1
        light = .75 + .75 * abs(v[t][:, 11:14].mean(0) @ (0, .6, .8))
        fill = tuple(int(min(255, c * light + 12)) for c in rgb[int(uv[1] * 511), int(uv[0] * 511)])
        draw.polygon([((x + .32) * scale, size / 2 - z * scale * 1.7) for x, _, z in p], fill=fill)
    return picture, scale


def icon(hilt, scale, core, glow):
    size = hilt.width
    x = np.arange(size)[None, :] / scale - .32
    y = (np.arange(size)[:, None] - size / 2) / scale / 1.7
    away = np.hypot(np.maximum(np.maximum(.2 - x, x - X1), 0), y)
    along = np.clip((np.arange(size) / scale - .52) / (X1 - .2), 0, 1) * (len(glow) - 1)
    ramp = lambda keys: np.stack([np.interp(along, range(len(keys)), [k[c] for k in keys]) for c in range(3)], -1)[None]  # noqa: E731
    halo = np.exp(-np.maximum(away - RADIUS, 0) / .045)[..., None]
    image = np.full((size, size, 3), (.05, .05, .08)) + ramp(glow) * halo * .95
    edge = np.clip((RADIUS * 1.5 - away) * scale, 0, 1)[..., None]
    image = np.clip(image * (1 - edge) + ramp(core) * edge, 0, 1)
    out = Image.fromarray((image * 255).astype(np.uint8), "RGB")
    out.paste(hilt, (0, 0), hilt)
    return out.rotate(45, Image.Resampling.BICUBIC, fillcolor=(13, 13, 20)).resize((64, 64), Image.Resampling.LANCZOS)


def sql(rows):
    ids = ",".join(str(r["id"]) for r in rows)
    looks_ = ",\n".join(f"({r['id']}, '{r['model']}', '{r['icon']}')" for r in rows)
    out = [f"-- Lightsabers: heirloom one-hand swords with the stats of the Battleworn Thrash Blade ({TEMPLATE}).",
           "-- Written by wowdecomp Tools/Lightsabers/build.py.", f"DELETE FROM `item_template` WHERE `entry` IN ({ids});",
           "DROP TEMPORARY TABLE IF EXISTS `saber`;",
           f"CREATE TEMPORARY TABLE `saber` AS SELECT * FROM `item_template` WHERE `entry` = {TEMPLATE};"]
    for r in rows:
        out += [f"UPDATE `saber` SET `entry` = {r['id']}, `displayid` = {r['id']}, `name` = {stage.quote(r['name'])}, "
                f"`description` = {stage.quote(r['text'])};", "INSERT INTO `item_template` SELECT * FROM `saber`;"]
    out += ["DROP TEMPORARY TABLE `saber`;", "", f"DELETE FROM `item_dbc` WHERE `ID` IN ({ids});", "INSERT INTO `item_dbc`",
            "(`ID`, `ClassID`, `SubclassID`, `Sound_Override_Subclassid`, `Material`, `DisplayInfoID`, `InventoryType`, `SheatheType`)",
            "SELECT `entry`, `class`, `subclass`, `SoundOverrideSubclass`, `Material`, `displayid`, `InventoryType`, `sheath`",
            f"FROM `item_template` WHERE `entry` IN ({ids});", "", f"DELETE FROM `itemdisplayinfo_dbc` WHERE `ID` IN ({ids});",
            "INSERT INTO `itemdisplayinfo_dbc` (`ID`, `ModelName_1`, `InventoryIcon_1`) VALUES", looks_ + ";"]
    undo = [f"DELETE FROM `{t}` WHERE `{c}` IN ({ids});" for t, c in (("item_template", "entry"), ("item_dbc", "ID"), ("itemdisplayinfo_dbc", "ID"))]
    return "\n".join(out) + "\n", "\n".join(undo) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--client", type=Path, default=Path("G:/3.3.5a - Dev"))
    args = parser.parse_args()
    m2, sk = (args.source / "Saber.m2").read_bytes(), (args.source / "Saber00.skin").read_bytes()
    texture = Image.open(args.source / "SaberHilt.blp")
    args.out.mkdir(parents=True)

    files = {WEAPONS + "esteria_saber_core.blp": blp_bytes(png(Image.new("RGBA", (8, 8), "white"))),
             WEAPONS + "esteria_saber_hilt.blp": (args.source / "SaberHilt.blp").read_bytes(),
             WEAPONS + "esteria_saber_glow.blp": blp_bytes(png(glow_texture()))}
    hilt, scale = hilt_picture(m2, sk, texture, 512)
    new_skin, rows = skin(sk), []
    sheet = Image.new("RGB", (10 * 72, (len(SABERS) + 9) // 10 * 72), (40, 40, 40))
    for i, saber in enumerate(SABERS):
        core, glow, loop = looks(saber)
        row = {"id": FIRST + i, "name": saber[1], "text": saber[2], "model": f"esteria_saber_{saber[0]}.mdx", "icon": f"INV_Esteria_Saber_{saber[0]}"}
        rows.append(row)
        files[WEAPONS + row["model"][:-4] + ".m2"] = model(m2, core, glow, loop)
        files[WEAPONS + row["model"][:-4] + "00.skin"] = new_skin
        picture = icon(hilt, scale, core, glow)
        files["Interface\\Icons\\" + row["icon"] + ".blp"] = blp_bytes(png(picture))
        sheet.paste(picture, (i % 10 * 72 + 4, i // 10 * 72 + 4))
    assert len({r["model"] for r in rows}) == len({r["name"] for r in rows}) == len(rows)
    sheet.save(args.out / "icons.png")

    # Client rows go on top of the registry the client uses now.
    config = (args.client / "Data/Retail/RetailCasc.ini").read_text()
    tables = next(line[7:] for line in config.splitlines() if line.startswith("tables="))
    base = args.client / "Data/Retail" / tables
    items = [[r["id"], 2, 7, 0xFFFFFFFF, 1, r["id"], 13, 3] for r in rows]
    text = {(i, column): r[key] for i, r in enumerate(rows) for column, key in ((1, "model"), (5, "icon"))}
    additions = {"Item": stage.native.make_wdbc(8, items),
                 "ItemDisplayInfo": stage.native.make_wdbc(25, [[r["id"]] + [0] * 24 for r in rows], text)}
    name = "Registries/lightsabers-" + hashlib.sha256(b"".join(additions.values()) + tables.encode()).hexdigest()[:12]
    registry = args.out / "client/Data/Retail" / name
    shutil.copytree(base, registry)
    for table, data in additions.items():
        path = registry / (table.lower() + ".dbc")
        path.write_bytes(stage.merge_registry(path.read_bytes(), data, {"Item": 8, "ItemDisplayInfo": 25}[table], stage.STRING_FIELDS[table]))
    (args.out / "client/Data/Retail/RetailCasc.ini").write_text(config.replace(tables, name))

    archive = args.out / "client/Data" / ARCHIVE
    lib.storm().create_archive(archive, files, compress=True)
    handle = lib.open_ro(archive)
    try:
        assert all(lib.storm().read(handle, n) == payload for n, payload in files.items())
    finally:
        lib.storm().dll.SFileCloseArchive(handle)
    for path, content in zip(("world.sql", "rollback.sql"), sql(rows)):
        (args.out / path).write_text(content, encoding="utf-8", newline="\n")
    print(f"{len(rows)} lightsabers, items {rows[0]['id']}-{rows[-1]['id']}, on top of {tables}, archive {archive.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()
