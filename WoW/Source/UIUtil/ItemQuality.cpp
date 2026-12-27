#include "WoW/Source/UIUtil/ItemQuality.h"
#include "Engine/Source/FrameScript/FrameScript.h"

void ItemQualityInitializeUI() {
    // The stock loot, roll and auction frames index ITEM_QUALITY_COLORS without a check. The new colors sit behind a
    // metatable because the auction house builds its rarity menu from the table's length.
    static const char script[] = R"lua(
ITEM_QUALITY8_DESC, ITEM_QUALITY9_DESC, ITEM_QUALITY10_DESC = "Cosmic", "Astral", "Vanity"
local more = {}
for quality = 8, 10 do
    local r, g, b, hex = GetItemQualityColor(quality)
    more[quality] = { r = r, g = g, b = b, hex = hex }
end
if ITEM_QUALITY_COLORS then setmetatable(ITEM_QUALITY_COLORS, { __index = more }) end
)lua";

    FrameScript_Execute(script, "NativeItemQualities", nullptr);
}
