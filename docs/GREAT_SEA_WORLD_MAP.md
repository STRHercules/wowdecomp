# Great Sea world map: handoff

Written 2026-12-13 for Codex. Goal: one painted parchment world map of the whole connected world (Kalimdor, Eastern
Kingdoms, Northrend, the Great Sea and the 18 Retail landmasses in it, and our five islands). The player's arrow on it
must sit where the player really is, on every map that makes up that world.

Everything referenced here is in `docs/great-sea-world-map/`.

**Status 2026-12-13: done as a data patch, no client code.** The art replaced the Azeroth view (`Interface\WorldMap\World`).
`EsteriaWoW/modules/mod-seamless-ocean/tools/make_world_art.py` sets WorldMapContinent for maps 0, 1 and 571 to one
scale and their atlas offsets and gives every sea WorldMapTransforms row its exact atlas offset, so the client's own
formula puts the arrow right on all 13 maps (self-check: 5178 points, 0 px error). Installed as
`G:/3.3.5a - Dev/Data/Patch-` + 40 Z + `WorldMapArt.MPQ`. Not yet checked in game. The plan below is kept for reference.

## The images

| File | What it is |
|---|---|
| **`parchment-final.webp`** | **The chosen art (2026-12-13), 2000 x 1500.** Painted on the template; its frame is the whole atlas (edge to edge = `u`, `v` 0..1). |
| `parchment-final-fit.png` | The final art with the real coastlines in red: they trace its shores. |
| `parchment-draft-1.webp`, `parchment-draft-2.webp` | The user's two art drafts. **The style is wanted.** The geography is wrong: see below. |
| `parchment-draft-1-fit.png`, `parchment-draft-2-fit.png` | Each draft with the real in-game coastlines drawn in red. Only ~21% and ~19% of the land overlaps. |
| `coastline-template-4096.png` | **The base for the final art.** True outer coastlines, 4096 x 3072, with names. |
| `coastline-template-full.png` | The same at 6720 x 5040 (40 px per ADT tile). |
| `terrain-preview.png` | Shaded terrain with names. Shows the lakes, rivers and narrow inlets the template leaves out. |
| `render_preview.py` | The script that made the template and the preview (a copy; the working one is `build/great-sea-measure/`). |

Why the drafts can't be used as they are: their landmasses are drawn 1.5 to 2 times too big and in the wrong places
(for example Kalimdor is too wide, Zandalar, Kul Tiras and Pandaria are about twice their real area, and Teldrassil,
the Lost Isles and the Wandering Isle are misplaced). With them, a player standing on a beach would show up in the
sea. The user chose to have the art redrawn on the template rather than warp a draft (warping would visibly distort
the art).

Regenerate the template or the preview from `build/great-sea-measure/`:

```
python render_preview.py <out.png> --template   # coastline template (+ -4096.png)
python render_preview.py <out.png> [--legend]   # shaded preview
python render_preview.py <out.png> --mask       # land mask as .npy, 10 px a tile, for fit checks
```

It reads the server grids under `G:/RetroportWork/great-sea/preview/maps` and `.../server3`, the continents' grids in
`G:/housing-build/seamless-islands/map-drawing/grids`, and Retail area IDs from the local Retail install on `T:` (cached
in `retail_areas.json`).

## The coordinate system

The world is one atlas of ADT tiles that wraps in both directions (a torus). Constants are in
`EsteriaWoW/modules/mod-seamless-ocean/tools/make_ocean_maps.py`:

- `WRAP = 168`, `WEST = 2`: global columns run 2..169.
- `HEIGHT = 126`, `TOP = -35`: global rows run -35..90.
- For any map below, **global tile = that map's own ADT tile + its offset**. A sea map uses the same tile numbers as
  its parent continent, so the parent shares the offset.

| Map | Offset (x, y) | Notes |
|---|---|---|
| 0 Eastern Kingdoms | (107, 0) | parent of 1461 |
| 1 Kalimdor | (0, 0) | parent of 1462 |
| 571 Northrend | (31, -36) | parent of 1463 |
| 1461 | (107, 0) | |
| 1462 | (0, 0) | |
| 1463 | (31, -36) | |
| 1464 | (0, -36) | |
| 1465 | (107, -36) | |
| 1466 | (62, 0) | |
| 1467 | (92, -36) | |
| 1468 | (40, 62) | |
| 1470 | (102, 62) | |
| 1471 | (155, 62) | |

Check this table against `SEAS` in `make_ocean_maps.py` before relying on it; `mo.owner(gx, gy)` gives the map that
owns a global tile.

From a position to the template:

```
tile_x = 32 - pos.y / 533.3333     # fractional ADT column (WoW's x/y are swapped against tiles)
tile_y = 32 - pos.x / 533.3333
gx = tile_x + offset.x;  gy = tile_y + offset.y
gx = (gx - 2) mod 168 + 2           # wrap
u = (gx - 2) / 168                  # 0..1 across the template
v = (gy + 35) / 126                 # 0..1 down the template
```

Prove it before building on it: take a few known spots (a dock on each continent, an island in each sea, a
Retail place's capital) from `.gps`, map them with the formula, and check they land on the right coast of
`coastline-template-full.png`.

## Tasks

### 1. The art

**Done:** `parchment-final.webp` fits the coastlines (see `parchment-final-fit.png`). The remaining art work:

- Get a higher-resolution export of the same art if one exists: 2000 x 1500 will look soft scaled to the ~3563 x 2672
  the world fills in-game. Otherwise upscale it locally.
- The torn border covers the outer ~40 px; islets right at the edge sit on it. That's acceptable.
- Run the fit check again on any re-export.

The original brief, kept for any redraw:

- New art in the drafts' parchment style, painted on `coastline-template-4096.png` (or larger, same 4:3 shape).
- Land must stay inside the template's outlines. Coasts may be simplified and smoothed (the template is stair-stepped
  by the terrain grid), but nothing may move or change size.
- Add back the big lakes and features the template fills in (`terrain-preview.png` shows them), such as Northrend's
  western lake and Kalimdor's southern crater.
- No scale bar in miles: the drafts' "4,000 miles" is wrong. The whole world is about 168 tiles x 533 yd, roughly
  51 miles across. Leave the scale bar off or make it correct.
- The edges wrap, so coastlines cut by an edge continue on the opposite edge.
- **Fit check, required before it goes in the client:** overlay the true coastlines (`--mask`) on the art, as the
  `*-fit.png` images do, and measure overlap. Target: land overlap (intersection over union) of 0.85 or more, and no
  island off by more than half a tile. Send the user the overlay.
- If a human artist or an image model does this, give them the template and the two drafts. Do not download anything
  for it.

### 2. The world map frame shape

The 3.3.5 world map shows 1002 x 668 of its 1024 x 768 tile grid (4 x 3 tiles; `WorldMap.cpp` uses 1002 at line 1086).
That frame is 3:2; the world is 4:3. So the world fills the frame's height and leaves a margin on each side: at 4 x 3
tiles of 1024 px, the visible area is 4008 x 2672, the world takes 3563 x 2672 of it, centred, with about 222 px of
decorative margin left and right (compass, legend, title). Verify these numbers in `WorldMap.cpp` before cutting art,
and fold the margin into `u` above.

Cutting and encoding: `docs/housing/tools/ui/make_worldmap.py` already turns art into `Interface\WorldMap\<name>\<name>1..12.blp`
(1024 px DXT5 BLP2 with mips, the form this client draws). Reuse its BLP code. It downloads from wago.tools; this job
must not: feed it the local art instead.

### 3. The player arrow (client)

The arrow must be right on all 13 maps above, including across the wrap.

What exists today: `EsteriaWoW/modules/mod-seamless-ocean/tools/make_sea_map_ui.py` places sea tiles on the nearby
continents' own maps through `WorldMapTransforms` rows. Those continent maps (Kalimdor, Eastern Kingdoms, Northrend)
must keep working unchanged.

The new map is a separate view of the whole world (a new world map entry, reachable from the continent dropdown or
the Azeroth view). Recommended: a native client change in `WoW/Source/Ui/WorldMap.cpp`. When this view is shown,
compute the player's position with the formula above from the player's map ID and position, using the offset table,
instead of the usual `WorldMapArea` bounds. `WorldMapTransforms` alone can't do it: those rows apply on the
continents' own maps too, and moving map 0 or 1 through them would break those maps. Party members, corpse and
quest points on this view use the same projection, or are hidden. Pick one and say which.

Clicking a spot on the new map does not need to open a zone map. Leave zooming in to the existing continent maps.

### 4. Ship and test

- Client data goes into the seamless patch chain. **The island client patch must stay last**: it carries whole copies
  of `Light`, `WorldMapArea`, `WorldMapTransforms`, `md5translate.trs` and `Azeroth.wdl`. Merge into the current
  winning copies; never replace other rows.
- New client code builds into `bin/Win/WowClientRetailInventoryPlex.exe`, and is shipped as `G:/3.3.5a - Dev/Wow.exe`.
- In game, check the arrow at: a coast on each continent, a spot in every sea map, each Retail landmass, each of our
  five islands, and on both sides of the east-west and north-south wraps. Compare with the coastline under the
  arrow. Screenshots go to the user.

## User rules that apply

- Work directly on Live. Back up before writing. WoW must be closed before writing MPQs or `Wow.exe`. No character may
  be online during server changes (`housing_dev_characters.characters.online = 1`).
- Don't download Retail data the local `T:/World of Warcraft` install has. Extract from `T:`.
- Leave the Eastern Kingdoms as they are: this job adds a view; it changes no continent's terrain or existing map.
- Don't delete anything without the user's approval.
- `G:/3.3.5a - Dev` is the user's daily client and the player download.

## Done means

1. Final art passes the fit check, and the user has approved it.
2. The new world map view shows the art in the client, with the arrow in the right place at every check spot above.
3. The existing continent maps and the sea maps' existing behaviour are unchanged.
4. The tool that cuts and packs the art, and the client change, are committed; the art's source file is kept next to
   this handoff.
