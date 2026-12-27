#ifndef WOW_SOURCE_UIUTIL_ITEMQUALITY_H
#define WOW_SOURCE_UIUTIL_ITEMQUALITY_H

// Not in the original 3.3.5a binary. Esteria's own item qualities, in step with ItemQualities and its helpers in
// EsteriaWoW src/server/shared/SharedDefines.h. Their colors are in Tooltip.cpp: the server compares chat links with
// its copy of them, so both have to change together.

#include <cstdint>

enum ESTERIA_ITEM_QUALITY : uint32_t {
    ITEM_QUALITY_COSMIC = 8,  // above legendary
    ITEM_QUALITY_ASTRAL = 9,  // above cosmic
    ITEM_QUALITY_VANITY = 10, // looks only: ranks as common
    NUM_ITEM_QUALITIES = 11
};

// For "at least this good" checks, where the number of a quality is not its rank.
constexpr uint32_t GetItemQualityRank(uint32_t quality) {
    return quality == ITEM_QUALITY_VANITY ? 1 : quality;
}

// The stock quality whose repair costs apply: DurabilityQuality.dbc ends at heirloom.
constexpr uint32_t GetStockItemQuality(uint32_t quality) {
    return quality == ITEM_QUALITY_VANITY ? 1 : quality >= ITEM_QUALITY_COSMIC ? 5 : quality;
}

// Gives the stock UI the names and colors, on login and /reload, before any addon loads.
void ItemQualityInitializeUI();

#endif
