# Azeroth Remastered port: handoff

Updated: **2026-10-29**. Donor: `R:\Users\Zach\Documents\GitHub\Azeroth-Remastered` (one squashed commit, `4929a78`): a
3.3.5a client with its own Vulkan backend (`wxl/`) and HD effects written against it. We do not take its backend; we port
its effects onto ours through `GxEffects` (see "Why not swap the backend").

## Where things stand

| | State |
|---|---|
| Branch | `azeroth-remastered-hd` (last commit `89980403`: contact shadows, GI, full casters, terrain); **uncommitted**: buildings, grass (`HdMapObj`, `HdDetailDoodad`, `HdGrassWind`, `HdShaderSwap` hooks) |
| Dev client | `G:\3.3.5a - Dev\Wow.exe` = `bin\Win\WowClientRetailInventory.exe` from `build/retail-satchel`; every install backed up in `G:\3.3.5a - Dev\_backups\` |
| Works in game (visuals 2) | AO, Fog (with sun-shadow light shafts), Bloom + sun rays, Grade, HdTime, custom-light fix, Forever data |
| Built, not confirmed in game | Contact shadows (mask now built before the grass), GI, full shadow casters |
| Works in game (material shaders) | Terrain (352 shaders, ~6 s on 15 threads), buildings, grass (dark-in-shade fixed with `hdGrassShadow`; that last build installed, not yet seen in game) |
| Built, installed, not seen in game | Sky (`HdSky`) |
| Built, installed, not seen in game | Point lights (`hdLights`: terrain, and buildings, which the donor lacks) |
| Built, installed, not seen in game | Forever PBR water, stage 1 (`HdWater`: no FFT waves, ripples or planar reflection yet) |
| Not started | the donor's own shadow module |

Everything below is gated on `visuals 2`; Stock (0) and Lumenveil (1) are untouched.

## The pieces

**The switch.** `visuals` cvar (saved): 0 Stock, 1 Lumenveil (default), 2 Azeroth Remastered. `WoW/Source/Ui/Visuals.h`;
the dropdown `WowDecompVisualsDropDown` on the Effects page (`WoW/Source/UIUtil/DistanceOptions.cpp`). Lumenveil only
draws in mode 1.

**Compute in GxEffects** (`Engine/Source/Gx/GxEffects.h`, Vulkan side `.../Vulkan/Effects.cpp`): `Device::Dispatch` with
samplers 0..15, constants 16, storage images 17..24, push constants up to 128 bytes; `CreateStorage`, `CanStore`; and
`Binding::engine`, which samples one of the engine's own textures (a `CGxTex*`, e.g. a sun shadow band) as it is. A pass
may not sample a texture it also writes. GLSL has no BGRA image format, so the passes work on a copy of the world:
`HD/HdFrame.cpp` holds one RGBA16F frame that `Open` copies the world into (or returns, if already open) and `Close`
draws back.

**The effects** (`WoW/Source/WorldClient/HD/`), each the donor's formulas, cvars and tuned defaults (its
`Tools/Pack/Reglages-HD.txt`):

| File | What | cvars (default) |
|---|---|---|
| `HdAO.cpp` | XeGTAO (MIT), temporal | `hdAO` 1, `hdAORadius` 1, `hdAOStrength` .85, `hdAOQuality` 1, `hdAOTemporal` 1, `hdAOHalfRes` 0 |
| `HdContactShadow.cpp` (+`Units`) | screen-space contact shadows; D3D9-only in the donor, translated | `hdContactShadow` 1, `...Length` 1.5, `...Strength` 1, `...Units` 0 |
| `HdGI.cpp` | one-bounce screen-space GI; D3D9-only in the donor, translated | `hdGI` 1, `hdGIRadius` 4, `hdGIStrength` 1 |
| `HdFog.cpp` | Forever volumetric fog, 3 layers, sun-shadow shafts | `hdFog` 1, `hdFogDensity` 3, `hdFogSun` 1, `hdFogAmbient` 4.75, `hdFogShadow` 1 |
| `HdBloom.cpp` | halo + sun rays | `hdBloom` 1, `hdBloomStrength`, `hdBloomThreshold` .7, `hdRays` 1, `hdRaysStrength` |
| `HdGrade.cpp` | Forever colour grading (LUTs) | `hdGrade` 1, `hdGradeStrength` 1, `hdGradeLut` 0 |
| `HdTime.cpp` | time and sun | `hdTime` -1, `hdSunPath` 1, `hdShadowSun` 1, `hdShadowBillboard` 1 |
| `HdForever.cpp` | reads `forever_data` (lights, grading, fog) | `hdForeverForce` 0 |
| `HdCamera.cpp` | the camera the passes use, captured after the opaque models; `ScreenRows` | |

Debug views: `hdAODebug 1`, `hdContactShadowDebug 1|2`, `hdGIDebug 1|2`, `hdFogDebug 1..4`, `hdBloomDebug 1..3`
(red dot = the sun), `hdGradeDebug 1` (**the white line down the centre**: left ungraded, right graded; `0` removes
it). They are not saved, but stay on until set back to 0 or the game restarts.

Status lines: read them in chat with `/run print(GetCVar("hdFogInfo"))` (`/console hdFogInfo` prints nothing in chat).
Each effect has one: `hdAOInfo`, `hdContactShadowInfo`, `hdGIInfo`, `hdFogInfo` (lists the lights, Forever settings and
weights the fog came from), `hdBloomInfo`, `hdGradeInfo`, `hdForeverInfo`.

**Frame order** (`WoW/Source/Ui/WorldFrame.cpp`, `CGWorldFrame` render; the donor's points):

1. `HD::CaptureCamera()` and `HD::AO::World()` after the opaque models (`M2PASS_0`, beside `Lumenveil::OpaqueDone`).
2. `HD::ContactShadowPrepare()` before `CWorldScene::RenderDetailDoodads`: the contact-shadow mask from the depth
   *without* the grass (thin grass seen as a 1-yard slab cast shadows that turned with the camera).
3. After the grass: `HD::ContactShadowRenderOpaque()` applies the mask, `HD::GIRenderOpaque()` bounces, `HD::Frame::Close()`.
4. `HD::Fog::World()` after liquids and weather, before `SpellVisualsTick`.
5. `HD::Bloom::World()`, `HD::Grade::World()`, `HD::Frame::Close()` after `PlayerNameUpdateLate`.

Hooks elsewhere: `HD::ApplyTimeOverride` in `CGWorldFrame::UpdateDayNight`; `hdSunPath` in `DayNight.cpp` (sun position,
skybox minutes); `hdShadowSun`, `hdShadowBillboard` (the donor's leaf-card block) and `HD::ShadowFullCasters` in
`ShadowQuery.cpp`. Cvars are registered in `WoW/Source/Client_CVar.cpp` next to `Lumenveil::Startup`.

**Material shaders** (terrain works in game, 2026-10-29). The donor puts its own HLSL into the client's own shaders: compiled at
start-up with the system's `d3dcompiler_47`, swapped into the `CGxShader`, and on Vulkan used only when a module
translated for that exact bytecode exists. Our backend works the same way (manifest by md5, `Tools/VulkanShaders`), so:
- `HdShaderSwap.cpp`: `ShaderUsable` asks the device (`GxEffects::Device::ShaderKnown`) and, for unknown code, writes it
  to `<VulkanShaders*>\hd-pending\<name>.bin`; `ShaderSetCode` swaps it in.
- `Tools/HdMaterials/install_hd_shaders.py --client "G:/3.3.5a - Dev"` translates the pending blobs (`--extra-vertex/
  --extra-pixel`) into every `VulkanShaders*` folder's manifest. Flow: start the game in visuals 2 once (it writes what it
  lacks), run the tool, restart. The modules match that machine's d3dcompiler, so run it where the game runs.
- Pixel constants past c19 use the translator's existing `pext` block (c20..c115), so the donor's vertex-row trick for
  them is not needed.
- **Terrain** (`HdTerrain.cpp`, the donor's HLSL unchanged: 128 vertex, 224 pixel permutations, all translate): Forever's
  sky/horizon/ground ambient (`hd_forever_ambient.txt`, `HD::ForeverAmbientsAt`), hooked in `CMap::GetTerrainPixelShader`,
  `CMapRenderChunk::GetVertexShader` and after the chunk's vertex constants. cvars `hdTerrainLight` (1; 3 = test view: sun
  after shadow only), `hdLightAmbient`, `hdTerrainHemi`, `hdTerrainInfo`.
- **Buildings** (`HdMapObj.cpp`, works in game): the donor's HLSL and family tables unchanged (7 vertex
  families x 18 distinct codes, 5 pixel kinds x 16; 184 records after folding identical ones), Forever lighting on
  exterior-lit batches with the terrain's hemisphere ratios; the vertex and pixel shader of a batch are swapped as a pair
  (all or nothing), looked up by the shader's name. Hooked in `CMapObj::SelectWorldShaders` and `CMapObj::Initialize`.
  cvars `hdWmoLight` (1; 3 = test view), `hdWmoInfo`.
- **Grass** (`HdDetailDoodad.cpp` + `HdGrassWind.cpp`, works in game): the donor's HLSL (6 vertex, 8 pixel slots)
  with the terrain's Forever lighting, and grass wind and parting around the player (WarcraftXL's algorithm, GPLv3) in
  the vertex shader; all 14 swapped together once per frame. Hooked in `CDetailDoodad::Initialize`,
  `InitializeRenderState`, `SetupVertexShader` and `Destroy`. cvars `hdGrassLight` (1; 3 = test view), `hdGrassWind`,
  `hdGrassWindSpeed` (3), `hdGrassWindDirection` (45), `hdGrassWindStrength` (1), `hdGrassReact` (1),
  `hdGrassReactRadius` (2), `hdGrassInfo`. Not ported: the donor's `hdGrassBuffers` / `hdGrassKeep` (buffer filling, not
  the look). `hdGrassShadow` (0.5, ours): with Forever lighting the shadow cut the sun fully and left a scaled-down
  ambient, so grass under trees went near-black; shaded grass now keeps this share of the sun (0 = the donor's look).
- **Pixel c14/c15 are taken on Vulkan**: `CGxDeviceVulkanDraw.cpp` overwrites them with fixed-function fog on every draw.
  The donor's grass and building flags lived in c15 (the fog's green turned on the test view: black grass); both now use
  c16 like the terrain, which each sets before its own draws. Never give a ported shader a constant in pixel c14/c15.
- **Sky** (`HdSky.cpp`, built and installed 2026-10-29, **not seen in game yet**): Forever's dnsky / dnclouds as 4 new
  shaders (made in the device's shader list, bound with `GxRs_VertexShader/PixelShader` inside `DNSky::Render` /
  `DNClouds::Render`; `RsPop` unbinds). Differences from the donor: pixel constants at c20..c25 (not c200), and the dither's
  pixel position is rebuilt from the clip position (a TEXCOORD) because the translator has no `VPOS`; c25.xy = half the
  target size. cvars `hdSky` (1; 2 = 3.3.5 look, must equal 0; 3 = test view), `hdSkyGlow`, `hdSkyGlowHorizon`,
  `hdSkyGlowSize`, `hdSkyCloudSun`, `hdSkyDither`, `hdSkyInfo`. The 4 blobs are named `HdSky-SkyVS/SkyPS/CloudVS/CloudPS`;
  all four or none (a missing one goes to `hd-pending`, Blizzard sky kept).
- **Point lights** (`HdLights.cpp`, built and installed 2026-10-29, **not seen in game yet**): the client's own M2 point lights (lamps, fires)
  light the terrain per pixel with Forever's light buffer maths, up to 4 per chunk, in the terrain pixel shader (c16.z count,
  c17..c32 the lights, vertex c53 camera origin); the vertex shader then leaves its 3 per-vertex lights out. cvars `hdLights`
  (1; 2 = light path with no light, must equal 0; 3 = test view, lights only), `hdLightsRadius`, `hdLightsInfo`. Hooks:
  `HD::TerrainVertexConstants(sphere, scene, camera)` from `MapRenderChunk`, `HD::LightsForget` in three places in
  `M2Model.cpp`. Grass does not get them (the donor does not either).
- **Point lights on buildings** (ours, not in the donor; built and installed 2026-10-29, **not seen in game yet**): the same
  light maths in the building pixel shaders (`HdMapObj.cpp`), 8 lights (c17..c48, view space) = the nearest to the camera,
  picked once per frame (`HD::LightsForSphere` with a 60 yd sphere on the camera, `limit` 8) since `SelectWorldShaders` has
  no batch bounds. Only exterior-lit batches in the shadowed pixel variants (they carry the view position and normal; with
  shadows off a building gets no lights), and the vertex shader then leaves its per-vertex lights out (c53.w). Same cvars
  (`hdLights`, `hdLightsStrength`). 206 blobs compiled offline (scratch `hd_compile_mapobj.py`, names `HdMapObj-v/p-...`).

- **Forever PBR water** (`HdWater.cpp`, `HdWaterShaders.h` generated by scratch `gen_water_shaders.py`; built and installed 2026-10-29,
  stage 1 seen in game, **FFT waves, ripples and the lake colours not seen yet**): the donor's water HLSL on the client's own water draws.
  Its D3D9 passes became GxEffects: `WaterBeginLiquidPass` (hooked in `CWorldScene::RenderLiquidPass`) copies the world image and depth,
  `HD/Shaders/WaterDepth.frag` makes linear view depth (R32F); results reach the draw through `GxEffects::SetDrawTexture(stage, texture,
  linear, wrap, mips)` (client draws can sample a GxEffects texture; `Effects.cpp`, `CGxDeviceVulkanDraw.cpp`): stages 6 depth, 7 scene,
  8..11 FFT cascades, 12 ripples. Two materials: this client's lakes use `CMaterialWater` (hdWaterInfo's `water N`; the donor never
  replaced it) with a lake shader pair of ours (position-only vertex shader, `main` calling the donor's `ForeverWater()`; game water
  colours from `DayNight` bands as body colour); the procedural water (`CMaterialProcWater`, sea / ocean) uses the donor's pair.
  `HD_FFT` variants add the FFT cascades (`HdWaterWaves.cpp`: the donor's CPU spectrum and FFT, textures remade each update with
  `CreateFilled`) and the ripples (`HdWaterRipples.cpp` + `WaterRipples.frag`: one full-target pass over the live ripples
  `WaterRipple::HdActiveRipples`). Changes to the donor's HLSL: model-view/sun rows at c38..c41 (pixel c14/c15 are the backend's), no
  `VPOS` (pixel position from `ScreenUv(iView)`), the shore fade over `hdWaterShore` yards (c35.z, smoothed; Forever's is 0.5).
  The translator gained `dsx`/`dsy`, `rep`/`endrep`, `break`/`breakc`. 7 blobs `HdWater-VS/PS/PS335/LakeVS/LakePS/PSFft/LakePSFft`
  (offline: scratch `hd_compile_water.py`). cvars `hdWater` (1; 2 = 3.3.5 look for the procedural water only), `hdWaterDebug` 1..7,
  `hdWaterBody`, `hdWaterReflect`, `hdWaterColor`, `hdWaterShore`, `hdWaterWaves`, `hdWaterWaveScale`, `hdWaterRipples`,
  `hdWaterRippleStrength`, `hdWaterInfo` (draw counts per material). Not ported: planar reflection (`HdWaterPlanar`, off in the donor).
  Forever's water data: `Tools/ForeverData/export_forever_water.py "D:/Blizzard/World of Warcraft" "G:/3.3.5a - Dev/forever_data"` writes
  `hd_forever_liquid.txt` (25 PBR water types) and `hd_forever_fft.txt` (23 FFT tiles, 25 types with tiles). Forever has no PBR water table in
  WoWDBDefs: the parameters are columns of `LiquidType` (1.60.1: 3 colours, 38 floats; the PBR types are IDs 12xx, `PBRWater - ...`); the
  slot mapping was found by matching the donor's built-in rows with the real ones (the docstring has it). FileDataIDs (from the
  wow-listfile): LiquidType 1371380, FFTTile 7489860, LiquidTypeXFFTTile 7489861. Without the files the donor's built-in values are used.

**Fixes past the donor.**
- *Custom lights:* the donor fades fog and grading out inside any light Forever lacks. This server's own lights (IDs 5000+,
  `patch-E.mpq`) overlapping a Forever light at full weight flipped the fog a step apart (L5000 and Stormwind's L77 at the
  gate). Nearby lights Forever does not have at all are now skipped (`HD::ForeverHasLight`). Checked at the gate.
- *Full shadow casters:* with `hdShadowSun` 1 the shadows are long and reach the view from casters outside the camera's
  frustum, which the client culls; while long shadows are on, every caster of a band is drawn and the shadow scissor is
  off (the donor's `FullCasters`). Costs shadow-pass time.

## Fireflies (not from the donor; Azeroth Remastered and Lumenveil)

- `HD/HdFireflies.cpp`, `HD/FireflySwarm.h`, shaders `Fireflies.vert/.frag`. Vulkan only, off in Stock.
- Where: over ground whose detail plants are grass, bushes, flowers, shrubs, clover or mushrooms; not on snow, steep slopes, open water
  or under a roof. When: from dusk to dawn, fewer in bad weather, none with the camera under water.
- Each one is a function of its 4 yd cell and the time, so nothing is stored per firefly and they stay put when the camera turns.
- Light: one additive draw with a quad over each one's reach. The shader draws the body and halo, and lights the surface
  behind the pixel from depth, so walls and hills hide them. Up to 1024 on screen, nearest first; they do not use the engine's lights.
- Order: Remastered draws them after its fog and before bloom; Lumenveil draws them after its own passes.
- Settings: Video options, "Esteria Fireflies" (`fireflies`, `firefliesDensity` 0.25-3, `firefliesBrightness` 0.1-3). Status:
  `/run print(GetCVar("firefliesInfo"))`.
- Tests: `firefly_swarm` and `firefly_device` in `Tools/VulkanTests`. On the development PC at 2560x1440 the draw took about 0.14 ms for 194
  and 0.45 ms for 595, without the copies of colour and depth.

## Nature (not from the donor; Azeroth Remastered and Lumenveil)

- `HD/HdNature.cpp`, `HD/NatureLife.h` (how they move and look, and the colours of the leaves), shaders `Nature.vert/.frag`, compiled into
  `Shaders/NatureSpirv.inc`. Vulkan only, off in Stock. One draw just before the fireflies, up to 2048 quads: blossoms, butterflies,
  dragonflies, pollen, dandelion seeds and falling leaves. Nothing is simulated or stored: each is a function of its place and the time.
- Blossoms sit on the plants the client drew this frame (`CMap::s_detailDoodadUpdateList`, age 0), at the top of the plant's model, moved
  by `HD::GrassWindSway`: the grass vertex shader's `GrassOffset` on the CPU. Change one and change the other. They glow at night.
- Butterflies live over plants in the open, dragonflies over fresh water with plants within two cells, pollen over plants; by day (6:00 to
  19:40) and not in bad weather. `HD/HdMeadow.cpp` looks at the ground for them and for the fireflies, in 4-yard cells.
- Leaves fall from placed trees within 50 yards, 16 to 700 a tree by the size of its crown; more in gusts. `NatureLife::Sheds` says by the model's name which trees are leafy, and
  `LeafTint` takes the colours from the installed leaf texture, one new model a second, so a patch that replaces a tree brings its own.
  Not from needles, palms, snowy and dead trees, nor from trees inside a building's own model.
- Birds (`HD/BirdLife.h`) follow the server's clock, so all players see the same: songbirds, eagles and wedges of geese by day (5:10 to
  20:25), gulls over water, crows in the dark lands, vultures over deserts; none in bad weather. They keep to the land's height from
  `HD/HdLand.cpp`, a map of the terrain 1536 yards wide in 12-yard texels. They only fly: none lands, none can be targeted.
- Settings: Video options, "Esteria Nature" (`natureFlowers`, `natureButterflies`, `natureDragonflies`, `naturePollen`, `natureLeaves`,
  `natureBirds`, `natureDensity`, `natureGlow`). Status: `/run print(GetCVar("natureInfo"))`.
- Tests: `nature_life` and `nature_device` in `Tools/VulkanTests`; the second writes pictures. On the development PC at 2560x1440 some 1100
  quads took about 0.1 ms, without gathering them or the copy of the depth. Seen in game 2026-12-26.

## Storms (not from the donor; Azeroth Remastered and Lumenveil)

- `WorldClient/Storms.h` is where they are: a 2600-yard grid that drifts 5 yards a second with the map's prevailing wind. Each cell may
  hold one storm (drizzle, rain or thunderstorm) that lives up to 45 minutes. It is a pure function of the map and the server's clock,
  so every player with the same `stormAmount` sees the same storms and the server knows nothing of them.
- `WorldClient/StormFronts.cpp` makes the client's own weather of the one overhead, each frame, through `Weather::Drive`: rain, snow or
  dust by the zone's climate (`AreaClimate.cdbc`, `Storms::ZoneHumidity`), the grey sky, wind, wet ground, the rain loops, flashes and
  thunder that arrives late by its distance. Weather the server sends wins; only its "clear" leaves the sky to the storms. Set
  `ActivateWeather = 0` in the worldserver's configuration, or its random weather covers whole zones over them. Not in instances.
- `HD/HdStorm.cpp`, `HD/StormView.h`, `Shaders/Storm.frag` (compiled into `StormSpirv.inc`): the four nearest storms within 7000 yards
  as cloud with rain under it, their inner lightning, and bolts to the ground. Vulkan only. They fade out as you come under them.
  Under a closed sky the others are not drawn either, and their grey is the zone's haze without most of its colour (`HD::Greyed`).
- Some thunderstorms carry hail in bursts, where it is over 3 degrees; `HdNature.cpp` draws the stones, which land where the rain does.
- Hard snow is a blizzard and hard dust a sandstorm: a gale, flakes that fly (`Snow.cpp`) and air one cannot see far in (`HdMist.cpp`).
- Hurricanes are on a 16000-yard grid of their own, up to 3400 yards in radius: rain in arms, wind around a calm eye with a wall of cloud
  about it. `LivingWind::StormWind` gives the world's wind the storm's. In cold lands they are blizzards.
- With `LivingWind` on, rain and snow go with the wind and not always to the south (`Rain.cpp`, `Snow.cpp`).
- Settings: Video options, "Esteria Storms" (`rollingStorms`, `stormDistant`, `stormHail`, `stormHurricanes`, `stormAmount`, `stormFlash`, `stormThunder`). To try them:
  `/console stormTest 3` brings a thunderstorm over you (1 drizzle, 2 rain, 4 hail, 5 blizzard, 6 a small hurricane, 0 ends it). Status: `/run print(GetCVar("stormInfo"))`.
- Tests: `storms` and `storm_device` in `Tools/VulkanTests`; the second writes pictures. On the development PC at 2560x1440 three storms
  and a bolt took about 1 ms, without the copy of the depth. Seen in game 2026-12-26, not heard.

## Mist (not from the donor; Azeroth Remastered and Lumenveil)

- `WorldClient/GroundMist.h` is when and where: morning mist (4:00 to 10:00) in the hollows and over water, on some 60% of the mornings;
  banks of fog that roll with the prevailing wind, mostly at night and in the morning. By the zone's humidity; wind and rain break it up.
  A function of the map and the server's clock. (`WorldClient/Mists.h` is the original client's own class and has nothing to do with it.)
- `HD/HdMist.cpp`, `HD/MistView.h`, `Shaders/Mist.frag` (compiled into `MistSpirv.inc`): a march of 18 steps over the land's map
  (`HD/HdLand.cpp`), after the far storms, before the blossoms. Vulkan only. It is on top of the fog either pack has of its own. Nothing
  well under the terrain, and none close to the camera in a house.
- Settings: Video options, "Esteria Mist" (`morningMist`, `rollingFog`, `mistAmount`). To try them: `/console mistTest 1` is morning mist
  now, 2 a bank that rolls over you, 0 ends it. Status: `/run print(GetCVar("mistInfo"))`.
- Tests: `mist_device` in `Tools/VulkanTests` writes pictures. On the development PC at 2560x1440 mist with two banks took about 1.8 ms;
  a frame without any draws nothing. Seen in game 2026-12-26.

## Night sky (not from the donor; Azeroth Remastered and Lumenveil)

- `HD/HdNightSky.cpp`, `HD/NightSky.h` (what is in the sky and where), shaders `Nebula.frag`, `NightSky.frag`, `NightSprite.vert/.frag`,
  compiled into `Shaders/NightSkySpirv.inc`. Vulkan only, off in Stock.
- Order: `DayNight::RenderSky` draws it in place of the stock star model; the moon, the sky's colours and the clouds then go over it. It
  gives way to the stock stars when it cannot draw.
- Stars: some 7400, denser along the Milky Way, plus nine constellations (Runeblade, Dragon, White Stag, Silver Hammer, Moon Mother,
  Frost Wolf, Voyager, Frozen Crown, Murloc). They turn once a day about a pole in the north and shift with the date. First ones at
  19:45, all by 21:45, gone by 5:45 (the stock ones: 22:30 to 4:30). Fewer in bad weather.
- Milky Way and nebulae: one 2048 x 1024 map made on the first frame in the world. Its shader's loops have a bound the driver cannot
  know; unrolled they took it 2.7 s to compile instead of 0.2 s.
- Shooting stars and the comet follow the computer's UTC clock, so players see the same ones. A comet every 45 days, for 9 nights.
- Settings: Video options, "Esteria Night Sky" (`nightSky`, `nightSkyStars`, `nightSkyNebula`, `nightSkyMeteors`, `nightSkyLines`). To see a
  comet now: `/console nightSkyComet 2`; to see night now: `/console hdTime 23`. Status: `/run print(GetCVar("nightSkyInfo"))`.
- Limits: zones with a skybox of their own do not draw the stars, so they do not get this sky either.
- Tests: `night_sky` and `night_sky_device` in `Tools/VulkanTests`; the second writes pictures. On the development PC at 2560x1440 the draw
  took about 0.07 ms, without the copy of the depth. Seen in game 2026-12-26.

## forever_data

(Water: see the Forever PBR water entry above, `export_forever_water.py`.)

Grading and fog read WoW Forever's lighting tables, which the donor keeps out of its repo. `Tools/ForeverData/
export_forever_data.py` rebuilds them, read only, from an installed Forever client (`wow_classic_beta`) through
`RetailAssetProbe` in CASC local mode:

    python Tools/ForeverData/export_forever_data.py "D:/Blizzard/World of Warcraft" "G:/3.3.5a - Dev/forever_data"

Build 1.60.1.70124: 626 lights, 282 grading keys over 8 LUTs, 9413 fog layers; 229 lights have fog and 163 grading.
Tables by FileDataID: Light 1375579, LightData 1375580 (`ColorGradingFileDataID`), LightDataGlobalVolumeFog 7492879
(unnamed fields: the donor's "column N" is `Field_1_60_1_69876_N`, flags 22, layer 23). Lights match by ID and map (the
284 IDs both clients have are the same lights). Layouts in `Tools/ForeverData/definitions` (WoWDBDefs); a newer Forever
build may need newer ones. Without `forever_data` beside `Wow.exe`, Grade and Fog do nothing.

## Building and shaders

- Material shaders: the client compiles the donor HLSL with the system `d3dcompiler_47` and swaps it into the engine's
  `CGxShader` (`HdShaderSwap`); unknown code goes to `<VulkanShadersRetail>\hd-pending\<name>.bin`. Then
  `python -I Tools/HdMaterials/install_hd_shaders.py --client "G:/3.3.5a - Dev" --glslang <abs path>/build/tools/glslang/bin/glslang.exe`
  (absolute glslang path, Windows form) translates them into both shader sets. Offline compiles are byte-identical, so
  blobs can be compiled ahead (scratch scripts `hd_compile*.py`: regex out the `R"HLSL(...)` pieces, D3DCompile via
  ctypes with the same macros and `D3DCOMPILE_OPTIMIZATION_LEVEL3`) and dropped into `hd-pending` before running it.
  Debug a translation with `Tools/VulkanShaders` `bls.translate.main([... '--names', 'X:0', '--extra-pixel', dir, '--print'])`.

- Client: `cmake --build build/retail-satchel --config Release --target WowClient`, then copy
  `bin\Win\WowClientRetailInventory.exe` over `G:\3.3.5a - Dev\Wow.exe` (back it up first, game closed).
- Shaders: GLSL in `HD/Shaders/` (`Grade`, `Copy`, `Bloom`, `Fog`, `AO` + `XeGTAO.glsl`, `ContactShadow`, `GI`), compiled
  into the committed `Spirv.inc` (32 modules) by `python Compile.py <glslang.exe>`; an entry's extra fields are `-D`
  defines (one source, several passes). glslang is not installed; 16.6.0 from the KhronosGroup GitHub release works.
- `RetailAssetProbe` (for the exporter): `cmake --build build/retail-satchel --config Release --target RetailAssetProbe`.

## Known limits

- Contact shadows are screen space: only what is on screen casts, and thin objects are taken as 1 yard thick.
- Not ported: G-buffer normals for AO (`hdAONormals`; no G-buffer here), the Cata water plane in the fog, the donor's
  D24 compare paths (this backend's shadow maps are R32F).
- `lumenveilTime` only applies in visuals 1; use `hdTime` in mode 2.
- Not compared against the donor's own screenshots: our `forever_data` is rebuilt, not the donor's files.
- Licence: the donor files carry `GPL-3.0-or-later`, Lumenveil's `Core` is GPL-2.0. Decide before shipping both.

## Next

1. Check `hdGrassShadow` in game (Goldshire road under the trees, `hdGrassLight 1`), then commit buildings + grass.
2. Check `hdLights` in game (a lamppost at night: `hdLights 3` shows only the lights; `hdLights 2` must equal `hdLights 0`).
3. **Water**: stage 1 of Forever PBR is in (above); left: FFT waves, ripples, the liquid/FFT exports. Cata water (`HdCata*`) is not ported. Largest: the Cata mirror replays the frame
   inside the donor's backend, and Cata water needs its `patch-w.mpq`. Lumenveil's water hook in `Liquid::CRenderer::Flush`
   is the likely entry point.

## Why not swap the backend

Could the donor's `wxl/` backend replace ours for every mode? Not wholesale: `GxEffects` (so all of Lumenveil) sits on our
backend's internals (frame, depth copies, `pipelines::ForgetBound`), our backend carries Retail work the donor lacks
(`VulkanShadersRetail`, Retail model and mount fixes, unit outline, loot beam), and about 277 shared files differ. A spike
(a CMake option building `wxl/` and `hd/` instead of `Vulkan/`, Stock only) would size it; it is only worth it for the
donor's performance work (depth pyramid, doodad batching).
