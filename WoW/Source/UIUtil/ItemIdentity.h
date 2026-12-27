#ifndef WOW_SOURCE_UIUTIL_ITEMIDENTITY_H
#define WOW_SOURCE_UIUTIL_ITEMIDENTITY_H

#include <cstdint>
#include <string>
#include <vector>

class CGTooltip;

// Esteria: what makes one physical item its own thing. Its ID travels in the item's property seed, which stock only
// uses for random suffixes (a negative random property); the rest is asked from the server the first time it is shown.
struct ItemIdentityInfo {
    int32_t m_itemId = 0; // 0: the server knows no such identity
    uint32_t m_createdAt = 0;
    uint32_t m_serial = 0; // 0: found, not made
    uint8_t m_label = 0; // 1 Mastercraft
    std::string m_creator;
    std::string m_name;
    std::string m_description;
    uint32_t m_look = 0; // the item it is drawn as, 0 for its own
    std::string m_title;
    std::string m_engraving;
    uint32_t m_frame = 0; // RGB of the engraving's tooltip border, 0 for none
    // What it went through; empty until someone got to know it well enough.
    uint32_t m_kills = 0;
    uint32_t m_bosses = 0;
    uint32_t m_bloodDuels = 0;
    std::vector<std::string> m_owners; // newest last
};

// Called on entering the world: IDs belong to one realm.
void ItemIdentityInitialize();

// The item's identity, or null while it has none or the answer is on its way. Once it arrives the tooltip, if one was
// given, is rebuilt and ESTERIA_ITEM_IDENTITY (Extensions/BespokeItems) is sent to the interface.
const ItemIdentityInfo* ItemIdentityGet(uint32_t propertySeed, int32_t randomPropertiesId, int32_t itemId, CGTooltip* tooltip);

// Its maker just changed it: ask again the next time it is shown.
void ItemIdentityInvalidate(uint32_t id);

// A destroyed tooltip must no longer be rebuilt.
void ItemIdentityForgetTooltip(CGTooltip* tooltip);

#endif
