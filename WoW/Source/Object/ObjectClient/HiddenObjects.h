#pragma once
#include <cstdint>

// Not in the original: the player's Battlemon off switch (Extensions/Battlemon). It only hides things on this client;
// the server still has them. Entries come from EsteriaWoW modules/mod-battlemon.

inline bool g_battlemonOff = false;

inline bool HiddenCreature(uint32_t entry) {
    if (!g_battlemonOff)
        return false;
    return (entry >= 60000 && entry <= 60002)        // wild fallback, capture orb, wild Pokemon
        || entry == 900598                           // Center Attendant
        || (entry >= 950100 && entry <= 950118)      // trainers and guards
        || (entry >= 951001 && entry <= 951032)      // gym leaders, League, rival
        || (entry >= 951201 && entry <= 951202)      // stewards
        || (entry >= 952000 && entry <= 952381)      // zone trainers
        || (entry > 1000000 && entry < 1010000)      // Pokemon forms
        || (entry >= 1100000 && entry <= 1104095);   // followers ("<Name's Follower>")
}

// Breeding Pen, Berry Soil, Fishing Pond, Healing Machine.
inline bool HiddenGameObject(uint32_t entry) {
    return g_battlemonOff && entry >= 9506300 && entry <= 9506303;
}

// A player riding a Pokemon rides a Swift White Steed instead (the spell the server mounts them with).
inline int32_t ShownMountDisplay(int32_t display) {
    return g_battlemonOff && display > 400000 && display < 800000 ? 14338 : display;
}
