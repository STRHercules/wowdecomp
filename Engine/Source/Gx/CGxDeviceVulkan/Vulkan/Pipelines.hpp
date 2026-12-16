// The graphics pipelines a draw binds, cached by what the draw needs; the samplers, the per-frame
// descriptor sets and the uniform slices a draw binds; and the record of one draw.
#pragma once

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Vk.hpp"

#include <cstdint>
#include <bit>

namespace gxvk::vk::manifest { struct Record; }

// Two families of programs, combined per draw:
//
//   The backend's own (Shaders/*.vert, *.frag), in their own interface -- position, colour,
//   texcoord 0 and texcoord 1 at locations 0..3, the transform and parameters pushed:
//     vertex    FixedFunction  the position through the matrix the draw pushes (World * View * ProjNative),
//                              the texcoords through the stages' texture transforms
//               Ui             the engine's "UI" vertex shader: the position against c0..c3 pushed
//     fragment  FixedFunction  D3D9's texture stages 0 and 1 as the engine configures them, then the alpha test
//               Ui             the engine's "UI" pixel shader: texture * vertex colour, alpha test
//               Desaturate     the engine's "Desaturate" pixel shader: the texture's luminance * colour
//
//   The translated (Tools/VulkanShaders: the client's own DX9 shaders), in the translated interface --
//   vertex inputs and varyings at fixed locations per semantic, the constant registers in a uniform
//   slice at set 1, one combined image sampler per D3D sampler slot at set 0 binding <slot>:
//     vertex    Translated             a manifest vertex record's module
//               FixedFunctionSemantic  the fixed-function vertex stage in that interface, for a
//                                      translated pixel module drawn with no vertex shader
//     fragment  Translated             a manifest pixel record's module (a generated companion included)
//               FixedFunctionTranslated the fixed-function pixel stage in that interface, for a
//                                      translated vertex module drawn with no pixel shader
//
// A pipeline is built for each distinct combination of vertex layout, programs (and records),
// topology, blend mode, depth and culling state, colour write mask, fill mode, sampler-slot set and
// render pass, on first use, and kept for the device's life. The viewport, the scissor, the depth
// bias and the blend constants are dynamic. Everything is Vulkan 1.0 core.
namespace gxvk::vk::pipelines
{
    /// Streams one draw may bind: one per distinct buffer of the engine's attribute table.
    constexpr uint32_t kMaxStreams = 8;

    /// The engine's vertex attributes (EGxVertexAttrib): position, blend weight, blend indices,
    /// normal, colour 0, colour 1, texcoord 0..7.
    constexpr uint32_t kAttribCount = 14;

    /// D3D's texture stages / sampler slots.
    constexpr uint32_t kTextureStages = 16;

    // Iterate only declared slots, in binding order, including sparse masks.
    struct ActiveSlots {
        uint32_t bits;
        ActiveSlots begin() const { return *this; }
        ActiveSlots end() const { return {0}; }
        bool operator!=(ActiveSlots other) const { return bits != other.bits; }
        void operator++() { bits &= bits - 1; }
        uint32_t operator*() const { return std::countr_zero(bits); }
    };
    inline ActiveSlots Samplers(uint32_t mask) { return {mask & ((1u << kTextureStages) - 1)}; }

    /// The constant register files of the translated interface: pixel c0..c15, vertex c0..c63 or
    /// c0..c511 by the vertex record's `vconst`.
    constexpr uint32_t kPixelRows       = 20;
    /// Pixel constants c20..c115, for the records that declare `pext=` (the module-owned M3 shaders): a block after
    /// the large vertex class, so every other record keeps the layout it was translated for.
    constexpr uint32_t kPixelExtraRows  = 96;
    constexpr uint32_t kVertexRowsSmall = 64;
    constexpr uint32_t kVertexRowsLarge = 512;
    /// Retail character bodies skin with a 246-bone palette (3 rows a bone from c31), past the large class.
    constexpr uint32_t kVertexRowsXL    = 1024;

    enum class VertexProgram : uint32_t
    {
        FixedFunction = 0,
        Ui            = 1,
        FixedFunctionSemantic = 2,
        Translated    = 3,
        Count
    };

    enum class FragmentProgram : uint32_t
    {
        FixedFunction = 0,
        Ui            = 1,
        Desaturate    = 2,
        FixedFunctionTranslated = 3,
        Translated    = 4,
        OutlineEdge   = 5,
        Count
    };

    struct Stream
    {
        VkBuffer     buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;     ///< byte offset the stream starts at inside the buffer
        uint32_t     stride = 0;
    };

    /// One vertex attribute: where in which stream, and how it is encoded.
    struct Attribute
    {
        uint32_t binding = 0;        ///< the stream
        uint32_t offset  = 0;        ///< inside the vertex
        VkFormat format  = VK_FORMAT_UNDEFINED;
    };

    /// One texture stage: the image's view and id (texture::Image), its sampler key (CGxTexFlags
    /// bits 0-4 and 9-13) and whether the image is a cube map.
    struct Texture
    {
        VkImageView view       = VK_NULL_HANDLE;
        uint32_t    imageId    = 0;
        uint32_t    samplerKey = 0;
        bool        cube       = false;
    };

    // Version the infrequently touched portion of the vertex register file.
    // Never infer what a relative shader can read from the model's bone count.
    struct PaletteVersions {
        // A single bone writes c31..33. Do not rewrite the following
        // 94 registers per draw while their device versions stay unchanged.
        static constexpr unsigned starts[] = {34, 64, 128, 256, 512, 800, kVertexRowsXL};
        static constexpr unsigned segments = sizeof(starts)/sizeof(*starts) - 1;
        uint64_t value[segments] = {};
        void Dirty(unsigned first, unsigned last) {
            for (unsigned i = 0; i < segments; ++i)
                if (first < starts[i+1] && last >= starts[i]) ++value[i];
        }
    };

    /// One draw, as the device reads it off the engine.
    struct Draw
    {
        Stream    streams[kMaxStreams];
        uint32_t  streamCount = 0;
        Attribute attribs[kAttribCount];   ///< by EGxVertexAttrib; set where attribMask has the bit
        uint32_t  attribMask  = 0;

        bool     indexed     = false;
        VkBuffer indexBuffer = VK_NULL_HANDLE;   ///< 16-bit indices, bound at offset 0
        uint32_t firstIndex  = 0;
        int32_t  vertexOffset = 0;               ///< added to each index (CGxBatch::m_baseVertex)
        uint32_t rigidInstances = 1;
        bool allowRigidFallback = false; // caller retries with ordinary draws
        uint32_t count       = 0;                ///< indices when indexed, vertices otherwise

        uint32_t topology = 3;       ///< EGxPrim
        uint32_t blend    = 0;       ///< EGxBlend

        /// The render states that shape the pipeline, as D3D9 would see them after the master
        /// enables: the depth test (its compare op by the engine's GxRs_DepthFunc value: 0
        /// LESS_OR_EQUAL, 1 EQUAL, 2 GREATER_OR_EQUAL, 3 LESS), the depth write, the culling (0
        /// none, 1 the clockwise face, 2 the counter-clockwise face), the colour write mask (R 1, G
        /// 2, B 4, A 8), the fill mode.
        bool     depthTest  = false;
        bool     depthWrite = false;
        uint32_t depthFunc  = 0;
        uint32_t cull       = 0;
        uint32_t colourMask = 0xF;
        bool     wireframe  = false;

        /// The dynamic states: D3D9's DEPTHBIAS, as Vulkan's constant depth bias factor (units of
        /// the depth buffer's smallest step); D3D9's BLENDFACTOR, for the ConstantAlpha blend.
        float depthBias        = 0.0f;
        float blendConstant[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

        VertexProgram           vertex         = VertexProgram::FixedFunction;
        FragmentProgram         fragment       = FragmentProgram::FixedFunction;
        const manifest::Record* vertexRecord   = nullptr;   ///< with VertexProgram::Translated
        const manifest::Record* fragmentRecord = nullptr;   ///< with FragmentProgram::Translated

        /// The push constants (Shaders/Push.glsl): the transform (the row-major matrix, or c0..c3),
        /// the parameters (alpha reference, textured stages, colour ops, alpha ops) and the texture
        /// transforms of stages 0 and 1 (identity by default).
        float xform[16] = {};
        float params[4] = {};
        float tex[12]   = { 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };

        Texture  textures[kTextureStages];   ///< set where textureMask has the bit
        uint32_t textureMask = 0;

        /// The translated interface's constants: the vertex register file (vertexRows rows of four
        /// floats), the pixel register file (kPixelRows rows) and the misc row (alpha reference / 255,
        /// 0, colour op, alpha op). Read when either program is of the translated family.
        const PaletteVersions* versions = nullptr;
        const float* vertexRegs = nullptr;
        uint32_t     vertexRows = kVertexRowsSmall;
        const float* pixelRegs  = nullptr;
        const float* pixelExtra = nullptr;   ///< rows kPixelRows.. of the pixel file, when pixelExtraRows is not 0
        uint32_t     pixelExtraRows = 0;
        float        misc[4]    = {};

        VkViewport viewport = {};
        VkRect2D   scissor  = {};
    };

    /**
     * The shader modules, the descriptor set layouts, the pipeline cache, the per-slot descriptor
     * pools, the uniform ring and the constant stream. After memory::Init(), texture::Init() and
     * shaders::Init(). Idempotent.
     */
    bool Init();

    // On a restored world frame, grow one uniform chunk ahead of demand.
    void ReserveUniforms(uint32_t slot);

    /// Everything, after the device is idle. Before shaders::Shutdown(), texture::Shutdown() and
    /// memory::Shutdown().
    void Shutdown();

    /**
     * Records one draw into an open render pass: the pipeline for the draw's key (built on first
     * use), the descriptor sets of its textures and constants, the vertex and index buffers, the
     * viewport and scissor, the push constants, the draw call. Binds only what changed since the
     * last draw of the same command buffer and frame.
     *
     * @param VkCommandBuffer cmd : the frame's main command buffer, its pass open
     * @param VkRenderPass pass : the pass it is open on (the frame's RenderPass())
     * @param uint32 passGeneration : frame::PassGeneration(); a change discards every pipeline
     * @param uint64 serial : frame::Serial()
     * @param uint32 slot : frame::Slot(), which per-slot pools the frame uses
     * @return bool drawn : false when the draw could not be issued (logged once per reason)
     */
    bool Record(VkCommandBuffer cmd, VkRenderPass pass, uint32_t passGeneration, uint64_t serial, uint32_t slot, const Draw& draw);

    /**
     * Forgets what Record() believes is bound on the command buffer (pipeline, descriptor sets, vertex buffers, viewport, scissor,
     * push constants), so the next draw binds all of it again. Whoever records into the same command buffer behind Record()'s back
     * (the post passes of GxEffects) must call this after, or the engine's next draw skips a bind that no longer holds.
     */
    void ForgetBound();
    void FinishRigidJobs();

    struct Stats
    {
        uint64_t rigidDraws = 0;
        uint64_t rigidInstances = 0;
        uint64_t drawn          = 0;
        uint64_t skipped        = 0;   ///< draws refused for any reason below or a missing position
        uint64_t refusedKeys    = 0;   ///< draws whose pipeline could not be built (logged once per reason)
        uint64_t cubeMismatch   = 0;   ///< draws whose texture is not the kind the sampler slot wants
        uint64_t pipelineBuilds = 0;
        uint32_t pipelines      = 0;   ///< live
        uint32_t samplers       = 0;   ///< live
        uint32_t layouts        = 0;   ///< distinct sampler-slot sets
        uint64_t descriptorSets = 0;   ///< set-0 sets allocated over the session
        uint64_t descriptorHits = 0;   ///< draws that reused a set
        uint64_t descriptorRetained = 0; ///< first reuse from an earlier frame in this slot
        uint64_t descriptorFull = 0;   ///< draws refused because the frame's pool was exhausted
        uint64_t regsSlices     = 0;   ///< uniform slices written
        uint64_t regsReused     = 0;   ///< draws that bound the previous slice again
        uint64_t recentHits = 0, rebased = 0;
        uint64_t noPushDraws = 0;
        uint64_t regsSaved      = 0;
        uint64_t regsBytes      = 0;
        uint64_t regsFull       = 0;   ///< draws refused because the frame's uniform ring was exhausted
    };
    void GetStats(Stats& out);
}
