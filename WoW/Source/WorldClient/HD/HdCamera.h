// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDCAMERA_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDCAMERA_H

#include <cstdint>

// Not in the original binary. The world's camera as the opaque models leave it, for the Azeroth Remastered passes
// that run after the world (the donor took it from its own backend's frame): D3D-style projection (row-major,
// _34 = 1, z 0..1), the engine's view matrix, and the viewport in target pixels.
namespace HD {

struct Camera {
    bool valid = false;
    float projection[16] = {};
    float view[16] = {};
    float x = 0, y = 0, width = 0, height = 0, minZ = 0, maxZ = 1;
};

// After the opaque models (beside Lumenveil::OpaqueDone); not with stock visuals. Lumenveil keeps its own; the fireflies
// use this one in both packs.
void CaptureCamera();
// The last capture. A frame whose world draws no models keeps the one before (the passes are skipped then).
const Camera& CurrentCamera();

// The rows the screen-space passes rebuild a pixel's view-space position with (the donor's HdGI/HdContactShadow c0..c3):
// 1/target size and the depth range's scale and offset, the projection's inverse in xy, the world viewport in target uv,
// and the projection's depth terms with the sky threshold. False for a projection that is not a forward-Z perspective.
bool ScreenRows(const Camera& camera, uint32_t width, uint32_t height, float rows[4][4]);

// The first six rows of the passes that look along each pixel's ray in world axes (Shaders/Storm.frag, Mist.frag): the
// viewport, the projection's inverse, the depth's terms with the seconds, and the view's rotation. The device maps the
// projection's -1..1 depth onto the viewport's range: depth = atInfinity + perInverseZ / z. False as ScreenRows.
bool RayRows(const Camera& camera, float seconds, float (*rows)[4]);

// A zone's own haze can be teal or blood red where the sky the packs draw is not: storms and mist are grey with a breath of it.
inline void Greyed(float (&colour)[3]) {
    const float grey = 0.30f * colour[0] + 0.59f * colour[1] + 0.11f * colour[2];
    for (float& part : colour) part = grey + 0.22f * (part - grey);
}

}  // namespace HD

#endif
