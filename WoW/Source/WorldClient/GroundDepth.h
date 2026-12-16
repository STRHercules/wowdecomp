#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace GroundDepth {
struct Sphere { float x, y, z, radius; };
struct View {
    // Camera-relative row-vector transform to Vulkan clip space before Y flip.
    float m[16];
    uint32_t width, height;
    float left, top, right, bottom, minZ, maxZ;
    bool Hidden(const Sphere& s, const float* tiles) const {
        const float nearLimit = 8.f + s.radius;
        if (!(s.radius > 0 && s.x*s.x + s.y*s.y + s.z*s.z > nearLimit*nearLimit) ||
            !width || !height || !(right > left && bottom > top && maxZ > minZ)) return false;
        float x0 = 1.f, y0 = 1.f, x1 = 0, y1 = 0, nearest = 1.f;
        for (unsigned i = 0; i < 8; ++i) {
            const float x = s.x + (i&1 ? s.radius : -s.radius);
            const float y = s.y + (i&2 ? s.radius : -s.radius);
            const float z = s.z + (i&4 ? s.radius : -s.radius);
            auto p = [&](int k) { return x*m[k] + y*m[4+k] + z*m[8+k] + m[12+k]; };
            const float w = p(3);
            if (!(w > 0.f) || !std::isfinite(w)) return false;
            const float u = .5f + .5f*p(0)/w, v = .5f - .5f*p(1)/w, d = p(2)/w;
            if (!(u >= 0 && u <= 1 && v >= 0 && v <= 1 && d > 0 && d <= 1)) return false;
            x0 = std::min(x0,u); x1 = std::max(x1,u);
            y0 = std::min(y0,v); y1 = std::max(y1,v);
            nearest = std::min(nearest, d);
        }
        // One whole tile of padding. Never extrapolate across a screen edge.
        const int cols = (width+7)/8, rows = (height+7)/8;
        const int l = int((left+x0*(right-left))*width/8)-1;
        const int r = int((left+x1*(right-left))*width/8)+1;
        const int t = int((top+y0*(bottom-top))*height/8)-1;
        const int b = int((top+y1*(bottom-top))*height/8)+1;
        if (l < 0 || r >= cols || t < 0 || b >= rows) return false;
        const float limit = minZ + nearest*(maxZ-minZ) - 0.000001f;
        for (int j=t; j<=b; ++j)
            for (int i=l; i<=r; ++i) {
                const float d = tiles[j*cols+i];
                if (!(d > 0.f && d < limit)) return false;
            }
        return true;
    }
};
}
