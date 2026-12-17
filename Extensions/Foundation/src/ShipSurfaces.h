#pragma once
#include <cstddef>
#include <cstdint>

struct ShipSurfaceData {
    const short (*faces)[9];
    size_t count;
    bool native;
};

inline ShipSurfaceData ShipSurface(uint32_t entry) {
    switch (entry) {
#include "ShipDecks.inl"
    default:
        return {};
    }
}
