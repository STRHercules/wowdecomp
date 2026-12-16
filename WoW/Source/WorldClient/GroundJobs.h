#pragma once
#include <algorithm>
#include <array>
#include <execution>
#include <cstdint>
#include <numeric>
#if defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace GroundJobs {
// Synchronous fork/join. Each task owns a contiguous interval. No map
// mutation, GPU API calls or list linking until all tasks have returned.
constexpr unsigned lanes = 64;
template<class Work>
void Run(size_t count, Work work) {
    if (!count) return;
    std::array<unsigned, lanes> ids{};
    std::iota(ids.begin(), ids.end(), 0u);
    const size_t n = std::min<size_t>(lanes, (count + 255) / 256);
#if defined(_M_X64)
    const unsigned mode = _mm_getcsr();
#endif
    std::for_each(std::execution::par, ids.begin(), ids.begin() + n, [&](unsigned id) {
#if defined(_M_X64)
        // Bucket selection uses lrintf. Pool threads can have a different
        // rounding/denormal mode, and must get their own mode back.
        const unsigned previous = _mm_getcsr();
        _mm_setcsr(mode);
#endif
        work(id, count * id / n, count * (id + 1) / n);
#if defined(_M_X64)
        _mm_setcsr(previous);
#endif
    });
}
}
