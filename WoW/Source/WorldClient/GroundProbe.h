#pragma once
#include "GroundVisibility.h"
#include "Engine/Source/Gx/GxEffects.h"
#include <vector>

// Diagnostics only. Match a depth snapshot with its own candidate list,
// never with a later camera. A pending read never stalls a frame.
namespace GroundDepth {
inline bool collecting = false, disabled = false;
inline unsigned samples = 0, hidden = 0, candidates = 0, tick = 0;
inline std::vector<Sphere> props;
inline std::vector<float> tiles;
inline View view{};
inline Eye origin{};
inline SceneBounds scene;
inline std::vector<float> results;
inline GxEffects::Readback* auditRead = nullptr;
inline bool audit = false;
inline unsigned audited = 0, unsafeCount = 0, sequence = 0;
inline GxEffects::Texture *depth = nullptr, *grid = nullptr;
inline GxEffects::Program* program = nullptr;
inline GxEffects::Readback* pending = nullptr;
inline void Reset() {
    if (auto* device = GxEffects::Get()) {
        if (pending) device->CancelRead(pending);
        if (auditRead) device->CancelRead(auditRead);
        device->Destroy(depth);
        device->Destroy(grid);
    }
    scene.Clear(GxEffects::Get());
    pending = auditRead = nullptr;
    sequence = 0;
    grid = depth = nullptr;
    collecting = false;
    props.clear();
}
inline void Begin(bool eligible) {
    collecting = false;
    if (disabled) return;
    if (pending || auditRead) {
        auto* device = GxEffects::Get();
        if (!device) return;
        if (pending) {
            if (!device->PollRead(pending, results.data())) return;
            pending = nullptr;
        }
        if (auditRead) {
            if (!device->PollRead(auditRead, tiles.data())) return;
            auditRead = nullptr;
        }
        ++samples;
        candidates += static_cast<unsigned>(props.size());
        for (size_t i = 0; i < props.size(); ++i) {
            if (!SceneBounds::Hidden(results.data(), i)) continue;
            ++hidden;
            if (audit) {
                ++audited;
                auto p = props[i];
                p.x -= origin.x;
                p.y -= origin.y;
                p.z -= origin.z;
                if (!view.Hidden(p, tiles.data())) ++unsafeCount;
            }
        }
        if (unsafeCount) { disabled = true; return; }
    }
    if (eligible && ++tick % 60 == 0) {
        props.clear();
        collecting = true;
    }
}
inline void Capture(View next, Eye eye) {
    if (!collecting) return;
    collecting = false;
    if (pending || auditRead || disabled || props.empty() || props.size() > SceneBounds::maxCount) return;
    using namespace GxEffects;
    auto* d = Get();
    if (!d || !d->TargetSize(next.width, next.height) || !next.width || !next.height) return;
    if (!program) {
        static constexpr uint32_t code[] = {
#include "GroundDepth.inc"
        };
        if (!d->CanStore(Format::R32F)) { disabled = true; return; }
        program = d->CreateProgram(code, sizeof code, "Terrain depth survey");
        if (!program) { disabled = true; return; }
    }
    const auto cols = (next.width+7)/8, rows = (next.height+7)/8;
    if (!grid || next.width != view.width || next.height != view.height) {
        d->Destroy(depth);
        d->Destroy(grid);
        depth = d->CreateTexture(next.width, next.height, Format::Depth, false);
        grid = d->CreateStorage(cols, rows, Format::R32F);
        if (!depth || !grid) { disabled = true; return; }
        tiles.resize(size_t(cols)*rows);
    }
    view = next;
    Compute cmd;
    cmd.program = program;
    cmd.textures[0].texture = depth;
    cmd.images[0] = grid;
    cmd.groupsX = (cols+7)/8;
    cmd.groupsY = (rows+7)/8;
    if (!d->CopyDepth(depth) || !d->Dispatch(cmd)) { disabled = true; return; }
    if (!scene.Dispatch(d, grid, next, eye, props)) { disabled = true; return; }
    origin = eye;
    const auto rowsUsed = (scene.count + SceneBounds::width - 1) / SceneBounds::width;
    results.resize(rowsUsed * SceneBounds::maskWidth);
    pending = d->BeginRead(scene.mask,0,0,SceneBounds::maskWidth,rowsUsed);
    if (!pending) { disabled = true; return; }
    // Compare the first capture and every sixteenth thereafter. Both
    // transfers belong to this immutable snapshot until Begin retires it.
    audit = (sequence++ % 16) == 0;
    if (audit) {
        auditRead = d->BeginRead(grid,0,0,cols,rows);
        if (!auditRead) {
            d->CancelRead(pending);
            pending = nullptr;
            disabled = true;
        }
    }
}
}
