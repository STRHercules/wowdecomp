#include "Liquid.h"
#include "LiquidOrder.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Lumenveil/Lumenveil.h"

// VERIFY: 3d910c8b manual
// OFFSET: 0x00791910
Liquid::CRenderer::~CRenderer() {
}

// VERIFY: f6fe74d2 manual
// OFFSET: 0x008A20C0
void Liquid::CRenderer::Draw(Liquid::CInstance* instance) {
    if (!instance->m_queued) {
        this->m_instances[instance->m_settings->m_transparent != 0].New(instance);
        instance->m_queued = 1;
    }
}

// VERIFY: d17a0633 manual
// OFFSET: 0x008A2240
void Liquid::CRenderer::Flush(const C3Vector& cameraPos, uint32_t pass) {
    CGxLight lights[4];

    for (uint32_t i = 0; i < 4; i++) {
        g_theGxDevicePtr->Light(i, lights[i]);
    }

    TSGrowableArray<Liquid::CInstance*>& instances = this->m_instances[pass];
    // Keep only a permutation across frames. Always resolve live instances.
    static DrawOrder orders[2];
    auto& order = orders[pass];
    order.Sort(instances.m_data, instances.Count(), pass != 0);

    uint32_t count = instances.Count();

    for (uint32_t i = 0; i < count; i++) {
        Liquid::CInstance* instance = instances.m_data[count < 2 ? i : order.sorted[i].index];
        Lumenveil::LiquidInstance(Liquid::CMaterialBank::s_materials.Count() > 2 && instance->m_material == Liquid::CMaterialBank::s_materials.m_data[2]);
        instance->m_material->Render(instance->m_environment, instance->m_geomFactory, instance->m_waveManager, cameraPos, &instance->m_transform, &instance->m_bounds, instance->m_settings);
        instance->m_queued = 0;
    }

    instances.Clear();

    for (uint32_t i = 0; i < 4; i++) {
        if (lights[i].m_flags & 0x1) {
            g_theGxDevicePtr->LightSet(i, lights[i], C3Vector(0.0f, 0.0f, 0.0f));
            g_theGxDevicePtr->LightEnable(i, 1);
        }
    }
}

// VERIFY: 520282aa manual
// OFFSET: 0x005EEB70
void Liquid::CRenderer::Validate() {
}
