# Bringing Retail and Forever landmasses into the Great Sea

Draft implementation guide · 12 December 2026 · Esteria 3.3.5a (12340)

The goal is continuous travel by ship, swimming and flight. Keep the existing world and all approved island work intact. Use Retail for the six expansion regions and eight expedition islands. Use **WoW: Forever for Zephras Isle**, suspended above navigable water. Start with terrain, objects, collision, navigation, lighting and map discovery. Track NPCs, quests, scenarios and encounter scripting separately.

**First deliverable** — a measured placement overlay for all 15 targets and a working isolated pilot of one expedition island. Reserve space for the continents before picking the pilot's final position. No coordinates, installation or Live restart are approved by this guide.

## 1. Reproduce the existing technique

Start with [ISLANDS_HANDOFF.md](R:/Users/Zach/Documents/GitHub/EsteriaWoW/modules/mod-seamless-ocean/ISLANDS_HANDOFF.md) and the working files under `../EsteriaWoW/modules/mod-seamless-ocean/`. The handoff reports all five islands installed on Live and distributed to players. The island tool and SQL are untracked in this checkout. Preserve them and leave the unrelated make_test_map.py change alone. Verify the actual database, volume and archive paths before using any defaults.

**Publication warning** — `G:/3.3.5a - Dev/Data` feeds player downloads within minutes. Use a separate client copy outside that tree, a private database and a separate server volume for every test below. The earlier install approval covered only the previous batch. Leave `G:/housing-build/seamless-islands` intact as the reference stage.

| Source under the module | What to reuse |
|---|---|
| `tools/make_test_map.py` | Map.dbc ownership, client paths and archive helpers |
| `tools/make_ocean_maps.py` | SEAS, owner, frame_owner, target_tile, plan_tiles, shared terrain and boundary rules |
| `tools/make_islands.py` | Island transform, ADT, water, WDL, lights, minimap, server and verification routines |
| `tools/make_sea_map_ui.py` | Player position and world map projections |
| `src/SeamlessOcean.cpp` | Server loading of seamless_ocean_boundary, player and ship handoffs |

### Reserve the installed footprint

All coordinates below are local to 1461. The original maps still exist. Teleports and graveyards now target 1461. Keep this row order in `ISLANDS`.

| Island | Source map and first tile | Destination and size | Z shift (yd) | Server input | Teleport IDs |
|---|---|---|---:|---|---|
| Fading Island | 907 AzzarArchipelago (33,22) | (5,8) 13×12 | +8.6 | shifted | 2340 |
| Risen Depths | 1430 RisenDepths (28,28) | (4,24) 9×9 | −1.0 | extracted | 2006 |
| Experience Island | 1405 expisland (28,19) | (5,38) 4×3 | 0 | extracted | 2000 |
| City of Karma | 1412 TheCityofKarma (10,10) | (6,48) 1×1 plus eight shore tiles | +0.45 | extracted | 2003 |
| Azzarfaire | 909 Azzarfaire (50,31) | (12,50) 9×8 | +8.7 | shifted | 2375, 2381, 2385 |

Reserve **330 cells** (228 shifted and 102 freshly extracted, including shore). Karma moved four tiles east to clear the 1462/1461 seam. Protect columns 5–7 and rows 47–49 inclusive. The old diagram and two-island build log predate the last batch.

### What the builder supports today

- The tool combines shifted server data with one tree extracted from the finished sea tiles. Keep all `extract=True` entries contiguous. `tree_parts` groups them and `merge_trees` joins successive parts only if their world-X bounds are strictly separated. Check full collision bounds before accepting a placement. A new extracted tile far from the group can make its combined bounds overlap a shifted island. If that happens, rebuild the whole frame's collision index or implement spatial grouping with validated offsets. Never bypass the assertion.
- The current tool targets `SEAS[0]` and requires a rectangular WDT footprint. Pass the frame explicitly for other seas and support exact tile masks for irregular coasts. Blend by distance to exposed boundaries, preserving lakes and holes. Karma's eight-neighbor shore generator is specific to one donor tile.
- `client_files()` excludes the island MPQ. Rebuild all retained islands together. Point the input reader at the isolated client containing converted donor assets and merged DBCs, including dependencies needed by extraction. Keep assertions enabled.

## 2. Resolve the donors

The installed CASC parent is `T:\World of Warcraft`. At inspection, product `wow` was 12.1.7.71423 and `wowf` was 1.60.1.71346. Re-read .build.info before extraction. Record product, version, build and CDN keys, locale, listfile revision, converter revision and file hashes in separate manifests. Keep source and derived game data outside Git.

The numbers below come from `G:\garrison-build\ref\wago_AreaTable.csv`. **Map** is ContinentID. **Area** is a sample area for cross-checking. Resolve Map.db2 Directory, WDT FileDataID, tile coverage and representative minimaps against the pinned source before accepting a donor. These are source IDs only.

| Target | Map | Area | Selection and placement intent |
|---|---:|---:|---|
| Pandaria | 870 | 5785 | Jade Forest anchor. South central, below Zandalar. Preserve offshore islands after checking their actual map membership. |
| Broken Isles | 1220 | 7558 | Val'sharah anchor. Southeast of Northrend, west of Kul Tiras. Inspect outlying terrain and sea lanes. |
| Kul Tiras | 1643 | 8567 | Tiragarde Sound. East of Broken Isles, west of Eastern Kingdoms. Keep Boralus harbor open. |
| Zandalar | 1642 | 8499 | Zuldazar. Between Broken Isles and Pandaria. Preserve the southern harbor approach. |
| Dragon Isles | 2444 | 13644 | Waking Shores. Northeast of Broken Isles, east of Northrend. Check high terrain and offshore islands. |
| Khaz Algar / Isle of Dorn | 2552 | 14717 | Southwest of Pandaria, southeast of Kalimdor. Include Dornogal (14771). See the vertical separation plan below. |
| Dread Chain | 1893 | 9576 | The Dread Chain |
| Jorundall | 1879 | 9616 | IslandJorundall |
| Molten Clay | 1897 | 9496 | Interpreted as **Molten Cay**, the matching Retail expedition name |
| Rotting Mire | 1892 | 9466 | The Rotting Mire |
| Skittering Hollow | 1898 | 9497 | Check subterranean paths and entrances |
| Un'gol Ruins | 1813 | 9469 | IslandUngolRuins |
| Verdant Wilds | 1882 | 9440 | Suggested pilot. Inspect foliage, alpha and walkable shores first. |
| Whispering Reef | 1883 | 9591 | Retain submerged reefs and shallow water |
| Zephras Isle | 2991 (Forever) | WDT 7198644 | Forever only. Own map, heightfield mesa; files decrypt with WoW.txt. See ISLANDS_HANDOFF.md "Zephras Isle source". |

For Forever, the bundled wotlkconv CascStorage opened `wowf`. The local RetailAssetProbe rejected that product and the historical `wow_classic_beta` preset failed to open this installation. Reading Map.db2 (1349477) encountered an encrypted chunk. Use matching available TACT keys or a verified same-build table export. Search Map, AreaTable and UiMap, then UiMapAssignment and the parent map's placements if the isle has no separate WDT. Confirm by rendering a preview. Stop this donor if identity or dependencies remain unresolved. Never silently substitute a Retail island or accept zero-filled chunks.

## 3. Fit the world at full scale

Compare the [requested layout](https://images.openai.com/static-rsc-4/mrKvoaWF-n3gvJTiHvtAAvRo-JQc9orbG8SQurmRdgMcfJQaU9QCIeEhI7dGaSWqkQJvrYMt5q33LZp-VEOygfcU3dixncskr4OBzThJX5lTWyVrnW34MKlk2lVK7pmHtln9whzmiD72BL7K-B_8VQLvK4wABcT9u2p0cxYlfKSV13NscSkUZQU32JLGUkCN?purpose=fullsize) with the locally reconstructed atlas. The illustration gives relative placement. The in-game map compresses distances and the atlas wraps. Regenerate the atlas from winning WDTs, ADTs and minimaps. The reference PNG omits Risen Depths, Experience Island and Karma. Mask all five footprints above, existing expedition islands, submerged Vashj'ir, the old Outland prototype and ship routes.

Global tile = local ADT (column,row) + frame offset. The current offsets are 1461 (61,0), 1462 (0,0), 1463 (31,−36), 1464 (0,−36), 1465 (61,−36). Canonicalize columns with `(gx - 2) % 122 + 2`. Call owner() for every tile. The Great Sea spans multiple frames. The far south has a hard edge at row 64.

1. For each donor, flood-fill exterior ocean, retain islands, reefs, seabed features, structures crossing tile boundaries and inland water. Review the mask over minimaps and a height plot. Add an offshore transition ring and clearance for ship traffic. Measure at native scale without rotation.
2. Run plan_tiles on each frame using the current parent files. Allow direct replacement only where the plan says **ocean** and independent inspection confirms the tile is still unused. The base plan can label already patched islands as ocean. Exclude sea, coast, overlap, existing overrides, handoff margins and protected routes. Check bounds of objects extending beyond their owning ADT.
3. Fit the six large masks together first. Produce a labeled PNG and CSV with source/destination tiles, owner, heights, reservations and reasons for rejected fits. Then place expeditions in remaining gaps with distinct approaches. Check duplicates by geometry and minimap against the existing unnamed islands. Keep a clear central sailing corridor.
4. If a region cannot fit, propose new connected frames or an atlas extension. For southern expansion revise owner(), offsets and coverage. Allocate free map IDs and directories, generate Map.dbc and lights, WDT/WDL, grids, identical overlap strips, .seamless manifests, reciprocal boundary SQL and UI transforms. Audit client and server map assumptions. Test both directions with a crewed ship. Keep boundaries in open water. Never truncate a continent, shrink it or split a city across a handoff to force a fit.

## 4. Convert before relocating

Use a private working copy of the wow-retroport skill's pinned wotlkconv package. Check `python -B -m wotlkconv build --help` from the directory containing that package. Use one product and build per run. Start with one shore tile, one dense settlement and one water tile before converting an entire region.

1. Read WDT MAIN and MAID before conversion drops MAID. Save root, texture, object, minimap and other relevant FileDataIDs by tile. Resolve unnamed entries by ID. Request the dependency graph through targeted file IDs or include manifests. Record unresolved files, variants and unsupported chunks.
2. Assemble root, _tex0 and _obj0 into Wrath ADTs. Check additional object and LOD streams for unique geometry. Resolve texture layers, MCAL, holes, normals, shadows, liquids, M2 and WMO placements. Convert WMO roots and groups, internal doodad sets, collision, M2 skins, animations and BLP textures. Namespace conflicting paths and rewrite all references. Preserve shared object identity across tile borders.
3. Validate the **destination** WDT MPHD bit 0x4. The converter emits big alpha. Sea 1461 uses big alpha. The existing `widen_alpha` expands the 4-bit masks on 1430 and 1412 losslessly. Apply it only to confirmed small-alpha input. If the sea expects small alpha, re-encode the imported layers and rebuild offsets and sizes. For big alpha check MCNK 0x8000 and actual payloads, including untextured chunks. Review repair_ek_alpha.py. Changing the entire sea's flag can break existing tiles.
4. Map retail area, liquid, light, sound and ground-effect references to compatible Wrath records. Allocate free target IDs, validate field widths, parent zones and exploration bits. Merge current winning DBCs and server equivalents. Inspect phase-only terrain, duplicate scenario objects, unsupported materials, holes and water types in a standalone preview in an isolated client.

## 5. Apply one transform everywhere

Let `dc, dr = destination ADT - source ADT` and `T = 1600/3` yards. For server world coordinates use `X' = X - dr*T`, `Y' = Y - dc*T`, `Z' = Z + dz`. For grounded islands measure the exterior ocean surface and set `dz = 0 - sourceOceanZ`. Example for Fading Island, dc = −28 and dr = −14, so world X increases by 14 tiles and Y by 28. Verify three noncollinear landmarks and inverse transforms. ADT placements, WDL, lights and navigation use their own coordinate conventions.

- Shift MCNK bases, MDDF/MODF origins and bounds, water levels, horizon heights and light centers. Rebuild placement references, extents and chunk offsets. Assign stable unique IDs across the complete destination. Preserve repeated references to the same object. Light.dbc uses 36 units per yard.
- Blend only exposed offshore seabed into the current ocean floor (−515 yd in the reference). Join exterior sea at Z=0. The old 0.75 yd snap tolerance is a starting point for connected seawater only. Keep elevated lakes, waterfalls, underwater caves and dry interiors. Recompute normals and match shared edge samples. Author a shore where the source ends on land. Check MH2O depth bytes separately from heights. Karma's `shade_sea` fades from beach to 255 at depths of 15 yd and beyond. Match open-ocean edges without flattening inland water colors. Generate minimaps for new beach tiles too.
- Regenerate missing WDL and minimap images. Update both sea and parent horizons where either can load first. Supply actual BLPs plus md5translate.trs entries. Merge Light, WorldMapArea and WorldMapTransforms. Add zone artwork and labels, verify map clicks and the player arrow at corners. Terrain alone will leave the world map incomplete.

**Khaz Algar.** Treat Isle of Dorn and Dornogal as the surface milestone. Inspect vertical sections through the Coreway. Keep surface-connected interiors. Inventory the Ringing Deeps, Hallowfall and Azj-Kahet separately. Preserve their relative vertical layout where supported, or stage a linked underground map with tested transitions and return routes. Protect shafts from ocean flooding and falling into voids. Report surface and underground coverage separately.

**Zephras Isle.** Keep the destination ocean ADTs, seabed and liquid intact. Prefer the original floating WMO/M2 assembly. For terrain-based land, build a bounded mesh with visible underside and collision, since one ADT heightfield cannot represent both floors. Pick altitude from measured underside clearance, ship and flight envelopes, fog and client draw range. Apply one rigid offset to island geometry, local water, lights and placements. Test deck and sea heights at the same XY, flight above and below, falling into water, camera clipping, path isolation, access and corpse recovery. Avoid an XY-only zone override that places sailors in the sky zone.

## 6. Reproduce the five-island build in isolation

From the module's tools directory, use Python with user-installed NumPy, without `-I` or `-O`. Prepare a new stage with copies of the reference `src/{maps,vmaps,mmaps}` for 907 and 909 and `bin/{map_extractor,vmap4_extractor,vmap4_assembler,mmaps_generator}`. Confirm Docker image `housing-build:base` and the matching mmaps-config.yaml are available. Extraction replaces extract/out and the server step clears its output directories. Never reuse a production directory.

```powershell
$stage = 'G:/housing-build/great-sea-pilot-001'  # separate prepared stage
rtk proxy python make_islands.py client  $stage
rtk proxy python make_islands.py extract $stage
rtk proxy python make_islands.py server  $stage
rtk proxy python make_islands.py check   $stage
```

Run one command at a time and stop on any failure. First reproduce the five-island baseline. Repeat after adding converted donors to the builder. These commands alone do not convert Retail assets. For textures, light or water shade alone, run client and check against matching existing outputs. Heights, liquid levels, areas, placements and new land require all four steps.

- **client** writes the overlay and teleport SQL. Inspect SQL before use. The existing rollback changes all five islands.
- **extract** builds a temporary WDT containing only selected destination cells and gathers models and DBCs. Verify converted M2 and WMO dependencies resolve in the reader, including WMO groups and internal doodads. Use vmap4_extractor without `-l` to avoid false blockers. Keep the Risen Depths (7,27) simplification override of 1.4 to stay below 65,535 points. Inspect extract/extract.log for overflows and missing paths on other dense tiles.
- **server** merges extracted outputs in place with shifted 907/909 data. Never shift freshly extracted files again.
- **check** must finish without assertions. Compare land and shore coverage, client/server heights, collision lookups, doodad IDs and navigation grid positions. Check actual paths separately.

## 7. Verify a matched release

1. Assemble an isolated copy of the intended client patch stack. Rebuild base ocean and UI outputs first when needed, then the combined island overlay. Shared DBCs, WDLs and minimap translations are whole-file overrides. Reopen every MPQ through the effective load order, compare hashes and resolve every dependency. Check archive capacity and memory use on the actual client.
2. Compare merged output with the expected island mask plus untouched ocean grids in the isolated volume. Check filenames carefully — .map and .mmtile use row then column, .vmtile uses column then row. Compare coverage with the assembled WDT and explain empty water tiles.
3. Stage reversible SQL for safe test teleports, graveyards, spirit healers, zone links and any changed boundaries. Move spawns, waypoints and transports only where separately sourced and verified. Do not import Retail scenario logic as permanent world spawns. Keep previous standalone destinations working.
4. Compare all shared edge samples, terrain and liquid queries, collision rays, interior floors and path connections. Include untouched islands as regression controls. Investigate every new discrepancy. Verify old and new destinations, no ID collisions, no unreachable coast, no phantom navigation across sea or sky. Save counts, worst deltas and coordinates.
5. In an isolated client and server, sail both ways across every changed seam with passengers, swim and dive at shorelines, fly around the horizon, enter buildings, walk stairs, test NPC routes, die and recover, relog and restart. Check map labels, discovery, lights, texture blending and missing models. Capture screenshots and positions. Repeat on the full stack after each batch.
6. Deliver the placement atlas, donor and ID manifests, conversion reports, patch order, hashes, matched server data, forward and undo SQL, test results and remaining defects.

### Existing regression checks

The handoff reports successful offline checks, installed file comparisons and a clean restart. Fading Island and Azzarfaire were seen in game. Karma was seen before the water fix. Recheck its beach, minimap and water, plus Risen Depths and Experience Island, NPC movement and spirit healers. Inspect underwater graveyards 1854 and 1856. Record pre-existing water shade jumps on Experience Island and Fading Island, Fading's area 10111 naming and Hardluck's missing paths separately. Preserve 772 Fading creatures and existing healer data. The three newer islands have only healers. The known spawn-mask warning on 1461 warrants a spawn readback, not an assumption that loading failed.

## 8. Publish only with separate approval

These names describe the handoff environment. Recheck them before use. For additional frames, expand the backup and install lists to cover every affected map.

1. Confirm WoW is closed and, for server work, no characters are online. Check free space before backing up. Save the winning MPQ, affected maps/vmaps/mmaps including all 1461 files, SQL rows and hashes. Keep a list of newly added files.
2. **Base ocean reinstall removes the island grids.** `make_ocean_maps.py install` replaces 1461 terrain with plain ocean. Restore the island grids afterward. Keep the island MPQ last. Rebuild it after any base map, UI or shared table change because it replaces Light, WorldMapArea, WorldMapTransforms, md5translate.trs and Azeroth.wdl in full.
3. For client-only changes, publish the verified MPQ and compare hashes. No restart is needed. For a coordinated change, install matching client and server data together. The handoff names container `housing-stage` and volume `esteriawow_ac-client-data`, mounted read-only there. Use a temporary writable container for the volume. Copy affected map files and **only missing .vmo names**. The last batch added 76 and deliberately skipped 17 conflicting models. Recompute this comparison each time. Test with the retained models and resolve incompatible geometry through distinct asset names before release.
4. Apply reviewed SQL manually to the verified world database (handoff name `housing_dev_world`). Avoid ALTER TABLE on temporary tables in rollback trials because it commits the transaction. Verify affected rows. Restart housing-stage, wait for “World Initialized”, then restart stage-chat-forward. Compare installed hashes, check logs and repeat travel tests.
5. Roll back to the immediate pre-release backup. Restore matched archives and server files, reverse only this batch's SQL and remove only newly added files confirmed unshared. The original graveyard script lacks an undo. Preserve row snapshots. Never use the five-island teleport rollback for a subset or reload a full world dump over later edits. Consult the handoff's backup section for historical recovery only.

**Suggested order** — full atlas survey → Verdant Wilds pilot → one dense harbor and one high-relief tile → largest constrained continent → remaining continents → remaining expeditions. Prototype Zephras independently once identified. Record each target as surveyed, converted, staged, tested in isolation or Live-accepted only when that evidence exists.
