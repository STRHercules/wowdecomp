#pragma once
#include <cstdint>

class CAaBox;
namespace World { class FacetData; }

// Optional Housing hooks. No attachment data survives a world unload.
namespace DeckObjects {
inline void (*facets)(uint64_t, const CAaBox&, World::FacetData*) = nullptr;
inline bool (*click)(uint64_t) = nullptr;
inline bool (*onDeck)(uint64_t) = nullptr;
}
