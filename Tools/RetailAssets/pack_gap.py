"""Stage the strict Retail originals that no MPQ in a published player manifest carries, as size-capped MPQs.

Reads the source client's decoded cache (pack_loose.sources), drops every key any manifest-listed MPQ already holds,
and packs the rest with the same verified writer and EsteriaRetail key contract as pack_cache.py. Writes only to --out.

  py -I pack_gap.py --client "G:\\3.3.5a - Dev" --live G:\\CDN\\client\\live --out G:\\EsteriaBuild\\RetailGap-<date>
"""
import argparse, json, sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
sys.path.insert(0, str(here.parent / "MountStudio"))
import pack_loose as pl  # noqa: E402
from worker import Storm, file_hash, save_json, MAX_ARCHIVE  # noqa: E402

m = pl.m


def gap(client, live):
    src = {k: v for k, v in pl.sources(client).items() if k.startswith("EsteriaRetail\\")}
    manifest = json.loads((live / "manifest-v2.json").read_text(encoding="utf-8"))
    shipped = [f["path"] for f in manifest["files"] if f["path"].lower().endswith(".mpq")]
    want, held = {m.key(k): k for k in src}, set()
    for rel in shipped:
        a = m.Archive(live / rel)
        held |= {want[n] for n in {m.key(x) for x, _, _ in a.files()} & want.keys()}
        a.close()
    return src, sorted(k for k in src if k not in held), manifest["version"]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--client", type=Path, required=True)
    ap.add_argument("--live", type=Path, required=True, help="published client tree holding manifest-v2.json")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--name", default="patch-RetailGap")
    args = ap.parse_args()
    if args.out.exists():
        raise SystemExit("Use a new staging directory")
    src, missing, version = gap(args.client, args.live)
    print(f"{len(src)} strict originals, {len(missing)} in no shipped MPQ", flush=True)
    if not missing:
        return
    raw = args.out / "originals"
    entries, groups, group, total = [], [], [], 0
    for i, key in enumerate(missing, 1):
        target = raw / key.replace("\\", "/")
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(pl.payload(*src[key]))
        entry = (key, target, file_hash(target))
        entries.append({"name": key, "source": str(src[key][0]), "sha256": entry[2], "bytes": target.stat().st_size})
        if group and total + entries[-1]["bytes"] > MAX_ARCHIVE:
            groups.append(group); group, total = [], 0
        group.append(entry); total += entries[-1]["bytes"]
        if i % 5000 == 0:
            print(f"  staged {i}/{len(missing)}", flush=True)
    groups.append(group)
    storm, archives = Storm(m.DLL), []
    for n, group in enumerate(groups, 1):
        target = args.out / f"{args.name}-{n:03}.MPQ"
        print(f"Compressing and verifying {target.name}: {len(group)} originals", flush=True)
        storm.pack(target, group)
        archives.append({"name": target.name, "sha256": file_hash(target), "bytes": target.stat().st_size,
                         "entries": len(group)})
        save_json(args.out / "archives.json", archives)
    assert sum(a["entries"] for a in archives) == len(missing)
    save_json(args.out / "originals.json", entries)
    save_json(args.out / "receipt.json", {"client": str(args.client), "compared_manifest": version,
              "archives": archives, "originals": len(entries), "raw_bytes": sum(e["bytes"] for e in entries),
              "installed": False, "published": False})
    print(json.dumps({"archives": archives}), flush=True)


if __name__ == "__main__":
    main()
