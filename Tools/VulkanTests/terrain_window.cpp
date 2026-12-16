#include "WoW/Source/WorldClient/TerrainStreamRadius.h"
#include <cstdio>
#include "Engine/Source/Gx/GxRigid.h"
#include "Engine/Source/Gx/GxTerrainBudget.h"
#include "Engine/Source/Base/FrameBudget.h"
#include "WoW/Source/WorldClient/GroundJobs.h"
#include "WoW/Source/WorldClient/GroundProjection.h"
#include "WoW/Source/WorldClient/GroundDepth.h"
#include <thread>
#include <limits>
#include "WoW/Source/LiquidSystem/LiquidOrder.h"
#include "WoW/Source/WorldClient/TerrainVisibility.h"
#include "WoW/Source/WorldClient/OpaqueBatchRun.h"
#include "WoW/Source/WorldClient/TerrainHorizon.h"
#include "Engine/Source/Model2/WorldDoodads.h"
#include "Engine/Source/Model2/ModelPreparation.h"

static bool CheckRuns() {
    struct Draw { uint32_t m_start, m_count, m_minIndex, m_maxIndex; };
    struct Batch { uint32_t m_indexStart, m_indexCount, m_vertexStart, m_vertexEnd, m_texture, m_flags; };
    for (unsigned test = 0; test < 10; ++test) {
        Draw d{9, 6, 4, 8};
        Batch b[] = {{9,6,4,8,2,0xf1}, {15,3,2,12,2,1}, {18,6,1,19,2,1}};
        uint32_t i = 0;
        if (test == 1) b[1].m_texture++;
        if (test == 2) b[1].m_flags++;
        if (test == 3) b[1].m_indexStart++;
        if (test == 4) b[1].m_indexCount--;
        if (test == 5 || test == 6) b[1].m_flags |= 0xf0;
        auto before = b[1].m_flags;
        WmoRun::Extend(d, b, i, test == 7 ? 2 : 3, test == 6,
            [&](Batch* p) { return (test == 8 && p == b+1) || (test == 9 && p == b+2); });
        if (test == 0 || test == 6) {
            if (i != 2 || d.m_count != 15 || d.m_minIndex != 1 || d.m_maxIndex != 19 || b[2].m_flags != 0xf1) return false;
        } else if (test == 7 || test == 9) {
            if (i != 1 || d.m_count != 9 || d.m_minIndex != 2 || d.m_maxIndex != 12 || b[2].m_flags != 1) return false;
        } else if (i || d.m_count != 6 || b[1].m_flags != before) return false;
    }
    return true;
}

static bool CheckVisibility() {
    using namespace TerrainVisibility;
    float heights[384]{};
    uint8_t mask[384]{};
    int identity[2]{};
    auto* a = reinterpret_cast<CMapChunk*>(&identity[0]);
    auto* b = reinterpret_cast<CMapChunk*>(&identity[1]);
    struct Draw {
        int* m_material;
        int* m_settings;
        int* m_geomFactory;
        struct { float d3; } m_transform;
    };
    Draw low{identity, identity, identity, {1}}, high{identity, identity, identity, {2}};
    Draw other{identity+1, identity, identity, {3}};
    Draw* draws[]{&other, &low, &high, &low};
    Liquid::DrawOrder order;
    if (order.Sort(draws, 4, true) || order.sorted[0].index != 2 ||
        order.sorted[1].index != 1 || order.sorted[2].index != 3 ||
        order.sorted[3].index != 0 || !order.Sort(draws, 4, true)) return false;
    if (order.Sort(draws, 4, false) || order.sorted[0].index != 1) return false;
    high.m_transform.d3 = -1;
    if (order.Sort(draws, 4, false) || order.sorted[0].index != 2) return false;
    high.m_geomFactory = identity + 1;
    if (order.Sort(draws, 4, false) || order.sorted[0].index != 1) return false;
    if (order.Sort(draws, 1, false) || order.Sort(draws, 0, false)) return false;
    LiquidOrder water;
    auto* first = reinterpret_cast<CChunkLiquid*>(a);
    auto* second = reinterpret_cast<CChunkLiquid*>(b);
    OrderedInput<CChunkLiquid> waterInput;
    waterInput.current = {first, second};
    waterInput.Start(true, heights, mask);
    waterInput.Finish();
    waterInput.current = {first, second};
    if (!waterInput.Match(true, heights, mask) || waterInput.Match(false, heights, mask)) return false;
    mask[17] = 1;
    if (waterInput.Match(true, heights, mask)) return false;
    mask[17] = 0;
    waterInput.current = {second, first};
    if (waterInput.Match(true, heights, mask)) return false;
    waterInput.Start(false, heights, mask);
    waterInput.Finish();
    waterInput.current = {first, second};
    if (waterInput.Match(true, heights, mask)) return false;
    water.entries = {{first, 63}, {second, 0}, {first, 2}};
    std::vector<int> linked;
    auto link = [&](CChunkLiquid* liquid, int bucket) {
        linked.push_back(bucket + (liquid == second ? 100 : 0));
    };
    water.Replay(2, link);
    water.Replay(2, link); // dry chunk
    water.Trim(); // order diverged, replace suffix
    water.entries.push_back({second, 7});
    water.Restart();
    water.Replay(3, link);
    if (linked != std::vector<int>{63,100,63,100,107}) return false;
    water.Restart();
    water.Trim();
    if (!water.entries.empty()) return false;
    // The grid wraps, but neither an alias nor a recycled pointer may
    // inherit another chunk's bounds.
    Tag tag{a, generation};
    if (!tag.Matches(a) || tag.Matches(b)) return false;
    ++generation;
    if (tag.Matches(a)) return false;
    if (Cell(8, 9) != Cell(264, 265) || Cell(8, 9) == Cell(9, 8)) return false;
    std::vector<bool> visited(65536);
    for (unsigned y = 890; y < 1133; ++y)
        for (unsigned x = 128; x < 371; ++x) {
            auto cell = Cell(x, y);
            if (cell >= visited.size() || visited[cell]) return false;
            visited[cell] = true;
        }
    Input input;
    input.current = {a, b};
    if (input.Match(true, heights, mask)) return false;
    input.Start(true, heights, mask);
    input.Finish();
    input.current = {a, b};
    if (!input.Match(true, heights, mask) || input.Match(false, heights, mask)) return false;
    input.current = {b, a};
    if (input.Match(true, heights, mask)) return false;
    input.current = {a};
    if (input.Match(true, heights, mask)) return false;
    input.current = {a, b};
    mask[383] = 1;
    if (input.Match(true, heights, mask)) return false;
    mask[383] = 0;
    heights[0] = 0.001f;
    if (input.Match(true, heights, mask)) return false;
    input.before.Apply(heights, mask);
    if (!input.Match(true, heights, mask)) return false;
    input.Start(false, heights, mask);
    if (input.Match(true, heights, mask)) return false;
    resourceClock = 32.0;
    if (Expired(2, 30) || !Expired(1, 30) || !Expired(29, 2) || Expired(30, 2)) return false;
    Hit x{a,true,1}, y{a,true,2};
    if (x == y || !(x == Hit{a,true,1}) || x == Hit{a,false,1} || x == Hit{b,true,1}) return false;
    stable = true;
    Verify(false);
    if (stable || !failed || mismatches != 1) return false;
    std::puts("Terrain cache: view, order, membership, clip data, expiry and invalidation passed");
    return true;
}

static bool CheckProjection() {
#if defined(_M_X64) || defined(__SSE2__)
    using GroundProjection::Span;
    struct Vec { float x,y,z; };
    struct Box { Vec b,t; };
    struct Matrix { float a0,a1,a2,b0,b1,b2,c0,c1,c2,d0,d1,d2; };
    const Matrix identity{1,0,0,0,1,0,0,0,1,0,0,0};
    float heights[384]{};
    Box box{{-1,0,50},{1,1,51}};
    const auto span = Span::Project(true,box,identity);
    if (!span.Visible(heights) || Span::Project(false,box,identity).Visible(heights)) return false;
    std::fill_n(heights,384,1.f);
    if (span.Visible(heights)) return false;
    heights[span.last] = -1;
    if (!span.Visible(heights)) return false;
    heights[span.last] = 1;
    box.b.z = 49;
    if (!Span::Project(true,box,identity).Visible(heights)) return false;
    std::vector<Box> boxes;
    for (int i=-6000;i<=6000;++i) {
        float x = float(i)/8.f, y = float(i%37), z = 49.f + float((i+6000)%220);
        boxes.push_back({{x,y,z},{x+7,y+4,z+10}});
    }
    std::vector<Span> projected(boxes.size());
    GroundJobs::Run(boxes.size(), [&](unsigned, size_t begin, size_t end) {
        for (auto i=begin;i<end;++i) projected[i] = Span::Project(true,boxes[i],identity);
    });
    for (size_t i=0;i<boxes.size();++i) {
        auto& b = boxes[i];
        float left, right, top;
        bool seen = true;
        if (TerrainProjection::Bounds(b, identity, left, right, top)) {
            int first = int(std::lrintf(left*64.f-.5f))+192;
            int last = int(std::lrintf(right*64.f-.5f))+193;
            if (first < 384 && last >= 0) {
                seen = false;
                for (int j=std::max(0,first); j<=std::min(383,last); ++j)
                    if (top > heights[j]) { seen = true; break; }
            }
        }
        if (seen != projected[i].Visible(heights)) return false;
        heights[i%384] = float(int(i%81)-40)/100.f;
    }
    std::puts("Parallel clip tests: 12001 boxes, changing heights, near and edge cases passed");
#endif
    return true;
}

static bool CheckGroundJobs() {
    for (unsigned count : {0u,1u,255u,256u,257u,4096u,17752u,22908u,65536u}) {
        std::array<size_t,GroundJobs::lanes> begin{}, end{};
        std::array<std::thread::id,GroundJobs::lanes> owners{};
        std::vector<unsigned> distances(count);
        GroundJobs::Run(count,[&](unsigned lane, size_t first, size_t last) {
            begin[lane] = first;
            end[lane] = last;
            owners[lane] = std::this_thread::get_id();
            for (size_t i=first; i<last; ++i)
                distances[i] = unsigned(std::lrintf(float(i)*0.03f-0.5f));
        });
        size_t cursor = 0;
        unsigned helpers = 0;
        for (unsigned i=0; i<GroundJobs::lanes && end[i]; ++i) {
            if (begin[i] != cursor || end[i] <= cursor || end[i] > count) return false;
            if (owners[i] != std::this_thread::get_id()) ++helpers;
            cursor = end[i];
        }
        if (cursor != count) return false;
        for (unsigned i=0; i<count; ++i)
            if (distances[i] != unsigned(std::lrintf(float(i)*0.03f-0.5f))) return false;
        if (count == 22908) std::printf("Ground jobs: %u blocks off main thread\n",helpers);
    }
    return true;
}

static bool CheckDepth() {
    GroundDepth::View v{};
    v.m[0] = v.m[5] = 1;
    v.m[10] = 0.01f;
    v.m[15] = 1;
    v.width = v.height = 128;
    v.right = v.bottom = v.maxZ = 1;
    float grid[256];
    std::fill_n(grid,256,0.3f);
    GroundDepth::Sphere s{0,0,50,.05f};
    if (!v.Hidden(s,grid)) return false;
    if (v.Hidden({0,0,7,.1f},grid) || v.Hidden({.99f,0,50,.05f},grid)) return false;
    for (float z : {1.f, .5f, .4995f, 0.f, std::numeric_limits<float>::quiet_NaN()}) {
        grid[8*16+8] = z;
        if (v.Hidden(s,grid)) return false;
    }
    grid[8*16+8] = .3f;
    grid[6*16+6] = 1.f;
    if (v.Hidden(s,grid)) return false;
    grid[6*16+6] = .3f;
    v.m[15] = -1;
    return !v.Hidden(s,grid);
}

int main() {
    {
        namespace P = ModelPreparation;
        for (unsigned flags = 0; flags < 32; ++flags) {
            const bool grouped = flags & 1, transparent = flags & 2, projected = flags & 4;
            const bool above = flags & 8, below = flags & 16;
            unsigned expected = 0;
            if (grouped) expected |= 8;
            else if (transparent) {
                if (projected ? !below : above) expected |= 2;
                if (below) expected |= 4;
            } else expected |= 1;
            if (P::PassMask(grouped, transparent, projected, above, below) != expected) return 52;
        }
        if (P::WorthDispatch(P::minimum-1, 4096) || P::WorthDispatch(P::minimum, 4095) ||
            !P::WorthDispatch(P::minimum,4096)) return 46;
        for (unsigned n : {1u, 47u, 48u, 49u, 1536u, 4097u, P::maxModels}) {
            struct Input { unsigned offset; };
            std::vector<Input> work;
            unsigned offset = 0;
            for (unsigned i = 0; i < n; ++i) {
                work.push_back({offset});
                offset += 1 + i%5;
            }
            unsigned cursor = 0, written = 0;
            for (unsigned j = 0; j*P::blockSize < n; ++j) {
                const auto block = P::Range(work,j);
                if (block.begin != cursor || block.offset != written || block.end > n) return 47;
                while (cursor < block.end) written += 1 + cursor++%5;
            }
            if (cursor != n || written != offset) return 48;
        }
        for (double ratio : {.7, .97, 1.2}) {
            P::Trial test;
            unsigned parallel = 0;
            for (unsigned j = 0; j < 64; ++j) {
                const bool fast = test.Parallel();
                parallel += fast;
                test.Observe(4096, fast ? ratio*4096 : 4096, fast);
            }
            if (parallel != 32 || !test.hold || test.Parallel() != (ratio < .95)) return 49;
            P::disabled = true;
            if (test.Parallel()) return 50;
            P::disabled = false;
            for (unsigned i = 0; i < 1200; ++i) test.Observe(4096,4096,test.Parallel());
            if (test.hold || test.samples) return 51;
        }
        std::puts("Model preparation ranges and adaptive dispatch passed");
    }
    {
        using namespace FrameBudget;
        using namespace std::chrono;
        Timeline trace{};
        const Clock::time_point start{};
        trace.Switch(Paint, start + milliseconds(3));
        trace.Switch(Terrain, start + milliseconds(5));
        const auto first = trace.Take(start + milliseconds(9));
        trace.Switch(Paint, start + milliseconds(10));
        trace.Switch(Between, start + milliseconds(13));
        const auto second = trace.Take(start + milliseconds(15));
        if (first.Total() != 9 || first.ms[Paint] != 2 || first.Largest() != Terrain ||
            second.Total() != 6 || second.ms[Terrain] != 1 || second.ms[Paint] != 3 ||
            second.ms[Between] != 2) return 43;
        {
            Scope outer(Paint);
            { Scope inner(Terrain); inner.Set(Ocean); }
            if (timeline.current != Paint) return 44;
        }
        if (timeline.current != Between) return 45;
        std::puts("Exclusive timing across frame boundaries passed");
    }
    constexpr auto largeHeap = 12ull << 30;
    using GxTerrainBudget::ExtraCells;
    static_assert(!ExtraCells(false, 4556.f, largeHeap));
    static_assert(!ExtraCells(true, 3499.f, largeHeap));
    static_assert(!ExtraCells(true, 4556.f, largeHeap - 1));
    static_assert(ExtraCells(true, 4556.f, largeHeap) == 8192);
    using WorldDoodads::OverlapSort;
    if (OverlapSort(255, 999, 999) || OverlapSort(256, 511, 511) ||
        !OverlapSort(256, 512, 0) || !OverlapSort(256, 0, 512)) return 41;
    WorldDoodads::disableOverlap = true;
    if (OverlapSort(10000, 10000, 10000)) return 42;
    WorldDoodads::disableOverlap = false;
    std::puts("Terrain capacity and sort overlap gates passed");
    if (!CheckProjection()) return 30;
    if (!CheckGroundJobs()) return 28;
    if (!CheckDepth()) return 29;
    if (!CheckVisibility()) return 27;
    // Simulate Storm's eight-element chunks after the small-list threshold.
    unsigned capacity = 64, expansions = 0, copied = 0;
    for (unsigned count = 0; count < 32768; ++count) {
        if (count < 64 && WorldDoodads::DrawListIncrement(count)) return 20;
        if (count == capacity) {
            copied += count;
            ++expansions;
            capacity += WorldDoodads::DrawListIncrement(count);
        }
        if (capacity <= count) return 21;
    }
    if (expansions > 16 || copied > 3 * 32768) return 22;
    std::printf("32k scene growth after 64 elements: %u expansions, %u existing entries at growth\n", expansions, copied);
    if (!CheckRuns()) return 5;
    {
        struct Lighting { unsigned m_lightCount; int* m_lights[4]; };
        int lights[4]{};
        Lighting a{2,{lights,lights+1}}, b=a;
        if (!GxRigid::SameLights(a,b)) return 31;
        std::swap(b.m_lights[0],b.m_lights[1]);
        if (GxRigid::SameLights(a,b)) return 32;
        b = a;
        b.m_lights[1] = lights+2;
        if (GxRigid::SameLights(a,b)) return 33;
        b.m_lightCount = 1;
        if (GxRigid::SameLights(a,b)) return 34;
        a.m_lightCount = b.m_lightCount = 0;
        if (!GxRigid::SameLights(a,b)) return 35;
        a.m_lightCount = b.m_lightCount = 5;
        if (GxRigid::SameLights(a,b)) return 36;
        a.m_lightCount = b.m_lightCount = 3;
        if (GxRigid::SameLights(a,a)) return 37;
        using TerrainHorizon::NeedsFullDetail;
        if (NeedsFullDetail(true,false,false,true) || NeedsFullDetail(true,true,true,true) ||
            !NeedsFullDetail(true,true,false,true) || !NeedsFullDetail(true,true,true,false) ||
            !NeedsFullDetail(false,false,false,true)) return 38;
        std::puts("Light slot identity and distant surface selection passed");
    }
    for (float reach : {300.f, 700.f, 1200.f, 2000.f, 2399.f, 2400.f}) {
        TerrainHorizon::Sweep far;
        bool seen[249][249]{};
        unsigned visits = 0;
        do {
            far.StartOutside(reach);
            if (far.x < -124 || far.x > 124 || far.y < -124 || far.y > 124 ||
                seen[far.x+124][far.y+124]) return 39;
            seen[far.x+124][far.y+124] = true;
            ++visits;
            far.Advance(124);
        } while (far.x || far.y);
        // Check every omitted cell against the farthest possible eye
        // corner, allowing a whole cell on each axis.
        for (int x = -124; x <= 124; ++x) for (int y = -124; y <= 124; ++y) {
            float dx = (1 + (x < 0 ? -x : x)) * (100.f / 3.f);
            float dy = (1 + (y < 0 ? -y : y)) * (100.f / 3.f);
            if (!seen[x+124][y+124] && dx*dx + dy*dy > reach*reach) return 40;
        }
        std::printf("Distant coverage %.0f: %u visits, %u slices at full budget\n",
                    reach, visits, (visits + 383) / 384);
    }
    for (int radius : {0, 1, 7, 11, 17, 64, 74, 124}) {
        TerrainHorizon::Sweep s;
        bool seen[249][249]{};
        const int side = 2 * radius + 1;
        for (int i = 0; i < side * side; ++i) {
            if (s.x < -radius || s.x > radius || s.y < -radius || s.y > radius ||
                seen[s.x+radius][s.y+radius]) return 20;
            seen[s.x+radius][s.y+radius] = true;
            s.Advance(radius);
        }
        if (s.x || s.y || s.dx != 1 || s.dy) return 21;
    }
    int16_t z[545]{};
    WorldDoodads::Add(z+2);
    WorldDoodads::Add(z);
    WorldDoodads::Prepare();
    if (!WorldDoodads::Contains(z) || WorldDoodads::Contains(z+1) || !WorldDoodads::Contains(z+2)) return 6;
    for (unsigned n : {1u, 251u, 256u, 257u, 3600u}) {
        auto size = WorldDoodads::TableSize(n);
        if (size < n*2 || (size & (size-1))) return 7;
    }
    using namespace TerrainHorizon;
    if (FogEnd(4556,true,80) <= 4556 || FogEnd(4556,false,80) != 1 || FogEnd(4556,true,0) != 1) return 8;
    if (UV(0, false) != 0.f || UV(16, false) != 1.f ||
        UV(0, true) != 1.f/32.f || UV(15, true) != 31.f/32.f) return 12;
    for (int i=0; i<16; ++i)
        if (UV(i, true) != (UV(i, false) + UV(i+1, false)) * 0.5f) return 13;
    if (Outside(2001,0,2000) || !Outside(-2017,0,2000) ||
        !Outside(1500,1500,2000) || Outside(-1400,1400,2000)) return 14;
    uint16_t holes[16]{};
    holes[3] = 1u << 12;
    if (Covered(556,387,holes) || !Covered(556,387,nullptr) ||
        !Covered(555,387,holes) || !Covered(556,386,holes)) return 15;
    bool ready = true, missingTile = false;
    auto available = [](bool value) { return value; };
    if (CanReplace(0, &ready, &ready, available) ||
        CanReplace(2000, &ready, &missingTile, available) ||
        CanReplace(2000, &missingTile, &ready, available) ||
        !CanReplace(2000, &ready, &ready, available) ||
        !CanReplace(2000, &ready, static_cast<bool*>(nullptr), available)) return 16;
    enabled = false;
    if (FogEnd(4556,true,80) != 1) return 9;
    z[0] = 100;
    if (Shade(z,289) <= Shade(z,290) || Shade(z,17) != Shade(z,33)) return 10;
    for (int i=0; i<545; ++i) z[i] = i%3 ? INT16_MIN : INT16_MAX;
    for (int i=0; i<545; ++i) if (Shade(z,i) < 8 || Shade(z,i) > 252) return 11;
    std::puts("WMO runs, world placement membership, grouping capacity and horizon shading passed");
    // Suramar capture at 4203, -1484, 680. Original 121-chunk radius.
    constexpr auto window = TerrainDetailWindow::Around(556, 385, 2000);
    // Moving from world x 4201 to 4197 crosses chunk 385 -> 386.
    // Every newly required tile must be eligible for staging beforehand.
    constexpr auto lo = TerrainDetailWindow::Around(554, 383, 2000);
    constexpr auto hi = TerrainDetailWindow::Around(558, 387, 2000);
    constexpr TerrainDetailWindow ahead{lo.left, lo.top, hi.right, hi.bottom};
    constexpr auto moved = TerrainDetailWindow::Around(556, 386, 2000);
    unsigned crossings = 0;
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        const bool staged = window.Border(x, y, ahead);
        if (staged && (!window.UseHorizon(x, y, true) || ahead.UseHorizon(x, y, true))) return 23;
        if (window.UseHorizon(x, y, true) && !moved.UseHorizon(x, y, true)) {
            if (!staged) return 24;
            ++crossings;
        }
        if (TerrainDetailWindow{}.Border(x, y, ahead)) return 25;
    }
    if (crossings != 11) return 26;
    std::printf("Suramar: %u potential edge tiles across the boundary, all eligible before movement\n", crossings);
    unsigned full = 0, partial = 0, missing = 0;
    for (int y = 16; y <= 31; ++y) {
        for (int x = 27; x <= 42; ++x) {
            full += window.UseHorizon(x, y, true);
            partial += window.UseHorizon(x, y, x != 27 || y != 16);
            missing += window.UseHorizon(x, y, false);
            if (TerrainDetailWindow{}.UseHorizon(x, y, true)) return 1;
        }
    }
    std::printf("256 tiles: %u covered outer, %u with one missing, %u without horizon\n", full, partial, missing);
    if (full != 146 || partial != 145 || missing) return 2;
    for (int x = 0; x < 1024; x += 7) {
        for (int y = 0; y < 1024; y += 9) {
            const auto edge = TerrainDetailWindow::Around(x, y, 300);
            if (edge.UseHorizon(x / 16, y / 16, true)) return 3;
            if (edge.UseHorizon(63, 63, false)) return 4;
        }
    }
}
