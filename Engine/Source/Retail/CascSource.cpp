#include "Engine/Source/Retail/CascSource.h"
#include "Engine/Source/Retail/BusyNotice.h"
#include "Engine/Source/Retail/DecodedCache.h"
#include "Engine/Source/Retail/PackedArchives.h"
#include "Engine/Source/Retail/RetailModel.h"
#include "Engine/Source/Retail/RetailWmo.h"
#include "Engine/Source/Retail/RetailTerrain.h"
#include <array>
#include "Engine/Source/Retail/ClientTables.h"
#include "Engine/Source/Retail/SlimeGiant.h"
#include "Engine/Source/Retail/Centaur.h"
#include "Engine/Source/Retail/Ethereal.h"
#include "Engine/Source/Retail/EtherealModel.h"
#include "Engine/Source/Retail/ShipSailsPrepare.h"
#include <CascLib.h>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <set>
#include <sstream>
#include <stdexcept>

namespace Retail {
namespace {
std::atomic<PackedAssetReader> packedAssetReader{nullptr};
std::string Normalize(std::string name) {
    for (auto& c : name) {
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return name;
}
std::string Trim(std::string text) {
    const auto start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return {};
    return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}
bool Number(const std::string& s, uint32_t& result, int base = 10) {
    auto parsed = std::from_chars(s.data(), s.data() + s.size(), result, base);
    return !s.empty() && parsed.ec == std::errc() && parsed.ptr == s.data() + s.size() && result;
}
std::string Extension(const std::string& name) {
    const auto dot = name.find_last_of('.');
    return dot == std::string::npos ? "" : name.substr(dot);
}
bool SafeName(const std::string& name) {
    if (name.empty() || name.front() == '/' || name.find(':') != std::string::npos) return false;
    std::istringstream parts(name);
    std::string part;
    while (std::getline(parts, part, '/')) if (part == ".." || part.empty()) return false;
    return true;
}
bool TableName(const std::string& name) {
    for (const char* table : {"item.dbc", "itemdisplayinfo.dbc", "creaturemodeldata.dbc", "creaturedisplayinfo.dbc",
        "spell.dbc", "spellicon.dbc", "skilllineability.dbc", "spellvisual.dbc", "spellvisualkit.dbc",
        "spellvisualeffectname.dbc", "spellvisualkitmodelattach.dbc", "spellcategory.dbc", "spellduration.dbc", "spellradius.dbc",
        "spellrange.dbc", "itemset.dbc", "itemlimitcategory.dbc", "itemextendedcost.dbc", "spellitemenchantment.dbc",
        "scalingstatdistribution.dbc", "gameobjectdisplayinfo.dbc"})
        if (name == std::string("dbfilesclient/") + table) return true;
    return false;
}
bool Failure(std::string& error, const char* message) { error = message; return false; }

// 3.3.5 draws only power-of-two textures (others show as the green missing-texture fill); retail's decor thumbnails
// are 400 x 400 DXT. Copies mip 0's blocks into the top-left of the next power-of-two canvas, padding with zero blocks
// and dropping the mip chain; the UI crops back with SetTexCoord. Leaves anything else untouched.
void PadBlpToPowerOfTwo(std::vector<uint8_t>& bytes) {
    const auto u32 = [&](size_t at) { uint32_t v; std::memcpy(&v, bytes.data() + at, 4); return v; };
    const uint32_t w = u32(12), h = u32(16), offset = u32(20), size = u32(84);
    const auto pow2 = [](uint32_t v) { uint32_t p = 1; while (p < v) p <<= 1; return p; };
    if (bytes[8] != 2 || !w || !h || w > 2048 || h > 2048 || (w % 4) || (h % 4) || (pow2(w) == w && pow2(h) == h))
        return;
    const uint32_t block = bytes[10] == 0 ? 8 : 16; // DXT1, else DXT3/DXT5
    const uint32_t rowBytes = w / 4 * block, rows = h / 4, W = pow2(w), H = pow2(h), outRow = W / 4 * block;
    if (size < rowBytes * rows || uint64_t(offset) + rowBytes * rows > bytes.size()) return;
    constexpr uint32_t data = 148 + 1024; // header, then BLP2's 256-entry palette (unused by DXT)
    std::vector<uint8_t> out(data + size_t(outRow) * (H / 4), 0);
    std::memcpy(out.data(), bytes.data(), 12);
    out[11] = 0; // no mips
    const uint32_t header[] = { W, H, data, outRow * (H / 4) };
    std::memcpy(out.data() + 12, header, 8);
    std::memcpy(out.data() + 20, header + 2, 4);
    std::memcpy(out.data() + 84, header + 3, 4);
    for (uint32_t y = 0; y < rows; ++y)
        std::memcpy(out.data() + data + size_t(y) * outRow, bytes.data() + offset + size_t(y) * rowBytes, rowBytes);
    bytes.swap(out);
}
bool CascFailure(std::string& error, const char* operation) {
    error = std::string(operation) + " (CascLib error " + std::to_string(GetCascError()) + ")";
    return false;
}
struct File {
    HANDLE handle = nullptr;
    ~File() { if (handle) CascCloseFile(handle); }
};
#ifdef _WIN32
struct CacheLock {
    HANDLE handle;
    explicit CacheLock(HANDLE mutex) : handle(mutex) {
        if (handle) {
            const auto status = WaitForSingleObject(handle, INFINITE);
            if (status != WAIT_OBJECT_0 && status != WAIT_ABANDONED) throw std::runtime_error("Cannot lock CDN cache");
        }
    }
    ~CacheLock() { if (handle) ReleaseMutex(handle); }
};
#else
struct CacheLock { explicit CacheLock(void*) {} };
#endif
struct Model {
    std::vector<uint8_t> bytes;
    ModelFiles files;
    bool character = false;
    bool slimeGiant = false;
    bool centaur = false;
    bool centaurFemale = false;
    uint32_t ethereal = 0;
};
struct Reference {
    uint32_t id = 0;
    std::shared_ptr<Model> owner;
    uint16_t animation = 0;
    uint16_t variation = 0;
};
}

struct CascSource::Impl {
    std::mutex mutex;
    HANDLE storage = nullptr;
    HANDLE cacheMutex = nullptr;
    std::string path, product = "wow", region = "us", build, keys, tables, cache, tablePolicy = "tables";
    SourceKind kind = SourceKind::Retail;
    Statistics stats;
    PackedArchives packed;
    int ReadPacked(const char* name, std::vector<uint8_t>& bytes, std::string& error, uint32_t* size) {
        if (auto reader = packedAssetReader.load()) return reader(name, bytes, error, size);
        return packed.Read(name, bytes, error, size);
    }
    // Where a packed patch MPQ keeps this file (Tools/RetailAssets/pack_cache.py, pack_hots.py); empty if not packable.
    std::string PackedName(const Reference& ref, const std::string& internal) const {
        if (build.empty()) return {};
        if (ref.id) return "EsteriaRetail\\" + product + "-" + build + "\\" + std::to_string(locale) + "\\" + std::to_string(ref.id) + ".bin";
        if (kind != SourceKind::HotS || !files || internal.empty()) return {};
        auto name = "EsteriaHotS\\" + product + "-" + build + "\\" + internal;
        std::replace(name.begin(), name.end(), '/', '\\');
        return name;
    }
    std::string Prefix() const { return SourcePrefix(kind); }
    uint32_t locale = CASC_LOCALE_ENUS;
    bool online = true, configured = false, files = false;
    std::string configurationError = "RetailCasc.ini has not been configured";
    std::map<std::string, uint32_t> names;
    std::map<std::string, std::string> sourcePaths;
    std::map<std::string, Reference> dependencies;
    std::map<std::string, std::array<uint32_t, 2>> terrainTiles; // <map>_<x>_<y>.adt -> obj0, tex0 (root is the dependency)
    std::map<uint32_t, TileTextures> terrainEdges; // by _tex0 FileDataID
    // Not in the original: Retail maps placed inside one of our maps (the seamless seas' landmasses), from the `places`
    // registry. A place's tiles are registered under the host map's tile names, shifted, the first time anything in
    // the host's folder is asked for; reading one moves the prepared tile by the same shift (ShiftAdt).
    struct Place {
        std::string prefix;          // world/maps/<host>/<host>_
        uint32_t wdt = 0, index = 0; // Retail WDT FileDataID; 1-31, the top five bits of the place's object unique IDs
        int dx = 0, dy = 0;          // Retail tile + (dx, dy) = host tile
        uint32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0; // Retail tiles taken, inclusive
        bool expanded = false;
        // Not in the original: a floating place (Zephras Isle). Per place tile (x, y), 2048 bytes of fine holes to cut
        // (FloatAdt); an ocean layer goes in at `sea` under every chunk of every tile of the place.
        struct Floats {
            float sea = 0;
            std::map<std::pair<uint32_t, uint32_t>, std::vector<uint8_t>> cut;
            // Not in the original: a place sunk into the sea instead (SinkAdt): per tile, vertex bits lowered to `floor`.
            float floor = 0;
            std::map<std::pair<uint32_t, uint32_t>, std::vector<uint8_t>> sink;
            float lift = 0; // yards the whole place moves up (negative: down), before sink and sea (LiftAdt)
            std::vector<ExtraDoodad> doodads; // the underside rocks (AddDoodads), in the place's placement space
        };
        std::shared_ptr<const Floats> floats;
    };
    std::vector<Place> places;
    struct TileFloat { float sea = 0; std::vector<uint8_t> cut; uint32_t x = 0, y = 0; std::vector<ExtraDoodad> doodads;
        float floor = 0; std::vector<uint8_t> sink; float lift = 0; };
    std::map<std::string, TileFloat> tileFloat; // host tile name -> its float cut, for floating places only
    std::map<std::string, std::array<int, 3>> tileShift; // host tile name -> dx, dy, place index

    void ExpandPlaces(const std::string& key) {
        std::map<uint32_t, std::vector<WdtTile>> wdts; // a place may be many rows (strips) of one Retail map
        for (auto& place : places) {
            const auto folder = place.prefix.substr(0, place.prefix.find_last_of('/') + 1);
            if (place.expanded || key.compare(0, folder.size(), folder) != 0) continue;
            place.expanded = true; // once, even on failure: a broken place must not refetch on every file open
            auto cached = wdts.find(place.wdt);
            if (cached == wdts.end()) {
                std::vector<uint8_t> raw, prepared;
                std::vector<WdtTile> read;
                std::string error;
                if (!Fetch(Reference{place.wdt}, "", raw, error) || !PrepareWdt(raw, prepared, read, error)) {
                    std::ofstream("Logs/RetailAssets.log", std::ios::app) << "place " << place.wdt << " in "
                        << place.prefix << ": " << error << "\n";
                    read.clear();
                }
                cached = wdts.emplace(place.wdt, std::move(read)).first;
            }
            for (const auto& t : cached->second) {
                const int hx = int(t.x) + place.dx, hy = int(t.y) + place.dy;
                if (t.x < place.x0 || t.x > place.x1 || t.y < place.y0 || t.y > place.y1 || hx < 0 || hx > 63 || hy < 0 || hy > 63)
                    continue;
                const auto name = place.prefix + std::to_string(hx) + "_" + std::to_string(hy) + ".adt";
                dependencies[name] = Reference{t.root};
            // Use the host coordinates after the placement shift.
            if (t.mapTexture) dependencies[name + ".blp"] = Reference{t.mapTexture};
                terrainTiles[name] = {t.obj0, t.tex0};
                tileShift[name] = {place.dx, place.dy, int(place.index)};
                if (place.floats) {
                    const auto cut = place.floats->cut.find({t.x, t.y});
                    TileFloat f{place.floats->sea,
                        cut != place.floats->cut.end() ? cut->second : std::vector<uint8_t>(256 * 8), t.x, t.y, {}};
                    const auto sink = place.floats->sink.find({t.x, t.y});
                    if (sink != place.floats->sink.end()) { f.floor = place.floats->floor; f.sink = sink->second; }
                    f.lift = place.floats->lift;
                    constexpr float kTile = 1600.0f / 3.0f;
                    for (const auto& d : place.floats->doodads) // every rock whose reach overlaps this tile
                        if (d.position[0] + d.radius >= t.x * kTile && d.position[0] - d.radius < (t.x + 1) * kTile &&
                            d.position[2] + d.radius >= t.y * kTile && d.position[2] - d.radius < (t.y + 1) * kTile)
                            f.doodads.push_back(d);
                    tileFloat[name] = std::move(f);
                }
            }
        }
    }
    std::map<std::string, std::pair<std::shared_ptr<Model>, size_t>> models;
    std::map<std::string, uint32_t> cachedSizes;
    std::set<uint32_t> characterModels;
    std::map<uint32_t, HandItemAppearance> handItems;
    HandItemAppearance mainHandPreview;
    ~Impl() {
        if (storage) CascCloseStorage(storage);
#ifdef _WIN32
        if (cacheMutex) CloseHandle(cacheMutex);
#endif
    }

    bool Open(std::string& error) {
        if (!configured) { error = configurationError; return false; }
        if (storage) return true;
        CASC_OPEN_STORAGE_ARGS args = {};
        args.Size = sizeof(args);
        args.szLocalPath = path.c_str();
        args.szCodeName = product.c_str();
        args.szRegion = region.c_str();
        args.szBuildKey = build.empty() ? nullptr : build.c_str();
        args.dwLocaleMask = locale;
        if (!CascOpenStorageEx(nullptr, &args, online, &storage)) return CascFailure(error, "Cannot open CASC storage");
        if (!keys.empty() && !CascImportKeysFromFile(storage, keys.c_str())) {
            CascFailure(error, "Cannot import encryption keys");
            CascCloseStorage(storage);
            storage = nullptr;
            return false;
        }
        return true;
    }

    bool Resolve(const std::string& name, Reference& ref, std::string& internal, std::string& error) {
        if (!SafeName(name)) return Failure(error, "Invalid Retail virtual path");
        if (!places.empty() && name.compare(0, 11, "world/maps/") == 0) ExpandPlaces(name);
        const auto sourcePath = sourcePaths.find(name);
        if (sourcePath != sourcePaths.end()) { internal = sourcePath->second; return true; }
        const auto dep = dependencies.find(name);
        if (dep != dependencies.end()) { ref = dep->second; return true; }
        const auto alias = names.find(name);
        if (alias != names.end()) { ref.id = alias->second; return true; }
        if (kind == SourceKind::Retail && (ref.id = SlimeGiant::PathModel(name))) return true;
        if (kind == SourceKind::Retail && (ref.id = Centaur::PathModel(name))) return true;
        if (kind == SourceKind::Retail && (ref.id = Ethereal::PathModel(name))) return true;
        if (name.compare(0, Prefix().size(), Prefix()) != 0) return Failure(error, "No CDN alias for this path");
        internal = name.substr(Prefix().size());
        // HotS uses named CASC roots, not WoW FileDataIDs (including numeric filenames).
        if (kind == SourceKind::HotS) return true;
        const auto dot = internal.find('.');
        const auto stem = internal.substr(0, dot);
        if (Number(stem, ref.id)) { internal.clear(); return true; }
        // Numeric-looking names must not silently turn an overflowing ID into a path.
        if (stem.find_first_not_of("0123456789") == std::string::npos)
            return Failure(error, "Invalid Retail FileDataID");
        return true;
    }

    bool OpenFile(const Reference& ref, const std::string& internal, File& file, std::string& error, bool lenient = false) {
        CacheLock lock(cacheMutex);
        if (!Open(error)) return false;
        const void* name = ref.id ? CASC_FILE_DATA_ID(ref.id) : internal.c_str();
        DWORD flags = (ref.id ? CASC_OPEN_BY_FILEID : CASC_OPEN_BY_NAME) | (lenient ? CASC_OVERCOME_ENCRYPTED : CASC_STRICT_DATA_CHECK);
        if (!CascOpenFile(storage, name, locale, flags, &file.handle)) return CascFailure(error, "Cannot open Retail file");
        return true;
    }

    bool Fetch(const Reference& ref, const std::string& internal, std::vector<uint8_t>& bytes, std::string& error, bool lenient = false) {
        if (const auto name = PackedName(ref, internal); configured && !name.empty() && !lenient)
        {
            const int packed = ReadPacked(name.c_str(), bytes, error, nullptr);
            if (packed < 0)
                return false;
            if (packed > 0)
            {
                ++stats.reused;
                return true;
            }
        }
        if (files) {
            if (!configured || (!ref.id && kind != SourceKind::HotS)) return Failure(error, "Offline Retail packs require configured FileDataID references");
            std::ifstream input(AssetDiskPath(std::filesystem::path(path) / (ref.id ? std::to_string(ref.id) + ".bin" : internal)), std::ios::binary | std::ios::ate);
            if (!input) return Failure(error, "Missing original asset in offline Retail pack");
            const auto size = input.tellg();
            if (size < 0 || size > 128 * 1024 * 1024) return Failure(error, "Invalid offline Retail asset size");
            bytes.resize(static_cast<size_t>(size));
            input.seekg(0);
            if (!input.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) return Failure(error, "Cannot read offline Retail asset");
            return true;
        }
        const auto cached = CachePath(ref, internal, lenient);
        if (!cached.empty() && ReadDecodedCache(cached, bytes)) { ++stats.reused; return true; }
        CacheLock lock(cacheMutex);
        // Another client/downloader may have completed this miss while we waited.
        if (!cached.empty() && ReadDecodedCache(cached, bytes)) { ++stats.reused; return true; }
        // CascLib may satisfy a miss from its encoded disk cache or a local installation.
        // Do not claim every read is a network download.
        auto const* notice = kind == SourceKind::HotS
            ? (online ? "HotS: accessing CDN/cache" : "HotS: reading local files") : online
            ? (kind == SourceKind::Forever ? "Forever: accessing CDN/cache" : "Retail: accessing CDN/cache")
            : (kind == SourceKind::Forever ? "Forever: reading local files" : "Retail: reading local files");
        BusyNotice busy(notice, 1);
        File file;
        if (!OpenFile(ref, internal, file, error, lenient)) return false;
        ULONGLONG size = 0;
        if (!CascGetFileSize64(file.handle, &size)) return CascFailure(error, "Cannot get Retail file size");
        if (size > 128 * 1024 * 1024) return Failure(error, "Retail file exceeds 128 MiB limit");
        bytes.resize(static_cast<size_t>(size));
        DWORD read = 0;
        if (size && (!CascReadFile(file.handle, bytes.data(), static_cast<DWORD>(size), &read) || read != size)) {
            bytes.clear();
            return CascFailure(error, "Cannot read Retail file (missing data or encryption key)");
        }
        if (!cached.empty() && !WriteDecodedCache(cached, bytes, error)) { bytes.clear(); return false; }
        ++stats.acquired;
        return true;
    }

    std::filesystem::path CachePath(const Reference& ref, const std::string& internal, bool lenient) const {
        if (cache.empty()) return {};
        std::filesystem::path key;
        std::string segment = "name-";
        if (!ref.id) {
            constexpr char hex[] = "0123456789abcdef";
            for (unsigned char c : internal) {
                segment += hex[c >> 4]; segment += hex[c & 15];
                if (segment.size() >= 120) { key /= segment; segment.clear(); }
            }
            key /= segment + ".bin";
        } else key = "id-" + std::to_string(ref.id) + ".bin";
        return std::filesystem::path(cache) / std::to_string(locale) / (lenient ? tablePolicy : "strict") / key;
    }

    bool LoadSkeleton(uint32_t id, std::vector<uint8_t>& bytes, std::string& error, std::vector<uint32_t>& chain) {
        if (chain.size() >= 8 || std::find(chain.begin(), chain.end(), id) != chain.end())
            return Failure(error, "Retail skeleton parent cycle or depth limit");
        chain.push_back(id);
        if (!Fetch(Reference{id}, "", bytes, error)) return false;
        uint32_t parent = 0;
        bool found = false;
        const auto word = [&](size_t at) {
            return uint32_t(bytes[at]) | (uint32_t(bytes[at + 1]) << 8) |
                (uint32_t(bytes[at + 2]) << 16) | (uint32_t(bytes[at + 3]) << 24);
        };
        for (size_t p = 0; p < bytes.size();) {
            if (bytes.size() - p < 8) return Failure(error, "Truncated Retail skeleton chunk header");
            const uint32_t tag = word(p), size = word(p + 4);
            p += 8;
            if (size > bytes.size() - p) return Failure(error, "Retail skeleton chunk exceeds file size");
            if (tag == 0x44504b53) { // SKPD: parent FileDataID is payload word 2.
                if (found || size < 12) return Failure(error, "Invalid or duplicate skeleton parent chunk");
                parent = word(p + 8);
                found = true;
            }
            p += size;
        }
        if (parent) {
            std::vector<uint8_t> ancestor, merged;
            if (!LoadSkeleton(parent, ancestor, error, chain) || !MergeSkeleton(bytes, ancestor, merged, error)) return false;
            bytes.swap(merged);
        }
        chain.pop_back();
        return true;
    }
};

CascSource::CascSource(SourceKind kind) : m_impl(new Impl) { m_impl->kind = kind; }
CascSource::~CascSource() = default;

void CascSource::RegisterCharacterModel(uint32_t id) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (id) m_impl->characterModels.insert(id);
}

bool CascSource::Configure(const char* configPath, std::string& error) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    auto& s = *m_impl;
    error.clear();
    if (s.storage || s.configured) return Failure(error, "CASC source is already configured; restart to change builds");
    try {
    // Failed configuration is retained for the client's diagnostic log.
    struct Remember { Impl& state; std::string& error; ~Remember() { state.configurationError = error; } } remember{s, error};
    std::ifstream input(configPath);
    if (!input) return Failure(error, s.kind == SourceKind::HotS
        ? "Cannot read HotSCasc.ini; set WOW_HOTS_CONFIG" : s.kind == SourceKind::Forever
        ? "Cannot read ForeverCasc.ini; set WOW_FOREVER_CONFIG"
        : "Cannot read RetailCasc.ini; set WOW_RETAIL_CONFIG");
    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        auto equal = line.find('=');
        if (equal == std::string::npos) return Failure(error, "Expected key=value in Retail CASC config");
        auto key = Normalize(Trim(line.substr(0, equal)));
        if (!values.emplace(key, Trim(line.substr(equal + 1))).second) return Failure(error, "Duplicate Retail CASC config key");
    }
    for (const auto& value : values) {
        if (value.first != "mode" && value.first != "path" && value.first != "product" && value.first != "region" &&
            value.first != "build" && value.first != "locale" && value.first != "aliases" && value.first != "listfile" && value.first != "keys" && value.first != "equipment" && value.first != "tables" && value.first != "cache" && value.first != "cdn" && value.first != "version" && value.first != "paths" && value.first != "places")
            return Failure(error, "Unknown Retail CASC config key");
    }
    if (values["mode"] != "online" && values["mode"] != "local" && values["mode"] != "files") return Failure(error, "mode must be online, local or files");
    s.online = values["mode"] == "online";
    s.files = values["mode"] == "files";
    if (!values["product"].empty()) s.product = values["product"];
    if (!values["region"].empty()) s.region = values["region"];
    if (s.kind == SourceKind::Forever && values["product"].empty()) s.product = "wow_classic_beta";
    if (s.kind == SourceKind::HotS && values["product"].empty()) s.product = "hero";
    if (s.kind == SourceKind::HotS ? s.product != "hero" :
        (s.product != "wow" && s.product != "wowt" && s.product != "wow_beta" &&
        !(s.kind == SourceKind::Forever && (s.product == "wowf" || s.product == "wow_classic_beta")))) return Failure(error, "Unsupported CDN product for this source");
    if (s.region.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos || s.region.empty())
        return Failure(error, "Invalid Retail region");
    s.build = Normalize(values["build"]);
    if ((s.online || s.files || !s.build.empty()) && (s.build.size() != 32 || s.build.find_first_not_of("0123456789abcdef") != std::string::npos))
        return Failure(error, "Online mode requires an explicit 32-digit build config key");
    if (!values["locale"].empty() && !Number(values["locale"], s.locale, 16)) return Failure(error, "locale must be a nonzero hexadecimal locale mask");
    const auto base = std::filesystem::absolute(configPath).parent_path();
    auto absolute = [&](const std::string& text) { return (base / std::filesystem::path(text)).lexically_normal(); };
    if (values["path"].empty()) return Failure(error, "CASC storage/cache path is required");
    auto path = absolute(values["path"]);
    if (s.online) {
        path /= s.product + "-" + s.build;
        // MPQ clients can own Data/Retail caches; avoid ancestors of actual CASC installs.
        for (auto parent = path; !parent.empty();) {
            for (const char* file : {".build.info", ".build.db", "data/.build.config"})
                if (std::filesystem::exists(parent / file)) return Failure(error, "Online cache must be outside installed CASC storages");
            if (parent != path && std::filesystem::exists(parent / "versions"))
                return Failure(error, "Online cache must not be nested beneath another versions manifest");
            auto next = parent.parent_path();
            if (next == parent) break;
            parent = next;
        }
    }
    s.path = path.string();
#ifdef _WIN32
    uint64_t identity = 14695981039346656037ull;
    for (unsigned char c : Normalize(s.path)) { identity ^= c; identity *= 1099511628211ull; }
    if (s.cacheMutex) CloseHandle(s.cacheMutex);
    s.cacheMutex = CreateMutexA(nullptr, FALSE, ("Local\\WowCascCache-" + std::to_string(identity)).c_str());
    if (!s.cacheMutex) return Failure(error, "Cannot create CDN cache lock");
#endif
    // CascLib overrides the build key but otherwise uses today's CDN index from /versions.
    // Pin the paired index as well so archived builds keep resolving their data archives.
    if (!values["cdn"].empty()) {
        const auto cdn = Normalize(values["cdn"]);
        const auto version = values["version"];
        if (!s.online || cdn.size() != 32 || cdn.find_first_not_of("0123456789abcdef") != std::string::npos ||
            version.empty() || version.find_first_not_of("0123456789.") != std::string::npos)
            return Failure(error, "cdn requires online mode, a 32-digit CDN config key and a numeric version");
        CacheLock lock(s.cacheMutex);
        std::filesystem::create_directories(path);
        const auto manifest = path / "versions";
        const std::string text = "Region!STRING:0|BuildConfig!HEX:16|CDNConfig!HEX:16|KeyRing!HEX:16|BuildId!DEC:4|VersionsName!String:0|ProductConfig!HEX:16\n" +
            s.region + "|" + s.build + "|" + cdn + "||" + version.substr(version.find_last_of('.') + 1) + "|" + version + "|\n";
        std::ifstream existing(manifest, std::ios::binary);
        const std::string previous((std::istreambuf_iterator<char>(existing)), {});
        existing.close();
        if (previous != text) {
            const auto temporary = path / "versions.tmp";
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output << text;
            output.close();
            if (!output) return Failure(error, "Cannot persist pinned CDN manifest");
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), manifest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return Failure(error, "Cannot commit pinned CDN manifest");
#else
            std::filesystem::rename(temporary, manifest);
#endif
        }
    } else if (!values["version"].empty()) return Failure(error, "version requires a pinned CDN config key");
    s.tables = values["tables"].empty() ? "" : absolute(values["tables"]).string();
    s.keys = values["keys"].empty() ? "" : absolute(values["keys"]).string();
    if (!s.files && (s.online || !s.build.empty())) {
        auto cache = values["cache"].empty() ? (s.online ? path / "decoded" : base / "CdnCache" / (s.product + "-" + s.build))
            : absolute(values["cache"]) / (s.product + "-" + s.build);
        s.cache = cache.string();
    } else if (!values["cache"].empty()) return Failure(error, "Decoded cache requires a pinned build and online or local mode");
    if (!s.keys.empty()) {
        std::ifstream keyFile(s.keys, std::ios::binary);
        if (!keyFile) return Failure(error, "Cannot read CDN encryption key file");
        uint64_t fingerprint = 14695981039346656037ull;
        for (char c; keyFile.get(c);) { fingerprint ^= static_cast<unsigned char>(c); fingerprint *= 1099511628211ull; }
        s.tablePolicy += "-" + std::to_string(fingerprint);
    }
    std::map<std::string, uint32_t> names;
    for (const char* kind : {"listfile", "aliases"}) {
        if (values[kind].empty()) continue;
        std::ifstream csv(absolute(values[kind]));
        if (!csv) return Failure(error, "Cannot read Retail listfile/aliases");
        while (std::getline(csv, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#') continue;
            auto separator = line.find(';');
            uint32_t id = 0;
            if (separator == std::string::npos || !Number(Trim(line.substr(0, separator)), id))
                return Failure(error, "Retail mapping must use FileDataID;path rows");
            auto name = Normalize(Trim(line.substr(separator + 1)));
            if (!SafeName(name)) return Failure(error, "Invalid Retail mapping path");
            if (std::string(kind) == "listfile") name = s.Prefix() + name;
            const auto result = names.emplace(name, id);
            if (!result.second && result.first->second != id) return Failure(error, "Conflicting Retail mappings");
        }
    }
    std::map<uint32_t, HandItemAppearance> handItems;
    std::map<std::string, std::string> sourcePaths;
    std::vector<Impl::Place> places;
    if (!values["places"].empty()) {
        std::ifstream csv(absolute(values["places"]));
        if (!csv) return Failure(error, "Cannot read Retail places");
        while (std::getline(csv, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#') continue;
            // host directory;Retail WDT FileDataID;dx;dy;place index;x0;y0;x1;y1[;float mask file]
            std::vector<std::string> f;
            for (size_t at = 0;;) {
                const auto next = line.find(';', at);
                f.push_back(Trim(line.substr(at, next == std::string::npos ? next : next - at)));
                if (next == std::string::npos) break;
                at = next + 1;
            }
            Impl::Place place;
            uint32_t dx = 0, dy = 0;
            const auto whole = [](const std::string& text, uint32_t& out) { // Number refuses 0: shifts and tiles may be 0
                return text == "0" ? (out = 0, true) : Number(text, out);
            };
            const auto shift = [&](const std::string& text, uint32_t& out) {
                return !text.empty() && (text[0] == '-' ? Number(text.substr(1), out) && (out = uint32_t(-int(out)), true) : whole(text, out));
            };
            if ((f.size() != 9 && f.size() != 10) || f[0].empty() || f[0].find_first_of("/\\.") != std::string::npos || !Number(f[1], place.wdt)
                || !shift(f[2], dx) || !shift(f[3], dy) || !Number(f[4], place.index) || place.index == 0 || place.index > 31
                || !whole(f[5], place.x0) || !whole(f[6], place.y0) || !whole(f[7], place.x1) || !whole(f[8], place.y1))
                return Failure(error, "Retail places rows must be host;wdtFileDataID;dx;dy;index(1-31);x0;y0;x1;y1[;floatMask]");
            place.dx = int(dx);
            place.dy = int(dy);
            const auto dir = Normalize(f[0]);
            place.prefix = "world/maps/" + dir + "/" + dir + "_";
            if (f.size() == 10 && !f[9].empty()) { // floating place: <float file> rows "sea;<z>" and "<x>;<y>;<4096 hex>"
                auto floats = std::make_shared<Impl::Place::Floats>();
                std::ifstream mask(absolute(f[9]));
                if (!mask) return Failure(error, "Cannot read a floating place's mask file");
                bool sea = false;
                for (std::string row; std::getline(mask, row);) {
                    row = Trim(row);
                    if (row.empty() || row[0] == '#') continue;
                    if (row.compare(0, 7, "doodad;") == 0) { // doodad;uid;model;x;y;z;rx;ry;rz;scale;radius
                        std::vector<std::string> v;
                        for (size_t at = 7;;) {
                            const auto next = row.find(';', at);
                            v.push_back(Trim(row.substr(at, next == std::string::npos ? next : next - at)));
                            if (next == std::string::npos) break;
                            at = next + 1;
                        }
                        ExtraDoodad d;
                        float n[8] = {};
                        bool ok = v.size() == 10 && Number(v[0], d.uid) && !v[1].empty() && v[1].find("..") == std::string::npos;
                        for (int k = 0; ok && k < 8; ++k) {
                            char* end = nullptr;
                            n[k] = std::strtof(v[2 + k].c_str(), &end);
                            ok = end != v[2 + k].c_str() && !*end;
                        }
                        if (!ok) return Failure(error, "Float mask doodad rows must be doodad;uid;model;x;y;z;rx;ry;rz;scale;radius");
                        d.model = v[1];
                        for (int k = 0; k < 3; ++k) { d.position[k] = n[k]; d.rotation[k] = n[3 + k]; }
                        d.scale = n[6];
                        d.radius = n[7] > 0 ? n[7] : 0;
                        floats->doodads.push_back(std::move(d));
                        continue;
                    }
                    if (row.compare(0, 5, "lift;") == 0) { // the whole place up (or down, negative) by this many yards
                        char* end = nullptr;
                        floats->lift = std::strtof(row.c_str() + 5, &end);
                        if (end == row.c_str() + 5 || *end) return Failure(error, "Float mask lift row must be lift;<yards>");
                        continue;
                    }
                    if (row.compare(0, 6, "floor;") == 0) { // sunk places: the height their outer ground goes down to
                        char* end = nullptr;
                        floats->floor = std::strtof(row.c_str() + 6, &end);
                        if (end == row.c_str() + 6 || *end) return Failure(error, "Float mask floor row must be floor;<height>");
                        continue;
                    }
                    if (row.compare(0, 4, "sea;") == 0) {
                        char* end = nullptr;
                        floats->sea = std::strtof(row.c_str() + 4, &end);
                        if (end == row.c_str() + 4 || *end) return Failure(error, "Float mask sea row must be sea;<height>");
                        sea = true;
                        continue;
                    }
                    const auto a = row.find(';'), b = a == std::string::npos ? a : row.find(';', a + 1);
                    uint32_t x = 0, y = 0;
                    if (b == std::string::npos || !whole(row.substr(0, a), x) || !whole(row.substr(a + 1, b - a - 1), y)
                        || (row.size() - b - 1 != 256 * 8 * 2 && row.size() - b - 1 != 256 * 19 * 2) || x > 63 || y > 63)
                        return Failure(error, "Float mask rows must be x;y;<4096 hex digits> (cut) or <9728> (sink)");
                    const bool sinkRow = row.size() - b - 1 == 256 * 19 * 2;
                    std::vector<uint8_t> bits((row.size() - b - 1) / 2);
                    for (size_t i = 0; i < bits.size(); ++i) {
                        const auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
                        const int hi = hex(row[b + 1 + i * 2]), lo = hex(row[b + 2 + i * 2]);
                        if (hi < 0 || lo < 0) return Failure(error, "Float mask rows must be x;y;<4096 hex digits>");
                        bits[i] = uint8_t(hi << 4 | lo);
                    }
                    if (!(sinkRow ? floats->sink : floats->cut).emplace(std::make_pair(x, y), std::move(bits)).second)
                        return Failure(error, "Duplicate float mask tile");
                }
                if (!sea) return Failure(error, "Float mask needs a sea;<height> row");
                place.floats = std::move(floats);
            }
            places.push_back(place);
        }
    }
    if (!values["paths"].empty()) {
        if (s.kind != SourceKind::HotS) return Failure(error, "Named source paths require the HotS provider");
        std::ifstream mappings(absolute(values["paths"]));
        if (!mappings) return Failure(error, "Cannot read HotS source path mapping");
        while (std::getline(mappings, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#') continue;
            const auto separator = line.find(';');
            if (separator == std::string::npos) return Failure(error, "HotS paths require virtual;source rows");
            const auto name = Normalize(Trim(line.substr(0, separator)));
            const auto target = Normalize(Trim(line.substr(separator + 1)));
            if (!SafeName(name) || name.compare(0, 5, "hots/") != 0 || !SafeName(target))
                return Failure(error, "Unsafe HotS source path mapping");
            if (!sourcePaths.emplace(name, target).second) return Failure(error, "Duplicate HotS virtual path");
        }
    }
    if (!values["equipment"].empty()) {
        std::ifstream csv(absolute(values["equipment"]));
        if (!csv) return Failure(error, "Cannot read Retail equipment mapping");
        while (std::getline(csv, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#') continue;
            const auto first = line.find(';'), second = line.find(';', first == std::string::npos ? first : first + 1);
            uint32_t display = 0;
            HandItemAppearance appearance;
            if (first == std::string::npos || second == std::string::npos ||
                !Number(Trim(line.substr(0, first)), display) ||
                !Number(Trim(line.substr(first + 1, second - first - 1)), appearance.modelId) ||
                !Number(Trim(line.substr(second + 1)), appearance.textureId))
                return Failure(error, "Retail equipment rows must be WrathDisplayID;modelFileDataID;textureFileDataID (positive IDs)");
            if (!handItems.emplace(display, appearance).second) return Failure(error, "Duplicate Retail equipment display ID");
        }
    }
    s.names = std::move(names);
    s.sourcePaths = std::move(sourcePaths);
    s.handItems = std::move(handItems);
    s.places = std::move(places);
    if (!packedAssetReader.load() && !s.packed.Open(base, path, error)) return false;
    s.configured = true;
    return true;
    } catch (const std::filesystem::filesystem_error& exception) {
        error = std::string("Invalid or inaccessible Retail CASC path: ") + exception.what();
        s.configurationError = error;
        return false;
    }
}

bool CascSource::HandItem(uint32_t displayId, HandItemAppearance& appearance, bool mainHand) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (mainHand && m_impl->mainHandPreview.modelId) {
        appearance = m_impl->mainHandPreview;
        return true;
    }
    const auto found = m_impl->handItems.find(displayId);
    if (found == m_impl->handItems.end()) return false;
    appearance = found->second;
    return true;
}

bool CascSource::SetHandItem(uint32_t displayId, HandItemAppearance appearance) {
    if (!displayId || !appearance.modelId || !appearance.textureId) return false;
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (!m_impl->configured) return false;
    m_impl->handItems[displayId] = appearance;
    return true;
}

bool CascSource::SetMainHandPreview(HandItemAppearance appearance) {
    if (!appearance.modelId || !appearance.textureId) return false;
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (!m_impl->configured) return false;
    m_impl->mainHandPreview = appearance;
    return true;
}

bool CascSource::HostsPlaceTile(const char* name) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (m_impl->places.empty()) return false;
    const auto key = Normalize(name ? name : "");
    if (key.compare(0, 11, "world/maps/") != 0) return false;
    m_impl->ExpandPlaces(key);
    return m_impl->tileShift.count(key) != 0;
}

bool CascSource::Handles(const char* name) {
    if (!name) return false;
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const auto key = Normalize(name);
    if (!m_impl->places.empty() && key.compare(0, 11, "world/maps/") == 0) m_impl->ExpandPlaces(key);
    return key.compare(0, m_impl->Prefix().size(), m_impl->Prefix()) == 0 || m_impl->names.count(key) || m_impl->dependencies.count(key);
}

bool CascSource::HasClientTable(const char* name) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const auto key = Normalize(name ? name : "");
    return m_impl->configured && !m_impl->tables.empty() &&
        TableName(key) && std::filesystem::is_regular_file(std::filesystem::path(m_impl->tables) / key.substr(14));
}

bool CascSource::MergeTable(const char* name, const std::vector<uint8_t>& base,
    std::vector<uint8_t>& merged, std::string& error) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const auto key = Normalize(name ? name : "");
    if (!TableName(key))
        return Failure(error, "Unsupported supplemental table name");
    const auto table = key.substr(14);
    std::ifstream input(std::filesystem::path(m_impl->tables) / table, std::ios::binary | std::ios::ate);
    if (!input) return Failure(error, "Missing configured supplemental client table");
    const auto size = input.tellg();
    if (size < 0 || size > 128 * 1024 * 1024) return Failure(error, "Supplemental table exceeds size limit");
    std::vector<uint8_t> additions(static_cast<size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(additions.data()), additions.size())) return Failure(error, "Cannot read supplemental table");
    return MergeClientTable(table, base, additions, merged, error);
}

// DB2 tables hold sections encrypted for unreleased content; stock clients skip those, so a
// missing key must not fail the table. Unreadable blocks come back zero-filled.
bool CascSource::ReadTable(const char* name, std::vector<uint8_t>& bytes, std::string& error) {
    error.clear();
    bytes.clear();
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    Reference ref;
    std::string internal;
    return m_impl->Resolve(Normalize(name ? name : ""), ref, internal, error) && m_impl->Fetch(ref, internal, bytes, error, true);
}

bool CascSource::Exists(const char* name, std::string& error) {
    error.clear();
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    Reference ref;
    std::string internal;
    File file;
    if (!m_impl->Resolve(Normalize(name ? name : ""), ref, internal, error)) return false;
    if (const auto path = m_impl->PackedName(ref, internal); !path.empty())
    {
        std::vector<uint8_t> original;
        uint32_t size = 0;
        const int found = m_impl->ReadPacked(path.c_str(), original, error, &size);
        if (found)
            return found > 0;
    }
    if (m_impl->files) return (ref.id || m_impl->kind == SourceKind::HotS) && std::filesystem::is_regular_file(
        std::filesystem::path(m_impl->path) / (ref.id ? std::to_string(ref.id) + ".bin" : internal));
    std::vector<uint8_t> cached;
    const auto path = m_impl->CachePath(ref, internal, false);
    if (!path.empty() && ReadDecodedCache(path, cached)) return true;
    return m_impl->OpenFile(ref, internal, file, error);
}

bool CascSource::Inspect(const char* name, std::vector<uint8_t>& bytes, std::string& error) {
    error.clear();
    bytes.clear();
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    Reference ref;
    std::string internal;
    return m_impl->Resolve(Normalize(name ? name : ""), ref, internal, error) && m_impl->Fetch(ref, internal, bytes, error);
}

bool CascSource::List(const char* mask, std::vector<std::string>& names, std::string& error) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    names.clear();
    error.clear();
    if (!mask || !*mask || m_impl->files) return Failure(error, "List requires a CASC storage and nonempty mask");
    CacheLock cacheLock(m_impl->cacheMutex);
    if (!m_impl->Open(error)) return false;
    CASC_FIND_DATA found = {};
    HANDLE search = CascFindFirstFile(m_impl->storage, mask, &found, nullptr);
    if (search == INVALID_HANDLE_VALUE) return CascFailure(error, "Cannot enumerate CASC source");
    struct CloseSearch { HANDLE handle; ~CloseSearch() { CascFindClose(handle); } } close{search};
    do {
        if (found.szFileName[0]) names.push_back(found.szFileName);
        if (names.size() > 2000000) return Failure(error, "CASC name list exceeds two million entries");
    } while (CascFindNextFile(search, &found));
    return true;
}

bool CascSource::Read(const char* name, std::vector<uint8_t>& bytes, std::string& error) {
    SourceScope scope(m_impl->kind);
    error.clear();
    bytes.clear();
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const std::string key = Normalize(name ? name : "");
    Reference ref;
    std::string internal;
    auto& s = *m_impl;
    if (!s.Resolve(key, ref, internal, error) || !s.Fetch(ref, internal, bytes, error)) return false;
    const auto ext = Extension(key);
    if (s.kind == SourceKind::HotS) {
        // ASECM3 owns M3/M3A/DDS parsing. Never pass HotS bytes through WoW M2 conversion.
        if (ext != ".m3" && ext != ".m3a" && ext != ".dds") {
            bytes.clear();
            return Failure(error, "HotS runtime supports native M3, M3A and DDS assets only");
        }
        s.cachedSizes[key] = static_cast<uint32_t>(bytes.size());
        return true;
    }
    bool success = true;
    if (ext == ".m2" || ext == ".mdx") {
        auto model = std::make_shared<Model>();
        model->slimeGiant = s.kind == SourceKind::Retail && SlimeGiant::PathModel(key) == ref.id;
        model->centaur = s.kind == SourceKind::Retail && Centaur::PathModel(key) == ref.id;
        model->centaurFemale = model->centaur && ref.id == Centaur::Bodies[1];
        model->ethereal = s.kind == SourceKind::Retail ? Ethereal::PathModel(key) : 0;
        model->character = model->slimeGiant || model->centaur || model->ethereal || s.characterModels.count(ref.id) != 0;
        // A shared skeleton lives in its own file; fetch it before the model is prepared.
        ModelFiles inspected;
        std::vector<uint8_t> skeleton;
        if (InspectModel(bytes, inspected, error) && inspected.skeleton) {
            std::vector<uint32_t> chain;
            success = s.LoadSkeleton(inspected.skeleton, skeleton, error, chain);
        }
        if (success && model->ethereal) {
            // Both Ethereal bodies share the male Nightborne-sized main joint layout.
            const uint32_t donorId = 1814471;
            std::vector<uint8_t> donor, donorSkeleton, donorPrepared;
            ModelFiles donorGraph, donorFiles;
            const bool borrowMotion = model->ethereal != Ethereal::Bodies[2];
            if (borrowMotion) success = s.Fetch(Reference{donorId}, "", donor, error) && InspectModel(donor, donorGraph, error);
            if (success && borrowMotion && donorGraph.skeleton) {
                std::vector<uint32_t> chain;
                success = s.LoadSkeleton(donorGraph.skeleton, donorSkeleton, error, chain);
            }
            if (success && borrowMotion) success = PrepareModel(donor, donorPrepared, donorFiles, error,
                donorSkeleton.empty() ? nullptr : &donorSkeleton, false);
            const auto read = [&](uint32_t id, std::vector<uint8_t>& out, std::string& reason) {
                return s.Fetch(Reference{id}, "", out, reason);
            };
            success = success && Ethereal::Motion::Prepare(bytes, donorPrepared, donorFiles, read,
                model->bytes, model->files, error, borrowMotion);
        } else {
            success = success && PrepareModel(bytes, model->bytes, model->files, error, skeleton.empty() ? nullptr : &skeleton);
        }
        // This water-ripple sheet's emitter is additive with a cyan texture (2904679) and relies on the retail EXP2 data the
        // legacy emitter ignores, so it floods the pool neon green. The same sheet without an emitter (2903897) draws fine.
        // shortcut: only this model, by id; read EXP2's alpha cutoff if other emitters show the same tint.
        if (success && s.kind == SourceKind::Retail && ref.id == 2904371 && model->bytes.size() >= 0x12C)
            std::memset(&model->bytes[0x128], 0, 4);
        if (success && model->slimeGiant) success = SlimeGiant::PrepareModel(model->bytes, ref.id, error);
        if (success && model->centaur) success = Centaur::PrepareModel(model->bytes, ref.id, error);
        if (success && s.kind == SourceKind::Retail) ShipSails::PrepareModel(model->bytes, ref.id); // Aetheria: furling sails
        if (success && model->ethereal && model->ethereal != Ethereal::Bodies[2])
            success = Ethereal::PrepareArmorModel(model->bytes, error);
        std::map<std::string, Reference> pending;
        const auto base = key.substr(0, key.find_last_of('.'));
        // Check every advertised profile before exposing the model to the renderer.
        for (size_t i = 0; success && i < model->files.skins.size(); ++i) {
            if (i >= 4 || i >= (model->bytes.size() > 0x44 ? model->bytes[0x44] : 0)) break;
            Reference skin{model->files.skins[i], model};
            std::vector<uint8_t> raw;
            success = s.Fetch(skin, "", raw, error);
            if (success && model->slimeGiant) success = SlimeGiant::PrepareSkin(raw, error);
            if (success && model->centaur) success = Centaur::PrepareSkin(raw, error, model->centaurFemale);
            if (success && model->ethereal && model->ethereal != Ethereal::Bodies[2])
                success = Ethereal::CompactSkin(raw, model->bytes, error);
            if (success && model->ethereal)
                success = Ethereal::PrepareSkin(raw, model->ethereal == Ethereal::Bodies[2], error, &model->bytes);
            success = success && PrepareSkin(raw, model->bytes, error, model->character || model->files.skeleton != 0);
            if (success) ShipSails::PrepareSkin(raw, model->bytes);
            char suffix[16];
            std::snprintf(suffix, sizeof(suffix), "%02u.skin", static_cast<unsigned>(i));
            pending.emplace(base + suffix, std::move(skin));
        }
        for (const auto& anim : model->files.animations) {
            if (!anim.fileId) continue;
            char suffix[32];
            std::snprintf(suffix, sizeof(suffix), "%04u-%02u.anim", anim.id, anim.variation);
            auto added = pending.emplace(base + suffix, Reference{anim.fileId, model, anim.id, anim.variation});
            if (!added.second && added.first->second.id != anim.fileId) success = Failure(error, "Conflicting AFID entries");
        }
        if (success) {
            // Same name always denotes the same file within a source's pinned build.
            auto& owner = s.models[key];
            if (!owner.first) owner.first = model;
            ++owner.second;
            for (auto& dep : pending) {
                dep.second.owner = owner.first;
                s.dependencies[dep.first] = dep.second;
            }
            bytes = model->bytes;
        }
    } else if (ext == ".skin") {
        success = ref.owner != nullptr;
        if (!success) error = "Open the Retail model before its skin";
        if (success && ref.owner->slimeGiant) success = SlimeGiant::PrepareSkin(bytes, error);
        if (success && ref.owner->centaur) success = Centaur::PrepareSkin(bytes, error, ref.owner->centaurFemale);
        if (success && ref.owner->ethereal && ref.owner->ethereal != Ethereal::Bodies[2])
            success = Ethereal::CompactSkin(bytes, ref.owner->bytes, error);
        if (success && ref.owner->ethereal)
            success = Ethereal::PrepareSkin(bytes, ref.owner->ethereal == Ethereal::Bodies[2], error, &ref.owner->bytes);
        success = success && PrepareSkin(bytes, ref.owner->bytes, error, ref.owner->character || ref.owner->files.skeleton != 0);
        if (success) ShipSails::PrepareSkin(bytes, ref.owner->bytes);
    } else if (ext == ".anim") {
        success = ref.owner ? (StripAnimationChunk(bytes, error) && ValidateAnimation(bytes, ref.owner->bytes, ref.animation, ref.variation, error)) :
            Failure(error, "Open the Retail model before its animation");
    } else if (ext == ".blp") {
        // BLP2 format version 1 is the existing client's native texture format.
        success = bytes.size() >= 148 && std::memcmp(bytes.data(), "BLP2\1\0\0\0", 8) == 0;
        if (!success) error = "Retail texture is not a supported BLP2 file";
        if (success) PadBlpToPowerOfTwo(bytes);
    } else if (ext == ".wmo") {
        std::vector<uint8_t> prepared;
        if (IsWmoGroup(bytes)) {
            success = PrepareWmoGroup(bytes, prepared, error);
        } else {
            std::vector<uint32_t> groups;
            success = PrepareWmoRoot(bytes, prepared, groups, error);
            // CMapObj::ReadGroup opens <root>_NNN.wmo; GFID says which file each one is. Kept for the
            // source's lifetime like any alias: a few bytes per group, and the name never changes meaning.
            const auto base = key.substr(0, key.find_last_of('.'));
            for (size_t i = 0; success && i < groups.size(); ++i) {
                if (!groups[i]) continue;
                char suffix[16];
                std::snprintf(suffix, sizeof(suffix), "_%03u.wmo", static_cast<unsigned>(i));
                s.dependencies[base + suffix] = Reference{groups[i]};
            }
        }
        if (success) bytes = std::move(prepared);
    } else if (ext == ".wdt") {
        // CMap::LoadArea opens <map>_<x>_<y>.adt beside the WDT; MAID says which three split files make each tile.
        std::vector<uint8_t> prepared;
        std::vector<WdtTile> tiles;
        success = PrepareWdt(bytes, prepared, tiles, error);
        const auto base = key.substr(0, key.find_last_of('.'));
        for (size_t i = 0; success && i < tiles.size(); ++i) {
            const auto name = base + "_" + std::to_string(tiles[i].x) + "_" + std::to_string(tiles[i].y) + ".adt";
            s.dependencies[name] = Reference{tiles[i].root};
            if (tiles[i].mapTexture) s.dependencies[name + ".blp"] = Reference{tiles[i].mapTexture};
            s.terrainTiles[name] = {tiles[i].obj0, tiles[i].tex0};
            // The minimap's own path for the tile (MinimapFrame falls back to it when md5translate.trs has no entry):
            // textures/minimap/<map directory>/map<x>_<yy>.blp, as 3.3.5 names minimap tiles.
            const auto dir = base.substr(0, base.find_last_of('/'));
            if (tiles[i].minimap && dir.find('/') != std::string::npos) {
                char tileName[32];
                std::snprintf(tileName, sizeof(tileName), "/map%u_%02u.blp", tiles[i].x, tiles[i].y);
                s.dependencies["textures/minimap/" + dir.substr(dir.find_last_of('/') + 1) + tileName] = Reference{tiles[i].minimap};
            }
        }
        if (success) bytes = std::move(prepared);
    } else if (ext == ".adt") {
        const auto tile = s.terrainTiles.find(key);
        std::vector<uint8_t> obj0, tex0, prepared;
        success = tile != s.terrainTiles.end() ? true : Failure(error, "Open the Retail WDT before its tiles");
        if (success && !s.Fetch(Reference{tile->second[0]}, "", obj0, error)) {
            // A tile's placements that won't fetch (Exile's Reach has two the pinned CDN build refuses) cost its
            // trees and buildings, not the ground: an empty obj0 leaves the terrain and textures standing.
            std::ofstream("Logs/RetailAssets.log", std::ios::app) << key << ": no placements (" << error << ")\n";
            obj0 = {'R', 'E', 'V', 'M', 4, 0, 0, 0, 18, 0, 0, 0}; // MVER 18 and nothing else
            error.clear();
        }
        success = success && s.Fetch(Reference{tile->second[1]}, "", tex0, error);
        if (success) {
            // <base>_<x>_<y>.adt: the four tiles around this one, so ground textures carry over the shared edges.
            const TileTextures* adjoining[4] = {};
            const size_t yAt = key.find_last_of('_'), xAt = yAt == std::string::npos ? yAt : key.find_last_of('_', yAt - 1);
            if (xAt != std::string::npos) {
                const int x = std::atoi(key.c_str() + xAt + 1), y = std::atoi(key.c_str() + yAt + 1);
                const int steps[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                for (int side = 0; side < 4; ++side) {
                    const auto next = s.terrainTiles.find(key.substr(0, xAt + 1) + std::to_string(x + steps[side][0]) + "_" + std::to_string(y + steps[side][1]) + ".adt");
                    if (next == s.terrainTiles.end()) continue;
                    auto cached = s.terrainEdges.find(next->second[1]);
                    if (cached == s.terrainEdges.end()) {
                        std::vector<uint8_t> nextTex;
                        std::string ignored; // a neighbour that won't read only costs a seam
                        TileTextures read;
                        if (s.Fetch(Reference{next->second[1]}, "", nextTex, ignored)) ReadTileTextures(nextTex, read);
                        cached = s.terrainEdges.emplace(next->second[1], std::move(read)).first;
                    }
                    adjoining[side] = &cached->second;
                }
            }
            const auto shift = s.tileShift.find(key);
            const auto floating = s.tileFloat.find(key);
            if (floating != s.tileFloat.end())
                success = AddDoodads(obj0, floating->second.doodads, floating->second.x, floating->second.y, error);
            success = success && PrepareAdt(bytes, obj0, tex0, prepared, error, adjoining,
                shift != s.tileShift.end() ? kPlaceAreaBase : 0u);
            if (success && shift != s.tileShift.end())
                success = ShiftAdt(prepared, shift->second[0], shift->second[1], uint32_t(shift->second[2]), error);
            if (success && floating != s.tileFloat.end() && floating->second.lift != 0.0f)
                success = LiftAdt(prepared, floating->second.lift, error);
            if (success && floating != s.tileFloat.end() && !floating->second.sink.empty())
                success = SinkAdt(prepared, floating->second.sink, floating->second.floor, error);
            if (success && floating != s.tileFloat.end())
                success = FloatAdt(prepared, floating->second.cut, floating->second.sea, error);
        }
        if (success) bytes = std::move(prepared);
    } else {
        success = Failure(error, "Retail runtime supports M2, SKIN, ANIM, BLP, WMO, WDT and ADT references only");
    }
    if (!success) bytes.clear();
    else s.cachedSizes[key] = static_cast<uint32_t>(bytes.size());
    return success;
}

bool CascSource::CachedSize(const char* name, uint32_t& size) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const auto found = m_impl->cachedSizes.find(Normalize(name ? name : ""));
    if (found == m_impl->cachedSizes.end()) return false;
    size = found->second;
    return true;
}

bool CascSource::CachedOriginalSize(const char* name, uint32_t& size) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    size = 0;
    const auto key = Normalize(name ? name : "");
    const auto prepared = m_impl->cachedSizes.find(key);
    if (prepared != m_impl->cachedSizes.end()) { size = prepared->second; return true; }
    Reference ref;
    std::string internal, error;
    if (!m_impl->Resolve(key, ref, internal, error)) return false;
    if (const auto packed = m_impl->PackedName(ref, internal); !packed.empty())
    {
        std::vector<uint8_t> original;
        const int found = m_impl->ReadPacked(packed.c_str(), original, error, &size);
        if (found)
            return found > 0;
    }
    if (m_impl->files) {
        std::error_code ec;
        const auto length = std::filesystem::file_size(std::filesystem::path(m_impl->path) /
            (ref.id ? std::to_string(ref.id) + ".bin" : internal), ec);
        if ((!ref.id && m_impl->kind != SourceKind::HotS) || ec || length > 128 * 1024 * 1024) return false;
        size = static_cast<uint32_t>(length);
        return true;
    }
    const auto path = m_impl->CachePath(ref, internal, false);
    std::vector<uint8_t> bytes;
    if (path.empty() || !ReadDecodedCache(path, bytes)) return false;
    size = static_cast<uint32_t>(bytes.size());
    return true;
}

void CascSource::ReleaseModel(const char* name) {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    const auto model = m_impl->models.find(Normalize(name ? name : ""));
    if (model == m_impl->models.end() || --model->second.second) return;
    for (auto it = m_impl->dependencies.begin(); it != m_impl->dependencies.end();) {
        if (it->second.owner == model->second.first) it = m_impl->dependencies.erase(it);
        else ++it;
    }
    m_impl->models.erase(model);
}

CascSource::Statistics CascSource::Stats() {
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    return m_impl->stats;
}

CascSource& Source() {
    static CascSource retail, forever(SourceKind::Forever), hots(SourceKind::HotS);
    static std::once_flag retailOnce, foreverOnce, hotsOnce;
    const bool isForever = currentSource == SourceKind::Forever;
    const bool isHotS = currentSource == SourceKind::HotS;
    auto& source = isHotS ? hots : isForever ? forever : retail;
    std::call_once(isHotS ? hotsOnce : isForever ? foreverOnce : retailOnce, [&] {
        const char* path = std::getenv(isHotS ? "WOW_HOTS_CONFIG" : isForever ? "WOW_FOREVER_CONFIG" : "WOW_RETAIL_CONFIG");
        const char* filename = isHotS ? "HotSCasc.ini" : isForever ? "ForeverCasc.ini" : "RetailCasc.ini";
        std::string error, fallback = filename;
#ifdef _WIN32
        if (!path || !*path) {
            // Launching the .exe directly: use the installed pack's config beside it (Data\\Retail\\RetailCasc.ini).
            char exe[MAX_PATH];
            const DWORD length = GetModuleFileNameA(nullptr, exe, sizeof(exe));
            if (length && length < sizeof(exe)) {
                const auto data = std::filesystem::path(exe).parent_path() / "Data";
                const auto installed = data / (isHotS ? "HotS" : "Retail") / filename;
                const auto legacy = data / "Forever" / filename;
                std::error_code code;
                if (std::filesystem::exists(installed, code)) fallback = installed.string();
                else if (isForever && std::filesystem::exists(legacy, code)) fallback = legacy.string();
            }
        }
#endif
        if (!source.Configure(path && *path ? path : fallback.c_str(), error))
            std::fprintf(stderr, "%s CASC: %s\n", isHotS ? "HotS" : isForever ? "Forever" : "Retail", error.c_str());
    });
    return source;
}
bool CascSource::MatchesBuild(const std::string& product, const std::string& build, uint32_t locale)
{
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    return m_impl->configured && m_impl->product == product && m_impl->build == build && m_impl->locale == locale;
}

namespace {
struct Ahead {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> queue;
    std::string current;      // being read now
    bool drop = false;        // nobody wants `current` any more
    std::map<std::string, std::vector<uint8_t>> done;
    std::thread thread;
    bool running = false;
};
Ahead& AheadState() { static auto* state = new Ahead; return *state; }     // never destroyed: the thread may outlive the statics

void AheadRun() {
    auto& a = AheadState();
    std::unique_lock<std::mutex> lock(a.mutex);
    while (!a.queue.empty()) {
        a.current = a.queue.front();
        a.queue.erase(a.queue.begin());
        a.drop = false;
        lock.unlock();
        std::vector<uint8_t> bytes;
        std::string error;
        const bool read = SourceForPath(a.current.c_str()).Read(a.current.c_str(), bytes, error);     // a failure is reported when it is opened
        lock.lock();
        if (read && a.drop) SourceForPath(a.current.c_str()).ReleaseModel(a.current.c_str());
        else if (read) a.done[a.current] = std::move(bytes);
        a.current.clear();
        a.changed.notify_all();
    }
    a.running = false;
}
}

void ReadAhead(const std::string& name) {
    auto& a = AheadState();
    const std::string key = Normalize(name);
    std::lock_guard<std::mutex> lock(a.mutex);
    if (key == a.current || a.done.count(key) || std::find(a.queue.begin(), a.queue.end(), key) != a.queue.end()) return;
    a.queue.push_back(key);
    if (a.running) return;
    if (a.thread.joinable()) a.thread.join();     // it has left its loop
    a.running = true;
    a.thread = std::thread(AheadRun);
}

bool ReadingAhead(const std::string& name) {
    auto& a = AheadState();
    const std::string key = Normalize(name);
    std::lock_guard<std::mutex> lock(a.mutex);
    return key == a.current || std::find(a.queue.begin(), a.queue.end(), key) != a.queue.end();
}

bool TakeReadAhead(const char* name, std::vector<uint8_t>& bytes) {
    auto& a = AheadState();
    const std::string key = Normalize(name ? name : "");
    std::unique_lock<std::mutex> lock(a.mutex);
    const auto queued = std::find(a.queue.begin(), a.queue.end(), key);
    if (queued != a.queue.end()) a.queue.erase(queued);
    a.changed.wait(lock, [&] { return a.current != key || key.empty(); });
    const auto found = a.done.find(key);
    if (found == a.done.end()) return false;
    bytes = std::move(found->second);
    a.done.erase(found);
    return true;
}

void ReadAheadStop(bool wait) {
    auto& a = AheadState();
    std::unique_lock<std::mutex> lock(a.mutex);
    a.queue.clear();
    a.drop = true;
    for (const auto& left : a.done) SourceForPath(left.first.c_str()).ReleaseModel(left.first.c_str());
    a.done.clear();
    if (!wait || !a.thread.joinable()) return;
    lock.unlock();
    a.thread.join();
}

void SetPackedAssetReader(PackedAssetReader reader)
{
    packedAssetReader.store(reader);
}

CascSource& SourceForPath(const char* name) {
    const auto key = Normalize(name ? name : "");
    // Not in the original: a Forever place (Zephras Isle) serves its host map's tiles from Forever, not Retail.
    if (key.compare(0, 11, "world/maps/") == 0) {
        SourceScope forever(SourceKind::Forever);
        auto& source = Source();
        if (source.HostsPlaceTile(key.c_str())) return source;
    }
    SourceScope scope(key.compare(0, 5, "hots/") == 0 ? SourceKind::HotS :
        key.compare(0, 8, "forever/") == 0 ? SourceKind::Forever : SourceKind::Retail);
    return Source();
}
}
