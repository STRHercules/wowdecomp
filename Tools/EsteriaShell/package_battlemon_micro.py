"""The Battlemon button on the DragonUI micro strip, as an overlay over whatever the client runs now.

Reads the winning DragonUI micromenu.lua from the installed client (today the Unified Collections overlay's), adds
MicroButtonFor("Battlemon") after the Neighborhood button and starts the strip 26 px further left, and packs it with
Addons/EsteriaShell/esteria_microbuttons.lua and the Poke Ball sheet into Patch-ZzzzzzzzzzzzzzBattlemonMicro.MPQ,
which sorts above Patch-ZzzzzzzzzzzzzUnifiedCollections.MPQ. The click calls Battlemon_MicroClick, which the Battlemon
add-on defines (EsteriaWoW modules/mod-battlemon/addon/Battlemon/Battlemon.lua).

build_shell_mpq.py carries the same button, so a rebuilt shell keeps it; repackage this overlay after anything else
replaces micromenu.lua. Rollback: with the client closed, delete the archive from the client's Data folder.

  python package_battlemon_micro.py [--client "G:\\3.3.5a - Dev"] [--install]
"""
import argparse
import ctypes
import json
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path[:0] = [str(HERE), str(REPO / "Tools" / "CosmeticsPack")]
import build_shell_mpq as shell  # noqa: E402  (the sheet drawing and the Poke Ball mark)
import stage  # noqa: E402  (the installed client's archive chain and the StormLib writer)

ARCHIVE = "Patch-ZzzzzzzzzzzzzzBattlemonMicro.MPQ"
B = "\\"
MODULES = "Interface" + B + "AddOns" + B + "DragonUI" + B + "modules" + B
SHEET = "Interface" + B + "AddOns" + B + "DragonUI" + B + "Textures" + B + "Micromenu" + B + "esteria-battlemon.tga"


def patch_micromenu(text):
    """The Battlemon button after Neighborhood, and the strip's start one 26 px button further left."""
    if 'MicroButtonFor("Battlemon")' not in text:
        old = 'MicroButtonFor("Neighborhood"),'
        assert text.count(old) == 1, "micromenu.lua: the Neighborhood button is not in the strip list once"
        text = text.replace(old, old + ' MicroButtonFor("Battlemon"),')
    if "-362" not in text:
        assert text.count("-336") == 3, "micromenu.lua: expected the strip offset -336 three times"
        text = text.replace("-336", "-362")
    # One row for the seventeen buttons (Help is hidden): the strip's minimum column count goes from 16 to 17.
    old = "math.max(tonumber(config.columns) or 12, 16)"
    if old in text:
        assert text.count(old) == 1
        text = text.replace(old, "math.max(tonumber(config.columns) or 12, 17)")
    assert "math.max(tonumber(config.columns) or 12, 17)" in text, "micromenu.lua: the column floor was not found"
    return text


def package(client, out):
    def readonly(self, path):
        handle = stage.mc.ed.cmp.H()
        if not self.dll.SFileOpenArchive(str(path), 0, 0x100, ctypes.byref(handle)):
            raise ctypes.WinError(ctypes.get_last_error())
        return handle
    stage.mc.ed.cmp.Storm.open_archive = readonly
    out.mkdir(parents=True, exist_ok=False)
    entries, before = {}, {}
    c = stage.mc.Client(client, True)
    try:
        key = MODULES + "micromenu.lua"
        baseline = c.read(key)
        before[key] = dict(archive=str(c.where()[stage.mc.ed.norm(key)]), sha256=stage.sha(baseline))
        entries[key] = patch_micromenu(baseline.decode("utf-8").replace("\r\n", "\n")).encode("utf-8")
        key = MODULES + "esteria_microbuttons.lua"
        try:
            old = c.read(key)
            before[key] = dict(archive=str(c.where()[stage.mc.ed.norm(key)]), sha256=stage.sha(old))
        except KeyError:
            before[key] = None
        entries[key] = (REPO / "Addons" / "EsteriaShell" / "esteria_microbuttons.lua").read_bytes()
    finally:
        c.archives.close()
    entries[SHEET] = shell.tga(shell.sheet(shell.pokeball))
    shell.sheet(shell.pokeball).save(out / "esteria-battlemon.png")  # to look at

    from lupa.lua51 import LuaRuntime
    compile_ok = LuaRuntime().eval("function(s) local f, e = loadstring(s); return f ~= nil, e end")
    for key, payload in entries.items():
        if key.endswith(".lua"):
            loaded, error = compile_ok(payload.decode("utf-8"))
            assert loaded, (key, error)

    archive = out / ARCHIVE
    s = stage.mc.ed.storm()
    s.create_archive(archive, entries)
    handle = s.open_archive(archive)
    try:
        for key, payload in entries.items():
            assert s.read(handle, key) == payload, key
    finally:
        s.dll.SFileCloseArchive(handle)
    receipt = dict(archive=str(archive), archive_sha256=stage.sha(archive.read_bytes()), before=before,
                   entries={k: stage.sha(v) for k, v in entries.items()},
                   scope="Battlemon button on the DragonUI micro strip",
                   validation=["Lua 5.1 compilation of the packaged Lua", "MPQ entry readback"], live_acceptance=False)
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    return receipt


def install(receipt, client, out):
    running = subprocess.check_output(["powershell", "-NoProfile", "-Command",
        "Get-Process Wow* -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Path"], text=True).strip()
    if running:
        raise SystemExit("Exit the client before installing the Battlemon micro button: " + running)
    source = Path(receipt["archive"])
    destination = client / "Data" / ARCHIVE
    assert stage.sha(source.read_bytes()) == receipt["archive_sha256"]
    had_previous = destination.exists()
    if had_previous:
        backup = out / ("previous-" + ARCHIVE)
        shutil.copy2(destination, backup)
        receipt["previous_overlay"] = str(backup)
    shutil.copy2(source, destination)
    assert stage.sha(destination.read_bytes()) == receipt["archive_sha256"]
    receipt["installed_archive"] = str(destination)
    receipt["rollback"] = ("With the client closed, copy previous_overlay over " if had_previous
                           else "With the client closed, delete ") + str(destination) + "."
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--client", default="G:/3.3.5a - Dev")
    ap.add_argument("--install", action="store_true")
    args = ap.parse_args()
    client = Path(args.client)
    out = REPO / "state" / ("battlemon-micro-" + datetime.now().strftime("%Y%m%d-%H%M%S"))
    receipt = package(client, out)
    print("staged", receipt["archive"])
    if args.install:
        install(receipt, client, out)


if __name__ == "__main__":
    main()
