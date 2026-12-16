#pragma once
#include <chrono>
#include <cstdint>

namespace FrameBudget {
    // Exclusive wall times. The boundary sits inside paint, so split active
    // scopes at the boundary rather than charging them to the next frame.
    enum Phase { Between, Paint, Update, Setup, Cull, Clear, Animate, Shadows,
        Terrain, Ocean, Buildings, Depth, Horizon, Sky, Units, Liquids,
        PostScene, Opaque, Effects, Grass, Transparent, Water, Spells, Composite,
        Present, Glare, Names, Bloom, Loot, Extensions, Outline, Chat, Fog, Ffx, Count };
    inline constexpr const char* names[] = {"between","paint","update","setup","cull",
        "clear","animate","shadows","terrain","ocean","buildings","depth","horizon",
        "sky","units","liquids","postScene","opaque","effects","grass","transparent",
        "water","spells","composite","present","glare","names","bloom","loot",
        "extensions","outline","chat","fog","ffx"};
    static_assert(sizeof(names)/sizeof(*names) == Count);
    using Clock = std::chrono::steady_clock;
    struct Sample {
        double ms[Count]{};
        double Total() const {
            double sum = 0;
            for (double x : ms) sum += x;
            return sum;
        }
        Phase Largest() const {
            Phase best = Between;
            for (int i = 1; i < Count; ++i) if (ms[i] > ms[best]) best = Phase(i);
            return best;
        }
    };
    struct Timeline {
        Clock::time_point last{};
        Phase current = Between;
        Sample sample{};
        void Switch(Phase next, Clock::time_point now) {
            sample.ms[current] += std::chrono::duration<double,std::milli>(now - last).count();
            last = now;
            current = next;
        }
        Sample Take(Clock::time_point now) {
            Switch(current, now);
            Sample result = sample;
            sample = {};
            return result;
        }
    };
    inline thread_local Timeline timeline;
    struct Scope {
        Phase previous;
        explicit Scope(Phase p) : previous(timeline.current) { Set(p); }
        void Set(Phase p) { timeline.Switch(p, Clock::now()); }
        ~Scope() { Set(previous); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };
}
