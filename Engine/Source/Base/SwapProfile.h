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
    COUNT
};

inline const char* const names[COUNT] = { "timers", "input", "poll", "queue", "idle", "paint", "world", "render",
    "present", "ui", "events", "async", "msgs", "opens" };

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
    std::chrono::steady_clock::time_point start;

    // enable = false makes the scope a no-op (calls off the main thread).
    explicit Scope(Phase p, const char* n = nullptr, bool enable = true)
        : phase(p), name(n), counted(enable && on), timed(counted && depth[p]++ == 0) {
        if (timed) {
            start = std::chrono::steady_clock::now();
        }
    }

    ~Scope() {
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
