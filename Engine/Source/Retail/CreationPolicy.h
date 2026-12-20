#ifndef ENGINE_SOURCE_RETAIL_CREATIONPOLICY_H
#define ENGINE_SOURCE_RETAIL_CREATIONPOLICY_H
#include "Engine/Source/Retail/SourceContext.h"
#include <cstdint>
#include <string_view>

namespace Retail {
inline bool AllowCreationChoice(SourceKind source, uint32_t model, uint32_t requirement, std::string_view name) {
    // Requirement 10 is the internal Transmog placeholder, including unnamed Forever copies.
    if (requirement == 10 || name == "Transmog") return false;
    // Demon Hunter looks belong to the Illidari race: Retail gates the horns, tattoos and blindfolds (143) and the
    // missing-eye Eyesight choices (144) to that class, and on the Night, Blood and Void Elf bodies requirement 12
    // marks the fel Eye Style. Saved characters keep whatever they already chose.
    if (source == SourceKind::Retail && (requirement == 143 || requirement == 144)) return false;
    if (source == SourceKind::Retail && requirement == 12 &&
        (model == 7 || model == 8 || model == 19 || model == 20 || model == 57 || model == 58)) return false;
    // The pinned Forever Skyborne models copy Blood Elf choices under requirement 12.
    // Their playable choices instead have requirements 141/144/145 or authored dependencies.
    // Scope this exclusion to those two models; do not impose a blanket ReqType filter.
    return !(source == SourceKind::Forever && (model == 218 || model == 219) && requirement == 12);
}
}
#endif
