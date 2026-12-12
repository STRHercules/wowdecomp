#include "GxBloom.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/GxEffects.h"
#include <algorithm>
#include <cstring>
namespace ASECM3::Client {
namespace {
#include "BloomShaders.generated.inc"
// The surface shader's rows: c16 up, c109 (row 93 from c16) .w is its bloom flag.
constexpr unsigned PixelBase=16,FlagIndex=93*4+3,MaxBloomVertices=1u<<20;
CVar* s_strength=nullptr;
std::vector<BloomDraw> s_draws;
size_t s_recordedVertices=0;
struct Targets{
    GxEffects::Device* device=nullptr;
    const GxEffects::Program *zero=nullptr,*copy=nullptr,*blur=nullptr,*composite=nullptr;
    GxEffects::Texture *saved=nullptr,*half[2]={},*quarter[2]={};
    uint32_t width=0,height=0;bool failed=false;
} s_targets;
uint32_t Part(uint32_t size,uint32_t divisor){return std::max(1u,(size+divisor-1)/divisor);}
bool Ready(GxEffects::Device* device,uint32_t width,uint32_t height){
    Targets& t=s_targets;
    if(t.failed&&t.device==device)return false;
    if(t.device!=device){t=Targets{};t.device=device;}
    if(!t.zero){
        t.zero=device->CreateProgram(bloomZero,sizeof bloomZero,"ASECM3 bloom zero");
        t.copy=device->CreateProgram(bloomCopy,sizeof bloomCopy,"ASECM3 bloom copy");
        t.blur=device->CreateProgram(bloomBlur,sizeof bloomBlur,"ASECM3 bloom blur");
        t.composite=device->CreateProgram(bloomComposite,sizeof bloomComposite,"ASECM3 bloom composite");
        if(!t.zero||!t.copy||!t.blur||!t.composite){t.failed=true;return false;}
    }
    if(t.saved&&t.width==width&&t.height==height)return true;
    for(auto* texture:{t.saved,t.half[0],t.half[1],t.quarter[0],t.quarter[1]})device->Destroy(texture);
    t.saved=device->CreateTexture(width,height,GxEffects::Format::BGRA8,true);
    for(unsigned i=0;i<2;++i){
        t.half[i]=device->CreateTexture(Part(width,2),Part(height,2),GxEffects::Format::RGBA16F,true);
        t.quarter[i]=device->CreateTexture(Part(width,4),Part(height,4),GxEffects::Format::RGBA16F,true);
    }
    t.width=width;t.height=height;
    t.failed=!t.saved||!t.half[0]||!t.half[1]||!t.quarter[0]||!t.quarter[1];
    return !t.failed;
}
bool Run(const GxEffects::Program* program,GxEffects::Texture* target,GxEffects::Texture* a,GxEffects::Texture* b,float x,float y,GxEffects::Blend blend=GxEffects::Blend::Opaque){
    GxEffects::Pass pass;pass.program=program;pass.target=target;pass.blend=blend;
    pass.textures[0].texture=a;pass.textures[0].linear=true;pass.textures[1].texture=b;pass.textures[1].linear=true;
    const float constants[1][4]={{x,y,0,0}};pass.constants=constants;pass.constantRows=1;
    return s_targets.device->Draw(pass);
}
// A separable blur of `image[0]` through `image[1]` and back, `spread` texels apart.
bool Blur(GxEffects::Texture* const (&image)[2],uint32_t width,uint32_t height,float spread){
    return Run(s_targets.blur,image[1],image[0],nullptr,spread/width,0)&&Run(s_targets.blur,image[0],image[1],nullptr,0,spread/height);
}
void Replay(CGxDevice* device,const BloomDraw& draw){
    static const CGxVertexAttrib attribs[]={{GxVA_Position,4,0,76},{GxVA_Normal,4,12,76},{GxVA_Color0,0,24,76},{GxVA_TexCoord0,3,28,76},{GxVA_TexCoord1,3,36,76},{GxVA_TexCoord2,3,44,76},{GxVA_TexCoord3,3,52,76},{GxVA_TexCoord4,4,60,76},{GxVA_TexCoord5,6,72,76}};
    device->ShaderConstantsSet(GxSh_Vertex,0,draw.vertexConstants,4);
    device->ShaderConstantsSet(GxSh_Pixel,PixelBase,draw.pixelConstants.data(),uint32_t(draw.pixelConstants.size()/4));
    device->RsSet(GxRs_VertexShader,draw.vertex);device->RsSet(GxRs_PixelShader,draw.pixel);
    for(unsigned i=0;i<13;++i)device->RsSet(static_cast<EGxRenderState>(GxRs_Texture0+i),draw.textures[i]);
    device->RsSet(GxRs_Culling,int32_t(draw.culling));
    auto* vb=device->BufStream(GxPoolTarget_Vertex,76,draw.vertexCount);
    std::memcpy(device->BufLock(vb),draw.vertices.data(),draw.vertices.size());GxBufUnlock(vb,0);
    for(size_t start=0;start<draw.indices.size();start+=60000){
        const uint32_t count=uint32_t(std::min<size_t>(60000,draw.indices.size()-start));
        auto* ib=device->BufStream(GxPoolTarget_Index,sizeof(uint16_t),count);
        std::copy_n(draw.indices.data()+start,count,reinterpret_cast<uint16_t*>(device->BufLock(ib)));GxBufUnlock(ib,0);
        device->PrimVertexFormat(vb,attribs,9);device->PrimVertexMask((1<<GxVA_Position)|(1<<GxVA_Normal)|(1<<GxVA_Color0)|(1<<GxVA_TexCoord0)|(1<<GxVA_TexCoord1)|(1<<GxVA_TexCoord2)|(1<<GxVA_TexCoord3)|(1<<GxVA_TexCoord4)|(1<<GxVA_TexCoord5));device->PrimIndexPtr(ib);
        CGxBatch batch;batch.m_primType=GxPrim_Triangles;batch.m_start=0;batch.m_count=count;batch.m_minIndex=0;batch.m_maxIndex=draw.vertexCount-1;device->Draw(&batch,1);
    }
}
}
bool BloomWanted(){
    if(!s_strength)s_strength=CVar::Register("m3Bloom","M3 units: HDR bloom strength 0..4 (0 off; Vulkan only)",0,"1",nullptr,CATEGORY_GRAPHICS,false,nullptr,false);
    return s_strength&&s_strength->m_floatValue>0&&GxEffects::Get();
}
void BloomRecord(BloomDraw&& draw){
    // shortcut: a frame with more than ~1M emissive vertices blooms only the first ones; raise MaxBloomVertices if units grow.
    if(s_recordedVertices+draw.vertexCount>MaxBloomVertices||draw.pixelConstants.size()<=FlagIndex)return;
    s_recordedVertices+=draw.vertexCount;
    draw.pixelConstants[FlagIndex]=1;s_draws.push_back(std::move(draw));
}
void BloomReset(){s_draws.clear();s_recordedVertices=0;}
void BloomComposite(){
    struct Clear{~Clear(){BloomReset();}} clear;
    if(s_draws.empty()||!BloomWanted())return;
    auto* effects=GxEffects::Get();auto* device=g_theGxDevicePtr;
    uint32_t width=0,height=0;
    if(!device||!effects->TargetSize(width,height)||!Ready(effects,width,height))return;
    Targets& t=s_targets;
    // Keep the finished world, then draw only the light above 1 onto a black copy of it, depth-tested against the world.
    if(!effects->CopyColor(t.saved))return;
    GxEffects::Pass zero;zero.program=t.zero;if(!effects->Draw(zero))return;
    float savedVS[16];std::vector<float> savedPS((PixelBase+s_draws.front().pixelConstants.size()/4)*4);
    std::memcpy(savedVS,device->ShaderConstantsLock(GxSh_Vertex),sizeof savedVS);
    std::memcpy(savedPS.data(),device->ShaderConstantsLock(GxSh_Pixel),savedPS.size()*sizeof(float));
    device->RsPush();
    device->RsSet(GxRs_BlendingMode,int32_t(GxBlend_Add));device->RsSet(GxRs_DepthTest,1);device->RsSet(GxRs_DepthFunc,0);device->RsSet(GxRs_DepthWrite,0);
    device->RsSet(GxRs_ColorWrite,15);device->RsSet(GxRs_ScissorTest,0);device->RsSet(GxRs_Fog,0);device->RsSet(GxRs_PolygonOffset,0.0f);
    for(const auto& draw:s_draws)Replay(device,draw);
    device->RsPop();
    device->ShaderConstantsSet(GxSh_Vertex,0,savedVS,4);device->ShaderConstantsSet(GxSh_Pixel,0,savedPS.data(),uint32_t(savedPS.size()/4));
    const bool copied=effects->CopyColor(t.half[0]);
    GxEffects::Pass restore;restore.program=t.copy;restore.textures[0].texture=t.saved;
    if(!effects->Draw(restore)||!copied)return;
    const uint32_t hw=Part(width,2),hh=Part(height,2),qw=Part(width,4),qh=Part(height,4);
    const float strength=std::min(s_strength->m_floatValue,4.0f);
    // Half size: a tight halo; quarter size, blurred twice as wide: the soft glow. 4 undoes the replay's 1/4.
    if(!Blur(t.half,hw,hh,1)||!Blur(t.half,hw,hh,2))return;
    if(!Run(t.blur,t.quarter[0],t.half[0],nullptr,0,0)||!Blur(t.quarter,qw,qh,2)||!Blur(t.quarter,qw,qh,4))return;
    Run(t.composite,nullptr,t.half[0],t.quarter[0],4*.5f*strength,0,GxEffects::Blend::Add);
}
}
