// SPDX-License-Identifier: GPL-3.0-or-later
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/Extension/ExtensionMgr.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/WorldClient/World.h"
#include "VideoShared.hpp"

#include <cmath>
#include <filesystem>
#include <vector>

namespace {
using namespace wxl_video_shared;

constexpr uint32_t kTextureWidth = 1024, kTextureHeight = 512;
static_assert((kTextureWidth & (kTextureWidth - 1)) == 0 && kTextureWidth >= kWidth);
static_assert((kTextureHeight & (kTextureHeight - 1)) == 0 && kTextureHeight >= kHeight);
const C2Vector kVideoUV[] = {
    { 0.5f / kTextureWidth, 0.5f / kTextureHeight },
    { 0.5f / kTextureWidth, (kHeight - 0.5f) / kTextureHeight },
    { (kWidth - 0.5f) / kTextureWidth, 0.5f / kTextureHeight },
    { (kWidth - 0.5f) / kTextureWidth, (kHeight - 0.5f) / kTextureHeight },
};

class Mapping {
public:
    ~Mapping() { Close(); }

    void* Open(const wchar_t* name, DWORD access, size_t bytes) {
        if (view_) return view_;
        HANDLE mapping = OpenFileMappingW(access, FALSE, MappingName(name, GetCurrentProcessId()).c_str());
        if (!mapping) return nullptr;
        view_ = MapViewOfFile(mapping, access, 0, 0, bytes);
        CloseHandle(mapping);
        return view_;
    }

    void Close() {
        if (view_) UnmapViewOfFile(view_);
        view_ = nullptr;
    }

private:
    void* view_ = nullptr;
};

Mapping s_uiMap, s_controlMap, s_framesMap, s_artMap, s_thumbMap;
HANDLE s_worker;
UiBridge* s_bridge;
ControlBlock* s_control;
UiSnapshot s_state;
const char* s_failure = "";
bool s_hasState, s_videoVisible;
struct ScreenSettings {
    float width = 8, distance = 10, height = 0.5f, rotation = 0, bias = -0.010f;
    float fullVolume = 6, silent = 60;
    int aspect = 0, fit = 0, frame = 0;
    bool visible = true, depth = true, outline = false, glow = false, spatial = true, pinned = false;
} s_screen;
int32_t s_map = -1, s_screenMap = -1;
C3Vector s_worldCenter(0, 0, 0);
float s_baseFacing = 0;
int s_masterVolume = 80, s_effectiveVolume = -1;
CTexture* s_screenMat = nullptr;
uint32_t s_ambient = 0xff101010u;
LONG s_frameSequence;
DWORD s_workerPid;
CTexture* s_texture;
std::vector<uint32_t> s_pixels, s_nextPixels;
// The playing track's cover, copied from the worker's art block.
CTexture* s_artTexture;
std::vector<uint32_t> s_artPixels;
LONG s_artSequence;
char s_artKey[sizeof(ArtBlock::key)];
uint32_t s_artColor;
// Browse-page thumbnails: the worker's cells laid out 8 across in one texture.
constexpr uint32_t kThumbColumns = 8, kThumbAtlasWidth = 1024, kThumbAtlasHeight = 2048;
static_assert(kThumbColumns * kThumbWidth == kThumbAtlasWidth &&
              (kThumbCells / kThumbColumns) * kThumbHeight <= kThumbAtlasHeight);
CTexture* s_thumbTexture;
std::vector<uint32_t> s_thumbPixels;
LONG s_thumbSequence[kThumbCells];
uint32_t s_thumbWidth[kThumbCells], s_thumbHeight[kThumbCells];
char s_thumbKey[kThumbCells][sizeof(ThumbCell::key)];

void CloseWorker() {
    s_bridge = nullptr;
    s_control = nullptr;
    s_uiMap.Close();
    s_controlMap.Close();
    s_framesMap.Close();
    if (s_worker) CloseHandle(s_worker);
    s_worker = nullptr;
    s_workerPid = 0;
    s_hasState = false;
    s_frameSequence = 0;
    s_effectiveVolume = -1;
    s_artMap.Close();
    s_artSequence = 0;
    s_artKey[0] = '\0';
    s_thumbMap.Close();
    std::fill(std::begin(s_thumbSequence), std::end(s_thumbSequence), 0);
}

bool StartWorker() {
    if (s_worker && WaitForSingleObject(s_worker, 0) == WAIT_TIMEOUT) return true;
    CloseWorker();
    std::wstring exe(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (!length || length >= exe.size()) {
        s_failure = "Could not find the game installation.";
        return false;
    }
    exe.resize(length);
    const auto directory = std::filesystem::path(exe).parent_path() / L"Plex";
    const auto worker = directory / L"wxl-video-host.exe";
    std::wstring command = L"\"" + worker.wstring() + L"\" --native-client --parent-pid " +
        std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(worker.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, directory.c_str(), &startup, &process)) {
        s_failure = "Could not start the bundled Plex worker. Check the Plex folder beside the game.";
        return false;
    }
    CloseHandle(process.hThread);
    s_worker = process.hProcess;
    s_workerPid = process.dwProcessId;
    s_failure = "";
    return true;
}

void VideoPixels(EGxTexCommand command, uint32_t, uint32_t, uint32_t, uint32_t,
                 void*, uint32_t& stride, const void*& texels) {
    if (command == GxTex_Latch) {
        stride = kTextureWidth * sizeof(uint32_t);
        texels = s_pixels.data();
    }
}

bool EnsureTexture() {
    if (!s_texture) {
        s_pixels.assign(kTextureWidth * kTextureHeight, 0xff000000);
        s_nextPixels.resize(kFrameBytes / sizeof(uint32_t));
        s_texture = TextureCreate(kTextureWidth, kTextureHeight, GxTex_Argb8888, GxTex_Argb8888,
            CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), nullptr, VideoPixels, "AzerothPlexVideo", 0);
        if (s_texture && !TextureGetGxTex(s_texture, 0, nullptr)) {
            HandleClose(reinterpret_cast<HOBJECT>(s_texture));
            s_texture = nullptr;
        }
    }
    return s_texture != nullptr;
}

void ArtTexels(EGxTexCommand command, uint32_t, uint32_t, uint32_t, uint32_t,
               void*, uint32_t& stride, const void*& texels) {
    if (command == GxTex_Latch) {
        stride = kArtSize * sizeof(uint32_t);
        texels = s_artPixels.data();
    }
}

bool EnsureArt() {
    if (!s_artTexture) {
        s_artPixels.assign(size_t(kArtSize) * kArtSize, 0xff000000);
        s_artTexture = TextureCreate(kArtSize, kArtSize, GxTex_Argb8888, GxTex_Argb8888,
            CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), nullptr, ArtTexels, "AzerothPlexArt", 0);
        if (s_artTexture && !TextureGetGxTex(s_artTexture, 0, nullptr)) {
            HandleClose(reinterpret_cast<HOBJECT>(s_artTexture));
            s_artTexture = nullptr;
        }
    }
    return s_artTexture != nullptr;
}

// Copies a new cover between two equal, even sequence reads (the worker holds it odd while writing).
void UpdateArt() {
    const auto* block = static_cast<const ArtBlock*>(s_artMap.Open(kArtMappingName, FILE_MAP_READ, sizeof(ArtBlock)));
    if (!block || block->magic != kArtMagic || block->version != kArtVersion || block->structBytes != sizeof(ArtBlock)) return;
    const LONG sequence = block->sequence;
    if (sequence <= 0 || (sequence & 1) || sequence == s_artSequence || !EnsureArt()) return;
    MemoryBarrier();
    char key[sizeof(block->key)];
    std::memcpy(key, block->key, sizeof(key));
    std::memcpy(s_artPixels.data(), block->pixels, sizeof(block->pixels));
    MemoryBarrier();
    if (block->sequence != sequence) return;
    uint64_t red = 0, green = 0, blue = 0;
    for (auto& pixel : s_artPixels) {
        pixel |= 0xff000000u;
        red += (pixel >> 16) & 0xff;
        green += (pixel >> 8) & 0xff;
        blue += pixel & 0xff;
    }
    const uint64_t count = s_artPixels.size();
    s_artColor = uint32_t(red / count) << 16 | uint32_t(green / count) << 8 | uint32_t(blue / count);
    key[sizeof(key) - 1] = '\0';
    std::memcpy(s_artKey, key, sizeof(key));
    s_artSequence = sequence;
    if (CGxTex* texture = TextureGetGxTex(s_artTexture, 0, nullptr))
        GxTexUpdate(texture, 0, 0, kArtSize, kArtSize, 1);
}

void ThumbTexels(EGxTexCommand command, uint32_t, uint32_t, uint32_t, uint32_t,
                 void*, uint32_t& stride, const void*& texels) {
    if (command == GxTex_Latch) {
        stride = kThumbAtlasWidth * sizeof(uint32_t);
        texels = s_thumbPixels.data();
    }
}

bool EnsureThumbs() {
    if (!s_thumbTexture) {
        s_thumbPixels.assign(size_t(kThumbAtlasWidth) * kThumbAtlasHeight, 0);
        s_thumbTexture = TextureCreate(kThumbAtlasWidth, kThumbAtlasHeight, GxTex_Argb8888, GxTex_Argb8888,
            CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), nullptr, ThumbTexels, "AzerothPlexThumbs", 0);
        if (s_thumbTexture && !TextureGetGxTex(s_thumbTexture, 0, nullptr)) {
            HandleClose(reinterpret_cast<HOBJECT>(s_thumbTexture));
            s_thumbTexture = nullptr;
        }
    }
    return s_thumbTexture != nullptr;
}

// Copies each cell the worker finished since last frame, then uploads only the rows that changed.
void UpdateThumbs() {
    const auto* atlas = static_cast<const ThumbAtlas*>(s_thumbMap.Open(kThumbMappingName, FILE_MAP_READ, sizeof(ThumbAtlas)));
    if (!atlas || atlas->magic != kThumbMagic || atlas->version != kThumbVersion || atlas->structBytes != sizeof(ThumbAtlas)) return;
    uint32_t top = kThumbAtlasHeight, bottom = 0;
    for (uint32_t index = 0; index < kThumbCells; ++index) {
        const ThumbCell& cell = atlas->cells[index];
        const LONG sequence = cell.sequence;
        if (sequence <= 0 || (sequence & 1) || sequence == s_thumbSequence[index]) continue;
        if (!EnsureThumbs()) return;
        MemoryBarrier();
        const uint32_t width = cell.width, height = cell.height;
        if (!width || !height || width > kThumbWidth || height > kThumbHeight) continue;
        char key[sizeof(cell.key)];
        std::memcpy(key, cell.key, sizeof(key));
        const uint32_t x = (index % kThumbColumns) * kThumbWidth, y = (index / kThumbColumns) * kThumbHeight;
        for (uint32_t row = 0; row < height; ++row) {
            const uint32_t* source = atlas->pixels[index] + size_t(row) * kThumbWidth;
            std::transform(source, source + width, s_thumbPixels.data() + size_t(y + row) * kThumbAtlasWidth + x,
                [](uint32_t pixel) { return pixel | 0xff000000u; });
        }
        MemoryBarrier();
        if (cell.sequence != sequence) continue; // rewritten mid-copy: picked up again next frame
        key[sizeof(key) - 1] = '\0';
        std::memcpy(s_thumbKey[index], key, sizeof(key));
        s_thumbWidth[index] = width;
        s_thumbHeight[index] = height;
        s_thumbSequence[index] = sequence;
        top = std::min(top, y);
        bottom = std::max(bottom, y + kThumbHeight);
    }
    if (top < bottom)
        if (CGxTex* texture = TextureGetGxTex(s_thumbTexture, 0, nullptr))
            GxTexUpdate(texture, 0, top, kThumbAtlasWidth, bottom, 1);
}

float SourceAspect() {
    const float aspect = s_state.videoAspectRatio;
    return std::isfinite(aspect) && aspect > 0.2f ? std::clamp(aspect, 0.5f, 4.0f) : 16.0f / 9.0f;
}

float ScreenAspect() {
    constexpr float ratios[] = { 0, 16.0f / 9.0f, 16.0f / 10.0f, 4.0f / 3.0f, 21.0f / 9.0f };
    return s_screen.aspect ? ratios[s_screen.aspect] : SourceAspect();
}

struct VideoFit {
    float width = 1, height = 1;
    C2Vector uv[4];
};

VideoFit LayoutVideo(float target, int mode) {
    constexpr float buffer = float(kWidth) / kHeight;
    const float source = SourceAspect();
    float u = std::min(1.0f, source / buffer);
    float v = std::min(1.0f, buffer / source);
    VideoFit result;
    if (mode == 0) {
        result.width = std::min(1.0f, source / target);
        result.height = std::min(1.0f, target / source);
    } else if (mode == 1 || mode == 3) {
        u *= std::min(1.0f, target / source);
        v *= std::min(1.0f, source / target);
    }
    const float left = kVideoUV[0].x + (kVideoUV[2].x - kVideoUV[0].x) * (1 - u) * 0.5f;
    const float right = kVideoUV[2].x - (left - kVideoUV[0].x);
    const float top = kVideoUV[0].y + (kVideoUV[1].y - kVideoUV[0].y) * (1 - v) * 0.5f;
    const float bottom = kVideoUV[1].y - (top - kVideoUV[0].y);
    result.uv[0] = {left, top};
    result.uv[1] = {left, bottom};
    result.uv[2] = {right, top};
    result.uv[3] = {right, bottom};
    return result;
}

bool DisplayPlaced() { return s_map >= 0 && s_screenMap == s_map && s_screen.visible; }

bool PlayingVideo() {
    return s_hasState && (s_state.worldWatching || s_state.partyLiveWatching ||
        (!s_state.playbackStopped && s_state.playingItem.ratingKey[0] &&
         std::strncmp(s_state.playingItem.type, "track", 32)));
}

void UpdateVideo() {
    if ((!s_videoVisible && !DisplayPlaced() && !s_screen.pinned && !s_state.worldWatching) ||
        !PlayingVideo() || !EnsureTexture()) return;
    auto* header = static_cast<const FrameHeader*>(s_framesMap.Open(kMappingName, FILE_MAP_READ, kMappingBytes));
    if (!header || header->magic != kMagic || header->version != kVersion ||
        header->headerBytes != sizeof(FrameHeader) || header->width != kWidth || header->height != kHeight ||
        header->stride != kStride || header->frameBytes != kFrameBytes ||
        static_cast<DWORD>(header->hostPid) != s_workerPid || !header->ready) return;

    const LONG sequence = header->sequence;
    MemoryBarrier();
    const LONG slot = header->activeIndex;
    if (sequence <= 0 || sequence == s_frameSequence || slot < 0 || slot > 1 ||
        header->slotSequence[slot] != sequence) return;
    MemoryBarrier();
    std::memcpy(s_nextPixels.data(), Pixels(header, slot), kFrameBytes);
    MemoryBarrier();
    if (header->slotSequence[slot] != sequence || header->sequence != sequence) return;
    for (uint32_t row = 0; row < kHeight; ++row) {
        const auto* source = s_nextPixels.data() + row * kWidth;
        std::transform(source, source + kWidth, s_pixels.data() + row * kTextureWidth,
            [](uint32_t pixel) { return pixel | 0xff000000u; });
    }
    s_frameSequence = sequence;
    if (s_screen.glow) {
        const uint32_t sample = s_nextPixels[(kHeight / 2) * kWidth + kWidth / 2];
        s_ambient = 0xff000000u | ((sample >> 2) & 0x003f3f3fu);
    }
    if (CGxTex* texture = TextureGetGxTex(s_texture, 0, nullptr))
        GxTexUpdate(texture, 0, 0, kWidth, kHeight, 1);
}

CImVector ScreenColor(uint32_t rgb) {
    return { static_cast<uint8_t>(rgb), static_cast<uint8_t>(rgb >> 8),
        static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 24) };
}

constexpr uint32_t kFrameColors[] = {
    0xff000000, 0xff43464c, 0xffbf8e35, 0xff5a95b5, 0xff98483a,
    0xffaa7350, 0xff6da8af, 0xff764c36, 0xff545d62,
};

void DrawScreenQuad(CGxDevice* device, CGxTex* texture, const C3Vector& center,
                    const C3Vector& right, float width, float height,
                    const C2Vector* uv, const CImVector* colors, uint32_t colorStride = 0) {
    const C3Vector side = right * (width * 0.5f);
    const C3Vector up(0, 0, height * 0.5f);
    const C3Vector vertices[] = { center - side + up, center - side - up,
                                  center + side + up, center + side - up };
    const C3Vector normal(0, 0, 1);
    const uint16_t indices[] = { 0, 1, 2, 3 };
    device->RsSet(GxRs_Texture0, texture);
    GxPrimLockVertexPtrs(4, vertices, sizeof(C3Vector), &normal, 0, colors, colorStride,
        nullptr, 0, uv, sizeof(C2Vector), nullptr, 0);
    GxDrawLockedElements(GxPrim_TriangleStrip, 4, indices);
    GxPrimUnlockVertexPtrs();
}

// Logs each change in why the world screen is (not) drawn, so a missing screen can be diagnosed from Extensions.log.
void TraceDraw(int reason, const C3Vector* center = nullptr, const C3Vector* eye = nullptr) {
    static int last = -1;
    if (reason == last) return;
    last = reason;
    static const char* names[] = { "drawing", "not placed", "pinned to viewport", "no world camera" };
    if (center && eye)
        sExtensionMgr->Log("AzerothPlex: screen %s at %.1f %.1f %.1f (camera %.1f %.1f %.1f, map %d, video %d)",
            names[reason], center->x, center->y, center->z, eye->x, eye->y, eye->z, s_map, s_frameSequence);
    else
        sExtensionMgr->Log("AzerothPlex: screen %s (map %d, screen map %d, visible %d, pinned %d)",
            names[reason], s_map, s_screenMap, int(s_screen.visible), int(s_screen.pinned));
}

class PlexRender : public RenderScript {
public:
    PlexRender() : RenderScript("AzerothPlexWorldScreen") {}

    // Drawn where the loot beam draws: the world's target and depth are still bound, so occlusion works.
    void OnWorldComposite() override {
        const bool nearby = s_state.worldWatching && s_state.worldVisible && s_state.worldMapId == s_map;
        if (!DisplayPlaced() && !nearby) return TraceDraw(1);
        if (s_screen.pinned) return TraceDraw(2);
        if (!CGWorldFrame::GetActiveCamera()) return TraceDraw(3);
        const C3Vector eye = CWorldScene::s_activeWorldView;
        if (!s_screenMat) s_screenMat = TextureCreateSolid(CImVector(255, 255, 255, 255));
        CGxTex* mat = TextureGetGxTex(s_screenMat, 0, nullptr);
        CGxTex* video = s_texture && s_frameSequence && PlayingVideo() ? TextureGetGxTex(s_texture, 0, nullptr) : nullptr;
        if (!mat) return;

        const float yaw = s_baseFacing + s_screen.rotation * 0.01745329252f;
        const C3Vector right = nearby ? C3Vector(s_state.worldRight[0], s_state.worldRight[1], 0)
                                     : C3Vector(std::sin(yaw), -std::cos(yaw), 0);
        const float width = nearby && std::isfinite(s_state.worldWidth) ?
            std::clamp(s_state.worldWidth, 2.0f, 30.0f) : s_screen.width;
        const float aspect = nearby && std::isfinite(s_state.worldAspect) ?
            std::clamp(s_state.worldAspect, 0.5f, 4.0f) : ScreenAspect();
        const float height = width / std::max(aspect, 0.5f);
        const C3Vector bottom = nearby ? C3Vector(s_state.worldCenter[0], s_state.worldCenter[1], s_state.worldCenter[2])
                                      : s_worldCenter + C3Vector(0, 0, s_screen.height);
        const C3Vector middle = bottom + C3Vector(0, 0, height * 0.5f);
        const float bias = nearby ? s_state.worldDepthOffset : s_screen.bias;
        const C3Vector center = middle + (middle - eye) * bias;
        TraceDraw(0, &center, &eye);
        const VideoFit fit = LayoutVideo(aspect, s_screen.fit);
        const CImVector white(255, 255, 255, 255);
        const C2Vector fullUV[] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};

        auto* device = g_theGxDevicePtr;
        device->RsPush();
        C44Matrix world, identity;
        world.Translate(-eye);
        device->XformPushAndSet(GxXform_World, world);
        device->XformPushAndSet(GxXform_Tex0, identity);
        // Every state is inherited from whatever the world drew last (LootBeam.cpp's recipe); any one left
        // wrong rejects the draw: a bound shader, a colour mask, the shadow pass's EQUAL depth compare.
        device->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
        device->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
        device->RsSet(GxRs_Texture1, static_cast<void*>(nullptr));
        GxRsSet(GxRs_ColorOp0, 0);     // modulate texture by vertex colour
        GxRsSet(GxRs_AlphaOp0, 0);
        GxRsSet(GxRs_ColorOp1, 3);     // GxTexOp_PassThru: stage 0 goes through untouched
        GxRsSet(GxRs_TexGen0, 0);
        GxRsSet(GxRs_TextureCoord0, 0);
        GxRsSet(GxRs_TextureShader0, 0);  // UVs as given: no texture matrix
        GxRsSet(GxRs_PolygonOffset, 0.0f);
        GxRsSet(GxRs_MatDiffuse, -1);
        GxRsSet(GxRs_Culling, 0);
        GxRsSet(GxRs_Fog, 0);
        GxRsSet(GxRs_Lighting, 0);
        GxRsSet(GxRs_ColorWrite, 15);
        GxRsSet(GxRs_ScissorTest, 0);
        GxRsSet(GxRs_DepthTest, int32_t(nearby ? s_state.worldDepthOcclusion != 0 : s_screen.depth));
        GxRsSet(GxRs_DepthFunc, 0);    // less or equal
        GxRsSet(GxRs_DepthWrite, 0);
        GxRsSet(GxRs_BlendingMode, 0);
        GxUpdateAlphaRef(GxRs_AlphaRef);
        if (s_screen.glow) {
            const auto glow = ScreenColor(s_ambient);
            DrawScreenQuad(device, mat, center, right, width * 1.12f, height * 1.18f, fullUV, &glow);
        }
        // Like the original surface: an idle screen still shows a bright card and frame, so a placement
        // can be seen (and told apart from a playback failure) before any video arrives.
        if (s_screen.outline || s_screen.frame || !video) {
            const float border = width * (s_screen.frame ? 0.022f : 0.010f);
            const auto color = ScreenColor(s_screen.outline || !s_screen.frame ? 0xffe5b45au : kFrameColors[s_screen.frame]);
            DrawScreenQuad(device, mat, center, right, width + 2 * border, height + 2 * border, fullUV, &color);
        }
        if (video) {
            const auto black = ScreenColor(0xff000000u);
            DrawScreenQuad(device, mat, center, right, width, height, fullUV, &black);
            DrawScreenQuad(device, video, center, right, width * fit.width, height * fit.height, fit.uv, &white);
        } else {
            const CImVector card[] = { ScreenColor(0xff2a1f4au), ScreenColor(0xff0d1424u),
                                       ScreenColor(0xff1b3a5cu), ScreenColor(0xff101826u) };
            DrawScreenQuad(device, mat, center, right, width, height, fullUV, card, sizeof(CImVector));
        }
        // Depth-only last: passes after this seam (foliage, temporal history) then treat the screen as a solid
        // surface instead of showing the scene behind it through the picture.
        const float border = width * (s_screen.frame ? 0.022f : 0.010f);
        GxRsSet(GxRs_ColorWrite, 0);
        GxRsSet(GxRs_DepthWrite, 1);
        DrawScreenQuad(device, mat, center, right, width + 2 * border, height + 2 * border, fullUV, &white);
        GxXformPop(GxXform_Tex0);
        GxXformPop(GxXform_World);
        device->RsPop();
    }
};

void UpdateVolume() {
    if (!s_control) return;
    int effective = s_masterVolume;
    const bool remote = s_state.worldWatching && s_state.worldVisible && s_state.worldMapId == s_map;
    const bool spatial = remote ? s_state.worldDistanceAudio != 0 : DisplayPlaced() && s_screen.spatial;
    if (spatial && !s_screen.pinned && PlayingVideo()) {
        if (const auto* player = ClntObjMgrGetActivePlayerObj()) {
            const C3Vector target = remote ? C3Vector(s_state.worldCenter[0], s_state.worldCenter[1], s_state.worldCenter[2]) : s_worldCenter;
            const auto delta = player->GetPosition() - target;
            const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
            const float silent = remote ? s_state.worldAudioRange : s_screen.silent;
            const float gain = 1.0f - std::clamp((distance - s_screen.fullVolume) /
                std::max(1.0f, silent - s_screen.fullVolume), 0.0f, 1.0f);
            effective = int(std::lround(effective * gain));
        }
    }
    if (effective == s_effectiveVolume) return;
    InterlockedExchange(&s_control->volumePercent, effective);
    InterlockedIncrement(&s_control->volumeSequence);
    s_effectiveVolume = effective;
}

void UpdateWorldPose() {
    if (!s_bridge) return;
    static ULONGLONG publishedAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - publishedAt < 250) return;
    publishedAt = now;
    WorldPose pose;
    pose.mapId = s_map;
    pose.guid = s_map >= 0 ? ClntObjMgrGetActivePlayer().m_guid : 0;
    const bool placed = DisplayPlaced();
    const float yaw = s_baseFacing + s_screen.rotation * 0.01745329252f;
    if (placed) {
        pose.center[0] = s_worldCenter.x;
        pose.center[1] = s_worldCenter.y;
        pose.center[2] = s_worldCenter.z + s_screen.height;
    }
    pose.right[0] = std::sin(yaw);
    pose.right[1] = -std::cos(yaw);
    pose.width = s_screen.width;
    pose.aspect = ScreenAspect();
    pose.visible = placed && !s_screen.pinned;
    pose.depthOcclusion = s_screen.depth;
    pose.depthOffset = s_screen.bias;
    pose.distanceAudio = s_screen.spatial;
    pose.audioRange = s_screen.silent;
    PublishWorldPose(s_bridge, pose);
}

// OnEnterWorld only fires per session; a transfer (SMSG_NEW_WORLD) changes the map without it.
class PlexMaps : public WorldScript {
public:
    PlexMaps() : WorldScript("AzerothPlexMaps") {}
    void OnMapLoaded(uint32_t map, const char*) override {
        s_map = static_cast<int32_t>(map);
        sExtensionMgr->Log("AzerothPlex: map %d loaded (screen map %d)", s_map, s_screenMap);
    }
    void OnMapUnload() override { s_map = -1; }
};

class PlexUpdate : public ClientScript {
public:
    PlexUpdate() : ClientScript("AzerothPlex") {}

    void OnUpdate(float) override {
        if (!s_worker) return;
        if (WaitForSingleObject(s_worker, 0) != WAIT_TIMEOUT) {
            DWORD code = 0;
            GetExitCodeProcess(s_worker, &code);
            CloseWorker();
            s_failure = code == 4 ? "The Plex worker could not initialize its media runtime."
                                  : "The Plex worker exited. Reopen the player to retry.";
            return;
        }
        auto* bridge = static_cast<UiBridge*>(s_uiMap.Open(kUiMappingName, FILE_MAP_ALL_ACCESS, sizeof(UiBridge)));
        if (bridge && bridge->magic == kUiMagic && bridge->version == kUiVersion &&
            bridge->structBytes == sizeof(UiBridge)) {
            s_bridge = bridge;
            static UiSnapshot snapshot;
            if (ReadUiSnapshot(bridge, snapshot)) {
                s_state = snapshot;
                s_hasState = true;
            }
        }
        auto* control = static_cast<ControlBlock*>(s_controlMap.Open(kControlMappingName, FILE_MAP_ALL_ACCESS, sizeof(ControlBlock)));
        if (control && control->magic == kControlMagic && control->version == kControlVersion &&
            control->structBytes == sizeof(ControlBlock)) s_control = control;
        UpdateVolume();
        UpdateWorldPose();
        UpdateVideo();
        UpdateArt();
        UpdateThumbs();
    }

    void OnEnterWorld(uint32_t map) override { s_map = static_cast<int32_t>(map); }
    void OnLeaveWorld() override { s_videoVisible = false; s_map = -1; }
    void OnClientDestroy() override {
        CloseWorker();
        if (s_texture) HandleClose(reinterpret_cast<HOBJECT>(s_texture));
        s_texture = nullptr;
        if (s_screenMat) HandleClose(reinterpret_cast<HOBJECT>(s_screenMat));
        s_screenMat = nullptr;
        if (s_artTexture) HandleClose(reinterpret_cast<HOBJECT>(s_artTexture));
        s_artTexture = nullptr;
        if (s_thumbTexture) HandleClose(reinterpret_cast<HOBJECT>(s_thumbTexture));
        s_thumbTexture = nullptr;
    }
};

int32_t Start(lua_State* L) {
    lua_pushboolean(L, StartWorker());
    return 1;
}

template<size_t N>
void Field(lua_State* L, const char* key, const char (&value)[N]) {
    lua_pushlstring(L, value, std::find(value, value + N, '\0') - value);
    lua_setfield(L, -2, key);
}

void Number(lua_State* L, const char* key, lua_Number value) {
    lua_pushnumber(L, value);
    lua_setfield(L, -2, key);
}

void Item(lua_State* L, const UiItemSnapshot& item) {
    lua_createtable(L, 0, 6);
    Field(L, "id", item.ratingKey);
    Field(L, "title", item.title);
    Field(L, "type", item.type);
    Field(L, "artist", item.grandparentTitle);
    Field(L, "parent", item.parentTitle);
    Number(L, "year", item.year);
    Number(L, "index", item.index);
    Number(L, "season", item.season);
    Number(L, "duration", item.durationMs);
    Number(L, "resume", item.viewOffsetMs);
    Number(L, "viewed", item.viewed);
}

int32_t State(lua_State* L) {
    if (!s_hasState) {
        lua_pushnil(L);
        lua_pushstring(L, s_worker ? "Starting Plex…" : s_failure);
        return 2;
    }

    lua_createtable(L, 0, 80);
    auto& state = s_state;
    Field(L, "error", state.error);
    Field(L, "status", state.status);
    Field(L, "heading", state.browseTitle);
    Field(L, "server", state.serverIdentifier);
    Field(L, "library", state.libraryKey);
    Field(L, "room", state.partyRoomCode);
    Field(L, "partyError", state.partyError);
    Number(L, "view", static_cast<LONG>(state.view));
    Number(L, "depth", state.browseDepth);
    Number(L, "root", state.browseRoot);
    Number(L, "category", state.browseType);
    Number(L, "aspect", state.videoAspectRatio);
    Number(L, "offset", state.pageOffset);
    Number(L, "size", state.pageSize);
    Number(L, "total", state.pageTotalSize);
    Number(L, "position", state.playbackPositionMs);
    Number(L, "duration", state.playbackDurationMs);
    Number(L, "paused", state.playbackPaused);
    Number(L, "stopped", state.playbackStopped);
    Number(L, "busy", state.browsing);
    Number(L, "queueIndex", state.musicQueueIndex + 1);
    Number(L, "volume", s_masterVolume);
    Number(L, "effectiveVolume", std::max(0, s_effectiveVolume));
    Number(L, "ambient", s_ambient & 0x00ffffffu);
    Number(L, "localPlaced", DisplayPlaced());
    Number(L, "worldWatching", state.worldWatching);
    Number(L, "worldPublishing", state.worldPublishing);
    Number(L, "worldCount", state.worldBroadcasterCount);
    Number(L, "worldAutoWatch", state.worldAutoWatch);
    Number(L, "partyRole", state.partyRole);
    Number(L, "liveWatching", state.partyLiveWatching);
    Number(L, "frame", s_frameSequence);
    Number(L, "nextEpisode", state.nextEpisodeAvailable);
    Number(L, "autoplay", state.autoplayRemainingMs);
    Number(L, "speed", state.playbackSpeedPermille);
    Number(L, "watchlistCount", state.watchlistCount);
    Number(L, "watchlistLoaded", state.watchlistLoaded);
    Field(L, "watchlistError", state.watchlistError);
    Number(L, "partyState", state.partyConnectionState);
    Number(L, "partyPermission", state.partyPermissionMode);
    Number(L, "partyQueueMode", state.partyQueueMode);
    Number(L, "partySyncAudio", state.partySyncAudio);
    Number(L, "partySyncSubtitles", state.partySyncSubtitles);
    Number(L, "partyDisconnect", state.partyDisconnectPolicy);
    Number(L, "publicRooms", state.partyPublicRoomsEnabled);
    Number(L, "readyCheck", state.partyReadyCheckActive);
    Number(L, "reconnects", state.partyReconnectCount);
    Number(L, "liveActive", state.partyLiveActive);
    Number(L, "liveBroadcasting", state.partyLiveBroadcasting);
    Number(L, "liveViewers", state.partyLiveViewerCount);
    Number(L, "liveFps", state.partyLiveFpsPermille / 1000.0);
    Number(L, "liveAudio", state.partyLiveAudioActive);
    Number(L, "rtt", lua_Number(state.partyRelayRttMs));
    Number(L, "drift", lua_Number(state.partyDriftMs));
    Field(L, "host", state.partyHostName);
    Field(L, "correction", state.partyCorrection);
    Field(L, "mediaMatch", state.partyMediaMatch);
    Field(L, "controlRequest", state.controlRequest);
    Number(L, "worldViewers", state.worldViewerCount);
    Field(L, "artKey", s_artKey);
    Number(L, "artColor", s_artColor);
    Number(L, "worldFps", state.worldFpsPermille / 1000.0);
    Field(L, "worldStatus", state.worldStatus);
    Field(L, "worldName", state.worldBroadcasterName);
    Item(L, state.nextEpisode);
    lua_setfield(L, -2, "next");
    Item(L, state.item);
    lua_setfield(L, -2, "item");
    Item(L, state.playingItem);
    lua_setfield(L, -2, "playing");

    const auto servers = std::min<size_t>(state.serverCount, kUiMaxServers);
    lua_createtable(L, int(servers), 0);
    for (size_t i = 0; i < servers; ++i) {
        lua_createtable(L, 0, 2);
        Field(L, "title", state.servers[i].name);
        Field(L, "id", state.servers[i].identifier);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "servers");

    const auto sections = std::min<size_t>(state.sectionCount, kUiMaxSections);
    lua_createtable(L, int(sections), 0);
    for (size_t i = 0; i < sections; ++i) {
        lua_createtable(L, 0, 3);
        Field(L, "title", state.sections[i].title);
        Field(L, "id", state.sections[i].key);
        Field(L, "type", state.sections[i].type);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "libraries");

    const auto items = std::min<size_t>(state.itemCount, kUiMaxItems);
    lua_createtable(L, int(items), 0);
    for (size_t i = 0; i < items; ++i) {
        Item(L, state.items[i]);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "items");

    const auto queue = std::min<size_t>(state.musicQueueCount, kMusicQueueLimit);
    lua_createtable(L, int(queue), 0);
    for (size_t i = 0; i < queue; ++i) {
        lua_createtable(L, 0, 2);
        Field(L, "title", state.musicQueue[i].title);
        Field(L, "artist", state.musicQueue[i].artist);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "queue");

    const auto streams = std::min<size_t>(state.streamCount, kUiMaxStreams);
    lua_createtable(L, int(streams), 0);
    for (size_t i = 0; i < streams; ++i) {
        lua_createtable(L, 0, 3);
        Field(L, "title", state.streams[i].title);
        Field(L, "language", state.streams[i].language);
        Number(L, "type", state.streams[i].streamType);
        Number(L, "id", state.streams[i].id);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "streams");

    const auto& layout = state.sharedCinema;
    if (layout.presetName[0]) {
        lua_createtable(L, 0, 16);
        Field(L, "name", layout.presetName);
        Number(L, "width", layout.width);
        Number(L, "height", layout.heightOffset);
        Number(L, "rotation", layout.rotationDegrees);
        Number(L, "pinned", layout.pinned);
        Number(L, "pinX", layout.pinnedX);
        Number(L, "pinY", layout.pinnedY);
        Number(L, "pinWidth", layout.pinnedWidth);
        Number(L, "depth", layout.depthOcclusion);
        Number(L, "bias", layout.depthOffset);
        Number(L, "spatial", layout.distanceAudio);
        Number(L, "silent", layout.audioRange);
        Number(L, "aspect", layout.aspectRatioMode);
        Number(L, "fit", layout.fitMode);
        Number(L, "frameStyle", layout.frameStyle);
        Number(L, "glow", layout.ambientLighting);
        lua_setfield(L, -2, "sharedScreen");
    }

    const auto broadcasters = std::min<size_t>(state.worldBroadcasterCount, kUiMaxWorldBroadcasters);
    lua_createtable(L, int(broadcasters), 0);
    for (size_t i = 0; i < broadcasters; ++i) {
        lua_createtable(L, 0, 2);
        Field(L, "name", state.worldBroadcasters[i].name);
        Number(L, "viewers", state.worldBroadcasters[i].viewers);
        Number(L, "distance", state.worldBroadcasters[i].distance);
        Number(L, "watching", state.worldBroadcasters[i].watching);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "broadcasters");

    const auto markers = std::min<size_t>(state.markerCount, kUiMaxMarkers);
    lua_createtable(L, int(markers), 0);
    for (size_t i = 0; i < markers; ++i) {
        lua_createtable(L, 0, 3);
        Field(L, "type", state.markers[i].type);
        Number(L, "start", state.markers[i].startMs);
        Number(L, "stop", state.markers[i].endMs);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "markers");

    const auto members = std::min<size_t>(state.partyMemberCount, kUiMaxPartyMembers);
    lua_createtable(L, int(members), 0);
    for (size_t i = 0; i < members; ++i) {
        lua_createtable(L, 0, 4);
        Field(L, "name", state.partyMembers[i].name);
        Number(L, "role", state.partyMembers[i].role);
        Number(L, "connected", state.partyMembers[i].connected);
        Number(L, "ready", state.partyMembers[i].ready);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "members");

    const auto partyQueue = std::min<size_t>(state.partyQueueCount, kUiMaxPartyQueue);
    lua_createtable(L, int(partyQueue), 0);
    for (size_t i = 0; i < partyQueue; ++i) {
        lua_createtable(L, 0, 3);
        Field(L, "title", state.partyQueue[i].title);
        Field(L, "type", state.partyQueue[i].type);
        Number(L, "resolved", state.partyQueue[i].resolved);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "partyQueue");

    const auto rooms = std::min<size_t>(state.publicRoomCount, kUiMaxPublicRooms);
    lua_createtable(L, int(rooms), 0);
    for (size_t i = 0; i < rooms; ++i) {
        lua_createtable(L, 0, 4);
        Field(L, "code", state.publicRooms[i].code);
        Field(L, "title", state.publicRooms[i].title);
        Field(L, "host", state.publicRooms[i].hostName);
        Number(L, "members", state.publicRooms[i].memberCount);
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setfield(L, -2, "rooms");
    return 1;
}

BOOL CALLBACK CloseWorkerWindow(HWND window, LPARAM) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != s_workerPid) return TRUE;
    wchar_t name[32]{};
    if (GetClassNameW(window, name, static_cast<int>(std::size(name))) &&
        std::wcscmp(name, L"WXLNativePlexHost") == 0) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        return FALSE;
    }
    return TRUE;
}

int32_t Action(lua_State* L) {
    struct Entry { const char* name; UiCommand command; };
    static constexpr Entry commands[] = {
        {"login", UiCommand::StartLogin}, {"logout", UiCommand::SignOut},
        {"server", UiCommand::SelectServer}, {"library", UiCommand::SelectSection},
        {"item", UiCommand::SelectItem}, {"search", UiCommand::Search},
        {"category", UiCommand::BrowseLibrary}, {"shareScreen", UiCommand::ShareCinemaSettings},
        {"play", UiCommand::Play}, {"playItem", UiCommand::PlaySelected},
        {"pause", UiCommand::Pause}, {"stop", UiCommand::Stop},
        {"seek", UiCommand::Seek}, {"view", UiCommand::SetView}, {"parent", UiCommand::BrowseParent},
        {"nextPage", UiCommand::NextPage}, {"prevPage", UiCommand::PreviousPage},
        {"watchlist", UiCommand::OpenWatchlist}, {"home", UiCommand::OpenHomeSection},
        {"musicPlay", UiCommand::MusicPlay}, {"enqueue", UiCommand::MusicEnqueue},
        {"next", UiCommand::MusicNext}, {"prev", UiCommand::MusicPrevious},
        {"queuePlay", UiCommand::MusicQueuePlay}, {"remove", UiCommand::MusicRemove},
        {"audio", UiCommand::SelectAudio}, {"subtitle", UiCommand::SelectSubtitle},
        {"create", UiCommand::CreateParty}, {"join", UiCommand::JoinParty}, {"leave", UiCommand::LeaveParty},
        {"worldStart", UiCommand::WorldBroadcastStart}, {"worldStop", UiCommand::WorldBroadcastStop},
        {"worldAuto", UiCommand::WorldSetAutoWatch}, {"worldWatch", UiCommand::WorldWatchBroadcaster},
        {"worldNearest", UiCommand::WorldWatchNearest}, {"worldUnwatch", UiCommand::WorldStopWatching},
        {"episode", UiCommand::PlayNextEpisode}, {"back", UiCommand::NavigateBack},
        {"speed", UiCommand::SetPlaybackSpeed}, {"skip", UiCommand::SkipMarker},
        {"cancelAutoplay", UiCommand::CancelAutoplay}, {"createPublic", UiCommand::CreatePublicParty},
        {"refreshRooms", UiCommand::RefreshPublicRooms}, {"joinPublic", UiCommand::JoinPublicRoom},
        {"permission", UiCommand::SetPartyPermissionMode}, {"queueMode", UiCommand::SetPartyQueueMode},
        {"syncAudio", UiCommand::SetPartySyncAudio}, {"syncSubtitles", UiCommand::SetPartySyncSubtitles},
        {"readyCheck", UiCommand::StartReadyCheck}, {"ready", UiCommand::SetReadyState},
        {"partyAdd", UiCommand::AddCurrentToQueue}, {"partyRemove", UiCommand::RemoveQueueItem},
        {"partyMove", UiCommand::MoveQueueItem}, {"partyPlay", UiCommand::PlayQueueItem},
        {"control", UiCommand::RespondControlRequest}, {"disconnect", UiCommand::SetDisconnectPolicy},
        {"goLive", UiCommand::GoLive}, {"stopLive", UiCommand::StopLive},
        {"watchLive", UiCommand::WatchLive}, {"stopWatchLive", UiCommand::StopWatchingLive},
    };

    const char* name = lua_tostring(L, 1);
    bool sent = false;
    if (name && std::strcmp(name, "closeWorker") == 0 && s_worker) {
        sent = !EnumWindows(CloseWorkerWindow, 0);
    } else if (name && std::strcmp(name, "volume") == 0 && s_control) {
        const double value = lua_tonumber(L, 3);
        if (value >= 0 && value <= 100) {
            s_masterVolume = static_cast<int>(value);
            UpdateVolume();
            sent = true;
        }
    } else if (name && s_bridge && s_hasState && s_bridge->commandSequence == s_bridge->acknowledgedCommand) {
        const auto* entry = std::find_if(std::begin(commands), std::end(commands),
            [name](const Entry& item) { return std::strcmp(name, item.name) == 0; });
        const double index = lua_tonumber(L, 2);
        const double value = lua_tonumber(L, 3);
        if (entry != std::end(commands) && index >= 0 && index <= 2147483647 &&
            value >= 0 && value <= 2147483647) {
            UiCommandPacket packet{};
            packet.command = static_cast<LONG>(entry->command);
            packet.index = static_cast<LONG>(index) - 1;
            packet.value = static_cast<LONG>(value);
            size_t length = 0;
            if (const char* text = lua_tolstring(L, 4, &length))
                std::memcpy(packet.text, text, std::min(length, sizeof(packet.text) - 1));
            s_bridge->command = packet;
            const LONG previous = s_bridge->commandSequence;
            InterlockedExchange(&s_bridge->commandSequence, previous == LONG_MAX ? 1 : previous + 1);
            sent = true;
        }
    }
    lua_pushboolean(L, sent);
    return 1;
}

int32_t Video(lua_State* L) {
    auto* region = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));
    const bool ready = region && EnsureTexture();
    const double aspect = lua_tonumber(L, 2);
    const double fitMode = lua_tonumber(L, 3);
    const auto layout = LayoutVideo(aspect >= 0.5 && aspect <= 4 ? float(aspect) : 16.0f / 9.0f,
        fitMode >= 0 && fitMode <= 3 ? int(fitMode) : 0);
    if (ready) {
        region->SetTexCoord(layout.uv);
        region->SetTexture(s_texture);
        s_videoVisible = true;
    }
    lua_pushboolean(L, ready);
    lua_pushnumber(L, layout.width);
    lua_pushnumber(L, layout.height);
    return 3;
}

double Option(lua_State* L, const char* key, double fallback, double low, double high) {
    lua_getfield(L, 2, key);
    const double value = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : fallback;
    lua_pop(L, 1);
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

int32_t Screen(lua_State* L) {
    const char* command = lua_tostring(L, 1);
    if (!command) return 0;
    if (!std::strcmp(command, "settings") && lua_istable(L, 2)) {
        s_screen.width = float(Option(L, "width", 8, 2, 30));
        s_screen.distance = float(Option(L, "distance", 10, 4, 30));
        s_screen.height = float(Option(L, "height", 0.5, -3, 10));
        s_screen.rotation = float(Option(L, "rotation", 0, -180, 180));
        s_screen.bias = float(Option(L, "bias", -0.010, -0.030, 0.005));
        s_screen.fullVolume = float(Option(L, "fullVolume", 6, 1, 30));
        s_screen.silent = float(Option(L, "silent", 60, s_screen.fullVolume + 1, 120));
        s_screen.aspect = int(Option(L, "aspect", 0, 0, 4));
        s_screen.fit = int(Option(L, "fit", 0, 0, 3));
        s_screen.frame = int(Option(L, "frameStyle", 0, 0, 8));
        s_screen.visible = Option(L, "visible", 1, 0, 1) != 0;
        s_screen.depth = Option(L, "depth", 1, 0, 1) != 0;
        s_screen.outline = Option(L, "outline", 0, 0, 1) != 0;
        s_screen.glow = Option(L, "glow", 0, 0, 1) != 0;
        s_screen.spatial = Option(L, "spatial", 1, 0, 1) != 0;
        s_screen.pinned = Option(L, "pinned", 0, 0, 1) != 0;
    } else if (!std::strcmp(command, "restore") && lua_istable(L, 2)) {
        s_screenMap = int32_t(Option(L, "map", -1, -1, 0x7fffffff));
        s_worldCenter = C3Vector(float(Option(L, "x", 0, -50000, 50000)),
            float(Option(L, "y", 0, -50000, 50000)), float(Option(L, "z", 0, -50000, 50000)));
        s_baseFacing = float(Option(L, "facing", 0, -7, 7));
    } else if (!std::strcmp(command, "place")) {
        const auto* player = ClntObjMgrGetActivePlayerObj();
        if (!player || s_map < 0) {
            sExtensionMgr->Log("AzerothPlex: place refused (player %d, map %d)", player != nullptr, s_map);
            return 0;
        }
        s_baseFacing = player->GetFacing();
        const C3Vector forward(std::cos(s_baseFacing), std::sin(s_baseFacing), 0);
        s_worldCenter = player->GetPosition() + forward * s_screen.distance;
        s_screenMap = s_map;
        sExtensionMgr->Log("AzerothPlex: placed screen on map %d at %.1f %.1f %.1f facing %.2f (width %.1f, visible %d)",
            s_map, s_worldCenter.x, s_worldCenter.y, s_worldCenter.z, s_baseFacing, s_screen.width, int(s_screen.visible));
    } else if (!std::strcmp(command, "move") && s_screenMap == s_map && s_map >= 0) {
        const double lateral = lua_tonumber(L, 2), forward = lua_tonumber(L, 3), up = lua_tonumber(L, 4);
        if (std::abs(lateral) > 10 || std::abs(forward) > 10 || std::abs(up) > 10 ||
            !std::isfinite(lateral) || !std::isfinite(forward) || !std::isfinite(up)) return 0;
        const float yaw = s_baseFacing + s_screen.rotation * 0.01745329252f;
        s_worldCenter = s_worldCenter + C3Vector(std::sin(yaw), -std::cos(yaw), 0) * float(lateral) +
            C3Vector(std::cos(yaw), std::sin(yaw), 0) * float(forward) + C3Vector(0, 0, float(up));
    }
    lua_createtable(L, 0, 6);
    Number(L, "map", s_screenMap);
    Number(L, "x", s_worldCenter.x);
    Number(L, "y", s_worldCenter.y);
    Number(L, "z", s_worldCenter.z);
    Number(L, "facing", s_baseFacing);
    Number(L, "placed", s_screenMap >= 0 && s_screenMap == s_map);
    return 1;
}

// AzerothPlex_Art(texture): shows the current cover on a texture region; false until one has arrived.
int32_t Art(lua_State* L) {
    auto* region = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));
    const bool ready = region && s_artSequence && s_artTexture;
    if (ready) {
        const C2Vector uv[] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } };
        region->SetTexCoord(uv);
        region->SetTexture(s_artTexture);
    }
    lua_pushboolean(L, ready);
    return 1;
}

// AzerothPlex_Thumb(texture, index, key): shows item `index`'s thumbnail when that cell holds `key`
// (the item's ratingKey). Returns true and the image's width and height, or false.
int32_t Thumb(lua_State* L) {
    auto* region = static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()));
    const double position = lua_tonumber(L, 2);
    const char* key = lua_tostring(L, 3);
    const uint32_t index = position >= 1 && position <= kThumbCells ? uint32_t(position) - 1 : kThumbCells;
    if (!region || !key || !s_thumbTexture || index >= kThumbCells || !s_thumbSequence[index] ||
        std::strncmp(s_thumbKey[index], key, sizeof(s_thumbKey[index]))) {
        lua_pushboolean(L, false);
        return 1;
    }
    const float x = float((index % kThumbColumns) * kThumbWidth), y = float((index / kThumbColumns) * kThumbHeight);
    const float u0 = (x + 0.5f) / kThumbAtlasWidth, u1 = (x + s_thumbWidth[index] - 0.5f) / kThumbAtlasWidth;
    const float v0 = (y + 0.5f) / kThumbAtlasHeight, v1 = (y + s_thumbHeight[index] - 0.5f) / kThumbAtlasHeight;
    const C2Vector uv[] = { { u0, v0 }, { u0, v1 }, { u1, v0 }, { u1, v1 } };
    region->SetTexCoord(uv);
    region->SetTexture(s_thumbTexture);
    lua_pushboolean(L, true);
    lua_pushnumber(L, s_thumbWidth[index]);
    lua_pushnumber(L, s_thumbHeight[index]);
    return 3;
}

int32_t HideVideo(lua_State*) {
    s_videoVisible = false;
    return 0;
}
}

void AddAzerothPlexExtension() {
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Start", Start, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_State", State, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Action", Action, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Video", Video, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_HideVideo", HideVideo, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Art", Art, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Thumb", Thumb, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("AzerothPlex_Screen", Screen, FRAMESCRIPT_CONTEXTS_GAME);
    new PlexUpdate();
    new PlexMaps();
    new PlexRender();
}
