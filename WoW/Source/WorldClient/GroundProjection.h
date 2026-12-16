#pragma once
#include "TerrainProjection.h"
#include <algorithm>
#include <cmath>

namespace GroundProjection {
// Only the screen span can be computed ahead of the ordered occluder walk.
// A box near the camera bypasses the height test; a frustum miss never passes.
struct Span {
    int first = 0, last = -1;
    float top = 0;
    bool inView = false;

    bool Visible(const float* heights) const {
        if (!inView) return false;
        if (first > last) return true;
        for (int i = first; i <= last; ++i)
            if (top > heights[i]) return true;
        return false;
    }

    template<class Box, class Matrix>
    static Span Project(bool inside, const Box& box, const Matrix& matrix) {
        Span s;
        s.inView = inside;
#if defined(_M_X64) || defined(__SSE2__)
        float left, right;
        if (inside && TerrainProjection::Bounds(box, matrix, left, right, s.top)) {
            s.first = std::max(0, int(std::lrintf(left * 64.f - .5f)) + 192);
            s.last = std::min(383, int(std::lrintf(right * 64.f - .5f)) + 193);
        }
#endif
        return s;
    }
};
}
