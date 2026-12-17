"""The Legacy window (Addons/EsteriaLegacy) and its button on the DragonUI micro strip, as an overlay over whatever
the client runs now: the same approach as package_battlemon_micro.py.

Reads the winning DragonUI micromenu.lua from the installed client (today the Battlemon overlay's), adds
MicroButtonFor("Legacy") after Paths of Fate and starts the strip 26 px further left, and packs it with
Addons/EsteriaShell/esteria_microbuttons.lua, the Legacy sheet and the EsteriaLegacy add-on into
Patch-ZzzzzzzzzzzzzzzLegacy.MPQ, which sorts above Patch-ZzzzzzzzzzzzzzBattlemonMicro.MPQ.

build_shell_mpq.py carries the same button and add-on, so a rebuilt shell keeps them; repackage this overlay after
anything else replaces micromenu.lua. Rollback: with the client closed, delete the archive from the client's Data folder.

  python package_legacy_micro.py [--client "G:\\3.3.5a - Dev"] [--install]
"""
import argparse
import json
from datetime import datetime
from pathlib import Path

import package_battlemon_micro as pbm
from package_battlemon_micro import B, MODULES, REPO, shell, stage

ARCHIVE = "Patch-ZzzzzzzzzzzzzzzLegacy.MPQ"
SHEET = "Interface" + B + "AddOns" + B + "DragonUI" + B + "Textures" + B + "Micromenu" + B + "esteria-legacy.tga"
ADDON = "Interface" + B + "AddOns" + B + "EsteriaLegacy" + B


def patch_micromenu(text):
    """The Legacy button after Paths of Fate, and the strip's start one 26 px button further left."""
    if 'MicroButtonFor("Legacy")' not in text:
        old = 'MicroButtonFor("Fate"),'
        assert text.count(old) == 1, "micromenu.lua: the Fate button is not in the strip list once"
        text = text.replace(old, old + ' MicroButtonFor("Legacy"),')
    if 'MicroButtonFor("Ship")' in text:
        assert text.count("-414") == 3 and "or 12, 19)" in text
        return text
    if "-388" not in text:
        assert text.count("-362") == 3, "micromenu.lua: expected the strip offset -362 three times"
        text = text.replace("-362", "-388")
    old = "math.max(tonumber(config.columns) or 12, 17)"
    if old in text:
        assert text.count(old) == 1
        text = text.replace(old, "math.max(tonumber(config.columns) or 12, 18)")
    assert "math.max(tonumber(config.columns) or 12, 18)" in text, "micromenu.lua: the column floor was not found"
    return text.replace('MicroButtonFor("Battlemon"),', 'MicroButtonFor("Ship"), MicroButtonFor("Battlemon"),').replace(
        "-388", "-414").replace("or 12, 18)", "or 12, 19)")


def package(client, out):
    # reuse the Battlemon packager's whole flow, swapping in this overlay's archive, patch, sheet and extra files
    pbm.ARCHIVE, pbm.SHEET, pbm.patch_micromenu = ARCHIVE, SHEET, patch_micromenu
    real_sheet = shell.sheet
    shell.sheet = lambda draw: real_sheet(shell.legacy if draw is shell.pokeball else draw)
    real_create = stage.mc.ed.storm().__class__.create_archive

    def create_with_addon(self, archive, entries):
        entries[SHEET.replace("esteria-legacy", "esteria-ship")] = shell.tga(real_sheet(shell.ship))
        for name in ("EsteriaLegacy.toc", "EsteriaLegacy.lua"):
            entries[ADDON + name] = (REPO / "Addons" / "EsteriaLegacy" / name).read_bytes()
        entries[ADDON + "esteria_style.lua"] = (REPO / "Tools" / "RetailAssets" / "glue" / "esteria_style.lua").read_bytes()
        return real_create(self, archive, entries)
    stage.mc.ed.storm().__class__.create_archive = create_with_addon
    try:
        receipt = pbm.package(client, out)
    finally:
        shell.sheet = real_sheet
        stage.mc.ed.storm().__class__.create_archive = real_create
    receipt["scope"] = "Legacy window and its button on the DragonUI micro strip"
    receipt["entries"] = {k: v for k, v in receipt["entries"].items()}
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    return receipt


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--client", default="G:/3.3.5a - Dev")
    ap.add_argument("--install", action="store_true")
    args = ap.parse_args()
    client = Path(args.client)
    out = REPO / "state" / ("legacy-micro-" + datetime.now().strftime("%Y%m%d-%H%M%S"))
    receipt = package(client, out)
    print("staged", receipt["archive"])
    if args.install:
        pbm.install(receipt, client, out)


if __name__ == "__main__":
    main()
