"""Small GlueXML fixes from the Esteria bug forum (2026-12-19), applied to every archive that carries the file:

  CharacterInfo.lua  appends character_info_fixes.lua (English racials for the Spanish base entries, real
                     descriptions for donor-cloned races); re-running replaces the earlier copy.
  GlueStrings.lua    the login box asks for an email address, but the server wants the account name.
  AccountLogin.lua   drops the unfinished "Starfield" login scene (a saved choice of it falls back to the default).
  ECS_Roster.lua     the row that fades out on a delete stayed invisible for the character that takes its place.
  CharacterFacialHairStyles.dbc  a merge added a blank second variation-0 row for female Broken (race 14), so the
                     creator offered 8 horn slots for 7 styles: slot 1 could show no horns and slot 8 did not exist.

Default is a dry run that writes the patched files to --stage. With --apply it backs up and rewrites the archives.
Close the game first.

  python patch_glue_fixes.py --client "G:\\3.3.5a - Dev"            # dry run
  python patch_glue_fixes.py --client "G:\\3.3.5a - Dev" --apply
"""

import argparse
import struct
import ctypes
import hashlib
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

GLUE = "Interface" + chr(92) + "GlueXML" + chr(92)
# The archives that outrank the stock copies; an archive without one of the files is skipped for it.
ARCHIVES = (Path("Data") / "patch-Z.MPQ", Path("Data") / "enUS" / "patch-enUS-Z.MPQ",
            Path("Data") / "Patch-ZzzzzzzzEthereal.MPQ", Path("Data") / "Patch-ZzzzzzzzzUprightUndead.MPQ",
            # The overlay players load (2026-12-20); it outranks every archive above.
            Path("Data") / ("Patch-" + "Z" * 45 + "GlueFixes.MPQ"))
FIXES = Path(__file__).with_name("character_info_fixes.lua")
INFO_MARKER = "-- Character info fixes (wowdecomp)"
EMAIL_OLD = 'ENTER_EMAIL = "Enter your email address";'
EMAIL_NEW = 'ENTER_EMAIL = "Enter your account name";'
STARFIELD = '\t{ id = "bl", label = "Starfield", model = [[Environments\\Stars\\Stars.m2]] },\n'

FADE_OLD = '''    anim.Fade(button, 0, startAlpha, C.DELETE_DURATION, function()
        if ( onComplete )'''
FADE_NEW = '''    anim.Fade(button, 0, startAlpha, C.DELETE_DURATION, function()
        button:SetAlpha(1);   -- the next character reuses this row
        if ( onComplete )'''


def lines(text):
    return ("\r\n" if "\r\n" in text else "\n"), text.replace("\r\n", "\n")


def patch_info(text):
    nl, text = lines(text)
    if INFO_MARKER in text:
        text = text[:text.index(INFO_MARKER)]
    fixes = FIXES.read_text(encoding="utf-8").replace("\r\n", "\n")
    return (text.rstrip("\n") + "\n\n" + fixes).replace("\n", nl)


def patch_strings(text):
    if EMAIL_OLD not in text and EMAIL_NEW not in text:
        raise SystemExit("GlueStrings.lua: ENTER_EMAIL line not found")
    return text.replace(EMAIL_OLD, EMAIL_NEW)


def patch_login(text):
    nl, text = lines(text)
    if text.count(STARFIELD) > 1:
        raise SystemExit("AccountLogin.lua: more than one Starfield scene row")
    return text.replace(STARFIELD, "").replace("\n", nl)


def patch_roster(text):
    nl, text = lines(text)
    if FADE_NEW not in text and text.count(FADE_OLD) != 1:
        raise SystemExit("ECS_Roster.lua: delete fade not found")
    return text.replace(FADE_OLD, FADE_NEW).replace("\n", nl)


def patch_facial_hair(data):
    """Drops female Broken's blank variation-0 row; the real one (geosets set) stays."""
    magic, count, fields, size, strings = struct.unpack("<4s4I", data[:20])
    rows = [data[20 + i * size:20 + (i + 1) * size] for i in range(count)]
    values = [struct.unpack("<%dI" % fields, row) for row in rows]
    real = {v[:3] for v in values if any(v[3:])}
    keep = [row for row, v in zip(rows, values) if any(v[3:]) or v[:3] != (14, 1, 0) or v[:3] not in real]
    if len(keep) == count:
        return data
    return struct.pack("<4s4I", magic, len(keep), fields, size, strings) + b"".join(keep) + data[20 + count * size:]


TEXT = {GLUE + "CharacterInfo.lua": patch_info, GLUE + "GlueStrings.lua": patch_strings,
        GLUE + "AccountLogin.lua": patch_login, GLUE + "ECS_Roster.lua": patch_roster}
ENTRIES = dict({name: (lambda fn: lambda data: fn(data.decode("utf-8")).encode("utf-8"))(fn) for name, fn in TEXT.items()},
               **{"DBFilesClient" + chr(92) + "CharacterFacialHairStyles.dbc": patch_facial_hair})


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--client", type=Path, required=True)
    parser.add_argument("--tools", type=Path, default=Path(r"R:\Users\Zach\Documents\GitHub\EsteriaWoW\tools"))
    parser.add_argument("--stage", type=Path, default=Path(__file__).with_name("staged"))
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    sys.path.insert(0, str(args.tools))
    from cars_mount_pack import DLL_DEFAULT, H, Storm  # noqa: E402
    repo_storm = Path(__file__).resolve().parents[2] / "MountStudio" / "runtime" / "backend" / "StormLib.dll"
    storm = Storm(DLL_DEFAULT if DLL_DEFAULT.exists() else repo_storm)
    args.stage.mkdir(parents=True, exist_ok=True)
    patched = {}
    for relative in ARCHIVES:
        path = args.client / relative
        handle = H()
        if not storm.dll.SFileOpenArchive(str(path), 0, 0x100, ctypes.byref(handle)):
            raise SystemExit("Cannot open " + str(path))
        original = {}
        try:
            for entry in ENTRIES:
                try:
                    original[entry] = storm.read(handle, entry)
                except OSError:
                    pass
        finally:
            storm.dll.SFileCloseArchive(handle)
        result = {entry: ENTRIES[entry](data) for entry, data in original.items()}
        for entry, data in result.items():
            (args.stage / (path.stem + "-" + entry.rsplit(chr(92), 1)[-1])).write_bytes(data)
        patched[path] = (original, result)
        changed = [name.rsplit(chr(92), 1)[-1] for name in result if result[name] != original[name]]
        print(path.name, "patched: " + ", ".join(changed) if changed else "already patched")

    if not args.apply:
        print("Dry run. Staged files are in", args.stage)
        return
    running = subprocess.run(["tasklist"], capture_output=True, text=True).stdout.lower()
    if "wowclient" in running or "wow.exe" in running or "wow64.exe" in running or "eclipse" in running:
        raise SystemExit("Close the game first; the archives are in use.")
    backup = args.client / "_backups" / ("glue-fixes-" + datetime.now().strftime("%Y%m%d-%H%M%S"))
    backup.mkdir(parents=True)
    for path, (original, result) in patched.items():
        if result == original:
            continue
        shutil.copy2(path, backup / path.name)
        print("backup", backup / path.name, hashlib.sha256((backup / path.name).read_bytes()).hexdigest()[:16])
        storm.replace_archive_entries(path, result)
        handle = H()
        storm.dll.SFileOpenArchive(str(path), 0, 0x100, ctypes.byref(handle))
        try:
            ok = all(storm.read(handle, name) == data for name, data in result.items())
        finally:
            storm.dll.SFileCloseArchive(handle)
        print(path.name, "verified" if ok else "VERIFY FAILED")
        if not ok:
            raise SystemExit("Readback mismatch; restore from " + str(backup))


if __name__ == "__main__":
    main()
