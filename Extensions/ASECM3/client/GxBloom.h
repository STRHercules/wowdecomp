#pragma once
#include <cstdint>
#include <vector>
class CGxShader;
class CGxTex;
namespace ASECM3::Client {
// HDR bloom for M3 world draws (Vulkan only). The world target is 8-bit, so light above 1 is lost when an M3 surface
// draws. GxSurface records each world draw with an emissive layer; at the world composite the records are replayed
// with the surface shader's bloom flag into the cleared world target (depth-tested against the finished world), that
// light is copied out and the world restored, then it is blurred at half and quarter size and added back.
struct BloomDraw{
    CGxShader *vertex=nullptr,*pixel=nullptr;
    CGxTex* textures[13]={};
    std::vector<uint8_t> vertices; // GxSurface's 76-byte vertices, as drawn
    std::vector<uint16_t> indices;
    uint32_t vertexCount=0,culling=0;
    float vertexConstants[16]={};
    std::vector<float> pixelConstants; // from c16, the surface's rows
};
bool BloomWanted(); // the m3Bloom cvar is on and the backend has GxEffects
void BloomRecord(BloomDraw&& draw);
void BloomComposite(); // RenderScript::OnWorldComposite
void BloomReset();     // a new frame or map: drop records whose textures may go away
}
