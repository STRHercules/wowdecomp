# Vulkan regression tests

From the repository root on Windows with MSVC and CMake:

```powershell
cmake -S Tools/VulkanTests -B build/vulkan-texture-tests -A x64
cmake --build build/vulkan-texture-tests --config Release
ctest --test-dir build/vulkan-texture-tests -C Release --output-on-failure
```

The registry test needs no Vulkan driver or client data. It tracks 40,000 synthetic image
handles, crosses the former 16,384-image limit, checks allocation failure rollback, and
verifies lookup, metadata, deletion, wrapped probe chains, and reinitialization.

Pass `-DVULKAN_TEXTURE_DEVICE_TEST=ON` when configuring to also run a driver test.
It opens a hidden window, creates 20,000 simultaneous one-pixel images, releases and
replaces alternating images, then checks that all 30,000 allocations were destroyed.
It requires a Vulkan-capable GPU and driver but no client data or server connection.

`firefly_swarm` checks where and how the night fireflies fly and needs no GPU. `firefly_device`, built with the same
option, draws them over a made-up meadow, checks what they light and what hides them, and writes `firefly_device.ppm`.
Run it with `2560 1440 1024` to time a dense scene at that size.

`night_sky` checks how the sky turns, its stars, constellations, shooting stars and comets, and needs no GPU.
`night_sky_device`, built with the same option, draws them behind made-up hills, checks where they land and what hides
them, and writes `night_sky_*.ppm`.

`nature_life` checks how blossoms, butterflies, dragonflies, pollen, leaves, birds and hail move and how many there are, and needs no
GPU. `nature_device`, built with the same option, draws them over a painted meadow, checks what hides them, and writes
`nature_*.ppm`.

`storms` checks how often it rains and storms, that nothing jumps, where lightning strikes, and when there is mist, and needs no GPU.
`storm_device`, built with the same option, draws far storms and bolts over a painted plain, checks that hills hide them, and
writes `storm_*.ppm`. `mist_device` does the same for mist, fog and blizzards over a valley (`mist_*.ppm`).

## Rigid M2 hardware instancing

Set `VULKAN_RIGID_SHADERS` to a directory containing the Retail manifest and its
translated SPIR-V. For example, from a shell with `WOW_CLIENT` set to the client directory,

```powershell
cmake -S Tools/VulkanTests -B build/rigid -A x64 "-DVULKAN_RIGID_SHADERS=$env:WOW_CLIENT/VulkanShadersRetail"
cmake --build build/rigid --config Release
ctest --test-dir build/rigid -C Release -V
```

The hidden-window test draws synthetic triangles with Color_T1:11 and Combiners_Add.
It compares the packed and instanced color buffers byte for byte, checks coverage at
2, 11 and 64 placements, verifies counters and exercises rejected input followed by
valid draws. It bypasses M2 scene selection and does not benchmark gameplay.

The Vulkan instancing switch requests grouping even when `M2BatchDoodads` is off.
It leaves the saved preference alone. For a packed versus instanced comparison,
leave `M2BatchDoodads` enabled in both runs. Start in Vulkan and use
`/console M2RigidInstancing 1` to enable hardware instancing for compatible batches.
Use `/console M2RigidInstancing 0` to restore the default packed path. Hold camera,
detail distance and farclip fixed. After each change discard the first 10-second
window, then compare several complete windows in Logs/WorldPerf.log and Logs/vulkan.log.
Check rigid instances and draws per frame, skips, model time and frame time.
The Vulkan log confirms the active switch at startup and after changes. While enabled,
it counts opaque sections, batch-compatible sections, grouped sections, rigid candidates
and fallbacks per frame. Zero rigid instances means the scene did not exercise the path. Inspect repeated
props, outlines, lighting and transitions during movement. Restart between runs
when comparing memory use because previously expanded mesh buffers can stay resident.

## Pooled submission comparison

Run the Release fixture on an idle GPU. Pass the shader directory from the same
client installation used for the other Vulkan device tests.

```powershell
python Tools/VulkanTests/submission_bench.py build/codex-rigid-test/Release/rigid_device.exe <shader-directory> --runs 5 --output build/submit.json
```

Each run starts a fresh process in an isolated temporary working directory.
Each workload compares the original path with verified pipeline reuse, pooled
vertex rebasing and finer palette version tracking in ABBA order. Both paths
use the same executable and device. The baseline retains the new code's
dispatch checks and stamp sizes. Each trial times CPU recording and drain
for 8,807 indexed draws, including a mid-pass clear. GPU readback checks the
final eleven placements outside the timed section. The grouped case moves
the vertex binding every eight draws. Pooled changes it every draw. Changing
also alternates depth writes, changes a matrix and writes unique uniforms.
The first quartet per process and workload is excluded. The table prints
independent medians, the median within-quartet percentage saved and positive
quartet counts. These samples cover submission only. They exclude game
simulation, scene visibility, animation and presentation.
