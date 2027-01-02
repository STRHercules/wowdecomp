// SPDX-License-Identifier: GPL-3.0-or-later
// Azeroth Remastered's HdWater.cpp, on Vulkan: the donor's water HLSL (HdWaterShaders.h) compiled at start-up by the
// system's d3dcompiler_47 and drawn through the translated modules; the donor's D3D9 passes (linear depth, world copy)
// are GxEffects passes here, and the two textures reach the water draw through GxEffects::SetDrawTexture.
#include "WoW/Source/WorldClient/HD/HdWater.h"

#include <windows.h>
#include <d3dcompiler.h>

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>
#include <vector>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Lumenveil/Lumenveil.h"
#include "Engine/Source/Lumenveil/Sea.h"
#include "Engine/Source/Os/TimeManager.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/HdShaderSwap.h"
#include "WoW/Source/WorldClient/HD/HdWaterRipples.h"
#include "WoW/Source/WorldClient/HD/HdWaterShaders.h"
#include "WoW/Source/WorldClient/HD/ShipWake.h"
#include "WoW/Source/WorldClient/HD/HdWaterWaves.h"
#include "WoW/Source/WorldClient/HD/SeaSwell.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"

    const float kSkyDepth = 5000.0f;
    // Time for the foam scroll wraps every 2000 s: a whole number of turns for Forever's scroll speeds (0.001 steps)
    const uint32_t kTimeWrapMs = 2000000;
    const int32_t kFirstConst = 12;   // the donor's block c12..c37 (26 rows); c12..c15 live at c38..c41 here (HdWaterShaders.h)
    const int32_t kConstCount = 26;

    enum { StateIdle, StateCompiling, StateReady, StateFailed };
    enum { Sh_VS, Sh_PS, Sh_PS335, Sh_LakeVS, Sh_LakePS, Sh_PSFft, Sh_LakePSFft, Sh_StockVS, Sh_StockPS, Sh_Count };
    const char* const kName[Sh_Count] = { "HdWater:VS", "HdWater:PS", "HdWater:PS335", "HdWater:LakeVS", "HdWater:LakePS", "HdWater:PSFft", "HdWater:LakePSFft", "HdWater:StockVS", "HdWater:StockPS" };
    const char* const kFile[Sh_Count] = { "HdWater-VS", "HdWater-PS", "HdWater-PS335", "HdWater-LakeVS", "HdWater-LakePS", "HdWater-PSFft", "HdWater-LakePSFft", "HdWater-StockVS", "HdWater-StockPS" };

    typedef HRESULT(WINAPI* D3DCompileFn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

    std::atomic<int32_t> s_state(StateIdle);
    std::vector<uint8_t> s_code[Sh_Count];  // written by the compile thread before s_state = StateReady
    char s_threadInfo[260] = "";
    CGxShader* s_shaders[Sh_Count] = {};
    bool s_shadersFailed = false;

    CVar* s_mode = nullptr;
    CVar* s_debug = nullptr;
    CVar* s_body = nullptr;
    CVar* s_reflect = nullptr;
    CVar* s_color = nullptr;
    CVar* s_shore = nullptr;
    CVar* s_depthFix = nullptr; // Aetheria: linearise the depth with the projection it was drawn with
    CVar* s_beach = nullptr;   // Aetheria: beach foam and run-up
    CVar* s_info = nullptr;
    char s_lastInfo[400] = "";

    // The pass's inputs
    struct Targets {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* depthProgram = nullptr;
        GxEffects::Texture* depth = nullptr;   // the world's depth (CopyDepth)
        GxEffects::Texture* linear = nullptr;  // linear view depth, R32F
        GxEffects::Texture* scene = nullptr;   // the world image before the liquids
        uint32_t width = 0;
        uint32_t height = 0;
    };
    Targets s_targets;
    bool s_passActive = false;
    bool s_drawBound = false;
    bool s_fftBound = false;  // the wave cascades and ripples are on stages 8..12 for the current draw
    const float kWhitecapThreshold = 0.75f;  // Jacobian under which the FFT crests foam (ours, not Forever's)
    const float kWhitecapGain = 4.0f;
    float s_invWidth = 0.0f;
    float s_invHeight = 0.0f;
    const char* s_passNote = "";
    int32_t s_drawsPbr = 0;
    int32_t s_drawsKept = 0;
    int32_t s_seen[6] = {};   // draws by material (WaterSeen), this liquid pass
    int32_t s_calls = 0;      // CMaterialProcWater::Render reached WaterBindProcWater
    int32_t s_notModel3 = 0;  // ... and its Blizzard shaders were not shader model 3 code
    int32_t s_lastLegacy = -1;
    int32_t s_lastPbr = 0;

    // ---------------------------------------------------------------------------------------------------------------
    // Water types: Forever's LiquidTypePBRWater rows (the pixel shader's cType[0..6]: r0, r1, r2, r3, r4, r5, r10)
    struct WaterType {
        float rows[7][4];
    };
    struct LegacyMap {
        int32_t pbr;
        bool interior;
    };
    std::map<int32_t, WaterType> s_types;
    std::map<int32_t, LegacyMap> s_legacy;
    bool s_typesLoaded = false;
    bool s_fileFound = false;

    // Built-in rows when the file is missing. Hand-made, NOT Forever's numbers (those come only from the file).
    const WaterType kBuiltinLake = { {
        { 0.90f, 0.36f, 0.22f, 0.30f },
        { 0.50f, 16.0f, 4.00f, 0.50f },
        { 0.25f, 0.50f, 0.90f, 1.00f },
        { 0.03f, 0.22f, 0.45f, -0.15f },
        { 0.80f, 25.0f, 1.00f, 0.010f },
        { 0.30f, 35.0f, 1.50f, 0.015f },
        { 0.25f, 0.03f, 0.50f, 4.00f },
    } };
    const WaterType kBuiltinOcean = { {
        { 0.80f, 0.36f, 0.50f, 0.25f },
        { 0.75f, 4.00f, 6.00f, 6.00f },
        { 0.10f, 0.50f, 0.55f, 2.00f },
        { 0.03f, 0.15f, 0.20f, -0.15f },
        { 0.60f, 22.0f, 15.0f, 0.003f },
        { 0.35f, 22.0f, 1.50f, 0.015f },
        { 0.75f, 0.03f, 0.80f, 4.00f },
    } };
    // 3.3.5 LiquidType -> Forever type, interior
    const int32_t kLegacyDefault[][3] = {
        { 1, 1240, 0 }, { 5, 1240, 0 }, { 9, 1288, 0 }, { 13, 1240, 0 }, { 17, 1290, 1 },
        { 2, 1250, 0 }, { 6, 1250, 0 }, { 10, 1250, 0 }, { 14, 1250, 0 },
        { 41, 1240, 0 }, { 61, 1240, 0 }, { 81, 1240, 0 }, { 100, 1240, 0 },
    };
    std::map<const Liquid::CMaterialSettings*, int32_t> s_settingsType;

    void SetInfo(const char* text) {
        if (!s_info || !strcmp(s_lastInfo, text)) return;
        snprintf(s_lastInfo, sizeof(s_lastInfo), "%s", text);
        s_info->Set(text, true, false, false, false);
    }

    int32_t Mode() {
        return s_mode ? s_mode->m_intValue : 0;
    }

    float Clamp(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    // Compile thread: the shaders, all or nothing.
    void CompileAll() {
        ULONGLONG start = GetTickCount64();
        HMODULE module = LoadLibraryA("d3dcompiler_47.dll");
        D3DCompileFn compile = module ? reinterpret_cast<D3DCompileFn>(GetProcAddress(module, "D3DCompile")) : nullptr;
        if (!compile) {
            snprintf(s_threadInfo, sizeof(s_threadInfo), "ERROR: d3dcompiler_47.dll not found, Blizzard water kept");
            s_state.store(StateFailed);
            return;
        }
        struct Job { const char* source; const char* profile; const char* original; const char* fft; const char* stock = nullptr; };
        const Job jobs[Sh_Count] = {
            { HdWaterShaders::kVertexShader, "vs_3_0", nullptr, nullptr },
            { HdWaterShaders::kPixelShader, "ps_3_0", "0", nullptr },
            { HdWaterShaders::kPixelShader, "ps_3_0", "1", nullptr },
            { HdWaterShaders::kLakeVertexShader, "vs_3_0", nullptr, nullptr },
            { HdWaterShaders::kLakePixelShader, "ps_3_0", "0", nullptr },
            { HdWaterShaders::kPixelShader, "ps_3_0", "0", "1" },      // FFT waves and ripples (hdWaterWaves 1)
            { HdWaterShaders::kLakePixelShader, "ps_3_0", "0", "1" },
            { HdWaterShaders::kLakeVertexShader, "vs_3_0", "0", "0", "1" },   // Lumenveil's moving sea
            { HdWaterShaders::kLakePixelShader, "ps_3_0", "0", "0", "1" },
        };
        for (int32_t i = 0; i < Sh_Count; i++) {
            D3D_SHADER_MACRO macros[4] = {};
            if (jobs[i].original) {
                macros[0].Name = "HD_ORIGINAL";
                macros[0].Definition = jobs[i].original;
            }
            if (jobs[i].fft) {
                macros[1].Name = "HD_FFT";
                macros[1].Definition = jobs[i].fft;
            }
            if (jobs[i].stock) {
                macros[2].Name = "HD_STOCK";
                macros[2].Definition = jobs[i].stock;
            }
            ID3DBlob* code = nullptr;
            ID3DBlob* errors = nullptr;
            HRESULT hr = compile(jobs[i].source, strlen(jobs[i].source), kFile[i], macros, nullptr, "main", jobs[i].profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
            if (FAILED(hr) || !code) {
                snprintf(s_threadInfo, sizeof(s_threadInfo), "ERROR: %s: %s", kFile[i], errors ? static_cast<const char*>(errors->GetBufferPointer()) : "unknown");
                if (errors) errors->Release();
                if (code) code->Release();
                s_state.store(StateFailed);
                return;
            }
            if (errors) errors->Release();
            const uint8_t* bytes = static_cast<const uint8_t*>(code->GetBufferPointer());
            s_code[i].assign(bytes, bytes + code->GetBufferSize());
            code->Release();
        }
        snprintf(s_threadInfo, sizeof(s_threadInfo), "shaders compiled in %u ms", static_cast<uint32_t>(GetTickCount64() - start));
        s_state.store(StateReady);
    }

    // Aetheria: the ships' wake map (ShipWake.h), painted on the CPU at most 20 times a second.
    ShipWake::Map s_wake;
    GxEffects::Device* s_wakeDevice = nullptr;
    GxEffects::Texture* s_wakeTex = nullptr;
    uint32_t s_wakeMs = 0;
    uint32_t s_wakeFrame = 0;
    ShipWake::Map s_wakeBase;
    bool s_wakeValid = false;

    void RenderWake(GxEffects::Device* device) {
        if (device != s_wakeDevice) {
            s_wakeDevice = device;
            s_wakeTex = nullptr;
            s_wakeValid = false;
        }
        const uint32_t now = FrameTime::s_curTimeMs;
        if (!device || now == s_wakeFrame) return;
        s_wakeFrame = now;
        // Old foam is repainted 20 times a second; the foam at each ship's stern every frame, so it keeps up with her.
        if (!s_wakeMs || now - s_wakeMs >= 50) {
            s_wakeMs = now;
            ShipWake::Forget(now);
            if (!ShipWake::Trails().empty())
                ShipWake::Paint(s_wakeBase, CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, now, false);
        }
        s_wakeValid = false;
        if (ShipWake::Trails().empty() || s_wakeBase.texels.empty()) return;
        if (!s_wakeTex) s_wakeTex = device->CreateTexture(ShipWake::kSize, ShipWake::kSize, GxEffects::Format::BGRA8, false);
        if (!s_wakeTex) return;
        s_wake = s_wakeBase;
        ShipWake::Paint(s_wake, 0.0f, 0.0f, now, true);
        s_wakeValid = s_wake.any && device->Upload(s_wakeTex, s_wake.texels.data());
    }

    void StartCompile() {
        int32_t expected = StateIdle;
        if (s_state.compare_exchange_strong(expected, StateCompiling)) std::thread(CompileAll).detach();
    }

    // Our shaders as shader objects in the device's own list (like the sky's), once the compile is done and the
    // device has a translated module for every one of them (all or nothing; the missing ones go to hd-pending).
    bool EnsureShaders() {
        if (s_shaders[Sh_Count - 1]) return true;
        if (s_shadersFailed || s_state.load() != StateReady) return false;
        bool usable = true;
        for (int32_t i = 0; i < Sh_Count; i++) usable = HD::ShaderUsable(s_code[i].data(), s_code[i].size(), kFile[i]) && usable;
        if (!usable) {
            SetInfo("not translated yet (run Tools/HdMaterials/install_hd_shaders.py, restart), Blizzard water kept");
            s_shadersFailed = true;
            return false;
        }
        CGxShader* made[Sh_Count] = {};
        for (int32_t i = 0; i < Sh_Count; i++) {
            EGxShTarget target = i == Sh_VS || i == Sh_LakeVS || i == Sh_StockVS ? GxSh_Vertex : GxSh_Pixel;
            CGxShader* shader = g_theGxDevicePtr->m_shaderList[target].Ptr(kName[i]);
            if (!shader) {
                shader = g_theGxDevicePtr->m_shaderList[target].New(kName[i], 0, 0);
                shader->m_refCount++;
                shader->m_target = target;
            }
            HD::ShaderSetCode(shader, s_code[i].data(), static_cast<uint32_t>(s_code[i].size()));
            if (!shader->Valid()) {
                char text[300];
                snprintf(text, sizeof(text), "ERROR: the device refused shader %s, Blizzard water kept", kFile[i]);
                SetInfo(text);
                s_shadersFailed = true;
                return false;
            }
            made[i] = shader;
        }
        for (int32_t i = 0; i < Sh_Count; i++) s_shaders[i] = made[i];
        return true;
    }

    // ---------------------------------------------------------------------------------------------------------------
    FILE* OpenData(const char* name) {
        char path[260];
        snprintf(path, sizeof(path), "forever_data\\%s", name);
        FILE* file = fopen(path, "rb");
        if (file) return file;
        snprintf(path, sizeof(path), "..\\..\\forever_data\\%s", name);
        return fopen(path, "rb");
    }

    // forever_data\hd_forever_liquid.txt (V 1): "T type 28 numbers" and "M legacyType foreverType flags"
    void LoadTypes() {
        if (s_typesLoaded) return;
        s_typesLoaded = true;
        FILE* file = OpenData("hd_forever_liquid.txt");
        if (file) {
            s_fileFound = true;
            char line[1024];
            while (fgets(line, sizeof(line), file)) {
                if (line[0] == 'T' && line[1] == ' ') {
                    char* p = line + 2;
                    char* end = nullptr;
                    long id = strtol(p, &end, 10);
                    if (end == p) continue;
                    p = end;
                    WaterType type;
                    int32_t n = 0;
                    for (; n < 28; n++) {
                        double v = strtod(p, &end);
                        if (end == p) break;
                        type.rows[n / 4][n % 4] = static_cast<float>(v);
                        p = end;
                    }
                    if (n == 28) s_types[static_cast<int32_t>(id)] = type;
                } else if (line[0] == 'M' && line[1] == ' ') {
                    int legacy = 0, pbr = 0;
                    char flags[16] = "";
                    if (sscanf(line + 2, "%d %d %15s", &legacy, &pbr, flags) >= 2) {
                        LegacyMap map = { pbr, strchr(flags, 'I') != nullptr };
                        s_legacy[legacy] = map;
                    }
                }
            }
            fclose(file);
        }
        if (s_legacy.empty()) {
            for (size_t i = 0; i < sizeof(kLegacyDefault) / sizeof(kLegacyDefault[0]); i++) {
                LegacyMap map = { kLegacyDefault[i][1], kLegacyDefault[i][2] != 0 };
                s_legacy[kLegacyDefault[i][0]] = map;
            }
        }
    }

    // The 3.3.5 liquid type of a settings object (the settings bank is indexed by liquid type).
    int32_t SettingsType(const Liquid::CMaterialSettings* settings) {
        TSGrowableArray<Liquid::CMaterialSettings*>& bank = Liquid::CSettingsBank::s_settings;
        std::map<const Liquid::CMaterialSettings*, int32_t>::iterator it = s_settingsType.find(settings);
        if (it != s_settingsType.end() && it->second >= 0 && static_cast<uint32_t>(it->second) < bank.Count() && bank.m_data[it->second] == settings) {
            return it->second;
        }
        int32_t found = -1;
        for (uint32_t i = 0; i < bank.Count(); i++) {
            if (bank.m_data[i] == settings) { found = static_cast<int32_t>(i); break; }
        }
        s_settingsType[settings] = found;
        return found;
    }

    bool NameHas(const char* name, const char* what) {
        char low[128];
        size_t i = 0;
        for (; name[i] && i + 1 < sizeof(low); i++) low[i] = static_cast<char>(tolower(static_cast<unsigned char>(name[i])));
        low[i] = 0;
        return strstr(low, what) != nullptr;
    }

    // Forever's rows for this water; interior = no sun (Forever's flag 128).
    const WaterType* TypeFor(const Liquid::CMaterialSettings* settings, bool* interior) {
        LoadTypes();
        int32_t legacy = SettingsType(settings);
        int32_t pbr = 0;
        *interior = false;
        std::map<int32_t, LegacyMap>::const_iterator m = s_legacy.find(legacy);
        if (m != s_legacy.end()) {
            pbr = m->second.pbr;
            *interior = m->second.interior;
        } else {
            // a 3.3.5 type the map does not know: by its depth ramp (texture 4: procedural Ocean / River / Wmo)
            pbr = NameHas(settings->m_textureNames[4], "ocean") ? 1250 : 1240;
        }
        s_lastLegacy = legacy;
        s_lastPbr = pbr;
        std::map<int32_t, WaterType>::const_iterator t = s_types.find(pbr);
        if (t != s_types.end()) return &t->second;
        return pbr == 1250 ? &kBuiltinOcean : &kBuiltinLake;
    }

    float Linear(uint8_t c) {
        return powf(c / 255.0f, 2.2f);
    }

    void LinearColor(const CImVector& c, float* out) {
        out[0] = Linear(c.r);
        out[1] = Linear(c.g);
        out[2] = Linear(c.b);
    }

    // The pass's targets for this size and device; false when one cannot be made.
    bool EnsureTargets(GxEffects::Device* device, uint32_t width, uint32_t height) {
        Targets& t = s_targets;
        if (t.device != device) t = Targets();
        if (!t.depthProgram) t.depthProgram = device->CreateProgram(kWaterDepthFrag, sizeof kWaterDepthFrag, "HD water depth");
        if (!t.depthProgram) return false;
        if (t.width != width || t.height != height) {
            device->Destroy(t.depth);
            device->Destroy(t.linear);
            device->Destroy(t.scene);
            t.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            t.linear = device->CreateTexture(width, height, GxEffects::Format::R32F, true);
            t.scene = device->CreateTexture(width, height, GxEffects::Format::BGRA8, true);
            t.width = width;
            t.height = height;
        }
        t.device = device;
        return t.depth && t.linear && t.scene;
    }

    void ShowPassInfo() {
        LoadTypes();   // the pass can report before anything has read the file
        char text[400];
        snprintf(text, sizeof(text), "on (%s) | %s | materials drawn: procedural %d, water %d, water no-spec %d, water FFP %d, magma %d, magma FFP %d | procedural: %d Forever, %d Blizzard, %d not SM3 | last type %d -> %d | %s",
                 s_fileFound ? "forever_data\\hd_forever_liquid.txt" : "built-in values, hd_forever_liquid.txt not found",
                 s_passNote, s_calls, s_seen[1], s_seen[2], s_seen[3], s_seen[4], s_seen[5], s_drawsPbr, s_drawsKept, s_notModel3, s_lastLegacy, s_lastPbr, s_threadInfo);
        SetInfo(text);
    }
}

// c58 to c125 = the open-sea swell. Ocean only; rivers, lakes and indoor water stay flat.
static void SetSwell(bool ocean, float beach, float lights = 0.0f) {
    float c[(4 + 64) * 4] = {};
    c[11] = -1.0f;   // no beach run-up
    if (ocean && beach > 0.0f) {
        const float cycles = static_cast<float>(OsGetAsyncTimeMs() % kTimeWrapMs) * 0.0001f;   // the shader's t * 0.1
        c[11] = (cycles - floorf(cycles)) * 6.2831853f;
    }
    SeaSwell::Update();
    const SeaSwell::State& sea = SeaSwell::Get();
    if (ocean && SeaSwell::WaterOn()) {
        c[0] = sea.x; c[1] = sea.y; c[2] = 1.0f; c[3] = 1.0f / (SeaSwell::kFadeEnd - SeaSwell::kFadeStart);
        for (int32_t i = 0; i < SeaSwell::kWaves; i++) c[4 + i] = sea.phase[i];
        c[7] = SeaSwell::kFadeStart;
        c[12] = sea.rollPhase;
        c[13] = sea.roll;
        c[14] = sea.alongPhase;
        c[8] = sea.gridX; c[9] = sea.gridY; c[10] = 1.0f / SeaSwell::kSpacing;
        for (int32_t n = 0; n < 64; n++) {
            const float* at = &sea.strength[n / 8 * SeaSwell::kNodes + n % 8];
            float* cell = &c[(4 + n) * 4];
            cell[0] = at[0]; cell[1] = at[1]; cell[2] = at[SeaSwell::kNodes]; cell[3] = at[SeaSwell::kNodes + 1];
        }
    }
    c[15] = lights;
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 58, c, ocean ? 4 + 64 : 4);
}

// The insides of the nearest eight ships, six rows each, where the sea is not drawn (a row of zeros: none).
static void FillHulls(float* hulls) {
    for (int32_t i = 0; i < SeaSwell::kHulls; i++) {
        const SeaSwell::HullShape& shape = SeaSwell::Get().hulls[i];
        if (!shape.frameMs || FrameTime::s_curTimeMs - shape.frameMs > 250) continue;
        float* at = &hulls[i * 24];
        memcpy(at, shape.place, sizeof(shape.place));
        memcpy(at + 4, shape.span, sizeof(shape.span));
        memcpy(at + 8, shape.plane, sizeof(shape.plane));
        memcpy(at + 12, shape.half, sizeof(shape.half));
    }
}

bool HD::WaterSwellReady() {
    return s_shaders[Sh_Count - 1] != nullptr;
}

// The sea moves here, or ships ride it and need their insides dry and their wakes (also by a coast, where it lies flat).
static bool SeaNeedsUs() {
    return SeaSwell::ShipsOn() || (SeaSwell::WaterOn() && SeaSwell::Get().size > 0.0f);
}

// Lumenveil: Blizzard's sea drawn with our shaders, so that it can move. Lumenveil's own water passes then relight it,
// and get the swell here for its slope and the white water.
static void BeginLumenveil() {
    if (!SeaSwell::Wanted()) { SetInfo("off"); return; }
    StartCompile();
    const int32_t state = s_state.load();
    if (state == StateFailed) { SetInfo(s_threadInfo); return; }
    if (state != StateReady) { SetInfo("compiling (flat sea until done)"); return; }
    if (!EnsureShaders()) return;
    SetInfo("Lumenveil: the sea can move");
    SeaSwell::Update();
    const SeaSwell::State& sea = SeaSwell::Get();
    if (!SeaNeedsUs()) return;
    const float moves = SeaSwell::WaterOn() ? 1.0f : 0.0f;
    RenderWake(GxEffects::Get());
    LumenveilSea out = {};
    const bool wake = SeaSwell::ShipsOn() && s_wakeValid;
    const float swell[5][4] = {
        { sea.x, sea.y, moves, 1.0f / (SeaSwell::kFadeEnd - SeaSwell::kFadeStart) },
        { sea.phase[0], sea.phase[1], sea.phase[2], SeaSwell::kFadeStart },
        { sea.rollPhase, sea.roll, sea.alongPhase, static_cast<float>(OsGetAsyncTimeMs() % kTimeWrapMs) * 0.001f },
        { -s_wake.originX, -s_wake.originY, 1.0f / (ShipWake::kSize * ShipWake::kTexel), wake ? 1.0f : 0.0f },
        { sea.gridX, sea.gridY, 1.0f / SeaSwell::kSpacing, 0.0f },
    };
    memcpy(out.swell, swell, sizeof(swell));
    memcpy(out.nodes, sea.strength, sizeof(sea.strength));
    if (SeaSwell::ShipsOn()) FillHulls(&out.hulls[0][0]);
    out.wake = wake ? s_wakeTex : nullptr;
    Lumenveil::SetSea(out);
}

// Binds them for one draw of the sea. Any other water stays Blizzard's.
static bool BindLumenveil(Liquid::CMaterialSettings* settings, CGxShader* clientVertex, CGxShader* clientPixel, bool lake) {
    if (!settings || !SeaNeedsUs()) return false;
    bool interior = false;
    TypeFor(settings, &interior);
    if (interior || (s_lastPbr != 1250 && s_lastPbr != 1296)) return false;
    if (!lake) {
        SetSwell(true, 0.0f);
        g_theGxDevicePtr->RsSet(GxRs_VertexShader, s_shaders[Sh_VS]);
        g_theGxDevicePtr->RsSet(GxRs_PixelShader, s_shaders[Sh_PS335]);
        return true;
    }
    const bool shiny = clientPixel == Liquid::CMaterialWater::s_pixelShader;
    CGxShader* const* permutations = shiny ? Liquid::CMaterialWater::s_vertexShaders : Liquid::CMaterialWaterNoSpec::s_vertexShaders;
    int32_t lights = 0;
    while (lights < 3 && permutations[lights] != clientVertex) lights++;
    SetSwell(true, 0.0f, static_cast<float>(lights));
    const float look[4] = { 0.0f, 0.0f, 0.0f, shiny ? 1.0f : 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 45, look, 1);
    float hulls[SeaSwell::kHulls * 24] = {};
    if (SeaSwell::ShipsOn()) FillHulls(hulls);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 46, hulls, SeaSwell::kHulls * 6);
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, s_shaders[Sh_StockVS]);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, s_shaders[Sh_StockPS]);
    return true;
}

void HD::RegisterWaterCVars() {
    if (s_mode) return;
    SeaSwell::Register();         // seaSwell, shipSwell
    s_mode = OptionCVars::Register("hdWater", "HD: 1 = WoW Forever PBR water, 2 = our shaders with the 3.3.5 look (test), 0 = Blizzard water", "1");
    s_debug = CVar::Register("hdWaterDebug", "HD: 1 = water depth, 2 = scattering, 3 = reflections, 4 = foam, 5 = roughness, 6 = world depth, 7 = world under the water (test views)", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_body = CVar::Register("hdWaterBody", "HD: strength of the water's own colour, 1 = Forever", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_reflect = CVar::Register("hdWaterReflect", "HD: screen-space reflections of the world on the water, 1 = on (Forever), 0 = sky only", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_color = CVar::Register("hdWaterColor", "HD: water colour, 1 = the game's own colours (follow the hour, dark at night), 0 = Forever's scattering", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_depthFix = CVar::Register("hdWaterDepthFix", "HD: 1 = the water reads the ground's true depth (soft shores, beach foam), 0 = as before", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_beach = CVar::Register("hdBeachFoam", "HD: foam and water running up the sand on ocean beaches, 0 = off to 1 = full", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_shore = CVar::Register("hdWaterShore", "HD: yards over which the water fades in from the shore (ours: Forever fades over 0.5; steep banks need more)", 1, "2", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    HD::WaterWavesEnabled();      // registers hdWaterWaves, hdWaterWaveScale
    HD::WaterRipplesRegister();   // registers hdWaterRipples, hdWaterRippleStrength
    s_info = CVar::Register("hdWaterInfo", "HD: hdWater status (read only)", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

void HD::WaterBeginLiquidPass(bool cameraInLiquid) {
    s_passActive = false;
    s_drawsPbr = 0;
    s_drawsKept = 0;
    s_calls = 0;
    s_notModel3 = 0;
    memset(s_seen, 0, sizeof(s_seen));
    if (Visuals::Current() == Visuals::Lumenveil) {
        BeginLumenveil();
        return;
    }
    if (!s_mode || Mode() == 0 || Visuals::Current() != Visuals::AzerothRemastered) {
        SetInfo("off");
        return;
    }
    StartCompile();
    int32_t state = s_state.load();
    if (state == StateFailed) { SetInfo(s_threadInfo); return; }
    if (state != StateReady) { SetInfo("compiling (Blizzard water until done)"); return; }
    if (!EnsureShaders()) return;
    if (Mode() != 1) {
        char text[300];
        snprintf(text, sizeof(text), "2 = our shaders with the 3.3.5 look | %s", s_threadInfo);
        SetInfo(text);
        return;
    }
    LoadTypes();
    if (cameraInLiquid) { s_passNote = "camera under water: Blizzard water"; ShowPassInfo(); return; }

    GxEffects::Device* device = GxEffects::Get();
    if (!device) { SetInfo("needs the Vulkan device"); return; }
    uint32_t width = 0;
    uint32_t height = 0;
    float rows[4][4];
    // Aetheria: the captured projection is the engine's (depth -1..1); the depth buffer was drawn with the backend's
    // 0..1 one (CGxDeviceVulkan::XformSetProjection). Linearised with the first, every distance came out twice as far.
    HD::Camera camera = HD::CurrentCamera();
    if (!s_depthFix || s_depthFix->m_intValue != 0) {
        camera.projection[10] = (camera.projection[10] + 1.0f) * 0.5f;
        camera.projection[14] *= 0.5f;
    }
    if (!device->TargetSize(width, height) || !HD::ScreenRows(camera, width, height, rows)) {
        s_passNote = "no world camera or depth: Blizzard water";
        ShowPassInfo();
        return;
    }
    if (!EnsureTargets(device, width, height)) { SetInfo("ERROR: the water's targets could not be made"); return; }

    // The world image before the liquids, and its linear depth
    if (!device->CopyColor(s_targets.scene) || !device->CopyDepth(s_targets.depth)) {
        s_passNote = "could not copy the world: Blizzard water";
        ShowPassInfo();
        return;
    }
    const float constants[2][4] = {
        { rows[0][2], rows[0][3], 0.0f, 0.0f },
        { rows[3][0], rows[3][1], rows[3][2], kSkyDepth },
    };
    GxEffects::Pass pass;
    pass.target = s_targets.linear;
    pass.program = s_targets.depthProgram;
    pass.textures[0].texture = s_targets.depth;
    pass.constants = constants;
    pass.constantRows = 2;
    if (!device->Draw(pass)) {
        s_passNote = "linear depth pass failed: Blizzard water";
        ShowPassInfo();
        return;
    }
    s_invWidth = 1.0f / width;
    s_invHeight = 1.0f / height;
    HD::WaterRipplesRender(device);  // this frame's ripples around the camera (only for the FFT variant)
    RenderWake(device);              // Aetheria: the ships' wakes around the camera
    s_passNote = "Forever PBR water";
    s_passActive = true;
}

void HD::WaterEndLiquidPass() {
    if (s_passActive || (s_mode && Mode() == 1 && (s_drawsPbr || s_drawsKept || s_calls || s_seen[1] || s_seen[2] || s_seen[3] || s_seen[4] || s_seen[5]))) ShowPassInfo();
    s_passActive = false;
}

// The procedural water (lake and sea in the donor's data) and the 3.3.5 water material (lake = true: this client's lakes)
// share everything but the shader pair.
static bool BindWater(Liquid::CMaterialSettings* settings, CGxShader* clientVertex, CGxShader* clientPixel, bool lake) {
    s_drawBound = false;
    s_calls++;
    if (Visuals::Current() == Visuals::Lumenveil) return BindLumenveil(settings, clientVertex, clientPixel, lake);
    int32_t mode = s_mode ? Mode() : 0;
    if (mode == 0 || !settings || !s_shaders[Sh_VS] || Visuals::Current() != Visuals::AzerothRemastered) return false;
    // only over the shader model 3 code
    if (!clientPixel || !clientVertex || clientPixel->m_code.Count() < 4 || clientVertex->m_code.Count() < 4 ||
        *reinterpret_cast<const uint32_t*>(clientPixel->m_code.m_data) != 0xFFFF0300u ||
        *reinterpret_cast<const uint32_t*>(clientVertex->m_code.m_data) != 0xFFFE0300u) {
        s_notModel3++;
        return false;
    }

    if (mode != 1) {
        if (lake) return false;  // hdWater 2 has no copy of the lake material's shaders
        // hdWater 2: our vertex shader and our copy of the 3.3.5 pixel shader, the client's constants and states
        SetSwell(false, 0.0f);
        g_theGxDevicePtr->RsSet(GxRs_VertexShader, s_shaders[Sh_VS]);
        g_theGxDevicePtr->RsSet(GxRs_PixelShader, s_shaders[Sh_PS335]);
        return true;
    }
    if (!s_passActive) { s_drawsKept++; return false; }

    bool interior = false;
    const WaterType* type = TypeFor(settings, &interior);
    SetSwell(!interior && (s_lastPbr == 1250 || s_lastPbr == 1296), s_beach ? Clamp(s_beach->m_floatValue, 0.0f, 1.0f) : 0.0f);

    // The donor's c12..c37 block (the pixel shader's header lists them)
    float c[kConstCount * 4];
    memset(c, 0, sizeof(c));
    const C44Matrix& mv = Liquid::s_vsConstants.m_modelView;
    c[0] = mv.a0; c[1] = mv.a1; c[2] = mv.a2;      // model -> view rows (x, y, z axes in view space)
    c[4] = mv.b0; c[5] = mv.b1; c[6] = mv.b2;
    c[8] = mv.c0; c[9] = mv.c1; c[10] = mv.c2;
    // to the sun, view space (the client's c33 is the direction the light travels)
    const C4Vector& sun = Liquid::s_vsConstants.m_sunDir;
    float sl = sqrtf(sun.x * sun.x + sun.y * sun.y + sun.z * sun.z);
    if (sl < 1e-6f) sl = 1.0f;
    c[12] = -sun.x / sl; c[13] = -sun.y / sl; c[14] = -sun.z / sl;
    c[16] = s_invWidth; c[17] = s_invHeight; c[18] = interior ? 1.0f : 0.0f; c[19] = 1.0f;     // c16
    const C4Vector& fog = Liquid::s_vsConstants.m_fog;                                         // c17
    c[20] = fog.x; c[21] = fog.y; c[22] = fog.z;
    c[23] = static_cast<float>(OsGetAsyncTimeMs() % kTimeWrapMs) * 0.001f;
    memcpy(&c[24], type->rows, sizeof(type->rows));                                            // c18..c24
    // c25..c29: sky colours (linear): top, middle, low band, horizon, average (DayNight bands 2, 3, 5, 6)
    const DayNight::CurrentLight& bands = DayNight::g_dnInfo.m_bands;
    LinearColor(bands.m_skyColors[0], &c[52]);
    LinearColor(bands.m_skyColors[1], &c[56]);
    LinearColor(bands.m_skyColors[3], &c[60]);
    LinearColor(bands.m_skyColors[4], &c[64]);
    for (int32_t k = 0; k < 3; k++) c[68 + k] = (c[52 + k] + c[56 + k] * 2.0f + c[60 + k] + c[64 + k]) * 0.2f;
    c[55] = static_cast<float>(s_debug ? s_debug->m_intValue : 0);
    c[59] = s_body ? Clamp(s_body->m_floatValue, 0.0f, 5.0f) : 1.0f;
    c[63] = s_reflect ? Clamp(s_reflect->m_floatValue, 0.0f, 1.0f) : 1.0f;   // c27.w: screen-space reflections
    // c30: what lights interior water's scattering (Forever: 1; here the client's ambient + sun colour, linear)
    const C4Vector& amb = Liquid::s_psProcWaterConstants.m_sunAmbient;
    const C4Vector& dif = Liquid::s_psProcWaterConstants.m_sunDiffuse;
    c[72] = powf(Clamp(amb.x + dif.x, 0.0f, 4.0f), 2.2f);
    c[73] = powf(Clamp(amb.y + dif.y, 0.0f, 4.0f), 2.2f);
    c[74] = powf(Clamp(amb.z + dif.z, 0.0f, 4.0f), 2.2f);
    c[75] = s_color ? Clamp(s_color->m_floatValue, 0.0f, 1.0f) : 1.0f;      // c30.w: the game's water colour (hdWaterColor)
    // c31: view -> screen uv (ndc = a0 x / z + c0, b1 y / z + c1; uv y points down)
    const C44Matrix& proj = g_theGxDevicePtr->m_projNative;
    c[76] = 0.5f * proj.a0; c[77] = -0.5f * proj.b1; c[78] = 0.5f + 0.5f * proj.c0; c[79] = 0.5f - 0.5f * proj.c1;
    // c32, c33: the client's ambient and sun colours (c7, c8) made linear here instead of in the shader
    for (int32_t k = 0; k < 3; k++) {
        c[80 + k] = powf(Clamp((&amb.x)[k], 0.0f, 4.0f), 2.2f);
        c[84 + k] = powf(Clamp((&dif.x)[k], 0.0f, 4.0f), 2.2f);
    }
    // c35.z: 1 / the shore fade distance (hdWaterShore, yards)
    c[94] = 1.0f / Clamp(s_shore ? s_shore->m_floatValue : 2.0f, 0.1f, 20.0f);
    // c35.w: beach foam, ocean only
    c[95] = !interior && (s_lastPbr == 1250 || s_lastPbr == 1296) && s_beach ? Clamp(s_beach->m_floatValue, 0.0f, 1.0f) : 0.0f;
    // HD: FFT waves: this water type's cascades stepped to now (c34 their tiling, c35.xy the whitecap threshold and gain),
    // and the ripple texture (c36, c37; strength 0 when there are none)
    bool fft = HD::WaterWavesUpdate(GxEffects::Get(), s_lastPbr);
    if (fft) {
        HD::WaterWavesTiling(&c[88]);
        c[92] = kWhitecapThreshold;
        c[93] = kWhitecapGain;
        HD::WaterRipplesConstants(&c[96]);
    }
    // the lake shader's body colour: the game's own water colours, shallow and deep (the river pair, or the ocean pair)
    const DayNight::CurrentLight& water = DayNight::g_dnInfo.m_bands;
    const int32_t pair = s_lastPbr == 1250 ? 0 : 1;
    const CImVector& shallow = water.m_waterColors[pair * 2];
    const CImVector& deep = water.m_waterColors[pair * 2 + 1];
    const float lakeColours[8] = { shallow.r * (1.0f / 255.0f), shallow.g * (1.0f / 255.0f), shallow.b * (1.0f / 255.0f), 0.0f,
                            deep.r * (1.0f / 255.0f), deep.g * (1.0f / 255.0f), deep.b * (1.0f / 255.0f), 0.0f };
    // c16..c37 as they are; the model-view and sun rows (the donor's c12..c15) at c38..c41
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 16, c + 16, kConstCount - 4);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 38, c, 4);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 42, lakeColours, 2);  // c42, c43: the lake shader's colours
    // c44, c45: the rolling wave's crest, for its white water (nothing where the surface does not move)
    float roller[8] = {};
    if (!interior && (s_lastPbr == 1250 || s_lastPbr == 1296) && SeaSwell::WaterOn()) {
        const SeaSwell::State& sea = SeaSwell::Get();
        roller[1] = sea.rollPhase;
        roller[6] = sea.alongPhase;
    }
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 44, roller, 2);
    // c46..c93: the insides of the nearest eight ships, six rows each, where the sea is not drawn (a row of zeros: none)
    float hulls[SeaSwell::kHulls * 24] = {};
    if (!interior && (s_lastPbr == 1250 || s_lastPbr == 1296) && SeaSwell::ShipsOn()) {
        FillHulls(hulls);
    }
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 46, hulls, SeaSwell::kHulls * 6);
    // c94, c95: where the wake map lies (uv = world * c94.x + c94.zw), and whether there is one
    const bool wake = s_wakeValid && !interior && (s_lastPbr == 1250 || s_lastPbr == 1296) && SeaSwell::ShipsOn();
    const float wakeScale = 1.0f / (ShipWake::kSize * ShipWake::kTexel);
    const float wakeAt[8] = { wakeScale, wakeScale, -s_wake.originX * wakeScale, -s_wake.originY * wakeScale,
                              wake ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 94, wakeAt, 2);
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, s_shaders[lake ? Sh_LakeVS : Sh_VS]);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, s_shaders[lake ? (fft ? Sh_LakePSFft : Sh_LakePS) : (fft ? Sh_PSFft : Sh_PS)]);
    // the shader mixes the world behind the water itself and writes alpha 1: keep the target's alpha (glow);
    // write the water's depth, so what is drawn after sees the surface
    g_theGxDevicePtr->RsSet(GxRs_ColorWrite, 7);
    g_theGxDevicePtr->RsSet(GxRs_DepthWrite, 1);
    g_theGxDevicePtr->RsSet(GxRs_Texture6, static_cast<void*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_Texture7, static_cast<void*>(nullptr));
    GxEffects::SetDrawTexture(6, s_targets.linear, false, false);
    GxEffects::SetDrawTexture(7, s_targets.scene, false, false);
    g_theGxDevicePtr->RsSet(GxRs_Texture14, static_cast<void*>(nullptr));
    GxEffects::SetDrawTexture(14, wake ? s_wakeTex : nullptr, true, false, false);
    s_fftBound = fft;
    if (fft) {
        // s8..s11 the wave cascades (trilinear, repeating tiles), s12 the ripples (linear, clamped)
        for (int32_t i = 0; i < HD::WaterWaveCascades; i++) {
            g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture8 + i), static_cast<void*>(nullptr));
            GxEffects::SetDrawTexture(8 + i, HD::WaterWavesTexture(i), true, true, true);
        }
        g_theGxDevicePtr->RsSet(GxRs_Texture12, static_cast<void*>(nullptr));
        GxEffects::SetDrawTexture(12, HD::WaterRipplesTexture(), true, false, false);
    }
    s_drawBound = true;
    s_drawsPbr++;
    return true;
}

bool HD::WaterBindProcWater(Liquid::CMaterialSettings* settings, uint32_t lightCount) {
    if (lightCount > 3) lightCount = 3;
    return BindWater(settings, Liquid::CMaterialProcWater::s_vertexShaders[lightCount], Liquid::CMaterialProcWater::s_pixelShader, false);
}

bool HD::WaterBindLake(Liquid::CMaterialSettings* settings, CGxShader* clientVertex, CGxShader* clientPixel) {
    return BindWater(settings, clientVertex, clientPixel, true);
}

void HD::WaterAfterDraw() {
    if (!s_drawBound) return;
    s_drawBound = false;
    GxEffects::SetDrawTexture(6, nullptr);
    GxEffects::SetDrawTexture(7, nullptr);
    GxEffects::SetDrawTexture(14, nullptr);
    if (s_fftBound) {
        for (int32_t i = 8; i <= 12; i++) GxEffects::SetDrawTexture(i, nullptr);
    }
    s_fftBound = false;
}

void HD::WaterSeen(int32_t kind) {
    if (kind >= 1 && kind <= 5) s_seen[kind]++;
}
