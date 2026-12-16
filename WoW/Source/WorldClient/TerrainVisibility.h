#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

class C3Vector;
class CMapChunk;
class CChunkLiquid;

// Frame-local ordered buckets replace the intrusive sort lists on the dense
// outdoor path. Previous results are usable only for the same live inputs.
namespace TerrainVisibility {
    struct Clip {
        float heights[384];
        uint8_t mask[384];

        bool Matches(const float* h, const uint8_t* m) const {
            return !std::memcmp(heights, h, sizeof heights) && !std::memcmp(mask, m, sizeof mask);
        }
        void Save(const float* h, const uint8_t* m) {
            std::memcpy(heights, h, sizeof heights);
            std::memcpy(mask, m, sizeof mask);
        }
        void Apply(float* h, uint8_t* m) const {
            std::memcpy(h, heights, sizeof heights);
            std::memcpy(m, mask, sizeof mask);
        }
    };

    template<class T>
    struct OrderedInput {
        std::vector<T*> current, previous;
        Clip before{};
        bool valid = false;

        bool Match(bool stable, const float* h, const uint8_t* m) const {
            return stable && valid && current == previous && before.Matches(h, m);
        }
        void Start(bool eligible, const float* h, const uint8_t* m) {
            valid = eligible;
            if (valid) before.Save(h, m);
        }
        void Finish() {
            if (valid) previous.swap(current);
            current.clear();
        }
    };
    using Input = OrderedInput<CMapChunk>;
    struct Hit {
        CMapChunk* chunk;
        bool terrain;
        int occluder;
        bool operator==(const Hit& other) const {
            return chunk == other.chunk && terrain == other.terrain && occluder == other.occluder;
        }
    };
    struct Bucket {
        Input chunks, occlusion;
        OrderedInput<CChunkLiquid> water;
        std::vector<CChunkLiquid*> visibleWater;
        std::vector<Hit> hits;
        Clip after{};
    };
    // Absolute time keeps the expiry list ordered by last use, so the
    // map update can stop at the first live buffer. The list owns no memory.
    inline double resourceClock = 0;
    inline bool Expired(float stamp, float lifetime) {
        return resourceClock - stamp > lifetime;
    }
    inline unsigned auditBucket = 0, checks = 0, mismatches = 0;
    inline bool failed = false, stable = false;
    inline void Verify(bool ok) {
        ++checks;
        if (!ok) {
            ++mismatches;
            failed = true;
            stable = false;
        }
    }
    // One contiguous range per submitted chunk, including empty ranges.
// A view or order change discards the unused suffix before recording again.
struct LiquidOrder {
    struct Entry { CChunkLiquid* liquid; int bucket; };
    std::vector<Entry> entries;
    uint32_t cursor = 0;

    void Restart() { cursor = 0; }
    void Trim() { entries.resize(cursor); }
    template<class Link>
    void Replay(uint32_t end, Link link) {
        while (cursor < end) {
            auto& item = entries[cursor++];
            link(item.liquid, item.bucket);
        }
    }
};
inline uint64_t liquidReused = 0, waterTestsSaved = 0, waterChecks = 0, waterErrors = 0;
inline bool repeat = false;
inline Bucket buckets[64];
    inline bool collecting = false, eligible = false;
    inline uint64_t generation = 1, reused = 0, rasterReused = 0, sorted = 0;
    inline void Clear() {
        collecting = false;
        for (auto& b : buckets) {
            b.water.current.clear();
            b.chunks.current.clear();
            b.occlusion.current.clear();
        }
    }
    void Invalidate();
    void Begin(bool enabled);
    // The active 243x243 window fits in this toroidal grid. Larger
    // windows can alias safely because each cell also checks its owner.
    inline unsigned Cell(unsigned x, unsigned y) { return ((y & 255u) << 8) | (x & 255u); }
    struct Tag {
        CMapChunk* owner = nullptr;
        uint64_t epoch = 0;
        bool Matches(CMapChunk* chunk) const { return owner == chunk && epoch == generation; }
    };
    inline uint64_t spatialHits = 0, spatialMisses = 0, spatialChecks = 0, refreshed = 0;
    struct Result { float distance; int bucket; uint32_t end; };
    int DistanceBucket(const C3Vector& pos, bool water);
    void TestGround(CMapChunk* chunk, Result& out, std::vector<LiquidOrder::Entry>& water);
    void FinishGround();
    void Submit(CMapChunk* chunk, unsigned cell);
    void Classify(CMapChunk* chunk, unsigned cell);
}
