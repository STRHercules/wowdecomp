#pragma once
#include <cstdint>

#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>

namespace TerrainProjection {
    // Four points in parallel. Preserve Tempest's z, y, x, translation
    // evaluation order and full-precision divide at clip-column boundaries.
    struct Points {
        __m128 x, y, z;
        __m128 Transform(float a, float b, float c, float d) const {
            auto zy = _mm_add_ps(_mm_mul_ps(z, _mm_set1_ps(c)), _mm_mul_ps(y, _mm_set1_ps(b)));
            return _mm_add_ps(_mm_add_ps(zy, _mm_mul_ps(x, _mm_set1_ps(a))), _mm_set1_ps(d));
        }
        template<class Matrix>
        Points View(const Matrix& m) const {
            return { Transform(m.a0,m.b0,m.c0,m.d0), Transform(m.a1,m.b1,m.c1,m.d1),
                     Transform(m.a2,m.b2,m.c2,m.d2) };
        }
    };

    template<class Box, class Matrix>
    bool Bounds(const Box& box, const Matrix& m, float& minX, float& maxX, float& maxY) {
        const auto& b = box.b;
        const auto& t = box.t;
        Points corners{_mm_setr_ps(b.x,t.x,t.x,b.x), _mm_setr_ps(b.y,b.y,t.y,t.y), _mm_set1_ps(b.z)};
        auto low = corners.View(m);
        corners.z = _mm_set1_ps(t.z);
        auto high = corners.View(m);
        if (_mm_movemask_ps(_mm_cmplt_ps(_mm_min_ps(low.z,high.z), _mm_set1_ps(50.f)))) return false;

        auto invLow = _mm_div_ps(_mm_set1_ps(1.f), low.z);
        auto invHigh = _mm_div_ps(_mm_set1_ps(1.f), high.z);
        auto x0 = _mm_mul_ps(low.x, invLow), x1 = _mm_mul_ps(high.x, invHigh);
        auto y = _mm_max_ps(_mm_mul_ps(low.y, invLow), _mm_mul_ps(high.y, invHigh));
        auto maximum = [](__m128 v) {
            v = _mm_max_ps(v, _mm_movehl_ps(v,v));
            return _mm_cvtss_f32(_mm_max_ss(v, _mm_shuffle_ps(v,v,1)));
        };
        minX = -maximum(_mm_sub_ps(_mm_setzero_ps(), _mm_min_ps(x0,x1)));
        maxX = maximum(_mm_max_ps(x0,x1));
        maxY = maximum(y);
        return true;
    }

    template<class Vec, class Matrix>
    void EdgeFirstEight(const Vec* verts, const float* heights, const uint32_t* indices, const Vec& offset,
              const Matrix& m, Vec* out, int32_t* columns) {
        for (int i = 0; i < 8; i += 4) {
            auto a = indices[i], b = indices[i+1], c = indices[i+2], d = indices[i+3];
            Points world{
                _mm_add_ps(_mm_setr_ps(verts[a].x,verts[b].x,verts[c].x,verts[d].x), _mm_set1_ps(offset.x)),
                _mm_add_ps(_mm_setr_ps(verts[a].y,verts[b].y,verts[c].y,verts[d].y), _mm_set1_ps(offset.y)),
                _mm_add_ps(_mm_setr_ps(heights[a],heights[b],heights[c],heights[d]), _mm_set1_ps(offset.z))
            };
            auto p = world.View(m);
            auto inv = _mm_div_ps(_mm_set1_ps(1.f), p.z);
            auto x = _mm_mul_ps(p.x, inv);
            auto scaled = _mm_sub_ps(_mm_mul_ps(x, _mm_set1_ps(64.f)), _mm_set1_ps(.5f));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(columns+i), _mm_cvtps_epi32(scaled));
            float y[4], z[4];
            _mm_storeu_ps(y, _mm_mul_ps(p.y, inv));
            _mm_storeu_ps(z, p.z);
            for (int j = 0; j < 4; ++j) {
                out[i+j].y = y[j];
                out[i+j].z = z[j];
            }
        }
    }
}
#endif
