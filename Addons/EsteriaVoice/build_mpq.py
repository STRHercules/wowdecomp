"""Pack Addons/EsteriaVoice into its own client archive so it deploys and rolls back alone.

  python build_mpq.py --out "G:\\3.3.5a - Dev\\Data\\Patch-ZzzzzzzzzzzEsteriaVoice.MPQ"
"""
import argparse
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, r"R:\Users\Zach\Documents\GitHub\EsteriaWoW\tools")
import cars_mount_pack  # noqa: E402

STORM_DLL = REPO / "Tools" / "MountStudio" / "runtime" / "backend" / "StormLib.dll"
FILES = ("EsteriaVoice.toc", "EsteriaVoiceIndicators.lua", "EsteriaVoice.lua")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", required=True)
    out = pathlib.Path(ap.parse_args().out)
    entries = {"Interface\\AddOns\\EsteriaVoice\\" + name: (HERE / name).read_bytes() for name in FILES}
    if out.exists():
        raise SystemExit(f"{out} exists; move it aside first")
    cars_mount_pack.Storm(STORM_DLL).create_archive(out, entries)
    print(f"{out}: {len(entries)} files, {out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
