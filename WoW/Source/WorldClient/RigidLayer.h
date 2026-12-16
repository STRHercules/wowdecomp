#pragma once
#include "Engine/Source/Gx/RigidDepth.h"

namespace RigidDepth {
inline GxEffects::Texture *source = nullptr, *tiles = nullptr;
inline GxEffects::Program* reduce = nullptr;
inline GxEffects::Readback* readback = nullptr;
inline GroundDepth::SceneBounds scene;
inline bool failed = false;
inline unsigned emptyLayers = 0, cooldown = 0;
inline bool attempted = false;

inline void Reset() {
    Start(false);
    cooldown = emptyLayers = savedInLayer = 0;
    attempted = false;
    auto* d = GxEffects::Get();
    if (d) {
        if (readback) d->CancelRead(readback);
        d->Destroy(tiles);
        d->Destroy(source);
    }
    readback = nullptr;
    source = tiles = nullptr;
    scene.Clear(d);
    objects.clear();
}

// Called only after a successful layer save or restore. Never block waiting
// for a result. An older pending transfer retains its storage until retired.
inline void Layer(bool restore) {
    using namespace GxEffects;
    auto* d = Get();
    if (!d || failed) return;
    if (readback) {
        if (!d->PollRead(readback,bits.data())) return;
        readback = nullptr;
    }
    uint32_t w=0,h=0;
    if (!d->TargetSize(w,h) || !w || !h) return;
    if (restore) {
        intact = ready = submitted == layer && !objects.empty() && w == view.width && h == view.height;
        return;
    }
    // Stop paying for a depth copy when repeated captures save no work.
    // Periodically retry so a different view can benefit.
    if (attempted) {
        emptyLayers = savedInLayer ? 0 : emptyLayers+1;
        attempted = false;
        if (emptyLayers >= 3) { cooldown = 24; emptyLayers = 0; }
    }
    if (cooldown) { --cooldown; return; }
    savedInLayer = 0;
    attempted = true;
    if (!reduce) {
        static constexpr uint32_t code[] = {
#include "GroundDepth.inc"
        };
        if (!d->CanStore(Format::R32F) || !(reduce = d->CreateProgram(code,sizeof code,"Rigid layer depth"))) {
            failed = true;
            return;
        }
    }
    const auto cols=(w+7)/8, rows=(h+7)/8;
    if (!source || w!=view.width || h!=view.height) {
        d->Destroy(source);
        d->Destroy(tiles);
        source = d->CreateTexture(w,h,Format::Depth,false);
        tiles = d->CreateStorage(cols,rows,Format::R32F);
        if (!source || !tiles) { failed = true; return; }
    }
    view = {};
    view.width=w;
    view.height=h;
    Compute cmd;
    cmd.program=reduce;
    cmd.textures[0].texture=source;
    cmd.images[0]=tiles;
    cmd.groupsX=(cols+7)/8;
    cmd.groupsY=(rows+7)/8;
    if (!d->CopyDepth(source) || !d->Dispatch(cmd)) return;
    objects.clear();
    intact = gathering = true;
}

inline void EndOpaque() {
    const bool send = intact && gathering && !objects.empty();
    Invalidate();
    if (!send) return;
    auto* d = GxEffects::Get();
    if (!scene.Dispatch(d,tiles,view,{},objects)) { failed=true; return; }
    const auto rows=(scene.count+scene.width-1)/scene.width;
    bits.resize(rows*scene.maskWidth);
    readback=d->BeginRead(scene.mask,0,0,scene.maskWidth,rows);
    if (!readback) { failed=true; return; }
    submitted=layer;
    ++captures;
}
}
