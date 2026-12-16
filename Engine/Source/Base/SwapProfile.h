#ifndef BASE_SWAP_PROFILE_H
#define BASE_SWAP_PROFILE_H

#include <chrono>
#include <cstdint>
#include <cstring>

// Not in the original: seamless-ocean frame profiler. While Client.cpp samples the seconds after a map handoff
// (SwapProfile::on), main-thread hot paths add their time here so a slow tick can say what filled it. Only the
// outermost call of each phase counts; phases nest (WORLD runs inside IDLE, RENDER and PRESENT inside PAINT).
namespace SwapProfile {

enum Phase {
    TIMERS,  // IEvtTimerDispatch (network and UI timers)
    INPUT,   // IEvtInputProcess
    POLL,    // SynthesizePoll
    QUEUE,   // IEvtQueueDispatchAll
    IDLE,    // SynthesizeIdle (game update)
    PAINT,   // SynthesizePaint (draw + present)
    WORLD,   // CWorld::Update
    RENDER,  // CWorld::Render
    PRESENT, // GxScenePresent
    UI,      // CSimpleTop::OnLayerUpdate (OnUpdate scripts)
    EVENTS,  // FrameScript_SignalEvent
    ASYNC,   // async read completion callbacks (model/texture setup on the main thread)
    MESSAGE, // one window message (OsGuiProcessMessage + DispatchMessage), named by its id
    FILES,   // SFile::OpenEx
    // CWorld::Render's stages and the tile streaming (WorldPerf.log, always on)
    CULL,      // sort table, portals and map object groups culled, models sorted
    ANIMATE,   // the M2 scene's time and animation
    SHADOWS,   // CShadowQuery::Update
    TERRAIN,   // CWorldScene::RenderChunks
    OCEAN,     // the open ocean past the tiles
    BUILDINGS, // CWorldScene::RenderMapObjDefGroups
    HORIZON,   // CWorldScene::RenderHorizon
    SKY,       // portals and the sky
    UNITS,     // CWorldScene::RenderEntitys
    WATER,     // liquids
    STREAM,    // CMap::PrepareUpdate (tiles loaded, purged and prepared)
    MODELS,    // CGWorldFrame::OnWorldRender: the M2 scene's opaque pass (doodads, units)
    HDFX,      // ambient occlusion, contact shadows, GI, volumetric fog, bloom and grading
    GRASS,     // detail doodads
    ALPHA,     // the M2 scene's transparent passes, liquids, weather and barriers
    SPELLS,    // spell visuals, particles and the sorted transparent draw list
    ANIMMT,    // CM2Scene::Animate: AnimateMT over the worker pool (inside animate)
    ANIMST,    // ... AnimateST, main thread
    ANIMLIGHT, // ... SetupLighting, main thread
    ANIMLIST,  // ... draw element construction and sorting
    ANIMTIME,  // AdvanceTime, including cache maintenance and callbacks
    ANIMHOOK,  // model extension callbacks
    ANIMGROUP, // doodad grouping within ANIMLIST
    ANIMSORT,  // pass sorting within ANIMLIST
    // Nested CPU costs within CULL.
    CULLCHUNKS, CULLOBJECTS, CULLPROPS, CULLOCCLUSION, CULLCOVERAGE, CULLPREP, CULLGROUPS, CULLMODELS,
    COUNT
};

inline const char* const names[COUNT] = { "timers", "input", "poll", "queue", "idle", "paint", "world", "render",
    "present", "ui", "events", "async", "msgs", "opens", "cull", "animate", "shadows", "terrain", "ocean", "buildings",
    "horizon", "sky", "units", "water", "stream", "models", "hdfx", "grass", "alpha", "spells", "animmt", "animst", "animlight", "animlist",
    "animtime", "animhook", "animgroup", "animsort",
    "cullchunks", "cullobjects", "cullprops", "cullocclusion", "cullcoverage", "cullprep", "cullgroups", "cullmodels" };

// Not in the original: the same phases summed all the time for Logs\WorldPerf.log (World.cpp WorldPerfTick), with
// depths of their own so the swap samples above are not disturbed.
inline bool perfOn = true;
inline double perfMs[COUNT];
inline uint32_t perfCalls[COUNT];
inline int32_t perfDepth[COUNT];

inline bool on = false;
inline double ms[COUNT];
inline uint32_t calls[COUNT];
inline int32_t depth[COUNT];
inline char slowName[COUNT][160]; // the slowest named call per phase (FILES, ASYNC)
inline double slowMs[COUNT];

inline void Reset() {
    std::memset(ms, 0, sizeof(ms));
    std::memset(calls, 0, sizeof(calls));
    std::memset(slowMs, 0, sizeof(slowMs));

    for (auto& name : slowName) {
        name[0] = '\0';
    }
}

struct Scope {
    Phase phase;
    const char* name;
    bool counted;
    bool timed;
    bool perfCounted;
    bool perfTimed;
    std::chrono::steady_clock::time_point start;

    // enable = false makes the scope a no-op (calls off the main thread).
    explicit Scope(Phase p, const char* n = nullptr, bool enable = true)
        : phase(p), name(n), counted(enable && on), timed(counted && depth[p]++ == 0),
          perfCounted(enable && perfOn), perfTimed(perfCounted && perfDepth[p]++ == 0) {
        if (timed || perfTimed) {
            start = std::chrono::steady_clock::now();
        }
    }

    ~Scope() {
        if (perfCounted) {
            perfDepth[phase] -= perfDepth[phase] > 0;

            if (perfTimed) {
                perfMs[phase] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                perfCalls[phase]++;
            }
        }

        if (!on) {
            depth[phase] = 0;
            return;
        }

        if (!counted) {
            return;
        }

        depth[phase] -= depth[phase] > 0;

        if (!timed) {
            return;
        }

        double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        ms[phase] += elapsed;
        calls[phase]++;

        if (name && elapsed > slowMs[phase]) {
            slowMs[phase] = elapsed;
            std::strncpy(slowName[phase], name, sizeof(slowName[phase]) - 1);
            slowName[phase][sizeof(slowName[phase]) - 1] = '\0';
        }
    }
};

} // namespace SwapProfile

#endif
