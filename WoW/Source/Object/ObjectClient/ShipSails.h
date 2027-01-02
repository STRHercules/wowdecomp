#pragma once

// Aetheria: furled and half sails. Each sail has its own bone (Engine/Source/Retail/ShipSailsPrepare.h); this
// squeezes it up toward the top of the sail, so it reads as rolled on its yard.

#include <cstdint>
#include <vector>
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/Object/ObjectClient/ShipSailMark.h"

namespace ShipSails {

struct Set {
    CM2Model* model;
    float furl; // 0 all sail set .. 1 rolled up
    float half; // 0 .. 1 at half sail
};
inline std::vector<Set> g_sails; // rebuilt every tick by the ship extension

// Main thread, after this frame's animation.
inline void ApplyBones(uint32_t frameStamp) {
    for (const Set& set : g_sails) {
        CM2Model* model = set.model;
        if (!model->IsLoaded() || !model->m_boneMatrices || model->m_frameStamp != frameStamp || !model->m_shared ||
            !model->m_shared->m_data)
            continue;
        M2Data* data = model->m_shared->m_data;
        const uint32_t count = model->GetBoneCount();
        bool tiered = false;
        for (uint32_t i = 0; i < count && i < data->m_bones.m_count; ++i)
            tiered |= data->m_bones[i].m_uDistToParent == BoneMark && (data->m_bones[i].m_boneNameCRC & 1);
        for (uint32_t i = 0; i < count && i < data->m_bones.m_count; ++i) {
            const M2CompBone& bone = data->m_bones[i];
            if (bone.m_uDistToParent != BoneMark) continue;
            // Half sail: a two-tier rig furls its lower sails, a single-tier one shortens every sail.
            const float halfHeight = tiered ? (bone.m_boneNameCRC & 1 ? 0.14f : 1.0f) : 0.55f;
            const float height = (1.0f + (halfHeight - 1.0f) * set.half) * (1.0f - set.furl) + 0.12f * set.furl;
            const float belly = height < 0.55f ? 0.25f + (height - 0.12f) * (0.75f / 0.43f) : 1.0f;
            const C3Vector& pivot = bone.m_pivot;
            const uint32_t base = bone.m_boneNameCRC >> 8; // posed from the bone the sail hung on
            C44Matrix matrix = model->m_boneMatrices[base < i ? base : 0];
            matrix.Translate(pivot);
            C44Matrix squeeze;
            squeeze.Identity();
            squeeze.a0 = belly < 0.25f ? 0.25f : belly;
            squeeze.c2 = height;
            matrix = squeeze * matrix;
            matrix.Translate(C3Vector(-pivot.x, -pivot.y, -pivot.z));
            model->m_boneMatrices[i] = matrix;
        }
    }
}

} // namespace ShipSails
