"""Render the survey CSV without loading game assets."""
import csv
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

build = Path(__file__).resolve().parents[1] / "build"
with (build / "great-sea-survey.csv").open() as f:
    rows = list(csv.DictReader(f))
im = Image.new("RGB", (1440, 1020), "#091927")
d = ImageDraw.Draw(im)


def label(x, y, message, size=20, color="#edf5fc", bold=False, anchor="lm"):
    font = ImageFont.truetype("segoeuib.ttf" if bold else "segoeui.ttf", size)
    d.text((x, y), message, font=font, fill=color, anchor=anchor)


label(40, 47, "Great Sea   /   Existing world", 36, bold=True)
label(40, 91, "Installed client survey     •     122 × 100 atlas cells     •     North up", 20, "#acd0df")
colors = {"plain": "#15677b", "margin": "#103e55", "parent": "#ac9062",
          "shared or modified": "#555b54", "island": "#ffb862"}
names = {"907": "Fading Island", "1430": "Risen Depths", "1405": "Experience Island",
         "1412": "City of Karma", "909": "Azzarfaire"}
for row in rows:
    x, y = 40 + 8*(int(row["gx"])-2), 140 + 8*(int(row["gy"])+36)
    color = colors.get(row["status"], colors["island"])
    d.rectangle((x, y, x+7, y+7), fill=color)
for i in range(0, 122, 10):
    label(44+i*8, 124, str(i+2), 13, "#95b6ca", anchor="mm")
for j in range(0, 100, 10):
    label(20, 144+j*8, str(j-36), 13, "#95b6ca", anchor="mm")
for x, y, name in [(61,-17,"NORTHREND"), (29,32,"KALIMDOR"), (100,30,"EASTERN"), (100,33,"KINGDOMS")]:
    cx, cy = 44+(x-2)*8, 144+(y+36)*8
    d.rounded_rectangle((cx-61, cy-12, cx+61, cy+12), radius=4, fill="#091927")
    label(cx, cy-1, name, 16, "#edf5fc", True, "mm")
for i, key in enumerate(names, 1):
    cells = [r for r in rows if r["status"] == key]
    x = 44 + 8*(sum(int(r["gx"]) for r in cells)/len(cells)-2)
    y = 144 + 8*(sum(int(r["gy"]) for r in cells)/len(cells)+36)
    d.ellipse((x-11,y-11,x+11,y+11),fill="#ffb862")
    label(x, y-1, str(i), 16, "#091927", True, "mm")
    label(1055, 549+i*45, str(i), 20, "#ffb862", True)
    label(1090, 549+i*45, names[key])
    label(1395, 549+i*45, str(len(cells)), 20, "#acd0df", anchor="rm")
label(1055, 156, "TILE COVERAGE", 17, "#97bdce", True)
for i, (key, title) in enumerate(zip(colors, ["Open candidates", "One-tile buffer", "Parent frame", "Shared or changed", "Existing islands"])):
    y = 210 + i*48
    count = sum(r["status"] == key or (key == "island" and r["status"] in names) for r in rows)
    d.rectangle((1055,y-10,1075,y+10), fill=colors[key])
    label(1090, y, title)
    label(1395, y, f"{count:,}", 20, "#acd0df", anchor="rm")
    print(title, count)
label(1055, 535, "WESTERN SEA    /    1461", 17, "#97bdce", True)
label(1055, 845, "Candidates match generated ocean.", 18, "#acd0df")
label(1055, 875, "Ship routes, spawns and collision", 18, "#acd0df")
label(1055, 905, "still need separate checks.", 18, "#acd0df")
label(40, 980, "Tile coverage only. Colored boundaries show map data ownership, not exact shorelines.", 18, "#acd0df")
im.save(build / "great-sea-survey.png")
