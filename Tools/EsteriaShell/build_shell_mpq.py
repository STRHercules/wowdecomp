"""Builds Patch-ZzzzzzzzzzzEsteriaShell.MPQ: the Esteria additions to the DragonUI micro strip, the Everlook radio
add-on, the transmog window and the character swap wheel with its sky and the Paths of Fate Codex, as one archive that sorts after every other
patch.

  python build_shell_mpq.py --client "G:\\3.3.5a - Dev" --out <archive path>

DragonUI is read out of the client's own DragonUI archive and patched by exact string replacement (each replacement
must match the expected number of times, so a DragonUI update fails loudly instead of half-applying).
"""
import argparse
import glob
import io
import os
import pathlib
import re
import sys

from PIL import Image, ImageDraw, ImageFilter

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "Tools" / "VulkanShaders" / "bls"))
sys.path.insert(0, r"R:\Users\Zach\Documents\GitHub\EsteriaWoW\tools")
import mpq_extract  # noqa: E402
import cars_mount_pack  # noqa: E402

B = chr(92)
DUI = "Interface" + B + "AddOns" + B + "DragonUI" + B
STORM_DLL = REPO / "Tools" / "MountStudio" / "runtime" / "backend" / "StormLib.dll"

# (file, old, new, expected matches)
PATCHES = {
    # the journal's info pane tells Addons/EsteriaMountCustomize which mount is shown (its Customize button)
    "modules" + B + "collections" + B + "journal.lua": [
        ("local function updateInfo()\n    local entry = selectedEntry()\n",
         "local function updateInfo()\n    local entry = selectedEntry()\n"
         "    if EsteriaMountCustomize_UpdateJournal then EsteriaMountCustomize_UpdateJournal(isMount() and entry or nil, model) end\n", 1),
    ],
    "modules" + B + "modules.xml": [
        ('<Script file="micromenu.lua"/>', '<Script file="esteria_microbuttons.lua"/>\n    <Script file="micromenu.lua"/>', 1),
    ],
    "modules" + B + "micromenu.lua": [
        # the strip: Esteria's five buttons sit after Collections (Transmog lives in the Collections window, the
        # Manastorm in the Adventure Finder behind the Dungeon Finder button)
        ('MicroButtonFor("MainMenu"), (MicroButtonFor("Help")),',
         'MicroButtonFor("Cosmetics"), MicroButtonFor("Flight"), MicroButtonFor("Fate"), MicroButtonFor("Legacy"), MicroButtonFor("Radio"), MicroButtonFor("Neighborhood"),\n    MicroButtonFor("Ship"), MicroButtonFor("Battlemon"),\n    MicroButtonFor("MainMenu"), (MicroButtonFor("Help")),', 1),
        ('-- The strip\'s default anchor allows for an eleventh button, which Pets & Mounts now supplies.',
         'for i = #MICRO_BUTTONS, 1, -1 do\n'
         '    if MICRO_BUTTONS[i] == _G.CollectionsMicroButton then table.remove(MICRO_BUTTONS, i) end\n'
         'end\n\n'
         '-- The strip\'s default anchor allows for an eleventh button, which Pets & Mounts now supplies.', 1),
        # seven more buttons of 26 px each: the strip starts further left
        ("-180", "-414", 3),
        # one row, however many buttons the profile's saved column count allows
        ("local columns = math.floor(tonumber(config.columns) or 12)", "local columns = math.floor(math.max(tonumber(config.columns) or 12, 19))", 1),
        # atlas rows for the new sheets
        ("-- The fifth field names the file: DragonUI's colour sheet predates the professions icon.",
         '''for _, spec in pairs(addon.EsteriaMicro or {}) do
    for i, state in ipairs({ "Up", "Mouseover", "Down", "Disabled" }) do
        MicromenuAtlas["UI-HUD-MicroMenu-" .. spec.atlas .. "-" .. state] = { (i - 1) * 0.25, i * 0.25, 0, 0.640625, spec.sheet }
    end
end
-- The fifth field names the file: DragonUI's colour sheet predates the professions icon.''', 1),
        ("    return buttonMap[buttonName]\nend",
         '''    local esteria = addon.EsteriaMicro and addon.EsteriaMicro[buttonName]
    return buttonMap[buttonName] or (esteria and "UI-HUD-MicroMenu-" .. esteria.atlas)
end''', 1),
        # Esteria's art is colour only: the client's grayscale atlas has no rows for it
        ("local shouldUseGrayscale = useGrayscale or (not isPVPButton and not upCoords and not isCharacterButton)",
         "local shouldUseGrayscale = not (addon.EsteriaMicro and addon.EsteriaMicro[name])\n                and (useGrayscale or (not isPVPButton and not upCoords and not isCharacterButton))", 1),
    ],
    "modules" + B + "talents" + B + "entry_points.lua": [
        # Character Advancement replaces the talent window; esteria_microbuttons.lua owns the Talents button
        ('if TM.applied or not IsLoggedIn() or not addon:IsModuleEnabled("talents") then return end',
         "if true then return end -- Esteria: the DragonUI talent window is off, Character Advancement replaces it", 1),
    ],
}


def patched_dragonui(client):
    archive = glob.glob(os.path.join(client, "Data", "*DragonUI.MPQ"))[0]
    mpq = mpq_extract.MPQ(archive)
    out = {}
    for name, edits in PATCHES.items():
        text = mpq.read_file(DUI + name)[0].decode("utf-8")
        for old, new, count in edits:
            if text.count(old) != count:
                raise SystemExit(f"{name}: expected {count} match(es) of {old[:60]!r}, found {text.count(old)}")
            text = text.replace(old, new)
        out[DUI + name] = text.encode("utf-8")
    return out


def patched_unit_popup(client):
    """The portrait menu hides Inspect and Compare Achievements for anyone attackable. UnitCanCooperate is true for
    every player outside a match (CGUnit_C::CanSocialize), so asking it too keeps them for players of any faction.

    Our menu entries go in here too. An addon that writes to UnitPopupMenus taints every entry shown after it, and the
    game then blocks Set Focus. Battlemon handles the clicks; Notoriety (EsteriaWanted) replaces the PvP submenu.
    Duel opens a submenu too: this file still starts the Friendly one, EsteriaWanted/Duels.lua offers the others."""
    name = "Interface" + B + "FrameXML" + B + "UnitPopup.lua"
    text = mpq_extract.MPQ(os.path.join(client, "Data", "enUS", "patch-enUS-3.MPQ")).read_file(name)[0].decode("utf-8")
    old = 'if ( not dropdownMenu.unit or UnitCanAttack("player", dropdownMenu.unit) ) then'
    if text.count(old) != 1:
        raise SystemExit(f"UnitPopup.lua: expected 1 match of the inspect rule, found {text.count(old)}")
    new = 'if ( not dropdownMenu.unit or (canCoop == 0 and UnitCanAttack("player", dropdownMenu.unit)) ) then'
    text = text.replace(old, new)
    for menu, entry in (("PLAYER", "BATTLEMON"), ("PARTY", "BATTLEMON"), ("RAID_PLAYER", "BATTLEMON"),
                        ("FRIEND", "BATTLEMON"), ("TARGET", "BATTLEMON"), ("SELF", "BATTLEMON_SELF")):
        text, count = re.subn(rf'(UnitPopupMenus\["{menu}"\] = \{{.*)"CANCEL" \}};', rf'\1"{entry}", "CANCEL" }};', text)
        if count != 1:
            raise SystemExit(f"UnitPopup.lua: expected 1 {menu} menu, found {count}")
    for old, new in (('"SET_FOCUS", "PVP_FLAG", ', '"SET_FOCUS", '),
                     ("UnitPopupMenus = { };", BATTLEMON_MENU + DUEL_MENU),
                     ('UnitPopupButtons["DUEL"] = { text = DUEL, dist = 3, space = 1 };',
                      'UnitPopupButtons["DUEL"] = { text = DUEL, dist = 3, space = 1, nested = 1 };'),
                     ('elseif ( button == "DUEL" ) then', 'elseif ( button == "DUEL_FRIENDLY" ) then')):
        if text.count(old) != 1:
            raise SystemExit(f"UnitPopup.lua: expected 1 match of {old!r}, found {text.count(old)}")
        text = text.replace(old, new)
    return {name: text.encode("utf-8")}


BATTLEMON_MENU = """UnitPopupButtons["BATTLEMON"] = { text = "Battlemon", dist = 0, nested = 1 };
UnitPopupButtons["BATTLEMON_SELF"] = { text = "Battlemon", dist = 0, nested = 1 };
UnitPopupButtons["BATTLEMON_CARD"] = { text = "Trainer Card", dist = 0 };
UnitPopupButtons["BATTLEMON_TRADE"] = { text = "Trade", dist = 0 };
UnitPopupButtons["BATTLEMON_BATTLE"] = { text = "Battle", dist = 0 };
UnitPopupMenus = { };
UnitPopupMenus["BATTLEMON"] = { "BATTLEMON_CARD", "BATTLEMON_TRADE", "BATTLEMON_BATTLE" };
UnitPopupMenus["BATTLEMON_SELF"] = { "BATTLEMON_CARD" };"""

DUEL_MENU = """
UnitPopupButtons["DUEL_FRIENDLY"] = { text = "Friendly Duel", dist = 3 };
UnitPopupButtons["DUEL_GOLD"] = { text = "|cffffd100Gold Duel|r", dist = 3 };
UnitPopupButtons["DUEL_BLOOD"] = { text = "|cffc41f1fBlood Duel|r", dist = 3 };
UnitPopupMenus["DUEL"] = { "DUEL_FRIENDLY", "DUEL_GOLD", "DUEL_BLOOD" };"""


def sheet(draw_icon):
    """Four 64x82 cells (up, mouseover, down, disabled) on a 256x128 sheet, drawn at 4x and reduced."""
    S = 4
    big = Image.new("RGBA", (256 * S, 128 * S), (0, 0, 0, 0))
    for i, (tint, dx, glow) in enumerate([((235, 200, 110), 0, 0), ((255, 235, 160), 0, 1), ((190, 150, 70), 1, 0), ((120, 120, 120), 0, 0)]):
        cell = Image.new("RGBA", (64 * S, 82 * S), (0, 0, 0, 0))
        if glow:
            halo = Image.new("RGBA", cell.size, (0, 0, 0, 0))
            draw_icon(ImageDraw.Draw(halo), S, (255, 230, 150))
            cell = Image.alpha_composite(cell, halo.filter(ImageFilter.GaussianBlur(5 * S)))
        draw_icon(ImageDraw.Draw(cell), S, tint)
        big.alpha_composite(cell, (i * 64 * S + dx * S, dx * S))
    return big.resize((256, 128), Image.LANCZOS)


def tunic(d, S, c):
    # a chest piece with a sparkle: the transmog mark
    cx, cy = 32 * S, 41 * S
    pts = [(-17, -14), (-8, -17), (-4, -12), (4, -12), (8, -17), (17, -14), (21, -2), (13, 1), (11, 18), (-11, 18), (-13, 1), (-21, -2)]
    d.polygon([(cx + x * S, cy + y * S) for x, y in pts], fill=c + (255,), outline=(60, 40, 10, 255))
    d.line([(cx, cy - 12 * S), (cx, cy + 18 * S)], fill=(60, 40, 10, 200), width=S)
    sx, sy, r = cx + 15 * S, cy - 17 * S, 7 * S
    d.polygon([(sx, sy - r), (sx + r // 3, sy - r // 3), (sx + r, sy), (sx + r // 3, sy + r // 3), (sx, sy + r), (sx - r // 3, sy + r // 3), (sx - r, sy), (sx - r // 3, sy - r // 3)], fill=(255, 255, 255, 255))


def wing(d, S, c):
    import math
    ox, oy = 32 * S - 14 * S, 41 * S + 16 * S
    for k, (ang, length) in enumerate([(-82, 32), (-66, 36), (-50, 37), (-34, 35), (-18, 30), (-4, 23)]):
        a, w = math.radians(ang), math.radians(ang + 90)
        tip = (ox + math.cos(a) * length * S, oy + math.sin(a) * length * S)
        mid = (ox + math.cos(a) * length * 0.55 * S, oy + math.sin(a) * length * 0.55 * S)
        wx, wy = math.cos(w) * 4.5 * S, math.sin(w) * 4.5 * S
        d.polygon([(ox, oy), (mid[0] + wx, mid[1] + wy), tip, (mid[0] - wx, mid[1] - wy)], fill=c + (255,), outline=(60, 40, 10, 255))
    d.ellipse([ox - 5 * S, oy - 5 * S, ox + 5 * S, oy + 5 * S], fill=c + (255,), outline=(60, 40, 10, 255))


def speed(d, S, c):
    # a swept wing racing forward with speed streaks behind it: the speedflying talents mark
    cx, cy = 36 * S, 41 * S
    ink = (60, 40, 10, 255)
    for dy, x0, x1 in ((-10, -27, -11), (-1, -30, -8), (8, -25, -10)):
        d.rounded_rectangle([cx + x0 * S, cy + (dy - 1.6) * S, cx + x1 * S, cy + (dy + 1.6) * S], radius=2 * S,
                            fill=c + (255,), outline=ink)
    feathers = [((-6, -4), (16, -22), (10, -6)), ((-6, -1), (20, -12), (12, 0)), ((-6, 2), (22, -1), (12, 5)),
                ((-6, 5), (18, 10), (8, 9))]
    for base, tip, back in feathers:
        d.polygon([(cx + base[0] * S, cy + base[1] * S), (cx + tip[0] * S, cy + tip[1] * S),
                   (cx + back[0] * S, cy + back[1] * S)], fill=c + (255,), outline=ink)
    d.ellipse([cx - 9 * S, cy - 5 * S, cx - 1 * S, cy + 7 * S], fill=c + (255,), outline=ink)

def compass(d, S, c):
    # a four-pointed star in a ring: the Paths of Fate mark
    cx, cy = 32 * S, 41 * S
    d.ellipse([cx - 19 * S, cy - 19 * S, cx + 19 * S, cy + 19 * S], outline=c + (255,), width=3 * S)
    for dx, dy in ((0, -1), (1, 0), (0, 1), (-1, 0)):
        tip = (cx + dx * 24 * S, cy + dy * 24 * S)
        side = (-dy * 6 * S, dx * 6 * S)
        d.polygon([tip, (cx + side[0], cy + side[1]), (cx, cy), (cx - side[0], cy - side[1])],
                  fill=c + (255,), outline=(60, 40, 10, 255))
    d.ellipse([cx - 4 * S, cy - 4 * S, cx + 4 * S, cy + 4 * S], fill=(255, 255, 255, 255))


def paw_at(d, cx, cy, u, c):
    # a beast's paw print: the Incarnations mark, about 42 u wide
    edge = (60, 40, 10, 255)
    w = max(1, round(u))
    d.ellipse([cx - 13 * u, cy - 6 * u, cx + 13 * u, cy + 15 * u], fill=c + (255,), outline=edge, width=w)
    for x, y, r in ((-15, -12, 5.5), (-6, -21, 6), (6, -21, 6), (15, -12, 5.5)):
        d.ellipse([cx + (x - r) * u, cy + (y - r) * u, cx + (x + r) * u, cy + (y + r) * u], fill=c + (255,), outline=edge, width=w)


def paw(d, S, c):
    paw_at(d, 32 * S, 45 * S, S, c)


def crystal(d, S, c):
    # a tall crystal shard with sparks: the Manastorm mark
    edge = (60, 40, 10, 255)
    cx, cy = 32 * S, 41 * S
    shard = [(cx, cy - 25 * S), (cx + 10 * S, cy - 8 * S), (cx + 7 * S, cy + 20 * S), (cx, cy + 25 * S),
             (cx - 7 * S, cy + 20 * S), (cx - 10 * S, cy - 8 * S)]
    d.polygon(shard, fill=c + (255,), outline=edge)
    d.line([(cx, cy - 25 * S), (cx - 2 * S, cy + 25 * S)], fill=edge, width=S)
    d.line([(cx - 10 * S, cy - 8 * S), (cx + 10 * S, cy - 8 * S)], fill=edge, width=S)
    for sx, sy, r in ((-17, -14, 4), (16, 4, 3), (-14, 14, 3)):
        x, y, r = cx + sx * S, cy + sy * S, r * S
        d.polygon([(x, y - r), (x + r // 3, y), (x, y + r), (x - r // 3, y)], fill=(255, 255, 255, 255))
        d.polygon([(x - r, y), (x, y - r // 3), (x + r, y), (x, y + r // 3)], fill=(255, 255, 255, 255))


def legacy(d, S, c):
    # a diamond holding a four-pointed star over three lineage dots: the Legacy mark (the window's root node)
    edge = (60, 40, 10, 255)
    cx, cy = 32 * S, 37 * S
    r = 20 * S
    d.polygon([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], outline=c + (255,), width=3 * S)
    for dx, dy in ((0, -1), (1, 0), (0, 1), (-1, 0)):
        tip = (cx + dx * 13 * S, cy + dy * 13 * S)
        side = (-dy * 4 * S, dx * 4 * S)
        d.polygon([tip, (cx + side[0], cy + side[1]), (cx, cy), (cx - side[0], cy - side[1])], fill=c + (255,), outline=edge)
    d.ellipse([cx - 3 * S, cy - 3 * S, cx + 3 * S, cy + 3 * S], fill=(255, 255, 255, 255))
    for dx in (-9, 0, 9):
        x, y = cx + dx * S, cy + 27 * S
        d.ellipse([x - 3 * S, y - 3 * S, x + 3 * S, y + 3 * S], fill=c + (255,), outline=edge)


def house_at(d, cx, cy, u, c):
    # a gabled house with a door: the Neighborhood mark, about 44 u wide
    edge = (60, 40, 10, 255)
    d.polygon([(cx - 22 * u, cy - 2 * u), (cx, cy - 22 * u), (cx + 22 * u, cy - 2 * u)], fill=c + (255,), outline=edge)
    d.rectangle([cx - 15 * u, cy - 2 * u, cx + 15 * u, cy + 20 * u], fill=c + (255,), outline=edge)
    d.rectangle([cx - 5 * u, cy + 6 * u, cx + 5 * u, cy + 20 * u], fill=edge)


def house(d, S, c):
    house_at(d, 32 * S, 41 * S, S, c)


def ship(d, S, c):
    # Pennant, mast, sails, hull and wake in the same four states as the strip.
    for points in ([(30,14),(46,18),(30,22)], [(30,17),(33,17),(33,51),(30,51)],
                   [(27,24),(27,48),(8,48)], [(36,24),(54,47),(36,47)],
                   [(7,52),(57,52),(48,62),(16,62)]):
        d.polygon([(x*S,y*S) for x,y in points], fill=c)
    d.line([(x*S,y*S) for x,y in [(12,68),(22,65),(32,68),(42,65),(52,68)]], fill=c, width=2*S)


def pokeball(d, S, c):
    # a Poke Ball: the Battlemon mark (top half in the state tint, a dark band, a white button)
    edge = (60, 40, 10, 255)
    cx, cy, r = 32 * S, 41 * S, 21 * S
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(245, 242, 232, 255), outline=edge, width=2 * S)
    d.pieslice([cx - r, cy - r, cx + r, cy + r], 180, 360, fill=c + (255,), outline=edge, width=2 * S)
    d.rectangle([cx - r, cy - 2.5 * S, cx + r, cy + 2.5 * S], fill=edge)
    d.ellipse([cx - 8 * S, cy - 8 * S, cx + 8 * S, cy + 8 * S], fill=edge)
    d.ellipse([cx - 5 * S, cy - 5 * S, cx + 5 * S, cy + 5 * S], fill=(255, 255, 255, 255))
    d.ellipse([cx - 13 * S, cy - 15 * S, cx - 7 * S, cy - 9 * S], fill=(255, 255, 255, 170))


def stock_micro(tint, dx=0, mark=None):
    """One state of the stock micro bar's button: a 32x64 texture with the frame in its lower part, as Blizzard's are."""
    S = 4
    big = Image.new("RGBA", (32 * S, 64 * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([(3 + dx) * S, (24 + dx) * S, (28 + dx) * S, (60 + dx) * S], radius=3 * S, fill=(42, 26, 18, 255), outline=tint + (255,), width=S)
    (mark or house_at)(d, (16 + dx) * S, (43 + dx) * S, S * 0.45, tint)
    return big.resize((32, 64), Image.LANCZOS)


def cloud_noise(width, height, seed, octaves=6):
    """Fractal value noise in [0, 1], height x width."""
    import numpy as np
    rng = np.random.default_rng(seed)
    noise = np.zeros((height, width))
    for octave in range(octaves):
        cells = 4 * 2 ** octave
        grid = Image.fromarray((rng.random((cells * height // width + 2, cells + 1)) * 255).astype(np.uint8))
        noise += np.asarray(grid.resize((width, height), Image.BICUBIC), dtype=float) / 255 / 2 ** octave
    noise -= noise.min()
    return noise / noise.max()


def swap_sky(width=2048, height=512):
    """The character swap's sky (client cover and in-world curtain), as two layers each shown half its width wide:
    a blue gradient under soft clouds, and nearer wisps with alpha that drift faster in front of it."""
    import numpy as np
    y = np.linspace(0.0, 1.0, height)[:, None]
    noise = cloud_noise(width, height, 12340)
    # denser clouds lower down, as if looking out across the cloud tops
    cover = np.clip((noise - 0.62 + 0.35 * y) * 3.0, 0.0, 1.0)
    top, horizon = np.array([58, 112, 178]), np.array([170, 205, 235])
    sky = top + (horizon - top) * y[..., None]
    cloud = np.array([246, 248, 252]) - 40 * (1 - noise[..., None])
    back = sky * (1 - cover[..., None]) + cloud * cover[..., None]
    back = Image.fromarray(back.clip(0, 255).astype(np.uint8), "RGB").filter(ImageFilter.GaussianBlur(1.5))

    wisps = cloud_noise(width, height, 33580, octaves=5)
    alpha = np.clip((wisps - 0.55) * 2.2, 0.0, 1.0) * 0.85 * (0.4 + 0.6 * y)
    shade = (235 + 20 * wisps).clip(0, 255)
    front = np.dstack([shade, shade, shade + 4, alpha * 255]).clip(0, 255).astype(np.uint8)
    front = Image.fromarray(front, "RGBA").filter(ImageFilter.GaussianBlur(2.0))
    return back, front


def tga(img):
    buf = io.BytesIO()
    img.save(buf, "TGA")
    return buf.getvalue()


def tree(root, prefix):
    """Every file under root as {archive name: bytes}."""
    out = {}
    for path in root.rglob("*"):
        if path.is_file():
            out[prefix + str(path.relative_to(root)).replace("/", B).replace(os.sep, B)] = path.read_bytes()
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--client", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    entries = patched_dragonui(args.client)
    entries.update(patched_unit_popup(args.client))
    entries[DUI + "modules" + B + "esteria_microbuttons.lua"] = (REPO / "Addons" / "EsteriaShell" / "esteria_microbuttons.lua").read_bytes()
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-transmog.tga"] = tga(sheet(tunic))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-ship.tga"] = tga(sheet(ship))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-flight.tga"] = tga(sheet(wing))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-speed.tga"] = tga(sheet(speed))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-fate.tga"] = tga(sheet(compass))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-neighborhood.tga"] = tga(sheet(house))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-legacy.tga"] = tga(sheet(legacy))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-incarnation.tga"] = tga(sheet(paw))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-manastorm.tga"] = tga(sheet(crystal))
    entries[DUI + "Textures" + B + "Micromenu" + B + "esteria-battlemon.tga"] = tga(sheet(pokeball))
    # the stock micro bar's Incarnations button (Addons/EsteriaIncarnations), for when DragonUI is off
    for state, tint, dx in (("Up", (235, 200, 110), 0), ("Down", (190, 150, 70), 1), ("Disabled", (120, 120, 120), 0)):
        entries["Interface" + B + "Esteria" + B + "IncarnationMicro-" + state + ".tga"] = tga(stock_micro(tint, dx, paw_at))
    # the stock micro bar's Neighborhood button (Addons/EsteriaHousing/Neighborhood.lua), for when DragonUI is off
    for state, tint, dx in (("Up", (235, 200, 110), 0), ("Down", (190, 150, 70), 1), ("Disabled", (120, 120, 120), 0)):
        entries["Interface" + B + "Esteria" + B + "NeighborhoodMicro-" + state + ".tga"] = tga(stock_micro(tint, dx))
    back, front = swap_sky()
    entries["Interface" + B + "Esteria" + B + "SwapSkyBack.tga"] = tga(back)
    entries["Interface" + B + "Esteria" + B + "SwapSkyFront.tga"] = tga(front)
    for addon in ("EverlookBroadcasting", "Manastorm_Transmog", "EsteriaSwap", "EsteriaPerks", "EsteriaWanted"):
        entries.update(tree(REPO / "Addons" / addon, "Interface" + B + "AddOns" + B + addon + B))
    # The Codex draws with the character creator's style kit: one file, shipped in both places.
    entries["Interface" + B + "AddOns" + B + "EsteriaPerks" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    # So does its trait picker and the generated trait catalog (Tools/FateTraits/generate.py).
    for shared in ("fate_traits.lua", "fate_picker.lua"):
        entries["Interface" + B + "AddOns" + B + "EsteriaPerks" + B + shared] = (
            REPO / "Tools" / "RetailAssets" / "glue" / shared).read_bytes()
    entries.update(tree(REPO / "Addons" / "EsteriaMountCustomize", "Interface" + B + "AddOns" + B + "EsteriaMountCustomize" + B))
    entries["Interface" + B + "AddOns" + B + "EsteriaMountCustomize" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    entries.update(tree(REPO / "Addons" / "EsteriaToolChest", "Interface" + B + "AddOns" + B + "EsteriaToolChest" + B))
    # The Manastorm window (Extensions/Manastorm; its data comes from Tools/ManastormPort/manastorm_client.py)
    entries.update(tree(REPO / "Addons" / "EsteriaManastorm", "Interface" + B + "AddOns" + B + "EsteriaManastorm" + B))
    # The Legacy talent trees (EsteriaWoW mod-esteria-legacy), opened by the Legacy micro button or /legacy
    entries.update(tree(REPO / "Addons" / "EsteriaLegacy", "Interface" + B + "AddOns" + B + "EsteriaLegacy" + B))
    entries.pop("Interface" + B + "AddOns" + B + "EsteriaLegacy" + B + "test_legacy.py", None)
    entries["Interface" + B + "AddOns" + B + "EsteriaLegacy" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    # The Adventure Finder (Dungeon Finder + Manastorm tabs), opened by the Dungeon Finder micro button
    entries.update(tree(REPO / "Addons" / "EsteriaFinder", "Interface" + B + "AddOns" + B + "EsteriaFinder" + B))
    entries["Interface" + B + "AddOns" + B + "EsteriaFinder" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    entries["Interface" + B + "AddOns" + B + "EsteriaManastorm" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    entries["Interface" + B + "AddOns" + B + "EsteriaToolChest" + B + "esteria_style.lua"] = (
        REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
    # The swap wheel's art (EasyController, MIT: easycontroller/README.md)
    for png in (REPO / "Tools" / "EsteriaShell" / "easycontroller").glob("*.png"):
        name = "Interface" + B + "AddOns" + B + "EsteriaSwap" + B + "Textures" + B + png.stem + ".tga"
        entries[name] = tga(Image.open(png).convert("RGBA"))

    out = pathlib.Path(args.out)
    if out.exists():
        out.unlink()
    cars_mount_pack.Storm(STORM_DLL).create_archive(out, entries)
    print(f"{out}: {len(entries)} files, {out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
