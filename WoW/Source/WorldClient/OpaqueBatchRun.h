#pragma once
#include <cstdint>

namespace WmoRun {
    inline bool enabled = true;
    inline uint64_t submitted = 0, merged = 0;

    // Preserve draw order, portal visibility and lighting partitions. The caller
    // already selected the first batch's material and its vertex/index buffers.
    template<class Draw, class Batch, class Cull>
    void Extend(Draw& draw, Batch* batches, uint32_t& i, uint32_t end, bool firstView, Cull culled) {
        const auto& first = batches[i];
        if (!draw.m_count || draw.m_count % 3) return;
        while (i + 1 < end) {
            auto& next = batches[i + 1];
            if (next.m_texture != first.m_texture || ((first.m_flags ^ next.m_flags) & 15) ||
                (!firstView && (next.m_flags & 0xF0)) || !next.m_indexCount || next.m_indexCount % 3 ||
                uint64_t(draw.m_start) + draw.m_count != next.m_indexStart ||
                uint64_t(draw.m_count) + next.m_indexCount > UINT32_MAX || culled(&next)) break;
            next.m_flags |= 0xF0;
            draw.m_count += next.m_indexCount;
            if (next.m_vertexStart < draw.m_minIndex) draw.m_minIndex = next.m_vertexStart;
            if (next.m_vertexEnd > draw.m_maxIndex) draw.m_maxIndex = next.m_vertexEnd;
            ++i;
        }
    }
}
