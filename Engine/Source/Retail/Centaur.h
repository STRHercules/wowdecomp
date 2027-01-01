#ifndef ENGINE_SOURCE_RETAIL_CENTAUR_H
#define ENGINE_SOURCE_RETAIL_CENTAUR_H

#include "Engine/Source/Retail/Appearance.h"
#include "Engine/Source/Retail/CentaurGun.h"
#include "Engine/Source/Retail/SlimeGiant.h"
#include "Engine/Source/Retail/Compose.h"
#include <cctype>

namespace Retail::Centaur {
constexpr uint32_t Profile = 0xf0020000u, SkinOption = Profile + 1, FirstSkin = Profile + 16;
constexpr uint32_t MaleHeadOption = Profile + 2, FemaleHeadOption = Profile + 3, BeardOption = Profile + 4;
constexpr uint32_t MaleHead = Profile + 64, FemaleHead = Profile + 96, Beard = Profile + 128;
inline bool ProfileModel(uint32_t id) { return id == Profile || id == Profile + 1; }
constexpr uint32_t Bodies[] = {4036647, 4081379};
constexpr uint16_t FemaleChestWrap = 6299;
constexpr uint32_t Skins[2][16] = {
    {4036659, 4036672, 4036678, 4036679, 4036680, 4036681, 4036682, 4036683,
     4036685, 4036686, 4036687, 4036688, 4036689, 4036690, 4036691, 4036692},
    {4081391, 4081390, 4081392, 4081393, 4081394, 4081395, 4081396, 4081397,
     4081399, 4081400, 4081401, 4081402, 4081403, 4081404, 4081405, 4081406}
};
inline bool Race(uint32_t race) { return race == 73 || race == 74; }
inline bool BeltLayer(uint32_t display, uint32_t belt) { return belt && display == belt; }
inline bool CropBeltRows(Image& image) {
    if (!image.width || !image.height || image.rgba.size() != size_t(image.width) * image.height * 4) return false;
    uint32_t top = image.height, bottom = 0;
    for (uint32_t y = 0; y < image.height; ++y)
        for (uint32_t x = 0; x < image.width; ++x)
            if (image.rgba[(size_t(y) * image.width + x) * 4 + 3]) {
                top = std::min(top, y); bottom = y + 1;
            }
    if (top < bottom) {
        std::vector<uint8_t> rows(image.rgba.begin() + size_t(top) * image.width * 4,
            image.rgba.begin() + size_t(bottom) * image.width * 4);
        image.height = bottom - top;
        image.rgba.swap(rows);
    }
    return true;
}
inline int32_t EquipmentSection(uint32_t section, uint32_t display, uint32_t boots, bool hasFoot) {
    if (!boots || display != boots) return int32_t(section);
    if (section == 7 || (section == 6 && !hasFoot)) return 7;
    return -1;
}
inline bool Model(uint32_t id) { return id == Bodies[0] || id == Bodies[1]; }
inline std::string Path(uint32_t id) { return "retail/centaur/" + std::to_string(id) + ".m2"; }
inline uint32_t PathModel(const std::string& path) {
    for (uint32_t id : Bodies) if (path == Path(id)) return id;
    return 0;
}
inline uint32_t PickupSequence(const char* filename, uint32_t sequence) {
    std::string path = filename ? filename : "";
    for (char& c : path) c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
    if (!PathModel(path)) return sequence;
    return sequence == 50 ? 128 : sequence == 188 ? 123 : sequence == 189 ? 129 : sequence;
}
inline uint32_t Count(uint32_t option) {
    return option == SkinOption ? 16 : option == MaleHeadOption ? 9 : option == FemaleHeadOption ? 14
        : option == BeardOption ? 8 : 0;
}
inline uint32_t VisibleHeads(uint32_t sex) { return sex ? 8 : 4; }
inline uint32_t First(uint32_t option) {
    return option == SkinOption ? FirstSkin : option == MaleHeadOption ? MaleHead
        : option == FemaleHeadOption ? FemaleHead : Beard;
}
inline uint32_t Option(uint32_t model, uint32_t index) {
    return index == 0 ? SkinOption : index == 1 ? (model == Profile ? MaleHeadOption : FemaleHeadOption)
        : model == Profile && index == 2 ? BeardOption : 0;
}
inline std::string OptionName(uint32_t option) {
    return option == SkinOption ? "Skin Color" : option == MaleHeadOption || option == FemaleHeadOption
        ? "Head Style" : option == BeardOption ? "Facial Hair" : "";
}
inline bool Choice(uint32_t option, uint32_t index, Db2::appearance::ChrChoice& out) {
    if (index >= Count(option)) return false;
    out = {First(option) + index, index, index, 0, 0};
    return true;
}
inline std::string ChoiceName(uint32_t id) {
    for (uint32_t option : {SkinOption, MaleHeadOption, FemaleHeadOption, BeardOption})
        if (id >= First(option) && id < First(option) + Count(option))
            return id == First(option) && option != SkinOption ? "None"
                : (option == SkinOption ? "Skin " : "Style ")
                    + std::to_string(id - First(option) + (option == SkinOption ? 1 : 0));
    return "";
}
inline bool Allowed(uint32_t model, uint32_t id) {
    for (uint32_t i = 0; i < (model == Profile ? 3u : 2u); ++i) {
        const uint32_t option = Option(model, i);
        if (id >= First(option) && id < First(option) + Count(option)) return true;
    }
    return false;
}
inline bool CreationAllowed(uint32_t model, uint32_t id) {
    if (!Allowed(model, id)) return false;
    const uint32_t first = model == Profile ? MaleHead : FemaleHead;
    return id < first || id >= first + Count(model == Profile ? MaleHeadOption : FemaleHeadOption)
        || id < first + VisibleHeads(model - Profile);
}
inline bool Build(uint32_t sex, const uint32_t* choices, uint32_t count, Db2::appearance::Recipe& out) {
    out.Clear();
    if (sex > 1 || count > (sex ? 2u : 3u) || (count && !choices)) return false;
    uint32_t color = 0, head = 0, beard = 0, seen = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (!Allowed(Profile + sex, choices[i])) return false;
        const uint32_t headFirst = sex ? FemaleHead : MaleHead;
        const uint32_t group = choices[i] >= Beard ? 2 : choices[i] >= headFirst ? 1 : 0;
        if (seen & (1u << group)) return false;
        seen |= 1u << group;
        if (group == 0) color = choices[i] - FirstSkin;
        else if (group == 1) head = choices[i] - headFirst;
        else beard = choices[i] - Beard;
    }
    if (head >= VisibleHeads(sex)) head = 0; // Removed helmets retain their saved byte but render as None.
    out.modelFileDataId = Bodies[sex];
    out.textureLayoutId = 141;
    out.geosets = {6701}; // Source tail; source cosmetic groups are isolated from equipment selectors.
    if (sex) {
        out.geosets.push_back(6101); // Female arms are a separate authored anatomy mesh.
        out.geosets.push_back(6201); // The female chest has an independent source selector.
        out.geosets.push_back(FemaleChestWrap); // Isolate the native wrap from source chest outfit 202 (6202).
    }
    if (head) out.geosets.push_back(uint16_t(7000 + head));
    if (beard) out.geosets.push_back(uint16_t(6100 + beard));
    out.layers.push_back({11, 0, 1, UINT32_MAX, 0, Skins[sex][color]});
    out.layers.push_back({12, 0, 1, UINT32_MAX, 0, sex ? 4081389u : 4036660u});
    return true;
}

// Adds the gun clips, and the release marks the female's file leaves out for the clips she inherits.
inline bool AddGunClips(std::vector<uint8_t>& b, std::vector<uint8_t>& sequences, std::string& error) {
    using namespace SlimeGiant;
    const auto append = [&b](const void* data, size_t size) {
        const auto* first = static_cast<const uint8_t*>(data);
        const std::vector<uint8_t> copy(first, first + size); // data may point into b, which is about to move
        b.resize((b.size() + 3) & ~size_t(3));
        const uint32_t at = uint32_t(b.size());
        b.insert(b.end(), copy.begin(), copy.end());
        return at;
    };
    const uint32_t count = uint32_t(sequences.size() / 64), total = count + uint32_t(std::size(Gun::Clips));
    const auto find = [&](uint16_t id) {
        uint32_t i = 0;
        while (i < sequences.size() / 64 && (Half(sequences, i * 64) != id || Half(sequences, i * 64 + 2))) ++i;
        return i;
    };
    std::vector<uint32_t> source(total);
    for (uint32_t i = 0; i < count; ++i) source[i] = i;
    for (uint32_t i = count; i < total; ++i) {
        const auto& clip = Gun::Clips[i - count];
        const uint32_t body = source[i] = find(clip.body);
        if (body >= count || find(clip.id) < count || !(Word(sequences, body * 64 + 12) & 0x20)) {
            error = "Centaur gun clips: source clips changed"; return false;
        }
        const uint16_t self = uint16_t(i), none = 0xffff;
        const std::vector<uint8_t> row(sequences.begin() + body * 64, sequences.begin() + (body + 1) * 64);
        sequences.insert(sequences.end(), row.begin(), row.end());
        std::memcpy(sequences.data() + i * 64, &clip.id, 2);
        std::memcpy(sequences.data() + i * 64 + 60, &none, 2);
        std::memcpy(sequences.data() + i * 64 + 62, &self, 2);
    }
    // The client probes this table by clip number and gives up at the first empty slot.
    std::vector<uint8_t> lookup(b.begin() + Word(b, 0x28), b.begin() + Word(b, 0x28) + size_t(Word(b, 0x24)) * 2);
    const uint32_t slots = Word(b, 0x24);
    for (uint32_t i = count; slots && i < total; ++i) {
        uint32_t slot = Gun::Clips[i - count].id % slots;
        for (uint32_t step = 1; step <= slots && Half(lookup, slot * 2) != 0xffff; ++step) slot = (slot + step * step) % slots;
        const uint16_t self = uint16_t(i);
        if (Half(lookup, slot * 2) == 0xffff) std::memcpy(lookup.data() + slot * 2, &self, 2);
    }
    Put(b, 0x28, append(lookup.data(), lookup.size()));

    // One entry per clip; a clip past the end of a short table plays entry 0, so it keeps doing that.
    const auto widen = [&](size_t array) {
        const uint32_t old = Word(b, array), offset = Word(b, array + 4);
        std::vector<uint8_t> rows(size_t(total) * 8);
        for (uint32_t i = 0; i < total; ++i)
            std::memcpy(rows.data() + i * 8, b.data() + offset + (source[i] < old ? source[i] : 0) * 8, 8);
        Put(b, array + 4, append(rows.data(), rows.size()));
        Put(b, array, total);
    };
    const size_t bones = append(b.data() + Word(b, 0x30), size_t(Word(b, 0x2c)) * 88);
    Put(b, 0x30, uint32_t(bones));
    for (uint32_t bone = 0; bone < Word(b, 0x2c); ++bone)
        for (const size_t track : {bones + bone * 88 + 16, bones + bone * 88 + 36, bones + bone * 88 + 56}) {
            if (Half(b, track + 2) != 0xffff || Word(b, track + 4) <= 1) continue;
            if (!Array(b, track + 4, 8) || !Array(b, track + 12, 8) || Word(b, track + 4) != Word(b, track + 12)) {
                error = "Centaur gun clips: invalid bone track"; return false;
            }
            widen(track + 4); widen(track + 12);
        }
    const uint8_t* keys = Gun::Counts;
    const uint16_t* times = Gun::Times;
    const uint16_t* turns = Gun::Turns;
    for (uint32_t i = count; i < total; ++i)
        for (size_t n = 0; n < std::size(Gun::Bones); ++n, ++keys) {
            const size_t bone = bones + size_t(Gun::Bones[n]) * 88, track = bone + 36;
            if (Gun::Bones[n] >= Word(b, 0x2c) || Word(b, bone + 12) != Gun::BoneNames[n] || Half(b, track) != 1 ||
                Word(b, track + 4) != total) {
                error = "Centaur gun clips: source rig changed"; return false;
            }
            const std::vector<uint32_t> at(times, times + *keys);
            const uint32_t timeData = append(at.data(), at.size() * 4), turnData = append(turns, size_t(*keys) * 8);
            Put(b, Word(b, track + 8) + i * 8, *keys); Put(b, Word(b, track + 8) + i * 8 + 4, timeData);
            Put(b, Word(b, track + 16) + i * 8, *keys); Put(b, Word(b, track + 16) + i * 8 + 4, turnData);
            times += *keys; turns += size_t(*keys) * 4;
        }

    struct Mark { char name[5]; uint16_t clip; uint32_t time; };
    constexpr Mark marks[] = {{"$BWP", 105, 433}, {"$BWP", 106, 433}, {"$BWR", 46, 33}, {"$BWR", 49, 33}, {"$CSR", 107, 234}};
    if (!Array(b, 0x100, 36)) { error = "Centaur gun clips: invalid event table"; return false; }
    const size_t events = append(b.data() + Word(b, 0x104), size_t(Word(b, 0x100)) * 36);
    Put(b, 0x104, uint32_t(events));
    for (const auto& mark : marks)
        for (uint32_t e = 0; e < Word(b, 0x100); ++e) {
            const size_t event = events + size_t(e) * 36, array = event + 28;
            if (std::memcmp(b.data() + event, mark.name, 4) || Half(b, event + 26) != 0xffff) continue;
            if (!Array(b, array, 8)) { error = "Centaur gun clips: invalid event track"; return false; }
            if (Word(b, array) < total) {
                std::vector<uint8_t> rows(size_t(total) * 8, 0);
                if (Word(b, array)) std::memcpy(rows.data(), b.data() + Word(b, array + 4), size_t(Word(b, array)) * 8);
                Put(b, array + 4, append(rows.data(), rows.size()));
                Put(b, array, total);
            }
            const uint32_t clip = find(mark.clip);
            if (clip >= total) { error = "Centaur gun clips: source clips changed"; return false; }
            const size_t row = Word(b, array + 4) + size_t(clip) * 8;
            if (!Word(b, row)) { const uint32_t data = append(&mark.time, 4); Put(b, row, 1); Put(b, row + 4, data); }
        }
    return true;
}

// Use the existing checked binary helpers; keep original vertices, tracks and material slots intact.
inline bool PrepareModel(std::vector<uint8_t>& b, uint32_t id, std::string& error) {
    using namespace SlimeGiant;
    if (!Centaur::Model(id) || b.size() < 0x130 || !Array(b, 0x2c, 88) || Word(b, 0x2c) != 208 ||
        !Array(b, 0x50, 16) || Word(b, 0x50) != 4 || !Array(b, 0x68, 2) ||
        !Array(b, 0xf0, 40) || !Array(b, 0xf8, 2) || !Array(b, 0x34, 2) || Word(b, 0x34) <= 6 ||
        !Array(b, 0x1c, 64) || !Word(b, 0x1c) || Word(b, 0x1c) > 65500 || !Array(b, 0x24, 2)) {
        error = "Centaur player adapter: source layout changed"; return false;
    }
    auto output = b;
    const uint32_t sequenceCount = Word(b, 0x1c);
    std::vector<uint8_t> sequences(b.begin() + Word(b, 0x20),
        b.begin() + Word(b, 0x20) + size_t(sequenceCount) * 64);
    std::vector<uint16_t> owners(sequenceCount);
    for (uint32_t i = 0; i < sequenceCount; ++i) {
        uint32_t owner = i;
        for (uint32_t depth = 0; Word(sequences, owner * 64 + 12) & 0x40; ++depth) {
            owner = Half(sequences, owner * 64 + 62);
            if (owner >= sequenceCount || depth >= sequenceCount) {
                error = "Centaur animation alias owner is invalid"; return false;
            }
        }
        owners[i] = uint16_t(owner);
    }
    // The Wrath loader traverses a circular list, including the real clip; inherited SKEL links are not that list.
    for (uint16_t i = 0; i < sequenceCount; ++i)
        std::memcpy(sequences.data() + size_t(i) * 64 + 62, &i, 2);
    for (uint16_t i = 0; i < sequenceCount; ++i) {
        if (owners[i] == i) continue;
        const size_t link = size_t(owners[i]) * 64 + 62;
        const uint16_t next = Half(sequences, link);
        std::memcpy(sequences.data() + size_t(i) * 64 + 62, &next, 2);
        std::memcpy(sequences.data() + link, &i, 2);
    }
    if (!AddGunClips(output, sequences, error)) return false;
    Put(output, 0x1c, uint32_t(sequences.size() / 64)); Put(output, 0x20, uint32_t(output.size()));
    output.insert(output.end(), sequences.begin(), sequences.end());
    std::vector<uint8_t> textures(b.begin() + Word(b, 0x54), b.begin() + Word(b, 0x54) + 4 * 16);
    textures.resize(7 * 16, 0);
    Put(textures, 4 * 16, 14); Put(textures, 5 * 16, 2); Put(textures, 6 * 16, 15);
    Put(output, 0x50, 7); Put(output, 0x54, uint32_t(output.size()));
    output.insert(output.end(), textures.begin(), textures.end());
    std::vector<uint16_t> textureMap(std::max(16u, Word(b, 0x68)), 65535);
    for (uint32_t i = 0; i < Word(b, 0x68); ++i) textureMap[i] = Half(b, Word(b, 0x6c) + i * 2);
    textureMap[14] = 4; textureMap[2] = 5; textureMap[15] = 6;
    Put(output, 0x68, uint32_t(textureMap.size())); Put(output, 0x6c, uint32_t(output.size()));
    const auto* first = reinterpret_cast<const uint8_t*>(textureMap.data());
    output.insert(output.end(), first, first + textureMap.size() * 2);

    std::vector<uint8_t> attachments(b.begin() + Word(b, 0xf4),
        b.begin() + Word(b, 0xf4) + Word(b, 0xf0) * 40);
    std::vector<uint16_t> lookup(std::max(37u, Word(b, 0xf8)), 65535);
    for (uint32_t i = 0; i < Word(b, 0xf8); ++i) lookup[i] = Half(b, Word(b, 0xfc) + i * 2);
    const uint16_t head = Half(b, Word(b, 0x38) + 6 * 2);
    if (head >= Word(b, 0x2c)) { error = "Centaur is missing its head bone"; return false; }
    // Audited key bones 0/1 are the left/right humanoid shoulders on both Centaur rigs.
    for (uint32_t socket : {5u, 6u, 11u}) {
        if (lookup[socket] != 65535) { error = "Centaur equipment socket ownership changed"; return false; }
        const uint16_t bone = socket == 11 ? head : Half(b, Word(b, 0x38) + (socket == 5 ? 1 : 0) * 2);
        if (bone >= Word(b, 0x2c)) { error = "Centaur shoulder bone is missing"; return false; }
        lookup[socket] = uint16_t(attachments.size() / 40);
        const size_t at = attachments.size(); attachments.resize(at + 40, 0);
        Put(attachments, at, socket);
        std::memcpy(attachments.data() + at + 4, &bone, 2);
        std::memcpy(attachments.data() + at + 8, b.data() + Word(b, 0x30) + size_t(bone) * 88 + 76, 12);
        attachments[at + 22] = attachments[at + 23] = 255; // No global sequence for socket visibility.
    }
    // The muzzle, where a gun's flash sits. Neither body has one.
    if (lookup[36] != 65535 || lookup[1] >= attachments.size() / 40) { error = "Centaur gun hand ownership changed"; return false; }
    std::vector<uint8_t> muzzle(attachments.begin() + lookup[1] * 40, attachments.begin() + (lookup[1] + 1) * 40);
    float ahead; std::memcpy(&ahead, muzzle.data() + 8, 4); ahead += Gun::Muzzle;
    Put(muzzle, 0, 36); std::memcpy(muzzle.data() + 8, &ahead, 4);
    lookup[36] = uint16_t(attachments.size() / 40);
    attachments.insert(attachments.end(), muzzle.begin(), muzzle.end());
    Put(output, 0xf0, uint32_t(attachments.size() / 40)); Put(output, 0xf4, uint32_t(output.size()));
    output.insert(output.end(), attachments.begin(), attachments.end());
    Put(output, 0xf8, uint32_t(lookup.size())); Put(output, 0xfc, uint32_t(output.size()));
    first = reinterpret_cast<const uint8_t*>(lookup.data());
    output.insert(output.end(), first, first + lookup.size() * 2);
    b.swap(output);
    return true;
}
inline bool PrepareSkin(std::vector<uint8_t>& b, std::string& error, bool female = false) {
    using namespace SlimeGiant;
    if (b.size() < 48 || std::memcmp(b.data(), "SKIN", 4) || !Array(b, 0x1c, 48) || !Array(b, 0x24, 24)) {
        error = "Centaur skin adapter: invalid source mesh table"; return false;
    }
    for (uint32_t i = 0; i < Word(b, 0x1c); ++i)
        if (Half(b, Word(b, 0x20) + i * 48) > 1101) {
            error = "Centaur source geoset ownership changed"; return false;
        }
    if (female) {
        std::vector<uint8_t> batches;
        const uint32_t count = Word(b, 0x24), offset = Word(b, 0x28);
        for (uint32_t i = 0; i < count; ++i) {
            const size_t at = offset + size_t(i) * 24;
            const uint16_t section = Half(b, at + 4);
            if (section >= Word(b, 0x1c)) {
                error = "Centaur source batch section is invalid"; return false;
            }
            const uint16_t geoset = Half(b, Word(b, 0x20) + size_t(section) * 48);
            // The playable female never draws the source waist belts or quiver, regardless of visibility resets.
            if (geoset == 601 || geoset == 602 || geoset == 902) continue;
            batches.insert(batches.end(), b.begin() + at, b.begin() + at + 24);
        }
        if (batches.size() != size_t(count) * 24) {
            Put(b, 0x24, uint32_t(batches.size() / 24)); Put(b, 0x28, uint32_t(b.size()));
            b.insert(b.end(), batches.begin(), batches.end());
        }
    }
    for (uint32_t i = 0; i < Word(b, 0x1c); ++i) {
        const size_t at = Word(b, 0x20) + i * 48;
        const uint16_t source = Half(b, at);
        bool top = false;
        if (female && source == 201)
            for (uint32_t batch = 0; batch < Word(b, 0x24); ++batch) {
                const size_t offset = Word(b, 0x28) + batch * 24;
                top = top || (Half(b, offset + 4) == i && Half(b, offset + 10) == 0);
            }
        const uint16_t target = top ? FemaleChestWrap : source ? source + 6000 : 0;
        std::memcpy(b.data() + at, &target, 2);
    }
    return true;
}
}
#endif
