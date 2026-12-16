#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>

// Cold paths only. Count calls and elapsed microseconds in one exchange so
// worker completions cannot race the frame reset. Nested costs overlap.
namespace TurnCosts {
    inline double capSleepMs = 0;
    inline unsigned backgroundFrames = 0;
    enum Event { Purge, MapObjects, Areas, TileWait, TileLoad, TilePurge, Definitions,
                 Props, Entities, TextureWait, Upload, Pipeline, Uniform, Mesh, MeshFill, ListGrowth, Count };
    inline std::atomic<uint64_t> totals[Count]{};
    struct Scope {
        using Clock = std::chrono::steady_clock;
        Event event;
        Clock::time_point start;
        explicit Scope(Event e) : event(e), start(Clock::now()) {}
        ~Scope() {
            auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
            totals[event].fetch_add((uint64_t(1) << 32) + uint64_t(us), std::memory_order_relaxed);
        }
    };
    // The main thread brackets the opaque pass, including its worker join.
    // Attribute only completions within that interval to the pass.
    inline uint64_t opaque[Count]{};
    struct OpaquePass {
        uint64_t before[Count];
        OpaquePass() {
            for (int i = TextureWait; i < Count; ++i)
                before[i] = totals[i].load(std::memory_order_relaxed);
        }
        ~OpaquePass() {
            for (int i = TextureWait; i < Count; ++i)
                opaque[i] += totals[i].load(std::memory_order_relaxed) - before[i];
        }
    };
    struct Sample {
        uint64_t model[Count]{};
        uint64_t values[Count];
        Sample() {
            for (int i = 0; i < Count; ++i) {
                values[i] = totals[i].exchange(0, std::memory_order_relaxed);
                model[i] = opaque[i];
                opaque[i] = 0;
            }
        }
        double modelMs(Event e) const { return double(uint32_t(model[e])) / 1000.0; }
        double ms(Event e) const { return double(uint32_t(values[e])) / 1000.0; }
        unsigned calls(Event e) const { return unsigned(values[e] >> 32); }
    };
}
