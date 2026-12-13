"""Read-only survey of installed ocean frames. Output is planning data only."""
from collections import Counter
import csv
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
tools = root.parent / "EsteriaWoW/modules/mod-seamless-ocean/tools"
sys.path.insert(0, str(tools))
import make_islands as islands
import make_ocean_maps as mo


def survey():
    cf = islands.lib.ClientFiles(islands.CLIENT_DATA, tools).open()
    reserved = {}
    for island in islands.ISLANDS:
        for t in [island.to(s) for s in island.tiles()] + islands.shore_tiles(island):
            assert t not in reserved
            reserved[t] = island.map_id
    rows = {}
    for sea in mo.SEAS:
        folder = sea.folder(sea.directory)
        mask = mo.parent_tiles(cf.read(folder + ".wdt"))
        template = cf.read(f"{sea.folder(sea.template_dir)}_{sea.template[0]}_{sea.template[1]}.adt")
        counts = Counter()
        for y in range(64):
            for x in range(64):
                if mo.frame_owner(sea, (x, y)) != sea.map_id:
                    continue
                gx = (x + sea.offset[0] - mo.WEST) % mo.WRAP + mo.WEST
                gy = y + sea.offset[1]
                assert (gx, gy) not in rows
                status = "parent"
                if (x, y) in mask:
                    adt = cf.read(f"{folder}_{x}_{y}.adt")
                    assert adt, (folder, x, y)
                    plain = adt == mo.reindex(template, x, y, sea.template)
                    status = "plain" if plain else "shared or modified"
                    if sea.map_id == islands.SEA.map_id and (x, y) in reserved:
                        assert not plain, (x, y)
                        status = str(reserved[x, y])
                counts[status] += 1
                rows[gx, gy] = [sea.map_id, x, y, status]
        print(sea.map_id, counts, flush=True)
    assert len(rows) == mo.WRAP * 100
    assert sum(row[-1].isdigit() for row in rows.values()) == len(reserved)
    for (x, y), row in rows.items():
        if row[-1] == "plain":
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    p = ((x+dx-mo.WEST) % mo.WRAP+mo.WEST, y+dy)
                    other = rows.get(p)
                    if not other or other[0] != row[0] or other[-1] not in ("plain", "margin"):
                        row[-1] = "margin"
    return rows


if __name__ == "__main__":
    rows = survey()
    with (root / "build/great-sea-survey.csv").open("w", newline="") as f:
        out = csv.writer(f)
        out.writerow(["gx", "gy", "frame", "column", "row", "status"])
        for xy, row in sorted(rows.items()):
            out.writerow([*xy, *row])
