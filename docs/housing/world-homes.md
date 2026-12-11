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

The vault seal is itself the front door (gameobject type 10 with the front door script): click anywhere on it to go in.
SQL: `mod-esteria-housing/sql/world/housing_glb_houses_world.sql` (re-apply after regenerating `housing_world.sql`, which
clears the exterior tables). Art: `Patch-ZzzzzzzzzzzEsteriaArcade.MPQ` in the Dev client.

## Foundations

A house on uneven ground gets a stone skirt from its base down into the terrain, drawn by the client
(`Extensions/Foundation`), so no placement looks like it floats. A cap over the outline closes it from above, and the
walls and cap join the client's movement collision (`CMap::s_extraFacets`, local player only; the server and creatures
don't know the skirt).

- `Tools/ArcadeProp/build.py` writes `<model>.foundation` beside each GLB house's model (not the vault): the ground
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
