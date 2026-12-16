#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <chrono>

namespace ModelPreparation {
    constexpr unsigned blockSize = 48, minimum = 2048, maxModels = 16384, maxBatches = 65536;
    // Bits 0..2 are the ordered render passes. Bit 3 is the group list.
    constexpr unsigned PassMask(bool grouped, bool transparent, bool projected, bool above, bool below) {
        if (grouped) return 8;
        if (!transparent) return 1;
        if (projected) return below ? 4 : 2;
        return (above ? 2u : 0u) | (below ? 4u : 0u);
    }
    struct Block {
        unsigned begin, end, offset;
    };
    // One output per batch at most. The owner emits split copies later.
    template<class Input>
    Block Range(const std::vector<Input>& inputs, unsigned i) {
        const auto begin = i * blockSize;
        return {begin, std::min(begin + blockSize, unsigned(inputs.size())), inputs[begin].offset};
    }
    // Below this size dispatch and ordered publication dominated local tests.
    inline bool WorthDispatch(size_t models, unsigned batches) {
        return models >= minimum && batches >= 4096;
    }
    inline unsigned jobs = 0, offMain = 0, checked = 0, mismatches = 0;
    inline bool disabled = false;

    // Include collection, dispatch, join and ordered merge in the comparison.
    // Ignore audits and small scenes. Alternate adjacent large frames to
    // reduce bias from camera direction, frame slot and warmup.
    struct Trial {
        unsigned samples = 0, hold = 0;
        double timings[2][32]{};
        double serialNs = 0, parallelNs = 0;
        bool winner = false;
        bool Parallel() const {
            return !disabled && (hold ? winner : (samples % 4 == 1 || samples % 4 == 2));
        }
        void Observe(unsigned batches, double ns, bool parallel) {
            if (disabled || batches < 1024 || parallel != Parallel()) return;
            if (hold) { --hold; return; }
            timings[parallel][samples / 2] = ns / batches;
            if (++samples != 64) return;
            for (auto& t : timings) std::sort(t, t + 32);
            serialNs = (timings[0][15] + timings[0][16]) * .5;
            parallelNs = (timings[1][15] + timings[1][16]) * .5;
            winner = parallelNs < serialNs * .95;
            hold = 1200;
            samples = 0;
        }
    };
    inline Trial trial;
}
