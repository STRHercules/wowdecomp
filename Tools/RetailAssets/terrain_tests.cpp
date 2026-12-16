// RetailTerrainTests <wdt.bin> [<root.bin> <obj0.bin> <tex0.bin>]...: prepares a retail WDT and split tiles and checks
// the result is laid out the way CMap::LoadWdt and CMapArea/CMapChunk::ProcessIffChunks read it
// (WoW/Source/WorldClient/Map.cpp, MapArea.cpp, MapChunk.cpp). Inputs are originals saved with RetailAssetProbe --extract.
#include "Engine/Source/Retail/RetailTerrain.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
int failures = 0;
void Check(bool ok, const std::string& what) { if (!ok) { std::fprintf(stderr, "FAIL: %s\n", what.c_str()); ++failures; } }
uint32_t Tag(const char* s) { return uint32_t(uint8_t(s[0])) << 24 | uint32_t(uint8_t(s[1])) << 16 | uint32_t(uint8_t(s[2])) << 8 | uint8_t(s[3]); }
uint32_t U32(const std::vector<uint8_t>& b, size_t at) { uint32_t v = 0; if (at + 4 <= b.size()) std::memcpy(&v, &b[at], 4); return v; }
std::vector<uint8_t> Load(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void CheckWdt(const std::vector<uint8_t>& w) {
    Check(U32(w, 0) == Tag("MVER") && U32(w, 12) == Tag("MPHD") && U32(w, 16) == 32, "WDT: MVER then 32-byte MPHD");
    Check(U32(w, 52) == Tag("MAIN") && U32(w, 56) == 32768 && w.size() == 60 + 32768, "WDT: MAIN and nothing after");
    Check(!(U32(w, 20) & ~0xEu), "WDT: only 3.3.5 MPHD flags");
    Check(U32(w, 20) & 0x4u, "WDT: big alpha set, split tiles carry 8-bit MCAL");
}

void CheckAdt(const std::vector<uint8_t>& a, const std::string& name) {
    const size_t h = 20; // MHDR payload: offsets count from here
    Check(U32(a, 0) == Tag("MVER") && U32(a, 12) == Tag("MHDR"), name + ": MVER, MHDR");
    const char* tables[] = {"MCIN", "MTEX", "MMDX", "MMID", "MWMO", "MWID", "MDDF", "MODF"};
    for (int i = 0; i < 8; ++i)
        Check(U32(a, h + U32(a, h + 4 + i * 4)) == Tag(tables[i]), name + ": MHDR points at " + tables[i]);
    Check(!(U32(a, h) & 1) || U32(a, h + U32(a, h + 36)) == Tag("MFBO"), name + ": MFBO flag matches");
    Check(U32(a, h + U32(a, h + 44)) == Tag("MTXF"), name + ": MTXF");
    const auto table = [&](int i) { return h + U32(a, h + 4 + i * 4); };
    // MH2O: what Liquid::CInstanceVertexData reads (WoW/Source/LiquidSystem/LiquidData.cpp).
    if (U32(a, h + 40)) {
        const size_t m = table(9);
        Check(U32(a, m) == Tag("MH2O"), name + ": MHDR points at MH2O");
        const size_t base = m + 8, size = U32(a, m + 4);
        size_t instances = 0;
        bool ok = true;
        for (int c = 0; ok && c < 256; ++c) {
            const uint32_t at = U32(a, base + c * 12), layers = U32(a, base + c * 12 + 4);
            for (uint32_t l = 0; ok && l < layers; ++l, ++instances) {
                const size_t inst = base + at + l * 24;
                const uint32_t type = U32(a, inst) & 0xFFFF, lvf = U32(a, inst) >> 16;
                const uint32_t w = a[inst + 14], hh = a[inst + 15], n = (w + 1) * (hh + 1);
                const uint32_t bitmap = U32(a, inst + 16), vertices = U32(a, inst + 20), per = lvf == 0 ? 5 : lvf == 1 ? 8 : 1;
                ok = type >= 1 && type <= 4 && lvf <= 2 && a[inst + 12] + w <= 8 && a[inst + 13] + hh <= 8
                    && (!bitmap || bitmap + (w * hh + 7) / 8 <= size) && vertices && vertices + n * per <= size;
            }
        }
        Check(ok, name + ": MH2O instances are stock types in 3.3.5 vertex formats");
        std::printf("%s: %zu liquid instances\n", name.c_str(), instances);
    }
    const uint32_t mmdxSize = U32(a, table(2) + 4), mmidCount = U32(a, table(3) + 4) / 4;
    const uint32_t mwmoSize = U32(a, table(4) + 4), mwidCount = U32(a, table(5) + 4) / 4;
    for (uint32_t i = 0; i < mmidCount; ++i) Check(U32(a, table(3) + 8 + i * 4) < mmdxSize, name + ": MMID inside MMDX");
    for (uint32_t i = 0; i < mwidCount; ++i) Check(U32(a, table(5) + 8 + i * 4) < mwmoSize, name + ": MWID inside MWMO");
    const uint32_t doodads = U32(a, table(6) + 4) / 36, objects = U32(a, table(7) + 4) / 64;
    for (uint32_t i = 0; i < doodads; ++i) Check(U32(a, table(6) + 8 + i * 36) < mmidCount, name + ": MDDF names an MMID slot");
    for (uint32_t i = 0; i < objects; ++i) Check(U32(a, table(7) + 8 + i * 64) < mwidCount, name + ": MODF names an MWID slot");
    const size_t mcin = table(0) + 8;
    // Each doodad must be listed by the chunk its position falls in (chunk 0's header gives the tile corner).
    const auto f32 = [&](size_t at) { float v; std::memcpy(&v, &a[at], 4); return v; };
    const size_t chunk0 = U32(a, mcin) + 8;
    const float originX = 17066.666f - f32(chunk0 + 0x6C), originZ = 17066.666f - f32(chunk0 + 0x68);
    size_t listed = 0, refsTotal = 0;
    for (uint32_t d = 0; d < doodads; ++d) {
        const int cx = int((f32(table(6) + 8 + d * 36 + 8) - originX) / (100.0f / 3)), cy = int((f32(table(6) + 8 + d * 36 + 16) - originZ) / (100.0f / 3));
        if (cx < 0 || cx > 15 || cy < 0 || cy > 15) { ++listed; continue; } // placed outside its own tile
        const size_t hdr = U32(a, mcin + (cy * 16 + cx) * 16) + 8, end = hdr + U32(a, hdr - 4);
        for (size_t p = hdr + 128; p < end; p += 8 + U32(a, p + 4))
            if (U32(a, p) == Tag("MCRF"))
                for (uint32_t r = 0; r < U32(a, hdr + 0x10); ++r) listed += U32(a, p + 8 + r * 4) == d;
    }
    for (int i = 0; i < 256; ++i) refsTotal += U32(a, U32(a, mcin + i * 16) + 8 + 0x10);
    Check(listed == doodads, name + ": every doodad listed by its own chunk (" + std::to_string(listed) + "/" + std::to_string(doodads) + ")");
    std::printf("%s: %u doodads, %zu doodad refs, %u WMOs\n", name.c_str(), doodads, refsTotal, objects);
    // Placed WMOs keep their retail scale for CMap::CreateMapObjDef.
    size_t scaled = 0;
    if (objects) {
        const size_t modf = table(7) + 8;
        for (uint32_t o = 0; o < objects; ++o) {
            const uint32_t scale = U32(a, modf + o * 64 + 0x3C) >> 16;
            Check(scale != 0, name + ": WMO placement " + std::to_string(o) + " keeps its scale");
            scaled += scale != 1024;
        }
    }
    std::printf("%s: %zu of %u WMOs not at scale 1.0\n", name.c_str(), scaled, objects);
    int holeChunks = 0;
    for (int i = 0; i < 256; ++i) {
        const size_t at = U32(a, mcin + i * 16), size = U32(a, mcin + i * 16 + 4);
        if (U32(a, at) != Tag("MCNK") || U32(a, at + 4) + 8 != size) { Check(false, name + ": MCIN entry " + std::to_string(i)); continue; }
        const size_t hdr = at + 8, end = hdr + U32(a, at + 4);
        const uint32_t layers = U32(a, hdr + 0x0C), refs = U32(a, hdr + 0x10) + U32(a, hdr + 0x38), alpha = U32(a, hdr + 0x28);
        bool ok = !(U32(a, hdr) & 0x10000);
        // A hole keeps its fine 8x8 mask and the flag that makes CMapChunk::HoleAt read it.
        const uint32_t folded = U32(a, hdr + 0x3C) & 0xFFFF;
        const bool fine = U32(a, hdr + 0x78) || U32(a, hdr + 0x7C);
        Check(!folded || (fine && (U32(a, hdr) & 0x20000)), name + ": MCNK " + std::to_string(i) + " hole keeps its fine mask");
        holeChunks += folded != 0;
        size_t mcly = 0;
        for (size_t p = hdr + 128; ok && p < end;) {
            const uint32_t tag = U32(a, p), n = U32(a, p + 4);
            if (tag == Tag("MCLY")) { ok = n == layers * 16 && layers <= 4; mcly = p + 8; }
            if (tag == Tag("MCAL") && mcly) // every layer with an alpha map (0x100) starts inside MCAL
                for (uint32_t l = 1; ok && l < layers; ++l) {
                    const uint32_t flags = U32(a, mcly + l * 16 + 4), offset = U32(a, mcly + l * 16 + 8);
                    ok = !(flags & 0x100) || offset < n;
                    // an uncompressed map holds all 4096 texels; flag 0x8000 makes the client read it as 8-bit
                    if (ok && (flags & 0x100) && !(flags & 0x200)) ok = n - offset >= 4096 && (U32(a, hdr) & 0x8000);
                    if (flags & 0x200) continue;
                    // the shaders subtract the alphas from the base, which breaks if they sum past 255
                    if (ok && l == layers - 1 && !(U32(a, mcly + 20) & 0x200) && layers > 1)
                        for (uint32_t t = 0; ok && t < 4096; t += 13) {
                            uint32_t sum = 0;
                            for (uint32_t k = 1; k < layers; ++k)
                                if (!(U32(a, mcly + k * 16 + 4) & 0x200)) sum += a[p + 8 + U32(a, mcly + k * 16 + 8) + t];
                            ok = sum <= 255;
                        }
                }
            if (tag == Tag("MCRF")) ok = n == refs * 4;
            if (tag == Tag("MCAL")) ok = n + 8 == alpha;
            if (tag == Tag("MCNR")) ok = n == 448;
            p += 8 + n;
            ok = ok && p <= end;
        }
        Check(ok, name + ": MCNK " + std::to_string(i) + " walks cleanly");
    }
    std::printf("%s: %d chunks with holes\n", name.c_str(), holeChunks);
}

void CheckLeftEdgeFaded(const std::vector<uint8_t>& a, const std::string& name) {
    const size_t h = 20, mcin = h + U32(a, h + 4) + 8;
    for (int y = 0; y < 16; ++y) {
        const size_t at = U32(a, mcin + y * 16 * 16), hdr = at + 8, end = hdr + U32(a, at + 4);
        const uint32_t layers = U32(a, hdr + 0x0C);
        size_t mcly = 0, mcal = 0;
        for (size_t p = hdr + 128; p < end; p += 8 + U32(a, p + 4)) {
            if (U32(a, p) == Tag("MCLY")) mcly = p + 8;
            if (U32(a, p) == Tag("MCAL")) mcal = p + 8;
        }
        bool clean = true;
        if (mcly && mcal && layers > 1 && !(U32(a, mcly + 20) & 0x200)) // a chunk left compressed had nothing to fade
            for (int row = 0; row < 64; ++row) {
                uint32_t sum = 0;
                for (uint32_t l = 1; l < layers; ++l) sum += a[mcal + U32(a, mcly + l * 16 + 8) + row * 64];
                clean = clean && (sum == 0 || sum >= 250); // 250+: no base was painted here, so the proportions stay
            }
        Check(clean || layers < 2, name + ": left edge of row " + std::to_string(y) + " fades to the base");
    }
}

float F32(const std::vector<uint8_t>& b, size_t at) { float v = 0; if (at + 4 <= b.size()) std::memcpy(&v, &b[at], 4); return v; }

// ShiftAdt by (3, -2) tiles as place 5: every MCNK, doodad and WMO moves by exactly that, IDs carry the place.
void CheckShift(const std::vector<uint8_t>& a, const std::string& name) {
    const float tile = 1600.0f / 3.0f;
    std::vector<uint8_t> b = a;
    std::string error;
    Check(Retail::ShiftAdt(b, 3, -2, 5, error), name + ": shift: " + error);
    Check(b.size() == a.size(), name + ": shift keeps the size");
    size_t mcnk = 0, doodads = 0, objects = 0;
    bool moved = true;
    for (size_t o = 0; o + 8 <= a.size(); o += 8 + U32(a, o + 4)) {
        const uint32_t tag = U32(a, o), size = U32(a, o + 4);
        const size_t d = o + 8;
        if (tag == Tag("MCNK")) {
            ++mcnk;
            moved = moved && std::abs(F32(b, d + 0x68) - F32(a, d + 0x68) - 2 * tile) < 0.01f
                && std::abs(F32(b, d + 0x6C) - F32(a, d + 0x6C) + 3 * tile) < 0.01f;
        }
        for (uint32_t k = 0; tag == Tag("MDDF") && k + 36 <= size; k += 36, ++doodads)
            moved = moved && U32(b, d + k + 4) == (5u << 27 | U32(a, d + k + 4))
                && std::abs(F32(b, d + k + 8) - F32(a, d + k + 8) - 3 * tile) < 0.01f
                && F32(b, d + k + 12) == F32(a, d + k + 12)
                && std::abs(F32(b, d + k + 16) - F32(a, d + k + 16) + 2 * tile) < 0.01f;
        for (uint32_t k = 0; tag == Tag("MODF") && k + 64 <= size; k += 64, ++objects)
            for (size_t v : {8u, 32u, 44u})
                moved = moved && std::abs(F32(b, d + k + v) - F32(a, d + k + v) - 3 * tile) < 0.01f
                    && std::abs(F32(b, d + k + v + 8) - F32(a, d + k + v + 8) + 2 * tile) < 0.01f;
    }
    Check(mcnk == 256 && moved, name + ": shift moves chunks, doodads (" + std::to_string(doodads) + ") and WMOs ("
        + std::to_string(objects) + ") by whole tiles");
    Check(!Retail::ShiftAdt(b, 0, 0, 32, error), name + ": place index 32 is refused");
}

// FloatAdt (a floating place): the cut bits reach every chunk's fine holes, the layout still reads, and every chunk
// gets exactly one ocean layer after the liquids it had; running it twice adds no second ocean.
void CheckFloat(const std::vector<uint8_t>& a, const std::string& name) {
    std::vector<uint8_t> cut(256 * 8), b = a;
    for (int c = 0; c < 256; ++c) cut[c * 8 + c % 8] = uint8_t(1u << (c % 7)); // one fine hole per chunk
    for (int y = 0; y < 8; ++y) cut[17 * 8 + y] = 0xFF;                       // chunk 17 cut whole
    std::string error;
    Check(Retail::FloatAdt(b, cut, -0.5f, error), name + ": float: " + error);
    CheckAdt(b, name + " (floated)");
    const size_t h = 20, mcin = h + U32(b, h + 4) + 8, mh2o = h + U32(b, h + 40) + 8;
    const size_t ah = 20, amh2o = U32(a, ah + 40) ? ah + U32(a, ah + 40) + 8 : 0;
    bool holes = true, ocean = true;
    for (int c = 0; c < 256; ++c) {
        const size_t chunk = U32(b, mcin + c * 16) + 8;
        holes = holes && (U32(b, chunk) & 0x20000) && (b[chunk + 0x78 + c % 8] & (1u << (c % 7)))
            && (c != 17 || (U32(b, chunk + 0x78) == 0xFFFFFFFFu && U32(b, chunk + 0x7C) == 0xFFFFFFFFu));
        const uint32_t before = amh2o ? U32(a, amh2o + c * 12 + 4) : 0, after = U32(b, mh2o + c * 12 + 4);
        uint32_t oceans = 0;
        for (uint32_t l = 0; l < after; ++l) oceans += (U32(b, mh2o + U32(b, mh2o + c * 12) + l * 24) & 0xFFFF) == 2;
        const bool hadOcean = amh2o && [&] { for (uint32_t l = 0; l < before; ++l)
            if ((U32(a, amh2o + U32(a, amh2o + c * 12) + l * 24) & 0xFFFF) == 2) return true; return false; }();
        ocean = ocean && oceans >= 1 && after == before + (hadOcean ? 0 : 1);
    }
    Check(holes, name + ": float cuts the fine holes it was given");
    Check(ocean, name + ": float adds one ocean layer to each chunk without one");
    std::vector<uint8_t> twice = b;
    Check(Retail::FloatAdt(twice, cut, -0.5f, error) && twice.size() == b.size(), name + ": float twice adds nothing");
    Check(!Retail::FloatAdt(b, std::vector<uint8_t>(10), 0.0f, error), name + ": a short mask is refused");
}
}

// LiftAdt: every chunk base and every doodad and WMO height move by exactly dz; nothing else changes size.
void CheckLift(const std::vector<uint8_t>& a, const std::string& name) {
    std::vector<uint8_t> b = a;
    std::string error;
    Check(Retail::LiftAdt(b, -450.0f, error), name + ": lift: " + error);
    CheckAdt(b, name + " (lifted)");
    const size_t h = 20, mcin = h + U32(a, h + 4) + 8, mddf = h + U32(a, h + 28) + 8, modf = h + U32(a, h + 32) + 8;
    bool moved = b.size() == a.size();
    for (int c = 0; c < 256; ++c) {
        const size_t chunk = U32(a, mcin + c * 16) + 8;
        moved = moved && std::fabs(F32(b, chunk + 0x70) - (F32(a, chunk + 0x70) - 450.0f)) < 0.01f;
    }
    for (size_t i = 0; i + 36 <= U32(a, mddf - 4); i += 36)
        moved = moved && std::fabs(F32(b, mddf + i + 12) - (F32(a, mddf + i + 12) - 450.0f)) < 0.01f
            && F32(b, mddf + i + 8) == F32(a, mddf + i + 8);
    for (size_t i = 0; i + 64 <= U32(a, modf - 4); i += 64)
        moved = moved && std::fabs(F32(b, modf + i + 12) - (F32(a, modf + i + 12) - 450.0f)) < 0.01f;
    Check(moved, name + ": lift moves chunks, doodads and WMOs down by exactly dz");
}

// SinkAdt (a place sunk into the sea): exactly the marked vertices go down to the floor, the rest keep their height.
void CheckSink(const std::vector<uint8_t>& a, const std::string& name) {
    std::vector<uint8_t> sink(256 * 19), b = a;
    for (int k = 0; k < 145; ++k) sink[5 * 19 + k / 8] |= uint8_t(1u << (k % 8)); // chunk 5 whole
    sink[6 * 19] = 1;                                                              // chunk 6, vertex 0 only
    std::string error;
    Check(Retail::SinkAdt(b, sink, -500.0f, error), name + ": sink: " + error);
    CheckAdt(b, name + " (sunk)");
    const size_t h = 20, mcin = h + U32(a, h + 4) + 8;
    const auto height = [&](const std::vector<uint8_t>& t, int c, int k) {
        const size_t chunk = U32(t, mcin + c * 16);
        float base = 0, v = 0;
        std::memcpy(&base, &t[chunk + 8 + 0x70], 4);
        std::memcpy(&v, &t[chunk + U32(t, chunk + 8 + 0x14) + 8 + k * 4], 4);
        return base + v;
    };
    bool down = true, kept = true;
    for (int k = 0; k < 145; ++k) down = down && height(b, 5, k) <= -499.99f;
    down = down && height(b, 6, 0) <= -499.99f;
    for (int k = 1; k < 145; ++k) kept = kept && height(b, 6, k) == height(a, 6, k);
    for (int k = 0; k < 145; ++k) kept = kept && height(b, 7, k) == height(a, 7, k);
    Check(down, name + ": sink lowers every marked vertex to the floor");
    Check(kept && b.size() == a.size(), name + ": sink leaves unmarked vertices and the layout alone");
    Check(!Retail::SinkAdt(b, std::vector<uint8_t>(10), 0.0f, error), name + ": a short sink mask is refused");
}

int main(int argc, char** argv) {
    if (argc < 2 || (argc - 2) % 3) {
        std::fprintf(stderr, "Usage: RetailTerrainTests <wdt.bin> [<root.bin> <obj0.bin> <tex0.bin>]...\n");
        return 2;
    }
    std::string error;
    std::vector<uint8_t> out;
    std::vector<Retail::WdtTile> tiles;
    Check(Retail::PrepareWdt(Load(argv[1]), out, tiles, error), error);
    CheckWdt(out);
    std::printf("%s: %zu tiles\n", argv[1], tiles.size());
    Check(!Retail::PrepareWdt(std::vector<uint8_t>(out.begin(), out.begin() + 10), out, tiles, error), "truncated WDT is refused");
    for (int i = 2; i + 2 < argc; i += 3) {
        const auto root = Load(argv[i]);
        const bool ok = Retail::PrepareAdt(root, Load(argv[i + 1]), Load(argv[i + 2]), out, error);
        Check(ok, std::string(argv[i]) + ": " + error);
        if (ok) CheckAdt(out, argv[i]);
        if (ok) CheckShift(out, argv[i]);
        if (ok) CheckFloat(out, argv[i]);
        if (ok) CheckSink(out, argv[i]);
        if (ok) CheckLift(out, argv[i]);
        if (ok) { // AddDoodads: one huge rock mid-tile is named, placed once and listed by every chunk it reaches
            const size_t h = 20, chunk0 = U32(out, h + U32(out, h + 4) + 8) + 8;
            const float tile = 1600.0f / 3.0f, originX = 17066.666f - F32(out, chunk0 + 0x6C), originZ = 17066.666f - F32(out, chunk0 + 0x68);
            const uint32_t tx = uint32_t(std::lround(originX / tile)), ty = uint32_t(std::lround(originZ / tile));
            Retail::ExtraDoodad rock;
            rock.model = "world\\expansion01\\doodads\\nagrand\\rocks\\nagrand_rockfloating_huge01.m2";
            rock.uid = 0x7FFF001;
            rock.position[0] = originX + tile / 2; rock.position[1] = 500; rock.position[2] = originZ + tile / 2;
            rock.scale = 2; rock.radius = 400;
            auto obj = Load(argv[i + 1]);
            std::vector<uint8_t> withRock;
            Check(Retail::AddDoodads(obj, {rock}, tx, ty, error), std::string(argv[i]) + ": add doodads: " + error);
            const bool prepared = Retail::PrepareAdt(root, obj, Load(argv[i + 2]), withRock, error);
            Check(prepared, std::string(argv[i]) + ": prepare with rock: " + error);
            if (prepared) {
                CheckAdt(withRock, std::string(argv[i]) + " (rock)");
                const size_t mmdx = h + U32(withRock, h + 12), mddf = h + U32(withRock, h + 28), mcin = h + U32(withRock, h + 4) + 8;
                const std::string names(withRock.begin() + mmdx + 8, withRock.begin() + mmdx + 8 + U32(withRock, mmdx + 4));
                const uint32_t count = U32(withRock, mddf + 4) / 36, last = count - 1;
                bool listed = true;
                for (int c = 0; c < 256; ++c) { // every chunk's MCRF (header 0x20 offset, 0x10 doodad count) names it
                    const size_t mc = U32(withRock, mcin + c * 16) + 8, refs = mc + U32(withRock, mc + 0x20); // offsets count from the MCNK header
                    bool found = false;
                    for (uint32_t r = 0; r < U32(withRock, mc + 0x10); ++r) found = found || U32(withRock, refs + r * 4) == last;
                    listed = listed && found;
                }
                Check(names.find("nagrand_rockfloating_huge01.m2") != std::string::npos && U32(withRock, mddf + 8 + last * 36 + 4) == 0x7FFF001
                    && (U32(withRock, mddf + 8 + last * 36 + 32) & 0xFFFF) == 2048, std::string(argv[i]) + ": rock named and placed at scale 2");
                Check(listed, std::string(argv[i]) + ": every chunk the rock reaches lists it");
            }
        }
        // A neighbour tile holding only each border chunk's base texture: the left column must lose every other layer.
        Retail::TileTextures own, left;
        Check(Retail::ReadTileTextures(Load(argv[i + 2]), own), std::string(argv[i]) + ": kept textures read");
        left.chunks = own.chunks;
        for (int y = 0; y < 16 && own.chunks.size() == 256; ++y) left.chunks[y * 16 + 15] = {own.chunks[y * 16][0], 0, 0, 0};
        const Retail::TileTextures* adjoining[4] = {&left, nullptr, nullptr, nullptr};
        std::vector<uint8_t> faded;
        if (ok && Retail::PrepareAdt(root, Load(argv[i + 1]), Load(argv[i + 2]), faded, error, adjoining)) CheckLeftEdgeFaded(faded, argv[i]);
        std::printf("%s: %zu -> %zu bytes\n", argv[i], root.size(), out.size());
    }
    if (failures) return 1;
    std::puts("RetailTerrainTests passed");
    return 0;
}
