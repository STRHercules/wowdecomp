# World homes (Azeroth houses)

One house per account, placed anywhere allowed in the open world, shared by all of the account's characters.
Server: `EsteriaWoW/modules/mod-esteria-housing/src/HousingWorldHome.inc`. Addon: `Addons/EsteriaHousing/WorldHome.lua`
(the **World Home** button in the Neighborhood window).

## What it is

- The world home is its own slot, separate from neighborhood plots. It holds a house: a **new** one, or a **mirror** of a
  house the account already has (the same rooms and decor; its exterior look is copied from that house's first plot).
- Only the exterior stands in the world. Its front door mat enters the house's normal instanced interior; leaving puts you
  back at the door.
- Everyone sees every world home. No faction limits.

## Placing

Stand where the front door should face and press **Place here**. The house is built in front of you, its door turned
toward you. **Preview** shows it for 30 seconds first (to everyone nearby). The server checks every rule again on Place:

| Rule | Default |
|---|---|
| Allowed maps (`WorldHome.Maps`) | 0, 1, 530, 571, 1820 |
| Area flags refused | capital, city, slave capital, sanctuary, arena |
| Extra refused areas/zones (`WorldHome.BlockedAreas`) | none |
| Footprint radius (terrain height samples, trees and buildings ignored; no water) | 14 yd x house scale |
| Height spread inside the footprint | 6 yd |
| Distance to another world home | 80 yd |
| No quest giver, vendor, trainer or other service NPC, and no object other than plain doodads, within (from the walls) | 20 yd (`SpawnClearance`) |
| No plain monster or herb/ore/fishing node within (from the walls) | 2 yd (`MonsterClearance`) |
| No flight master within / dungeon entrance (area trigger) within | 60 yd / 40 yd |
| On foot, out of combat, alive, not swimming or flying | — |

GMs with GM mode on skip the area, spacing and spawn checks (never the ground checks).

**Placement** has the plot window's keys: move north/south/east/west (up to 15 yd from the spot in front of you),
raise or lower (15 yd), turn 15° and resize (x0.5–x1.5); Shift for quarter steps. Before placing each key re-shows the
preview and Place builds it there; on a standing home the keys move it within 15 yd of where it was placed, every rule
checked again, for free.

**Style** picks the house style: "Its own look" keeps the look of the chosen house's plot; any other style (the retail
ones and the converted GLB houses below) builds it in that style.

## GLB houses

Converted at full detail (no decimation: Meshy's own vertices, UVs and texture, a wide M2 skin) by `Tools/ArcadeProp`
(`build.py` PROPS, folder `Houses`; Blender only makes the collision hull). Each is a house style of one piece; the door
is part of the model and the front door mat lies 1 yd in front of it. They are offered on neighborhood plots too.

| Style | House | Size | Display / GO entry |
|---|---|---|---|
| 90012 | Blue Hearth Inn | 22 yd wide | 3610021 / 9610601 |
| 90022 | Lionheart Manor | 24 yd wide | 3610022 / 9610602 |
| 90032 | Lioncrest Manor | 22 yd wide | 3610023 / 9610603 |
| 90042 | Lioncrest Inn (Apartments) | 26 yd tall | 3610024 / 9610604 |
| 90052 | Runic Clockwork Seal (Vault) | 8 yd across, sunk 1 yd | 3610025 / 9610605 |
| 90062 | Stonebound Gate | 8 yd wide | 3610026 / 9610606 |
| 90072 | Terran Command Center | 22 yd wide | 3610027 / 9610607 |
| 90082 | Terran Barracks | 18.6 yd wide | 3610028 / 9610608 |
| 90092 | Terran Starport | 18.4 yd wide | 3610029 / 9610609 |
| 90102 | Terran Supply Depot | 15.9 yd wide | 3610030 / 9610610 |
| 90112 | Terran Factory | 17 yd wide | 3610031 / 9610611 |
| 90122 | Terran Bunker | 11.1 yd wide | 3610032 / 9610612 |
| 90132 | Protoss Nexus | 23.4 yd wide | 3610033 / 9610613 |
| 90142 | Protoss Gateway | 21.8 yd wide | 3610034 / 9610614 |
| 90152 | Zerg Hatchery | 24.6 yd wide | 3610035 / 9610615 |
| 90162 | Zerg Spawning Pool | 16.5 yd wide | 3610036 / 9610616 |
| 90172 | Zerg Spire | 11.1 yd wide | 3610037 / 9610617 |
| 90182 | Terran Orbital Command | 22 yd wide | 3610038 / 9610618 |
| 90192 | Terran Planetary Fortress | 25 yd wide | 3610039 / 9610619 |
| 90202 | Terran Engineering Bay | 18.4 yd wide | 3610040 / 9610620 |
| 90212 | Terran Armory | 13.4 yd wide | 3610041 / 9610621 |
| 90222 | Terran Fusion Core | 16.6 yd wide | 3610042 / 9610622 |
| 90232 | Terran Ghost Academy | 13.4 yd wide | 3610043 / 9610623 |
| 90242 | Terran Refinery | 19.8 yd wide | 3610044 / 9610624 |
| 90252 | Terran Missile Turret | 5.6 yd wide | 3610045 / 9610625 |
| 90262 | Terran Sensor Tower | 6 yd wide | 3610046 / 9610626 |
| 90272 | Terran Tech Lab | 11.9 yd wide | 3610047 / 9610627 |
| 90282 | Terran Reactor | 12.4 yd wide | 3610048 / 9610628 |
| 90292 | Terran Tech Reactor | 11.5 yd wide | 3610049 / 9610629 |
| 90302 | Terran Merc Compound | 16 yd wide | 3610050 / 9610630 |
| 90312 | Terran Science Facility | 17 yd wide | 3610051 / 9610631 |
| 90322 | Terran Hive Mind Emulator | 9.8 yd wide | 3610052 / 9610632 |
| 90332 | Terran Perdition Turret | 7.3 yd wide | 3610053 / 9610633 |
| 90342 | Terran Auto-Turret | 6.4 yd wide | 3610054 / 9610634 |
| 90352 | Rustic Cottage Farm | island, 48 yd wide | 3610055 / 9610635 |
| 90362 | Lunar Sanctuary | island, 48 yd wide | 3610056 / 9610636 |
| 90372 | Alliance Floating Manor | island, 48 yd wide | 3610057 / 9610637 |
| 90382 | Floating Island Estate | island, 48 yd wide | 3610058 / 9610638 |

The vault seal and the Stonebound Gate are themselves the front door (gameobject type 10 with the front door script):
click anywhere on them to go in.
SQL: `mod-esteria-housing/sql/world/housing_glb_houses_world.sql` (re-apply after regenerating `housing_world.sql`, which
clears the exterior tables). Art: `Patch-ZzzzzzzzzzzEsteriaArcade.MPQ` in the Dev client.

## The style browser

`Addons/EsteriaHousing/Styles.lua`: the Style button of the World Home window and of the neighborhood Plot window opens every
style as a tile with its 3D model (it turns under the mouse), under tabs by category, nine to a page, sorted by name.

- The category is `housing_exterior_style.category` (Vanilla by default, StarCraft, Custom, Floating), sent as the last field of
  `whstyle`. A new value is a new tab; nothing else needs changing.
- A tile shows `World\Esteria\Houses\Preview\<style>.m2`, a small still model with its own small textures, cut off at the ground. build.py writes
  it for the StarCraft II buildings; `Tools/ArcadeProp/previews.py` puts the stock houses together from their WMO pieces (with
  one of their doors) and thins out the .glb ones; install.py packs its output as `previews=<out_dir>`. A style without one
  shows its name only.

## Floating islands

The styles of the category `Floating` are a house on an island. The server treats them apart (`Floating(style)`):

- They are placed at the player's own height, flying or standing, the rim 4 yd in front of them. Water, slopes and missing
  ground don't matter; only land rising more than 4 yd over the lawn refuses them. Cities, spacing to other homes, flight
  masters and entrances count at any height; creatures and objects only from 20 yd below the lawn to 35 yd above it.
- The way up is flying (the owner also has Go). World homes only: neighborhood plots don't offer them.
- `sink` in build.py is the height of the lawn, the model's origin in the game. No foundation.
- Nobody falls: whoever logs in on an island, leaves its house or uses Go hangs at their height for 8 seconds (gravity off) while the
  client loads it, with Slow Fall on top. Who stands on one that is packed up, moved or a preview that ends gets Slow Fall
  (`SettleTick`).
- They keep every triangle of their source (1.8 to 4.4 million). Collision is a 24,000 triangle copy:
  `export_blender.py <glb> <hull.json> - 24000`.

## StarCraft II buildings

`Tools/ArcadeProp/sc2_house.py` reads an `.m3` from the installed game and hands `build.py` the building as it stands, at
its original triangle count:

    python Tools/ArcadeProp/build.py CommandCenter "E:/Blizzard/StarCraft II" - <out_dir>
    python Tools/ArcadeProp/install.py CommandCenter=<out_dir>

- It needs `sc2fetch` (`Extensions/ASECM3/tools/sc2fetch`, path in `SC2FETCH`) and the ASECM3 inspectors in
  `build/asec-m3`.
- A new building is one `sc2(...)` line in `build.py`: the model, the mesh regions that are the building itself (one `.m3`
  also holds its upgrades, scaffolding and effects), its width (4.34 yd to a StarCraft unit keeps them in proportion),
  where the mat's door is, measured from the model, and `gain` (the game lights its dark textures harder than WoW does).
  `turn` brings a side door to the front (the Bunker), `team` is the team colour (blue; purple for Zerg).
- Kept: the diffuse with the team colour baked in, the insignia decal, the glowing parts and one looping animation. Not
  kept: normal maps, specular light and particles. Collision is the building's own mesh at rest, so moving parts don't push.
- `sequence` is the animation it loops: `Stand`, or `Stand Work` (producing a unit) for the Terran ones whose `Stand` is
  still, `Stand Attached Work` for the add-ons. The Command Center only pulses its lights; the Bunker, the Sensor Tower and
  the turrets have no idle animation in the game either. The bones are
  sampled 15 times a second (7 for loops over 10 s, 60 for those under 2.5 s) as whole transforms on a global loop, so they run whatever state the
  gameobject is in. build.py stops if a key is more than 0.05 yd from the game's pose.
- They start without a foundation (`housing_exterior_style.foundation` = 0). Switched on, it is one convex pad,
  which reaches under the door mat too.
- Every structure a Terran can build in multiplayer is here, with the campaign's Merc Compound, Science Facility, Tech
  Reactor, Hive Mind Emulator and Perdition Turret. Skins, scenery and mission props are not.
- `install.py` keeps its backups in `E:/EsteriaBackups` (`PROP_BACKUPS`): the art archive is 2 GB, built there and
  then swapped in, so the client's drive only needs room for what it grows by.

## Foundations

A house on uneven ground gets a stone skirt from its base down into the terrain, drawn by the client
(`Extensions/Foundation`), so no placement looks like it floats. A cap over the outline closes it from above, and the
walls and cap join the client's movement collision (`CMap::s_extraFacets`, local player only; the server and creatures
don't know the skirt).

- `Tools/ArcadeProp/build.py` writes `<model>.foundation` beside each GLB house's model (not the sunken vault): the ground
  outline of the bottom yard of the mesh, traced and simplified, with a texture (`MM_GREYSTONE_06`) and how far up the
  model the skirt starts (0.25 yd). install.py packs it with the model.
- Stock houses (retail WMO `base` pieces in exterior.tsv) get theirs from `Tools/ArcadeProp/stock_foundations.py`: it
  reads each base from the client's decoded retail cache, outlines the house below 0.5 yd grown 0.2 yd outward (retail
  plinths reach a yard underground; a skirt on their edge hides inside them), starts the skirt 5 cm under the floor, and writes `World\Esteria\Houses\Retail\<fdid>.foundation` (the Retail source answers every `retail\` name,
  so the client looks there for a `retail\<fdid>` model). Packed into Patch-ZzzzzzzzzzzEsteriaArcade.MPQ. A base the
  client never loaded is not in the cache (7835491, Spirited Grimtide Manse (Small), on 2026-12-10): view it once in
  game, rerun, repack.
- Any gameobject whose model has that sibling file gets a skirt: the outline is moved by the object's world matrix, the
  terrain under it sampled a yard apart, and the wall reaches 0.6 yd below the ground. It is rebuilt when the house
  moves and retried while the terrain under it is still streaming in.
- It is shaded with the zone's current light and fogged by distance, like the scene around it.
- The owner switches it on or off (the checkbox in the World Home window's Foundation row; verb `foundation 0|1`, and the
  last field of `preview`/`place`). Until they pick, the style decides: `housing_exterior_style.foundation`, 1 for all but
  the StarCraft II buildings; neighborhood plots always follow the style. Off is bit 0x80 of `housing_world_home.skirt` and
  art kit 255, under which the client neither draws the skirt nor makes it solid; a door mat that would lie on it is laid
  on the terrain instead.
- The owner picks the stone (World Home window, Foundation row; free on a standing home, verb `skirt`). The server keeps
  it in `housing_world_home.skirt` and sends it as every piece's art kit, 200 + index (no GameObjectArtKit row, so the
  client does nothing else with it). `World\Esteria\Houses\Foundation.styles` (`Tools/ArcadeProp/Foundation.styles`)
  lists one texture per style in the order of the server's `SkirtNames`; any other art kit keeps the outline's own.

## Finding homes

- The Neighborhood window's My Homes lists the world home under its own "In the World" header; its Go (verb `go`)
  teleports the owner to 3 yd outside the front door mat, facing the house (an apartment: its building's door), with
  the window's usual travel rules (`TravelBlock`). The window asks `wh status` quietly on open, so the World Home window
  stays closed.
- `Addons/EsteriaHousing/MinimapHomes.lua` asks `wh pins` every 10 s and on each loading screen; the server answers
  with every standing world home on the asker's map (`whpin` x y owner state: open to you, closed, locked, yours). Pins
  are placed from `EsteriaHousing_GetPlayerPosition`, follow a rotating minimap, and assume outdoor zoom.

## Apartments

GMs place apartment buildings at fixed spots with `.apartment add [units]` (default 12, at most 24): a Lioncrest Inn
(`Apartment.Style`) 16 yd in front of the GM, its door toward them. `.apartment list` shows them with how many units
are rented; `.apartment remove` takes down the closest one within 60 yd once nobody rents there (`.worldhome pack` near
it moves a tenant out). Buildings live in `housing_apartment_building` and stand on the map from startup. `.apartment move` puts the closest one (60 yd) where `.apartment add` would, tenants and all; `.apartment nudge forward [side] [up] [turn]` fine-tunes it (yards along its own facing: forward out of its door, side to its left; turn in degrees anticlockwise). `.apartment skirt [n]` sets its foundation stone (no n lists them; saved in its `skirt` column). The Apartments window (`Addons/EsteriaHousing/ApartmentGM.lua`, `/apartments` or the World Home window's GM-only button) does all of this with keys: Place new, Move here, Remove, nudge keys along the building's facing (0.5 yd, 0.25 yd up, 5 degrees; Shift a fifth), the foundation cycler and its tenants. Its verbs are `wh gm...`, refused below GameMaster, and share the commands' code (AptAdd, AptMove, AptNudge, AptSkirt, AptRemove).

The building's front door mat opens a menu:

- **Rent a unit** with a new home, or for one of your houses (its rooms and decor), for the move-in fee. A unit **is**
  the account's one world home: you can't rent while a world home stands, or place one while you rent.
- **Go up to your apartment**: your own unit's instanced interior.
- **Knock at unit N (name)**: a neighbour's unit, if they have opened their house to you.

Rent works like upkeep: paid weekly from the same coffer, the unit locks when it can't be paid, and after `PackUpWeeks`
owed weeks the tenant is moved out (rooms, decor and coffer kept). Apartments have no condition and need no materials.
**Move out** in the World Home window frees the unit.

| Setting | Default |
|---|---|
| `Apartment.MoveInFee` | 50 g, covers the first week |
| `Apartment.WeeklyRent` | 25 g a week |
| `Apartment.Units` | 12 per building |
| `Apartment.Style` | 90042 (Lioncrest Inn) |

## Upkeep

All tunable in `esteria_housing.conf`:

| Setting | Default |
|---|---|
| `WorldHome.PlacePrice` | 250 g once per placement |
| `WorldHome.WeeklyUpkeep` | 50 g a week, paid from the home's **coffer** |
| `WorldHome.MaxPrepaidWeeks` | 12 (the coffer holds at most 12 weeks) |
| `WorldHome.PackUpWeeks` | 4 missed weeks, then the house is packed up |
| `WorldHome.WeeklyWear` | 20 condition points a week (100 = perfect) |
| `WorldHome.DisrepairSurcharge` | +50 % upkeep while condition is 0 |
| `WorldHome.Materials` | `item:points` list, see the conf file |

- A new home starts with one week paid and condition 100.
- Each week the coffer pays. If it can't, the week is **owed** and the home is **locked**: nobody, the owner included,
  can go in through its door. Depositing gold pays what's owed first and unlocks it.
- After `PackUpWeeks` owed weeks the exterior is removed and the spot freed. The house, rooms and decor are kept; the
  owner can place it again (a new placement fee, owed weeks forgiven, coffer kept).
- Materials (wood, cloth bolts, leather, bars, stone) refill **condition**. Low condition never locks a home; at 0 the
  upkeep costs more.
- Server downtime doesn't count: on startup every due date moves forward by how long the realm was down.
- The owner gets mail when the home locks, a week before it's packed up, and when it's packed up. On login they're told
  if it's locked or the coffer can't cover next week.

## Not yet

- Exterior customizing in place (style, parts): the look is copied when placing. Re-place to change it.
- Per-style footprint: the vault uses the same 14 yd site checks as a house.
- Server collision for retail-style exteriors: monsters and line of sight ignore their walls (the GLB houses have a
  collision hull). The 20 yd spawn clearance keeps monsters away from the house.

## In-game checklist (Live, 2026-12-10 build)

1. Neighborhood window → **World Home** (or `/worldhome`): the window opens with "You have no world home yet."
2. In Stormwind: **Preview** says homes can't be built in a city.
3. In open Elwynn, away from NPCs: **Preview** shows a house in front of you for 30 s, door toward you.
4. **Place here** (250 g): the house stays; relog and it's still there; `.worldhome info` (GM) shows it.
5. Click the front door mat: you enter your house's interior; leaving puts you back at the door.
6. Deposit 100 gold: the coffer shows it, and **Deposit** greys out at 12 weeks.
7. **Repair** with some Linen Cloth bolts or Copper Bars after condition drops (or set `cond` lower in the DB to test).
8. **Pack up**: the house disappears; **Place here** again offers the same house.
9. Style → each GLB house: **Preview** shows it full detail, door toward you; the mat in front enters.
10. Style → Runic Clockwork Seal: it lies flush in the ground; clicking it enters.
11. As a GM outside Stormwind: `.apartment add 6`; the Lioncrest Inn appears with its door toward you.
12. Another account (no world home): click the building's mat → **Rent a unit with a new home** (50 g); the World Home
    window shows "Unit 1"; the mat now offers **Go up to your apartment**. Others see **Knock at unit 1**.
13. **Move out** in the window: unit 1 is free again on the menu.

Logs: `docker logs housing-stage | grep housing:` (each placement and pack-up logs a line).
