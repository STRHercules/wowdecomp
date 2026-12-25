"""Pack this addon and Masterwork's ItemRandomProperties.dbc into a client patch MPQ: python build_mpq.py <output.MPQ>"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(REPO / "Tools" / "EclipseImport"))
import eclipse_data as ed  # noqa: E402
import eclipse_install as ei  # noqa: E402

if __name__ == "__main__":
    toc = HERE / f"{HERE.name}.toc"
    files = [toc.name] + [line.strip() for line in toc.read_text(encoding="utf-8").splitlines()
                          if line.strip() and not line.startswith("#")]
    extra = {"Interface\\AddOns\\" + HERE.name + "\\" + name: (HERE / name).read_bytes() for name in files}
    # Names and stat lines of Masterwork, written by mod-esteria-ascendant/tools/stage_ascendant.py table
    extra["DBFilesClient\\ItemRandomProperties.dbc"] = (
        REPO / "Assets" / "Ascendant" / "ItemRandomProperties.dbc").read_bytes()
    ei.pack_assets(ed.storm(), [], [], Path(sys.argv[1]), extra)
    print(f"Wrote {sys.argv[1]} ({len(extra)} files)")
