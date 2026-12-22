#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Base/TurnCosts.h"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include <cstdarg>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace gxvk::log {
void Write(Level level, const char* format, ...) {
    if (level < Warn && !std::strstr(format, "pipeline history") &&
        !std::strstr(format, "prewarmed") && !std::strstr(format, "damaged pipeline")) return;
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::puts("");
}
}

namespace {
void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}
}

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Manifest.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Shaders.hpp"
#include "Engine/Source/Gx/GxRigid.h"
#include "Engine/Source/Model2/M2Data.h"
#include <array>
#include <chrono>
#include "Engine/Source/Gx/GxRecording.h"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Effects.hpp"
#include "WoW/Source/WorldClient/GroundProbe.h"
#include "WoW/Source/WorldClient/RigidLayer.h"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Present.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines/Internal.hpp"
#include <cstring>

int main(int argc, char** argv) {
    {
        using namespace TurnCosts;
        totals[TextureWait].store((uint64_t(1) << 32) + 750);
        {
            OpaquePass pass;
            totals[TextureWait].fetch_add((uint64_t(2) << 32) + 1250);
            Scope pipeline(Pipeline);
        }
        Sample frame;
        if (frame.calls(TextureWait) != 3 || frame.ms(TextureWait) != 2.0 ||
            frame.modelMs(TextureWait) != 1.25 || frame.calls(Pipeline) != 1) return 101;
        Sample next;
        if (next.modelMs(TextureWait) || next.calls(TextureWait) || next.calls(Pipeline)) return 102;
    }
    using namespace gxvk::vk;
    static_assert(GxRigid::WantsGroups(false, true, true));
    static_assert(!GxRigid::WantsGroups(false, false, true));
    static_assert(!GxRigid::WantsGroups(false, true, false));
    static_assert(GxRigid::WantsGroups(true, false, false));
    for (uint32_t mask = 0; mask < 65536; ++mask) {
        uint32_t seen = 0;
        for (uint32_t slot : pipelines::Samplers(mask | 0xFFFF0000u)) {
            Check(slot < 16 && (1u << slot) > seen, "ascending sparse bindings");
            seen |= 1u << slot;
        }
        Check(seen == mask, "sampler mask coverage");
    }
    {
        auto small = GxRecording::water.trial;
        small.Observe(383, 500, false, false);
        Check(!small.large, "tiny water bypass");
        small.Observe(384, 500, false, false);
        Check(small.large && GxRecording::alpha1.trial.minimum == 384 &&
              GxRecording::opaque.trial.minimum == 1024, "independent worker thresholds");
    }
    for (double ratio : {0.8, 0.99, 1.2}) {
        GxRecording::Trial trial;
        for (int i = 0; i < 64; ++i) trial.Observe(8000, 8000, false, false);
        unsigned recorded = 0;
        for (int i = 0; i < 128; ++i) {
            if (i == 5) {
                trial.Observe(100, 100, true, true);
                Check(!trial.UseWorker(), "small view bypass");
                trial.Observe(8000, 8000, false, false);
            }
            const bool use = trial.UseWorker();
            recorded += use;
            trial.Observe(8000, use ? 8000 * ratio : 8000, use, use);
        }
        Check(recorded == 64 && trial.hold && trial.UseWorker() == (ratio < 0.98), "automatic selection");
        for (int i = 0; i < 1800; ++i) trial.Observe(8000, 8000, trial.UseWorker(), true);
        Check(!trial.hold && !trial.samples, "repeat measurement");
    }
    Check(argc == 2, "supply the VulkanShadersRetail directory");
    HWND window = CreateWindowExA(0, "STATIC", "Rigid draw regression", WS_OVERLAPPEDWINDOW,
                                  0, 0, 384, 320, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done, "hidden Vulkan device");
    Check(manifest::Load(argv[1]) && memory::Init() && texture::Init() &&
          shaders::Init(argv[1]) && pipelines::Init() && present::Init(), "load translated shaders");
    texture::Image image{};
    Check(texture::CreateTarget(128, 128, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    struct Vertex { float x, y, z; uint32_t indices; float u, v; };
    const Vertex triangle[] = {{-.08f,-.08f,.5f}, {.08f,-.08f,.5f}, {0,.08f,.5f}};
    memory::Buffer vb{}, ib{};
    constexpr unsigned N = GxRigid::Capacity;
    Check(memory::CreateBuffer(N * sizeof triangle, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, memory::Where::Stream, vb)
       && memory::CreateBuffer(N * 3 * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, memory::Where::Stream, ib), "geometry");
    float vs[pipelines::kVertexRowsXL][4]{}, ps[pipelines::kPixelRows][4]{};
    for (unsigned i = 0; i < 4; ++i) vs[2+i][i] = 1; // Color_T1 projection at c2..c5
    for (unsigned i = 6; i < 31; ++i) for (float& x : vs[i]) x = 1;
    for (auto& row : ps) for (float& x : row) x = 1;
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            auto& v = static_cast<Vertex*>(vb.block.mapped)[3*i+j];
            v = triangle[j];
            v.indices = i * 0x01010101u; // legacy CM2Shared::SetVertices
            static_cast<uint16_t*>(ib.block.mapped)[3*i+j] = uint16_t(3*i+j);
            vs[31+3*i+j][j] = 1;
        }
        vs[31+3*i][3] = -.875f + .25f * (i % 8);
        vs[32+3*i][3] = -.875f + .25f * (i / 8);
    }
    memory::FlushHost(vb.block);
    memory::FlushHost(ib.block);
    pipelines::Draw d;
    d.vertex = pipelines::VertexProgram::Translated;
    d.fragment = pipelines::FragmentProgram::Translated;
    d.vertexRecord = manifest::ByMd5("5d06c5c4023c87df724a1b16c32e6f4d"); // Color_T1:11
    d.fragmentRecord = manifest::ByMd5("4b4f3dc99e590c3de3f3a0fb1d50aa03"); // Combiners_Add
    Check(d.vertexRecord && d.fragmentRecord, "fixture shader records");
    d.vertexRows = d.vertexRecord->vconst;
    d.vertexRegs = &vs[0][0];
    d.pixelRegs = &ps[0][0];
    d.streamCount = 1;
    d.streams[0] = {vb.handle, 0, sizeof(Vertex)};
    d.attribMask = 1 | (1<<2) | (1<<6);
    d.attribs[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT};
    d.attribs[2] = {0, 12, VK_FORMAT_R8G8B8A8_USCALED};
    d.attribs[6] = {0, 16, VK_FORMAT_R32G32_SFLOAT};
    d.indexed = true;
    d.indexBuffer = ib.handle;
    d.viewport = {0,0,128,128,0,1};
    d.scissor = {{0,0},{128,128}};
    bool deferred = false;
    auto render = [&](unsigned count, bool rigid) {
        const float clear[4] = {0.25f,0.5f,0.75f,1};
        frame::Clear(3, clear, nullptr);
        auto cmd = frame::Pass();
        d.count = rigid ? 3 : 3 * count;
        d.rigidInstances = rigid ? count : 1;
        Check(cmd != VK_NULL_HANDLE, "pass");
        auto record = [&] { return pipelines::Record(cmd, frame::RenderPass(), frame::PassGeneration(),
              frame::Serial(), frame::Slot(), d); };
        d.allowRigidFallback = rigid;
        if (!record()) {
            Check(rigid && !deferred && count == 2, "defer only first rigid draw");
            deferred = true;
            d.rigidInstances = 1;
            float original[3][4];
            std::memcpy(original, vs + 31, sizeof original);
            Check(record(), "first ordinary placement");
            std::memcpy(vs + 31, vs + 34, sizeof original);
            Check(record(), "second ordinary placement");
            std::memcpy(vs + 31, original, sizeof original);
        }
        std::array<uint32_t, 128*128> pixels{};
        Check(frame::ReadImage(image, 0, d.scissor, reinterpret_cast<uint8_t*>(pixels.data())), "read pixels");
        return pixels;
    };
    for (unsigned n : {2u, 11u, N}) {
        auto packed = render(n, false);
        auto rigid = render(n, true);
        if (deferred && n == 2) {
            Check(packed == rigid, "ordinary retry pixels match");
            pipelines::FinishRigidJobs();
            rigid = render(n, true);
            std::puts("Deferred rigid retry passed");
        }
        Check(packed == rigid, "packed and instanced pixels match");
        unsigned occupied = 0;
        for (unsigned y = 8; y < 128; y += 16)
            for (unsigned x = 8; x < 128; x += 16)
                occupied += rigid[y*128+x] != rigid[0];
        std::printf("%u instances, %u occupied cells\n", n, occupied);
        Check(occupied == n, "one visible triangle per placement");
    }
    pipelines::Stats stats{};
    pipelines::GetStats(stats);
    Check(stats.skipped == 0 && stats.refusedKeys == 0, "no dropped draws");
    Check(stats.rigidDraws == 3 && stats.rigidInstances == 2 + 11 + N, "instancing counters");
    Check(stats.descriptorRetained > 0, "readback draws reused a prior frame descriptor");
    // Unsupported inputs must fail before recording, so the caller can retry.
    auto cmd = frame::Pass();
    Check(cmd && frame::RenderPass(), "open pass for rejected inputs");
    auto rejected = [&] {
        return !pipelines::Record(cmd, frame::RenderPass(), frame::PassGeneration(), frame::Serial(), frame::Slot(), d);
    };
    d.rigidInstances = N + 1;
    Check(rejected(), "instance capacity");
    d.rigidInstances = N;
    d.vertexRows = pipelines::kVertexRowsSmall;
    Check(rejected(), "insufficient palette");
    d.vertexRows = pipelines::kVertexRowsXL;
    d.attribMask &= ~(1u << 2);
    Check(rejected(), "missing blend indices");
    d.attribMask |= 1u << 2;
    Check(render(2, false) == render(2, true), "valid draws after fallback");
    // A retail skin (ElwynnTreeMid01) names slots 0,1,2,3 in a two-bone section. Slots 2 and 3 weigh nothing,
    // but the shader still multiplies whatever the previous draw left there, and 0 * NaN hides the model.
    {
        struct Weighted { float x, y, z; uint32_t weights, indices; float u, v; };
        memory::Buffer mesh{};
        Check(memory::CreateBuffer(3 * sizeof(Weighted), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, memory::Where::Stream, mesh), "weighted mesh");
        const auto saved = d;
        float palette[12][4];
        std::memcpy(palette, vs + 31, sizeof palette);
        std::memcpy(vs + 34, vs + 31, 3 * sizeof *vs);
        d.vertexRecord = manifest::ByMd5("28be206c46e26ee66626e6c38dbf0b2b"); // Color_T1:21, four influences
        Check(d.vertexRecord != nullptr, "weighted shader record");
        d.vertexRows = d.vertexRecord->vconst;
        d.streams[0] = {mesh.handle, 0, sizeof(Weighted)};
        d.attribMask |= 1u << 1;
        d.attribs[1] = {0, 12, VK_FORMAT_R8G8B8A8_UNORM};
        d.attribs[2].offset = 16;
        d.attribs[6].offset = 20;
        auto visible = [&](uint32_t indices) {
            for (unsigned j = 0; j < 3; ++j)
                static_cast<Weighted*>(mesh.block.mapped)[j] = {triangle[j].x, triangle[j].y, triangle[j].z, 0x000014EBu, indices, 0, 0};
            memory::FlushHost(mesh.block);
            const auto pixels = render(1, false);
            for (uint32_t pixel : pixels) if (pixel != pixels.back()) return true;
            return false;
        };
        Check(visible(0x03020100u), "finite stale bones are harmless");
        for (unsigned i = 37; i < 43; ++i) for (float& x : vs[i]) x = NAN;
        std::printf("stale NaN bones: raw skin indices %s\n", visible(0x03020100u) ? "visible" : "hidden");
        Check(visible(M2UsedBoneIndices(0x03020100u, 0x000014EBu)), "unweighted slots ignore stale bones");
        std::memcpy(vs + 31, palette, sizeof palette);
        d = saved;
    }
    // Saturate the queue, force a clear mid-batch, then verify the partial
    // final group reaches the driver before the pass ends. Time CPU only.
    pipelines::PaletteVersions sceneVersions;
    const bool stablePush = std::getenv("WOW_TEST_STABLE_PUSH") != nullptr;
    auto benchmark = [&](bool threaded, bool alpha = false, bool water = false, unsigned span = 8, bool changing = false) {
        auto& pass = water ? GxRecording::water : alpha ? (threaded ? GxRecording::alpha1 : GxRecording::alpha2)
                           : (threaded ? GxRecording::terrain : GxRecording::opaque);
        pass.trial.large = true;
        pass.trial.warm = 64;
        pass.trial.hold = 20;
        pass.trial.winner = threaded;
        const auto initialDraws = pass.draws;
        const auto initialQueued = pass.recorded;
        const auto before = GxRecording::queued;
        const float clear[4] = {0.25f,0.5f,0.75f,1};
        frame::Clear(3, clear, nullptr);
        auto buffer = frame::Pass();
        auto packet = d;
        packet.versions = &sceneVersions;
        packet.rigidInstances = 1;
        packet.count = 3;
        const unsigned draws = 8807;
        auto start = std::chrono::steady_clock::now();
        pass.Run(true, 2, [&] {
            for (unsigned i = 0; i < draws; ++i) {
                if (i == draws - 11) frame::Clear(3, clear, nullptr);
                // Change the vertex binding and dynamic uniform offset at
                // group boundaries. Individual draws select different indices.
                unsigned triangleIndex = (i + N - draws % N + 11) % N;
                packet.firstIndex = 3 * (triangleIndex % span);
                packet.streams[0].offset = (triangleIndex / span) * span * sizeof triangle;
                packet.misc[3] = float(changing ? i : triangleIndex / 8);
            if (changing) {
                // c31 changes every draw and c64 occasionally. Restore both
                // before the final visible group. Keep all matrix values valid.
                vs[31][3] = -.875f + (i < draws-11 ? float(i & 3) * .001f : 0.f);
                sceneVersions.Dirty(31,33);
                if (i % 32 == 0 || i == draws-11) {
                    vs[64][3] = -.125f + (i < draws-11 ? float(i & 127) * .0001f : 0.f);
                    sceneVersions.Dirty(64,64);
                }
            }
            if (changing) packet.depthWrite = (i & 1) != 0;
                packet.params[3] = stablePush ? 0.f : float(i % 3);
                Check(pipelines::Record(buffer, frame::RenderPass(), frame::PassGeneration(),
                    frame::Serial(), frame::Slot(), packet), "record queued draw");
            }
        });
        Check(pass.draws - initialDraws == draws && pass.recorded - initialQueued == (threaded ? draws : 0),
              "per-pass draw counts");
        Check(pass.trial.hold == 19 && GxRecording::enabled, "pass restores recorder state");
        auto elapsed = std::chrono::steady_clock::now() - start;
        Check(GxRecording::queued - before == (threaded ? draws : 0), "recording route");
        std::printf("%s %u draws %.3f ms\n", threaded ? "worker" : "serial", draws,
            std::chrono::duration<double, std::milli>(elapsed).count());
        std::array<uint32_t, 128*128> pixels{};
        Check(frame::ReadImage(image, 0, d.scissor, reinterpret_cast<uint8_t*>(pixels.data())), "queued pixels");
        return pixels;
    };
    auto expected = render(11, false);
    Check(shaders::WithoutPush(d.vertexRecord->spv) && shaders::WithoutPush(d.fragmentRecord->spv),
          "translated shaders have no push constants");
    const uint32_t probe[] = {0x07230203u, 0x10000, 0, 4, 0,
        (5u<<16)|15u, 0, 1, 0, 0, (4u<<16)|32u, 2, 9, 3};
    Check(!shaders::NoPushStorage(probe,14) && !shaders::NoPushStorage(probe,13) &&
          !shaders::NoPushStorage(nullptr,0), "push declarations and truncation stay conservative");
    {
        const uint32_t index[] = {0x07230203u, 0x10000, 0, 4, 0, (5u<<16)|15u, 0, 1, 0, 0,
                                  (4u<<16)|71u, 2, 11, 42};
        Check(!shaders::IndependentOfVertexIndex(index,14) &&
              !shaders::IndependentOfVertexIndex(index,13) &&
              shaders::IndependentOfVertexIndex(index,10), "vertex index must stay observable");
        auto& state = pipelines::detail::s;
        // Alternate pipeline state that deliberately shares a cache bucket.
        // If a stale pipeline is reused, the masked draw will paint the target.
        d.colourMask = 0;
        const auto masked = render(11, false);
        Check(masked != expected, "color mask cache collision");
        d.colourMask = 15;
        Check(render(11, false) == expected, "color mask restoration");
        const auto prior = state.stats;
        Check(benchmark(true, false, false, 1, true) == expected, "rebase changing state");
        Check(benchmark(false, false, false, 1) == expected, "rebase serial");
        Check(state.stats.recentHits > prior.recentHits && state.stats.rebased > prior.rebased,
              "both submission paths exercised");
        std::puts("Pooled vertex and pipeline checks passed");
        if (std::getenv("WOW_TEST_SUBMIT_ABBA")) {
            for (unsigned profile = 0; profile < 3; ++profile) {
                for (unsigned trial=0; trial<32; ++trial) {
                    const bool fast = trial%4 == 1 || trial%4 == 2;
                    state.reuseKeys = state.rebase = state.finePalette = fast;
                    std::printf("profile %u trial %u fast %u\n", profile, trial, unsigned(fast));
                    for (bool threaded : {false,true})
                        Check(benchmark(threaded, false, false, profile == 0 ? 8 : 1, profile == 2) == expected,
                              "paired pooled pixels");
                }
            }
            state.reuseKeys = state.rebase = state.finePalette = true;
        }
    }
    if (std::getenv("WOW_TEST_PUSH_ABBA")) {
        auto& state = pipelines::detail::s;
        std::vector<unsigned> eligible;
        for (unsigned i=0; i<state.entryCount; ++i)
            if (!state.entries[i].needsPush) eligible.push_back(i);
        Check(!eligible.empty(), "fixture fast path active");
        for (unsigned trial=0; trial<32; ++trial) {
            const bool skip = trial%4 == 1 || trial%4 == 2;
            for (auto index : eligible) state.entries[index].needsPush = !skip;
            std::printf("trial %u skip %u\n", trial, unsigned(skip));
            Check(benchmark(false) == expected, "paired serial pixels");
            Check(benchmark(true) == expected, "paired worker pixels");
        }
        for (auto index : eligible) state.entries[index].needsPush = false;
    }
    Check(benchmark(true, false, true) == expected, "water worker clear order");
    Check(benchmark(true, true) == expected, "alpha1 worker clear order");
    Check(benchmark(false, true) == expected, "alpha2 serial clear order");
    for (int round = 0; round < 5; ++round) {
        Check(benchmark(false) == expected, "serial clear order");
        Check(benchmark(true) == expected, "worker clear order");
    }
    {
        GxRecording::Scope scope;
        Check(render(11, true) == expected, "readback flush inside recording scope");
    }
    {
        const float base[4] = {0.25f,0.5f,0.75f,1};
        const float black[4] = {};
        auto drawLayer = [&](float z) {
            d.viewport.minDepth = d.viewport.maxDepth = z;
            d.depthTest = d.depthWrite = true;
            d.depthFunc = 0;
            d.count = 3;
            d.rigidInstances = 1;
            auto cmd = frame::Pass();
            Check(cmd && pipelines::Record(cmd, frame::RenderPass(), frame::PassGeneration(),
                  frame::Serial(), frame::Slot(), d), "layer geometry");
        };
        auto readLayer = [&] {
            std::array<uint32_t, 128*128> pixels{};
            Check(frame::ReadScene(d.scissor, reinterpret_cast<uint8_t*>(pixels.data())), "layer readback");
            return pixels;
        };
        frame::Clear(3, base, nullptr);
        drawLayer(.25f);
        Check(!GxRecording::WorldLayer(false), "exclude auxiliary targets");
        frame::SetTarget(nullptr, 0);
        frame::Clear(3, base, nullptr);
        Check(!GxRecording::WorldLayer(true), "no replay before capture");
        drawLayer(.25f);
        Check(GxRecording::WorldLayer(false), "capture layer");
        auto original = readLayer();
        Check(original != std::array<uint32_t, 128*128>{}, "layer populated");
        for (int i = 0; i < 6; ++i) {
            frame::Clear(3, black, nullptr);
            Check(GxRecording::WorldLayer(true), "restore layer");
            frame::Clear(1, black, nullptr);
            drawLayer(.75f);
            auto blocked = readLayer();
            Check(blocked == std::array<uint32_t, 128*128>{}, "restored depth occludes later draw");
            frame::Clear(3, black, nullptr);
            Check(GxRecording::WorldLayer(true) && readLayer() == original, "restored colour");
        }
        Check(shaders::RigidProjection(d.vertexRecord->spv) && shaders::PreservesDepth(d.fragmentRecord->spv),
              "installed rigid projection and depth shader");
        {
            using namespace RigidDepth;
            frame::Clear(3, black, nullptr);
            auto saved = d;
            float rows[pipelines::kVertexRowsXL][4];
            std::memcpy(rows,vs,sizeof rows);
            rows[31][0]=rows[32][1]=20;
            rows[31][3]=rows[32][3]=0;
            d.vertexRegs=&rows[0][0];
            d.versions=nullptr;
            d.viewport={0,0,128,128,0,1};
            drawLayer(.25f);
            Start(false);
            Check(GxRecording::WorldLayer(false), "rigid depth save");
            Layer(false);
            Check(Active() && gathering, "collect against saved scene");
            view.right=128.f/view.width;
            view.bottom=128.f/view.height;
            view.maxZ=1;
            view.m[0]=view.m[5]=view.m[15]=1;
            view.m[10]=.01f;
            Box box;
            struct Lookup {
                uint32_t m_count=3, values[3]={0,1,2};
                uint32_t operator[](unsigned i) const { return values[i]; }
            };
            struct { Lookup m_indices, m_vertices; } skin;
            struct { uint32_t m_vertexStart=0, m_vertexCount=3, m_indexCount=3; } section;
            struct Mesh {
                uint32_t m_count=3;
                struct Point { Vertex m_position; } points[3];
                const Point& operator[](unsigned i) const { return points[i]; }
            };
            struct { Mesh m_vertices; } mesh;
            for (unsigned i=0;i<3;++i) mesh.m_vertices.points[i].m_position=triangle[i];
            box.Measure(skin,mesh,section,1);
            Check(!box.valid,"out of range index span");
            skin.m_indices.values[2]=3;
            box.Measure(skin,mesh,section,0);
            Check(!box.valid,"out of range vertex");
            skin.m_indices.values[2]=2;
            box.Measure(skin,mesh,section,0);
            Check(box.valid && box.lo[0]==-.08f && box.hi[2]==.5f,"indexed bounds");
            rows[4][2]=.01f;
            d.viewport.maxDepth=1;
            d.viewport.minDepth=0;
            float scratch[pipelines::kVertexRowsXL*4];
            for (unsigned i=0;i<4;++i) {
                rows[31+i*3][0]=rows[32+i*3][1]=1;
                rows[31+i*3][3]=i==1 ? .95f : 0;
                rows[32+i*3][3]=0;
                rows[33+i*3][3]=i==3 ? 12.f : 50.f;
            }
            auto filter = [&] { return Filter(box,&rows[0][0],4,scratch,pipelines::kVertexRowsXL); };
            Check(filter()==4,"no suppression during capture");
            EndOpaque();
            Check(readback && !failed,"queued rigid visibility");
            readLayer();
            frame::Clear(3,black,nullptr);
            Start(true);
            Check(GxRecording::WorldLayer(true),"rigid depth restore");
            Layer(true);
            Check(Active() && ready,"rigid results ready");
            Check(filter()==2,"two placements behind occluder");
            Check(!std::memcmp(scratch+31*4,rows[34],48) && !std::memcmp(scratch+34*4,rows[40],48),
                  "ordered survivor palette");
            auto comparePixels = [&](const float* regs,unsigned count) {
                frame::Clear(3,black,nullptr);
                Check(GxRecording::WorldLayer(true),"reload same depth");
                frame::Clear(1,black,nullptr);
                d.vertexRegs=regs;
                d.rigidInstances=count;
                d.allowRigidFallback=false;
                auto cmd=frame::Pass();
                Check(cmd && pipelines::Record(cmd,frame::RenderPass(),frame::PassGeneration(),
                      frame::Serial(),frame::Slot(),d),"render surviving geometry");
                return readLayer();
            };
            auto all=comparePixels(&rows[0][0],4);
            Check(all!=std::array<uint32_t,128*128>{} && all==comparePixels(scratch,2),
                  "filtered pixels equal full draw");
            Check(!Active(),"clear invalidates depth");
            Start(true);
            Layer(true);
            rows[33][3]=10;
            Check(filter()==3,"moved bone retained");
            frame::Clear(2,black,nullptr);
            Check(!Active(),"clear invalidates depth");
            Start(false);
            Layer(true);
            Check(!Active(),"stale generation rejected");
            Reset();
            d=saved;
            std::puts("Rigid GPU depth and ordered survivor palette passed");
        }
        frame::Clear(3, black, nullptr);
        drawLayer(.75f);
        Check(readLayer() != std::array<uint32_t, 128*128>{}, "visible without restored depth");
    }
    frame::SetTarget(nullptr, 0);
    Check(present::Ready(), "scene present pipeline");
    // Capture and asynchronously reduce an actual cleared Vulkan depth target.
    const float probeColour[4]{};
    frame::Clear(3, probeColour, nullptr);
    GroundDepth::collecting = true;
    GroundDepth::props.push_back({0,0,50,.05f});
    GroundDepth::View surveyView{};
    surveyView.right = surveyView.bottom = surveyView.maxZ = 1.f;
    surveyView.m[0] = surveyView.m[5] = surveyView.m[15] = 1.f;
    surveyView.m[10] = .01f;
    GroundDepth::Capture(surveyView, {});
    Check(GroundDepth::pending != nullptr, "depth survey dispatched");
    std::array<uint32_t, 128*128> flush{};
    Check(frame::ReadScene(d.scissor, reinterpret_cast<uint8_t*>(flush.data())), "finish probe commands");
    GroundDepth::Begin(false);
    Check(!GroundDepth::pending && GroundDepth::samples == 1 && !GroundDepth::tiles.empty(), "depth survey completed");
    for (float z : GroundDepth::tiles) Check(z == 1.f, "clear depth reduction");
    Check(!GroundDepth::auditRead && GroundDepth::hidden == 0, "clear depth keeps placement visible");
    GroundDepth::collecting = true;
    GroundDepth::Capture(surveyView, {.125f,0,0});
    Check(GroundDepth::pending && !GroundDepth::auditRead && GroundDepth::scene.hits == 1,
          "resident scene, packed read only");
    Check(frame::ReadScene(d.scissor, reinterpret_cast<uint8_t*>(flush.data())), "finish packed read");
    GroundDepth::Begin(false);
    Check(GroundDepth::samples == 2 && GroundDepth::hidden == 0 && !GroundDepth::pending,
          "packed read completed");
    // A far texel in a near tile must prevent a false occlusion.
    // Include odd image dimensions to exercise partial groups and tiles.
    auto* effectsDevice = GxEffects::Get();
    std::array<float, 17*9> depths{};
    depths.fill(.25f);
    depths[7*17+7] = .875f;
    depths[8*17+16] = .75f;
    const void* levels[] = {depths.data()};
    auto* src = effectsDevice->CreateFilled(17,9,1,GxEffects::Format::R32F,levels);
    auto* dst = effectsDevice->CreateStorage(3,2,GxEffects::Format::R32F);
    Check(src && dst, "odd depth targets");
    GxEffects::Compute reduce;
    reduce.program = GroundDepth::program;
    reduce.textures[0].texture = src;
    reduce.images[0] = dst;
    Check(effectsDevice->Dispatch(reduce), "mixed depth dispatch");
    std::array<float,6> reduced{};
    Check(effectsDevice->Read(dst,0,0,3,2,reduced.data()), "mixed depth readback");
    Check(reduced == std::array<float,6>{.875f,.25f,.25f,.25f,.25f,.75f}, "farthest depth per tile");
    effectsDevice->Destroy(src);
    effectsDevice->Destroy(dst);

    // Vary the camera independently of a persistent world-space input.
    // Compare every active slot, including a partial last workgroup.
    std::array<float,64*64> field;
    field.fill(.25f);
    field[32*64+32] = 1.f;
    field[16*64+16] = 0.f;
    const void* fieldLevels[] = {field.data()};
    auto* fieldTex = effectsDevice->CreateFilled(64,64,1,GxEffects::Format::R32F,fieldLevels);
    surveyView.width = surveyView.height = 512;
    std::vector<GroundDepth::Sphere> objects;
    for (int i = 0; i < 4099; ++i)
        objects.push_back({float(i%67-33)/32.f,float(i/67-30)/32.f,i%3 ? 50.f : 20.f,.01f});
    GroundDepth::SceneBounds gpu;
    auto compare = [&](GroundDepth::Eye eye) {
        Check(gpu.Dispatch(effectsDevice, fieldTex, surveyView, eye, objects), "GPU visibility dispatch");
        std::vector<float> output(16*17);
        Check(effectsDevice->Read(gpu.mask,0,0,16,17,output.data()), "visibility read");
        unsigned rejected = 0;
        for (size_t i = 0; i < objects.size(); ++i) {
            auto s = objects[i];
            s.x -= eye.x; s.y -= eye.y; s.z -= eye.z;
            const bool expected = surveyView.Hidden(s,field.data());
            Check(GroundDepth::SceneBounds::Hidden(output.data(), i) == expected, "visibility reference agreement");
            rejected += expected;
        }
        Check(rejected > 500 && rejected < 3500, "mixed visible and hidden");
    };
    compare({});
    compare({.125f,-.125f,0});
    Check(gpu.uploads == 1 && gpu.hits == 1, "camera-only reuse");
    objects[4098] = {.5f,.5f,50.f,.01f};
    compare({});
    Check(gpu.uploads == 2, "changed bounds invalidate");
    surveyView.m[0] = surveyView.m[5] = 40.f;
    surveyView.m[10] = 1.f;
    surveyView.m[11] = 1.f;
    surveyView.m[14] = -5.f;
    surveyView.m[15] = 0.f;
    surveyView.left = surveyView.top = .0625f;
    surveyView.right = surveyView.bottom = .9375f;
    compare({0,0,25});
    surveyView.maxZ = 0;
    Check(!gpu.Dispatch(effectsDevice, fieldTex, surveyView, {}, objects), "reject invalid viewport");
    gpu.Clear(effectsDevice);
    effectsDevice->Destroy(fieldTex);
    std::puts("GPU visibility: 16396 comparisons and scene reuse passed");
    std::puts("Depth survey: Vulkan copy, asynchronous readback and mixed-depth tiles passed");
    GroundDepth::Reset();
    effects::Shutdown();
    frame::Destroy();
    present::Shutdown();

    {
        using namespace pipelines::detail;
        // Check all tracked register boundaries and the crossing case.
        for (unsigned row = 0; row < pipelines::kVertexRowsXL; ++row) {
            pipelines::PaletteVersions dirty;
            dirty.Dirty(row, row + 1);
            for (unsigned j = 0; j < dirty.segments; ++j)
                Check(dirty.value[j] == unsigned(row < dirty.starts[j+1] && row+1 >= dirty.starts[j]),
                      "palette dirty interval");
        }
        pipelines::PaletteVersions versions;
        auto packet = d;
        packet.vertexRows = pipelines::kVertexRowsXL;
        packet.versions = &versions;
        auto& slot = s.slots[0];
        for (unsigned turn = 0; turn < 6; ++turn) {
            auto saved = s.stats.regsSaved;
            for (unsigned i = 0; i < 530; ++i) {
                vs[31][0] = float(i);
                if (turn == 2 && i % 10 == 0) {
                    const unsigned row = 34 + i * 17 % 990;
                    vs[row][2] += 1;
                    versions.Dirty(row, row);
                }
                packet.versions = turn == 3 ? nullptr : &versions;
                VkDescriptorSet set{};
                uint32_t at = 0;
                Check(RegsSlice(0, 10000 + turn, packet, set, at), "XL uniform placement");
                unsigned j = 0;
                while (j < slot.regsCount && slot.regsSet[j] != set) ++j;
                Check(j < slot.regsCount, "uniform buffer binding");
                auto* bytes = static_cast<uint8_t*>(slot.regs[j].block.mapped) + at;
                Check(!std::memcmp(bytes, ps, sizeof ps) &&
                      !std::memcmp(bytes + kPixelRows * 16, packet.misc, 16) &&
                      !std::memcmp(bytes + kSliceHeadBytes, vs, sizeof vs), "full XL register equivalence");
            }
            if (turn == 1 || turn == 5)
                Check(s.stats.regsSaved - saved == 530ull * (1024 - 34) * 16, "unchanged palette tail retained");
        }
        packet.versions = nullptr;
        auto bench = [&](bool tracked, unsigned serial) {
            packet.versions = tracked ? &versions : nullptr;
            auto before = s.stats.regsSaved;
            auto start = std::chrono::steady_clock::now();
            for (unsigned i = 0; i < 4000; ++i) {
                vs[31][0] = float(i);
                VkDescriptorSet set{};
                uint32_t at;
                Check(RegsSlice(0, serial, packet, set, at), "palette benchmark");
            }
            std::printf("XL %s 4000 slices %.3f ms, %llu bytes retained\n", tracked ? "tracked" : "full",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start).count(),
                static_cast<unsigned long long>(s.stats.regsSaved - before));
        };
        for (unsigned i = 0; i < 8; ++i) bench(i % 4 >= 2, 20000+i);
    }
    // Readbacks have completed. Exercise the actual driver with synthetic texture
    // identities over a live view. Each tuple uses five stages like layered terrain.
    {
        using namespace pipelines::detail;
        uint32_t layoutIndex = 0;
        Check(LayoutFor(31, layoutIndex), "terrain layout");
        const auto& layout = s.layouts[layoutIndex];
        pipelines::Texture stages[pipelines::kTextureStages]{};
        for (unsigned i = 0; i < 5; ++i) {
            stages[i].view = image.view;
            stages[i].imageId = 100000 + i;
        }
        auto run = [&](uint64_t serial, unsigned base, unsigned count) {
            const auto start = std::chrono::steady_clock::now();
            const auto writes = s.stats.descriptorSets;
            for (unsigned i = 0; i < count; ++i) {
                stages[4].imageId = base + i;
                Check(DescriptorFor(0, serial, layout, stages) != VK_NULL_HANDLE, "descriptor capacity");
            }
            const auto elapsed = std::chrono::steady_clock::now() - start;
            std::printf("%u tuples, %.3f ms, %llu writes\n", count,
                std::chrono::duration<double, std::milli>(elapsed).count(),
                static_cast<unsigned long long>(s.stats.descriptorSets - writes));
            return s.stats.descriptorSets - writes;
        };
        Check(run(100, 200000, 16826) == 16826, "cold frame");
        Check(run(102, 200000, 16826) == 0, "stationary frame");
        Check(run(104, 300000, 32768) == 32768, "camera cut with fresh image ids");
        Check(run(106, 200000, 16826) == 16826, "retention limit recycles the slot");
        Check(run(108, 200000, 16826) == 0, "reuse after recycling");
        stages[4].samplerKey = 1;
        Check(run(110, 200000, 1) == 1, "sampler changes force a fresh set");
    }
    memory::DestroyBuffer(vb);
    memory::DestroyBuffer(ib);
    texture::DestroyIdle(image);
    pipelines::Shutdown();
    shaders::Shutdown();
    texture::Shutdown();
    memory::Shutdown();
    context::Teardown();
    manifest::Unload();
    DestroyWindow(window);
}
