#pragma once
#include <cstdint>
#include <algorithm>
#include <chrono>

// Render-thread API. Only the Vulkan command writes move to the worker.
// Resource ownership, constant snapshots and descriptor updates stay local.
namespace GxRecording {
    inline bool enabled = true;
    inline uint64_t queued = 0;
    // Compare adjacent frames in ABBA order so neither mode always gets
    // the same frame slot. Time includes the final queue drain.
    struct Trial {
        unsigned minimum = 1024;
        unsigned warm = 0, samples = 0, hold = 0;
        double times[2][64]{};
        double serialUs = 0, workerUs = 0;
        bool winner = false, large = false;
        bool UseWorker() const {
            if (!large || warm < 64) return false;
            if (hold) return winner;
            return samples % 4 == 1 || samples % 4 == 2;
        }
        void Observe(uint64_t draws, double us, bool threaded, bool ran) {
            large = draws >= minimum;
            if (!large) return;
            if (hold) {
                if (!--hold) samples = 0;
                return;
            }
            if (warm < 64) { ++warm; return; }
            // A small view between samples can force one serial frame.
            if (threaded != UseWorker()) return;
            if (threaded && !ran) {
                winner = false;
                hold = 1800;
                return;
            }
            times[threaded][samples / 2] = us / double(draws);
            if (++samples != 128) return;
            for (auto& group : times) std::sort(group, group + 64);
            serialUs = (times[0][31] + times[0][32]) * 0.5;
            workerUs = (times[1][31] + times[1][32]) * 0.5;
            winner = workerUs < serialUs * 0.98;
            hold = 1800;
        }
    };
    
    inline int mode = 2;
    inline uint64_t submitted = 0;
    void Begin();
    void Drain();
    void End();
    struct Scope {
        Scope() { Begin(); }
        ~Scope() { End(); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };

    // Each pass has its own crossover. Count deltas so one pass cannot
    // contribute draws to another pass's timings or reporting interval.
    struct Pass {
        Trial trial;
        uint64_t draws = 0, recorded = 0;

        template<class Draw>
        void Run(bool vulkan, int policy, Draw draw) {
            if (!vulkan || policy == 0) {
                draw();
                return;
            }
            const bool threaded = policy == 1 || trial.UseWorker();
            const auto previous = enabled;
            enabled = threaded;
            const auto first = submitted, before = queued;
            const auto start = std::chrono::steady_clock::now();
            {
                Scope recording;
                draw();
            }
            enabled = previous;
            draws += submitted - first;
            recorded += queued - before;
            if (policy == 2) {
                const auto elapsed = std::chrono::steady_clock::now() - start;
                trial.Observe(submitted - first, std::chrono::duration<double, std::micro>(elapsed).count(),
                              threaded, queued != before);
            }
        }

        const char* Status(int policy) const {
            if (!policy) return "off";
            if (!draws) return "idle";
            if (policy == 1) return "forced";
            if (!trial.large) return "small";
            if (!trial.hold) return "sampling";
            return trial.winner ? "worker" : "serial";
        }
    };
    inline Pass buildings, terrain, opaque, alpha2;
    // These passes typically stay below 1024 draws, even in a dense view.
    // Include queue drain cost in the same independent crossover trials.
    inline Pass alpha1{Trial{384}}, water{Trial{384}};
inline double alpha1Ms = 0, alpha2Ms = 0, waterMs = 0;
    inline int sceneMode = 2;
    bool WorldLayer(bool restore);
    inline bool reuseWorld = true, restored = false, cameraChanged = false;
    inline uint64_t captures = 0, reused = 0;
}
