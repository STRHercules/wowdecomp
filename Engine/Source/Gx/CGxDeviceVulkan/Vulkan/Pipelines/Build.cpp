// The pipeline of a key: the blend and topology tables, the vertex input of each program family,
// the pairing checks, the build, the pipeline table.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines/Internal.hpp"
#include "Engine/Source/Base/TurnCosts.h"

#include <cstring>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace
{
    using namespace gxvk::vk::pipelines::detail;

    /**
     * The colour blend state of one EGxBlend value (CGxDeviceD3d's s_srcBlend / s_dstBlend table):
     *
     *   0 Opaque        off                     7 InvSrcAlphaAdd    INVSRCALPHA / ONE
     *   1 AlphaKey      off (the test, not a blend)  8 InvSrcAlphaOpaque INVSRCALPHA / ZERO
     *   2 Alpha         SRCALPHA / INVSRCALPHA  9 SrcAlphaOpaque    SRCALPHA / ZERO
     *   3 Add           SRCALPHA / ONE         10 NoAlphaAdd        ONE / ONE
     *   4 Mod           DSTCOLOR / ZERO        11 ConstantAlpha     CONSTANT_COLOR / ONE_MINUS_CONSTANT_COLOR
     *   5 Mod2x         DSTCOLOR / SRCCOLOR
     *   6 ModAdd        DSTCOLOR / ONE
     *
     * The same factors for alpha as for colour, op ADD on both: D3D9 with SEPARATEALPHABLENDENABLE
     * off, which the engine never turns on. 11 reads the blend constants, which the draw sets
     * (D3D9's BLENDFACTOR). The write mask is the key's colour mask.
     */
    bool BlendState(uint32_t blend, uint32_t colourMask, VkPipelineColorBlendAttachmentState& a)
    {
        a.blendEnable  = VK_TRUE;
        a.colorBlendOp = VK_BLEND_OP_ADD;
        a.alphaBlendOp = VK_BLEND_OP_ADD;

        VkBlendFactor src = VK_BLEND_FACTOR_ONE;
        VkBlendFactor dst = VK_BLEND_FACTOR_ZERO;
        switch (blend)
        {
            case 0:
            case 1:  a.blendEnable = VK_FALSE; break;
            case 2:  src = VK_BLEND_FACTOR_SRC_ALPHA;           dst = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
            case 3:  src = VK_BLEND_FACTOR_SRC_ALPHA;           dst = VK_BLEND_FACTOR_ONE;                 break;
            case 4:  src = VK_BLEND_FACTOR_DST_COLOR;           dst = VK_BLEND_FACTOR_ZERO;                break;
            case 5:  src = VK_BLEND_FACTOR_DST_COLOR;           dst = VK_BLEND_FACTOR_SRC_COLOR;           break;
            case 6:  src = VK_BLEND_FACTOR_DST_COLOR;           dst = VK_BLEND_FACTOR_ONE;                 break;
            case 7:  src = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; dst = VK_BLEND_FACTOR_ONE;                 break;
            case 8:  src = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; dst = VK_BLEND_FACTOR_ZERO;                break;
            case 9:  src = VK_BLEND_FACTOR_SRC_ALPHA;           dst = VK_BLEND_FACTOR_ZERO;                break;
            case 10: src = VK_BLEND_FACTOR_ONE;                 dst = VK_BLEND_FACTOR_ONE;                 break;
            case 11: src = VK_BLEND_FACTOR_CONSTANT_COLOR;      dst = VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR; break;
            default: return false;
        }

        a.srcColorBlendFactor = src;
        a.dstColorBlendFactor = dst;
        a.srcAlphaBlendFactor = src;
        a.dstAlphaBlendFactor = dst;
        // The engine's GxRs_ColorWrite bits are D3D9's D3DCOLORWRITEENABLE_RED (1), GREEN (2),
        // BLUE (4), ALPHA (8): the same bits as VkColorComponentFlagBits.
        a.colorWriteMask      = colourMask & 0xFu;
        return true;
    }

    /// The compare op of the engine's GxRs_DepthFunc value (CGxDeviceD3d::s_cmpFunc).
    bool DepthOp(uint32_t func, VkCompareOp& out)
    {
        switch (func)
        {
            case 0: out = VK_COMPARE_OP_LESS_OR_EQUAL;    return true;
            case 1: out = VK_COMPARE_OP_EQUAL;            return true;
            case 2: out = VK_COMPARE_OP_GREATER_OR_EQUAL; return true;
            case 3: out = VK_COMPARE_OP_LESS;             return true;
            default: return false;
        }
    }

    /**
     * The cull mode of the engine's GxRs_Culling value under the master enable
     * (CGxDeviceD3d::s_cullMode: NONE, CW, CCW). The draw's clip-space y is negated for Vulkan and
     * both APIs put window y downwards, so a triangle's window-space winding is the same under
     * both: with the pipeline's front face CLOCKWISE, D3D's "cull clockwise" is cull FRONT and its
     * "cull counter-clockwise" is cull BACK.
     */
    bool CullMode(uint32_t cull, VkCullModeFlags& out)
    {
        switch (cull)
        {
            case 0: out = VK_CULL_MODE_NONE;      return true;
            case 1: out = VK_CULL_MODE_FRONT_BIT; return true;
            case 2: out = VK_CULL_MODE_BACK_BIT;  return true;
            default: return false;
        }
    }

    /// An EGxPrim as a Vulkan topology (CGxDeviceD3d::s_primitiveConversion).
    bool Topology(uint32_t prim, VkPrimitiveTopology& out)
    {
        switch (prim)
        {
            case 0: out = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;     return true;
            case 1: out = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;      return true;
            case 2: out = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;     return true;
            case 3: out = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;  return true;
            case 4: out = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; return true;
            case 5: out = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN;   return true;
            default: return false;
        }
    }

    /**
     * The engine attribute (EGxVertexAttrib) that carries a translated-interface semantic
     * (manifest::Semantic): position0 -> 0, blendweight0 -> 1, blendindices0 -> 2, normal0 -> 3,
     * color0 -> 4, color1 -> 5, texcoordN -> 6 + N. False for fog0 / psize0, which no vertex carries.
     */
    bool AttribOfSemantic(uint32_t semantic, uint32_t& attrib)
    {
        switch (semantic)
        {
            case manifest::kPosition0:     attrib = 0; return true;
            case manifest::kBlendWeight0:  attrib = 1; return true;
            case manifest::kBlendIndices0: attrib = 2; return true;
            case manifest::kNormal0:       attrib = 3; return true;
            case manifest::kColor0:        attrib = 4; return true;
            case manifest::kColor1:        attrib = 5; return true;
            default:
                if (semantic >= manifest::kTexcoord0 && semantic < manifest::kTexcoord0 + 8)
                {
                    attrib = 6 + (semantic - manifest::kTexcoord0);
                    return true;
                }
                return false;
        }
    }

    /**
     * The attribute location a translated module declares for a semantic (the translator's
     * VIN_LOCATION): position0 0, normal0 1, color0 2, color1 3, texcoord0 4, texcoord1 5,
     * blendweight0 6, blendindices0 7; texcoord2..7 at 8..13 (no module names them).
     */
    bool LocationOfSemantic(uint32_t semantic, uint32_t& location)
    {
        switch (semantic)
        {
            case manifest::kPosition0:     location = 0; return true;
            case manifest::kNormal0:       location = 1; return true;
            case manifest::kColor0:        location = 2; return true;
            case manifest::kColor1:        location = 3; return true;
            case manifest::kTexcoord0:     location = 4; return true;
            case manifest::kTexcoord0 + 1: location = 5; return true;
            case manifest::kBlendWeight0:  location = 6; return true;
            case manifest::kBlendIndices0: location = 7; return true;
            default:
                if (semantic > manifest::kTexcoord0 + 1 && semantic < manifest::kBlendWeight0)
                {
                    location = 8 + (semantic - (manifest::kTexcoord0 + 2));
                    return true;
                }
                return false;
        }
    }

    struct VertexInput
    {
        VkVertexInputAttributeDescription attrs[kAttribCount + 2];
        uint32_t                          count     = 0;
        bool                              needConst = false;   ///< the constant stream is read
    };

    /// One attribute from the key's table, or from the constant stream when the vertex lacks it.
    void AddAttribute(const Key& k, VertexInput& in, uint32_t location, uint32_t attrib, VkFormat constFormat, uint32_t constOffset)
    {
        VkVertexInputAttributeDescription& a = in.attrs[in.count++];
        a.location = location;
        if (k.attribMask & (1u << attrib))
        {
            a.binding = k.attribs[attrib].binding;
            a.format  = k.attribs[attrib].format;
            a.offset  = k.attribs[attrib].offset;
        }
        else
        {
            a.binding    = k.streamCount;
            a.format     = constFormat;
            a.offset     = constOffset;
            in.needConst = true;
        }
    }

    /**
     * The vertex input of a key's vertex program.
     *
     *   FixedFunction, Ui        position at 0, colour at 1, texcoord 0 at 2, texcoord 1 at 3 (the
     *                            backend's interface)
     *   FixedFunctionSemantic    position0 at 0, colours at 2..3, texcoords 0..1 at 4..5,
     *                            texcoords 2..7 at 8..13
     *   Translated               the record's declared inputs, each at its semantic's location, each
     *                            required of the vertex
     *
     * A colour the vertex lacks reads opaque white, a texcoord zero, from the constant stream.
     */
    bool BuildVertexInput(const Key& k, VertexInput& in, const char*& why)
    {
        in.count     = 0;
        in.needConst = false;
        if (!(k.attribMask & (1u << kAttribPosition)))
        {
            why = "the vertex has no position";
            return false;
        }
        switch (static_cast<VertexProgram>(k.vertex))
        {
            case VertexProgram::FixedFunction:
            case VertexProgram::Ui:
                AddAttribute(k, in, 0, kAttribPosition, VK_FORMAT_R32G32B32_SFLOAT, 0);
                AddAttribute(k, in, 1, kAttribColor0, VK_FORMAT_B8G8R8A8_UNORM, kConstantColourOffset);
                AddAttribute(k, in, 2, kAttribTexCoord0, VK_FORMAT_R32G32_SFLOAT, kConstantTexcoordOffset);
                AddAttribute(k, in, 3, kAttribTexCoord1, VK_FORMAT_R32G32_SFLOAT, kConstantTexcoordOffset);
                return true;

            case VertexProgram::FixedFunctionSemantic:
                AddAttribute(k, in, 0, kAttribPosition, VK_FORMAT_R32G32B32_SFLOAT, 0);
                AddAttribute(k, in, 2, kAttribColor0, VK_FORMAT_B8G8R8A8_UNORM, kConstantColourOffset);
                AddAttribute(k, in, 3, 5, VK_FORMAT_R32G32B32A32_SFLOAT, kConstantTexcoordOffset);
                AddAttribute(k, in, 4, kAttribTexCoord0, VK_FORMAT_R32G32_SFLOAT, kConstantTexcoordOffset);
                AddAttribute(k, in, 5, kAttribTexCoord1, VK_FORMAT_R32G32_SFLOAT, kConstantTexcoordOffset);
                for (uint32_t i = 2; i < 8; ++i)
                    AddAttribute(k, in, 6 + i, kAttribTexCoord0 + i, VK_FORMAT_R32G32_SFLOAT, kConstantTexcoordOffset);
                return true;

            case VertexProgram::Translated:
            {
                const manifest::Record* r = manifest::At(k.vertexRecord);
                if (!r)
                {
                    why = "the vertex record is gone";
                    return false;
                }
                for (uint32_t sem = 0; sem < manifest::kSemanticCount; ++sem)
                {
                    if (!(r->inputMask & (1u << sem))) continue;
                    uint32_t attrib = 0, location = 0;
                    if (!AttribOfSemantic(sem, attrib) || !LocationOfSemantic(sem, location))
                    {
                        why = "the vertex module reads a semantic no vertex carries";
                        return false;
                    }
                    if (!(k.attribMask & (1u << attrib)))
                    {
                        why = "the vertex module reads a semantic this vertex layout does not carry";
                        return false;
                    }
                    VkVertexInputAttributeDescription& a = in.attrs[in.count++];
                    a.location = location;
                    a.binding  = k.attribs[attrib].binding;
                    a.format   = k.attribs[attrib].format;
                    a.offset   = k.attribs[attrib].offset;
                }
                return true;
            }

            default:
                why = "an unknown vertex program";
                return false;
        }
    }

    /**
     * Whether the fragment program's varying reads are written by the vertex program: a Vulkan
     * fragment input must have a matching vertex output. The backend's own family is paired only
     * with itself; FixedFunctionSemantic writes every varying of the translated interface.
     */
    bool PairingOk(const Key& k, const char*& why)
    {
        const auto v = static_cast<VertexProgram>(k.vertex);
        const auto f = static_cast<FragmentProgram>(k.fragment);
        if (TranslatedFamily(v) != TranslatedFamily(f))
        {
            why = "the vertex and fragment programs are of different interfaces";
            return false;
        }
        if (!TranslatedFamily(v)) return true;

        uint32_t outputs = 0xFFFFFFFFu;
        if (v == VertexProgram::Translated)
        {
            const manifest::Record* r = manifest::At(k.vertexRecord);
            if (!r)
            {
                why = "the vertex record is gone";
                return false;
            }
            outputs = r->outputMask;
        }
        uint32_t reads = 0;
        if (f == FragmentProgram::Translated)
        {
            const manifest::Record* r = manifest::At(k.fragmentRecord);
            if (!r)
            {
                why = "the pixel record is gone";
                return false;
            }
            reads = r->readsMask;
        }
        else
            reads = (1u << manifest::kColor0) | (1u << manifest::kTexcoord0) | (1u << (manifest::kTexcoord0 + 1));
        if ((reads & ~outputs) != 0)
        {
            why = "the pixel module reads a varying the vertex module does not write";
            return false;
        }
        return true;
    }

    /// The name of a key's record for a log line, or the program's.
    const char* ProgramName(uint32_t program, uint16_t record, bool vertex)
    {
        if (const manifest::Record* r = manifest::At(record)) return manifest::FirstName(*r);
        static const char* kVertex[]   = { "FixedFunction", "Ui", "FixedFunctionSemantic", "Translated" };
        static const char* kFragment[] = { "FixedFunction", "Ui", "Desaturate", "FixedFunctionTranslated", "Translated", "OutlineEdge" };
        if (vertex) return program < kVertexPrograms ? kVertex[program] : "?";
        return program < kFragmentPrograms ? kFragment[program] : "?";
    }

    void Refuse(const Key& k, const char* why)
    {
        ++s.stats.refusedKeys;
        Write(Warn, "vulkan: pipelines: a draw with vertex %s / pixel %s on attribute mask 0x%04X is refused: %s (draws with this key are skipped)",
              ProgramName(k.vertex, k.vertexRecord, true), ProgramName(k.fragment, k.fragmentRecord, false), k.attribMask, why);
    }

    /**
     * Builds the pipeline of a key.
     *
     * The vertex input has one binding per stream at the key's stride, plus the constant stream
     * at binding streamCount with stride 0 when a program reads an element the vertex lacks.
     * Viewport, scissor, depth bias and blend constants are dynamic; the depth test and write,
     * the culling, the colour mask and the fill mode are the key's; one sample.
     */
    bool Build(const Key& k, VkPipeline& out, VkShaderModule vertex = VK_NULL_HANDLE, VkShaderModule pixel = VK_NULL_HANDLE)
    {
        VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineColorBlendAttachmentState blend = {};
        VkCompareOp     depthOp = VK_COMPARE_OP_ALWAYS;
        VkCullModeFlags cull    = VK_CULL_MODE_NONE;
        if (!Topology(k.topology, topology) || !BlendState(k.blend, k.colourMask, blend) || !DepthOp(k.depthFunc, depthOp) || !CullMode(k.cull, cull))
        {
            if (!vertex) Refuse(k, "the topology, the blend mode, the depth function or the cull mode is outside the tables");
            return false;
        }
        const char* why = "";
        if (!PairingOk(k, why))
        {
            if (!vertex) Refuse(k, why);
            return false;
        }
        VertexInput in;
        if (!BuildVertexInput(k, in, why))
        {
            if (!vertex) Refuse(k, why);
            return false;
        }
        const VkShaderModule vert = vertex ? vertex : VertexModule(k);
        const VkShaderModule frag = pixel ? pixel : FragmentModule(k);
        if (vert == VK_NULL_HANDLE || frag == VK_NULL_HANDLE)
        {
            if (!vertex) Refuse(k, vert == VK_NULL_HANDLE ? "the vertex module could not be loaded" : "the pixel module could not be loaded");
            return false;
        }
        // Worker jobs have already resolved an immutable layout on the owner.
        if (!vertex && k.layoutIndex >= s.layoutCount)
        {
            if (!vertex) Refuse(k, "the sampler-slot layout is gone");
            return false;
        }

        VkPipelineShaderStageCreateInfo stages[2] = {};
        stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vert;
        stages[0].pName  = "main";
        stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = frag;
        stages[1].pName  = "main";

        VkVertexInputBindingDescription bindings[kMaxStreams + 1] = {};
        uint32_t bindingCount = 0;
        for (uint32_t i = 0; i < k.streamCount; ++i)
        {
            bindings[bindingCount].binding   = i;
            bindings[bindingCount].stride    = k.stride[i];
            bindings[bindingCount].inputRate = (k.instanceRateMask & (1u << i))
                ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
            ++bindingCount;
        }
        if (in.needConst)
        {
            bindings[bindingCount].binding   = k.streamCount;
            bindings[bindingCount].stride    = 0;
            bindings[bindingCount].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
            ++bindingCount;
        }

        VkPipelineVertexInputStateCreateInfo vertexInput = {};
        vertexInput.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount   = bindingCount;
        vertexInput.pVertexBindingDescriptions      = bindings;
        vertexInput.vertexAttributeDescriptionCount = in.count;
        vertexInput.pVertexAttributeDescriptions    = in.attrs;

        VkPipelineInputAssemblyStateCreateInfo assembly = {};
        assembly.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = topology;

        VkPipelineViewportStateCreateInfo viewport = {};
        viewport.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport.viewportCount = 1;
        viewport.scissorCount  = 1;

        // The bias is always enabled and set per draw: a constant factor of 0 is no bias.
        VkPipelineRasterizationStateCreateInfo raster = {};
        raster.sType           = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode     = (k.wireframe && s.wireframe) ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
        raster.cullMode        = cull;
        raster.frontFace       = VK_FRONT_FACE_CLOCKWISE;
        raster.depthBiasEnable = VK_TRUE;
        raster.lineWidth       = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample = {};
        multisample.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        // A depth write without a test is D3D's ZFUNC ALWAYS with ZWRITEENABLE: Vulkan writes only
        // when the test is enabled, so the test is on with compare ALWAYS.
        VkPipelineDepthStencilStateCreateInfo depth = {};
        depth.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth.depthTestEnable  = (k.depthTest || k.depthWrite) ? VK_TRUE : VK_FALSE;
        depth.depthWriteEnable = k.depthWrite ? VK_TRUE : VK_FALSE;
        depth.depthCompareOp   = k.depthTest ? depthOp : VK_COMPARE_OP_ALWAYS;
        depth.minDepthBounds   = 0.0f;
        depth.maxDepthBounds   = 1.0f;

        VkPipelineColorBlendStateCreateInfo blending = {};
        blending.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blending.attachmentCount = 1;
        blending.pAttachments    = &blend;

        const VkDynamicState dynamics[4] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_BLEND_CONSTANTS };
        VkPipelineDynamicStateCreateInfo dynamic = {};
        dynamic.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic.dynamicStateCount = 4;
        dynamic.pDynamicStates    = dynamics;

        VkGraphicsPipelineCreateInfo info = {};
        info.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.stageCount          = 2;
        info.pStages             = stages;
        info.pVertexInputState   = &vertexInput;
        info.pInputAssemblyState = &assembly;
        info.pViewportState      = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState   = &multisample;
        info.pDepthStencilState  = &depth;
        info.pColorBlendState    = &blending;
        info.pDynamicState       = &dynamic;
        info.layout              = s.layouts[k.layoutIndex].layout;
        info.renderPass          = k.pass;
        info.subpass             = 0;

        VkResult r;
        if (vertex)
            r = s.dapi->CreateGraphicsPipelines(s.device, s.cache, 1, &info, nullptr, &out);
        else {
            TurnCosts::Scope timer(TurnCosts::Pipeline);
            r = s.dapi->CreateGraphicsPipelines(s.device, s.cache, 1, &info, nullptr, &out);
        }
        if (r != VK_SUCCESS)
        {
            out = VK_NULL_HANDLE;
            if (!vertex) Write(Error, "vulkan: pipelines: vkCreateGraphicsPipelines failed: %s (vertex %s, pixel %s, topology %u, blend %u, %u stream(s))",
                  ResultName(r), ProgramName(k.vertex, k.vertexRecord, true), ProgramName(k.fragment, k.fragmentRecord, false),
                  k.topology, k.blend, k.streamCount);
            if (!vertex) ++s.stats.refusedKeys;
            return false;
        }
        if (!vertex) ++s.stats.pipelineBuilds;
        return true;
    }
}

namespace
{
    // An open-addressed index over the entries (index + 1, 0 empty). The linear memcmp scan it replaces was 4% of
    // the whole client over Suramar (28k draws a frame against ~1000 pipelines).
    constexpr uint32_t kIndexSlots = 2 * gxvk::vk::pipelines::detail::kMaxPipelines;
    static_assert((kIndexSlots & (kIndexSlots - 1)) == 0, "the probe masks with kIndexSlots - 1");
    uint16_t s_index[kIndexSlots];

    uint32_t HashKey(const gxvk::vk::pipelines::detail::Key& k)
    {
        static_assert(sizeof k % 4 == 0, "hashed four bytes at a time");
        const uint8_t* b = reinterpret_cast<const uint8_t*>(&k);
        uint64_t h = 1469598103934665603ull;
        size_t i = 0;
        for (; i + 8 <= sizeof k; i += 8)
        {
            uint64_t w;
            std::memcpy(&w, b + i, 8);
            h = (h ^ w) * 0x9E3779B97F4A7C15ull;
            h ^= h >> 29;
        }
        if (i < sizeof k)
        {
            uint32_t w;
            std::memcpy(&w, b + i, 4);
            h = (h ^ w) * 0x9E3779B97F4A7C15ull;
        }
        return static_cast<uint32_t>(h ^ (h >> 32));
    }

    const gxvk::vk::pipelines::detail::Entry* s_last = nullptr; // consecutive draws mostly share a pipeline
}

namespace gxvk::vk::pipelines::detail
{
    // Only the render thread publishes entries. A worker owns its result until
    // joined. Modules, layouts and the internally synchronized driver cache live
    // until Shutdown, and DestroyTargets joins before freeing the render pass.
    struct RigidJob {
        std::thread worker;
        std::atomic<bool> ready{false};
        Entry* entry = nullptr;
        VkPipeline result = VK_NULL_HANDLE;
        uint32_t us = 0;
    };
    static RigidJob jobsRigid[3];
    static unsigned activeRigid = 0;
    static uint64_t lastPoll = 0;

    void CollectRigid(bool wait, uint64_t serial)
    {
        if (!activeRigid || (!wait && serial == lastPoll)) return;
        lastPoll = serial;
        for (auto& job : jobsRigid) {
            if (!job.entry || (!wait && !job.ready.load(std::memory_order_acquire))) continue;
            job.worker.join();
            job.entry->pipeline = job.result;
            job.entry->buildUs = job.us;
            if (job.result) {
                ++s.stats.pipelines;
                ++s.stats.pipelineBuilds;
            } else ++s.stats.refusedKeys;
            Write(Info, "vulkan: rigid worker pipeline %s in %.2f ms",
                  job.result ? "ready" : "failed", job.us / 1000.0);
            job.entry = nullptr;
            --activeRigid;
        }
    }

    // Resolve once per pipeline on the owner, including warm and async paths.
    static bool CanRebase(const Key& key) {
        if (key.vertex != uint32_t(VertexProgram::Translated)) return false;
        const auto* vs = manifest::At(key.vertexRecord);
        return vs && shaders::CanRebase(vs->spv);
    }

    static bool NeedsPush(const Key& key) {
        if (key.vertex != uint32_t(VertexProgram::Translated) ||
            key.fragment != uint32_t(FragmentProgram::Translated)) return true;
        const auto* vs = manifest::At(key.vertexRecord);
        const auto* ps = manifest::At(key.fragmentRecord);
        return !vs || !ps || !shaders::WithoutPush(vs->spv) || !shaders::WithoutPush(ps->spv);
    }

    static bool ScheduleRigid(Entry& entry)
    {
        for (auto& job : jobsRigid) {
            if (job.entry) continue;
            auto vs = VertexModule(entry.key);
            auto ps = FragmentModule(entry.key);
            if (!vs || !ps) return false;
            entry.canRebase = CanRebase(entry.key);
            entry.needsPush = NeedsPush(entry.key);
            job.entry = &entry;
            job.result = VK_NULL_HANDLE;
            job.ready.store(false, std::memory_order_relaxed);
            try {
                job.worker = std::thread([&job, vs, ps] {
                    auto start = std::chrono::steady_clock::now();
                    Build(job.entry->key, job.result, vs, ps);
                    job.us = uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - start).count());
                    job.ready.store(true, std::memory_order_release);
                });
            } catch (...) { job.entry = nullptr; return false; }
            ++activeRigid;
            return true;
        }
        return false;
    }

    /// The entry of a key: found, or built and remembered -- a refused key too, with a null
    /// pipeline, so its draws are skipped without a second attempt. Null when the table is full.
    const Entry* Lookup(const Key& k, const Attribute* original, uint64_t serial)
    {
        if (original && activeRigid) CollectRigid(false, serial);
        if (s_last && std::memcmp(&s_last->key, &k, sizeof k) == 0) return s_last;
        uint32_t at = HashKey(k) & (kIndexSlots - 1);
        for (; s_index[at]; at = (at + 1) & (kIndexSlots - 1))
            if (std::memcmp(&s.entries[s_index[at] - 1].key, &k, sizeof k) == 0) return s_last = &s.entries[s_index[at] - 1];
        if (s.entryCount == kMaxPipelines)
        {
            if (!s.warnedFull)
            {
                s.warnedFull = true;
                Write(Warn, "vulkan: pipelines: %u pipelines live, the table is full; further distinct draws are skipped (logged once)", kMaxPipelines);
            }
            return nullptr;
        }
        if (original) {
            // Reconstruct the exact non-instanced key only on a miss.
            Key plain;
            std::memcpy(&plain, &k, sizeof k);
            plain.stride[--plain.streamCount] = 0;
            plain.instanceRateMask = 0;
            plain.attribs[2] = *original;
            uint32_t slot = HashKey(plain) & (kIndexSlots - 1);
            for (; s_index[slot]; slot = (slot + 1) & (kIndexSlots - 1)) {
                const auto& fallback = s.entries[s_index[slot] - 1];
                if (std::memcmp(&fallback.key, &plain, sizeof plain)) continue;
                if (!fallback.pipeline) break;
                if (activeRigid == 3) return nullptr; // retry on a later frame
                auto& pending = s.entries[s.entryCount];
                std::memcpy(&pending.key, &k, sizeof k);
                pending.pipeline = VK_NULL_HANDLE;
                if (!ScheduleRigid(pending)) break;
                s_index[at] = uint16_t(++s.entryCount);
                return s_last = &pending;
            }
        }
        VkPipeline pipeline = VK_NULL_HANDLE;
        const auto start = std::chrono::steady_clock::now();
        Build(k, pipeline);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        s_index[at] = static_cast<uint16_t>(s.entryCount + 1);
        Entry& e = s.entries[s.entryCount++];
        // Bytewise, padding included: the lookup above compares the whole struct.
        std::memcpy(&e.key, &k, sizeof k);
        e.canRebase = CanRebase(k);
        e.needsPush = NeedsPush(k);
        e.pipeline = pipeline;
        if (elapsed >= std::chrono::milliseconds(2))
            Write(Info, "vulkan: blocking pipeline %.2f ms rigid %u shaders %u/%u",
                  std::chrono::duration<double,std::milli>(elapsed).count(),
                  unsigned(k.instanceRateMask != 0), unsigned(k.vertexRecord), unsigned(k.fragmentRecord));
        e.buildUs = uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count());
        if (pipeline != VK_NULL_HANDLE) ++s.stats.pipelines;
        return s_last = &e;
    }

    /// Destroys every pipeline (the pass they were built against is gone). The caller has made the
    /// device idle.
    void DropPipelines()
    {
        for (uint32_t i = 0; i < s.entryCount; ++i)
            if (s.entries[i].pipeline != VK_NULL_HANDLE) s.dapi->DestroyPipeline(s.device, s.entries[i].pipeline, nullptr);
        s.scenePass = VK_NULL_HANDLE;
        s.entryCount      = 0;
        std::memset(s_index, 0, sizeof s_index);
        s_last = nullptr;
        std::memset(s.recent, 0, sizeof s.recent);
        s.stats.pipelines = 0;
        s.bound           = Bound();
    }
}

namespace gxvk::vk::pipelines::detail
{
    namespace
    {
        // Only translated pairs. The serialized range excludes both pass fields
        // and the layout index. Recreate all handles against the live device.
        constexpr size_t first = offsetof(Key, streamCount);
        constexpr size_t last = offsetof(Key, layoutIndex);
        constexpr unsigned maxRecipes = 1536;
        constexpr size_t maxBlob = 64u << 20;
        // The record format is unchanged. Keep the smaller Perf16 file
        // intact so older clients can still read it on rollback.
        constexpr char legacy[] = "Cache/Wow64-Vulkan-v1.bin";
        constexpr char path[] = "Cache/Wow64-Vulkan-wide-v1.bin";
        struct Recipe {
            uint8_t state[last-first];
            char vs[33], ps[33];
            uint32_t us;
        };
        struct Header {
            uint32_t version, vendor, device, driver;
            uint8_t uuid[VK_UUID_SIZE];
            uint32_t stride, count, bytes;
            uint64_t digest;
        };
        Header identity{};
        std::vector<Recipe> learned;

        uint64_t Digest(const void* data, size_t n, uint64_t hash = 14695981039346656037ull) {
            auto p = static_cast<const uint8_t*>(data);
            while (n--) hash = (hash ^ *p++) * 1099511628211ull;
            return hash;
        }
        bool ReadCache(FILE* file, std::vector<uint8_t>& blob) {
            Header h{};
            if (fread(&h, sizeof h, 1, file) != 1 ||
                std::memcmp(&h, &identity, offsetof(Header, count)) ||
                h.count > maxRecipes || h.bytes > maxBlob) return false;
            learned.resize(h.count);
            blob.resize(h.bytes);
            if ((h.count && fread(learned.data(), sizeof(Recipe), h.count, file) != h.count) ||
                (h.bytes && fread(blob.data(), 1, h.bytes, file) != h.bytes) || fgetc(file) != EOF ||
                h.digest != Digest(blob.data(), h.bytes, Digest(learned.data(), h.count*sizeof(Recipe)))) return false;
            if (!h.bytes) return true;
            // Vulkan v1 cache header, little-endian. Verify the driver's own
            // identity as well as the enclosing file before passing it back.
            uint32_t fields[4]{};
            if (h.bytes < 16 + VK_UUID_SIZE) return false;
            std::memcpy(fields, blob.data(), sizeof fields);
            return fields[0] == 16 + VK_UUID_SIZE && fields[1] == VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
                fields[2] == h.vendor && fields[3] == h.device &&
                !std::memcmp(blob.data()+16, h.uuid, VK_UUID_SIZE);
        }

        bool Restore(const Recipe& recipe, Key& k) {
            std::memcpy(reinterpret_cast<uint8_t*>(&k)+first, recipe.state, sizeof recipe.state);
            if (!k.streamCount || k.streamCount > kMaxStreams || k.instanceRateMask >> k.streamCount ||
                k.attribMask >> kAttribCount || k.vertex != uint32_t(VertexProgram::Translated) ||
                k.fragment != uint32_t(FragmentProgram::Translated) || (k.wireframe && !s.wireframe)) return false;
            for (unsigned i=0; i<k.streamCount; ++i) if (k.stride[i] > 2048) return false;
            for (unsigned i=0; i<kAttribCount; ++i) {
                if (!(k.attribMask & (1u<<i))) continue;
                const auto& a = k.attribs[i];
                if (a.binding >= k.streamCount || a.offset > 2047) return false;
                switch (a.format) {
                    case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_R8G8B8A8_USCALED:
                    case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R32G32_SFLOAT:
                    case VK_FORMAT_R32G32B32_SFLOAT: case VK_FORMAT_R16G16_SSCALED:
                    case VK_FORMAT_R32_SFLOAT: break;
                    default: return false;
                }
            }
            auto vs = manifest::At(k.vertexRecord);
            auto ps = manifest::At(k.fragmentRecord);
            return vs && ps && vs->kind == manifest::Kind::Vertex && ps->kind == manifest::Kind::Pixel &&
                !std::memcmp(vs->md5, recipe.vs, 33) && !std::memcmp(ps->md5, recipe.ps, 33) &&
                LayoutFor(ps->samplerMask, k.layoutIndex);
        }
    }

    void LoadWarmCache(const VkPhysicalDeviceProperties& props) {
        identity = {};
        identity.version = 1;
        identity.vendor = props.vendorID;
        identity.device = props.deviceID;
        identity.driver = props.driverVersion;
        identity.stride = sizeof(Recipe);
        std::memcpy(identity.uuid, props.pipelineCacheUUID, VK_UUID_SIZE);
        learned.clear();
        std::vector<uint8_t> blob;
        FILE* file = fopen(path, "rb");
        if (!file) file = fopen(legacy, "rb");
        if (file) {
            bool ok = false;
            try { ok = ReadCache(file, blob); } catch (...) {}
            fclose(file);
            if (!ok) {
                learned.clear();
                blob.clear();
                Write(Info, "vulkan: ignoring incompatible or damaged pipeline cache");
            }
        }
        VkPipelineCacheCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
        info.initialDataSize = blob.size();
        info.pInitialData = blob.empty() ? nullptr : blob.data();
        if (s.dapi->CreatePipelineCache(s.device, &info, nullptr, &s.cache) != VK_SUCCESS) {
            info.initialDataSize = 0;
            info.pInitialData = nullptr;
            if (s.dapi->CreatePipelineCache(s.device, &info, nullptr, &s.cache) != VK_SUCCESS)
                s.cache = VK_NULL_HANDLE;
        }
        Write(Info,"vulkan: pipeline history: %u recipes, %u driver bytes", unsigned(learned.size()), unsigned(info.initialDataSize));
    }

    void SaveWarmCache() try {
        std::vector<Recipe> list;
        for (unsigned i=0; i<s.entryCount; ++i) {
            const Entry& e = s.entries[i];
            const Key& k = e.key;
            if (!e.pipeline || k.pass != s.scenePass || k.vertex != uint32_t(VertexProgram::Translated) ||
                k.fragment != uint32_t(FragmentProgram::Translated)) continue;
            auto vs = manifest::At(k.vertexRecord);
            auto ps = manifest::At(k.fragmentRecord);
            if (!vs || !ps) continue;
            Recipe r{};
            std::memcpy(r.state, reinterpret_cast<const uint8_t*>(&k)+first, sizeof r.state);
            std::memcpy(r.vs, vs->md5, 33);
            std::memcpy(r.ps, ps->md5, 33);
            r.us = e.buildUs;
            list.push_back(r);
        }
        if (list.empty()) return;
        std::sort(list.begin(),list.end(),[](const Recipe& a,const Recipe& b){ return a.us>b.us; });
        if (list.size()>maxRecipes) list.resize(maxRecipes);
        size_t bytes = 0;
        std::vector<uint8_t> blob;
        if (s.cache && s.dapi->GetPipelineCacheData &&
            s.dapi->GetPipelineCacheData(s.device,s.cache,&bytes,nullptr)==VK_SUCCESS &&
            bytes && bytes <= maxBlob) {
            blob.resize(bytes);
            if (s.dapi->GetPipelineCacheData(s.device,s.cache,&bytes,blob.data())==VK_SUCCESS)
                blob.resize(bytes);
            else blob.clear();
        }
        Header h = identity;
        h.count = unsigned(list.size());
        h.bytes = unsigned(blob.size());
        h.digest = Digest(blob.data(),h.bytes,Digest(list.data(),list.size()*sizeof(Recipe)));
        std::filesystem::create_directories("Cache");
        const auto tmp = std::string(path)+"."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".tmp";
        FILE* file = fopen(tmp.c_str(),"wb");
        if (!file) return;
        const bool ok = fwrite(&h,sizeof h,1,file)==1 &&
            fwrite(list.data(),sizeof(Recipe),list.size(),file)==list.size() &&
            (!h.bytes || fwrite(blob.data(),1,h.bytes,file)==h.bytes);
        if (fclose(file) || !ok) { std::remove(tmp.c_str()); return; }
        std::error_code ec;
        std::filesystem::rename(tmp,path,ec);
        if (ec) std::remove(tmp.c_str());
        else Write(Info,"vulkan: pipeline history saved: %u recipes, %u driver bytes",h.count,h.bytes);
    } catch (...) {
        Write(Warn,"vulkan: could not save optional pipeline history");
    }

    void WarmPipelines(VkRenderPass pass, uint32_t generation) {
        if (learned.empty() || s.entryCount > kMaxPipelines - maxRecipes) return;
        const auto start = std::chrono::steady_clock::now();
        struct Job {
            Key key;
            VkShaderModule vert, frag;
            VkPipeline pipeline;
            uint32_t us;
        };
        std::unique_ptr<Job[]> jobs(new(std::nothrow) Job[learned.size()]{});
        if (!jobs) { learned.clear(); return; }
        unsigned count = 0;
        for (const auto& r : learned) {
            auto& job = jobs[count];
            std::memset(&job.key,0,sizeof(Key));
            job.key.pass = pass;
            job.key.passGen = generation;
            if (!Restore(r,job.key)) continue;
            job.vert = VertexModule(job.key);
            job.frag = FragmentModule(job.key);
            job.us = r.us;
            if (job.vert && job.frag) ++count;
        }
        learned.clear();
        // Resolve mutable shader and layout tables on the owner thread first.
        // The default Vulkan pipeline cache is internally synchronized. Join
        // before publishing any entry or allowing the render pass to change.
        const unsigned previousCount = s.entryCount;
        std::atomic<unsigned> next{0};
        auto compile = [&]() {
            for (;;) {
                unsigned i = next.fetch_add(1,std::memory_order_relaxed);
                if (i>=count) break;
                auto& job = jobs[i];
                Build(job.key,job.pipeline,job.vert,job.frag);
            }
        };
        std::thread workers[3];
        for (unsigned i=0; i<3 && i+1<count; ++i) {
            try { workers[i] = std::thread(compile); } catch (...) { break; }
        }
        compile();
        for (auto& worker : workers) if (worker.joinable()) worker.join();
        for (unsigned i=0; i<count; ++i) {
            const auto& job = jobs[i];
            if (!job.pipeline) continue; // ordinary lookup retries a failed warmup
            uint32_t at = HashKey(job.key) & (kIndexSlots-1);
            while (s_index[at] && std::memcmp(&s.entries[s_index[at]-1].key,&job.key,sizeof(Key)))
                at = (at+1) & (kIndexSlots-1);
            if (s_index[at]) {
                s.dapi->DestroyPipeline(s.device,job.pipeline,nullptr);
                continue;
            }
            Entry& e = s.entries[s.entryCount++];
            std::memcpy(&e.key,&job.key,sizeof(Key));
            e.canRebase = CanRebase(e.key);
            e.needsPush = NeedsPush(e.key);
            e.pipeline = job.pipeline;
            e.buildUs = job.us - job.us/8;
            s_index[at] = uint16_t(s.entryCount);
            ++s.stats.pipelines;
            ++s.stats.pipelineBuilds;
        }
        Write(Info,"vulkan: prewarmed %u pipelines in %.2f ms",s.entryCount - previousCount,
              std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
    }
}
