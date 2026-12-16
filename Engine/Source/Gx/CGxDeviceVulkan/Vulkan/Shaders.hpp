// SPIR-V modules read from the translated-shader folder, created once and cached by path.
#pragma once

#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Vk.hpp"

// The translated modules live where the manifest does (<folder>/vertex/<md5>.spv,
// <folder>/pixel/<md5>.spv), named by the manifest's spv paths. This module reads one, checks it is
// SPIR-V, creates the VkShaderModule once and remembers it by path; a failure is remembered too, so a
// missing file costs one open per session and not one per draw. Render thread only.
namespace gxvk::vk::shaders
{
    /**
     * Prepares the cache for the live device. Idempotent.
     *
     * @param const char* folder : the folder the manifest's spv paths are relative to
     * @return bool ok : false without a live context
     */
    bool Init(const char* folder);

    /// Destroys every module. After the device is idle, after the pipelines are gone.
    void Shutdown();

    /**
     * The module for <folder>/<relative>, created on first use.
     *
     * @param const char* relative : a manifest spv path, forward or back slashes
     * @return VkShaderModule module : VK_NULL_HANDLE when the file is missing or not SPIR-V (logged
     *         once per path), or when the cache is full
     */
    VkShaderModule Get(const char* relative);
    bool WithoutPush(const char* relative);
    bool RigidProjection(const char* relative);
    bool PreservesDepth(const char* relative);
    bool CanRebase(const char* relative);
    // Folding a vertex buffer offset into baseVertex changes the built-in
    // index values. Reject any module mentioning these, including member
    // decorations. Reject extended decoration mechanisms conservatively.
    inline bool IndependentOfVertexIndex(const uint32_t* words, size_t count) {
        if (!words || count <= 5 || words[0] != 0x07230203u || words[4]) return false;
        bool vertex = false;
        for (size_t i = 5; i < count; ) {
            const unsigned length = words[i] >> 16, op = words[i] & 65535u;
            if (!length || length > count-i) return false;
            if (op == 15 && length >= 5 && words[i+1] == 0) vertex = true;
            if (op == 332 || op == 5632 || op == 5633) return false;
            if (op == 71 || op == 72) {
                const unsigned at = op == 71 ? 2 : 3;
                if (length <= at) return false;
                if (words[i+at] == 11) {
                    if (length <= at+1) return false;
                    const auto builtin = words[i+at+1];
                    if (builtin == 5 || builtin == 42 || builtin == 4424) return false;
                }
            }
            i += length;
        }
        return vertex;
    }

    // SPIR-V OpTypePointer, OpTypeForwardPointer and OpVariable carry
    // storage classes. Unknown or malformed input keeps ordinary pushes.
    inline bool NoPushStorage(const uint32_t* words, size_t count) {
        if (!words || count <= 5 || words[0] != 0x07230203u || words[4]) return false;
        bool entry = false;
        for (size_t i = 5; i < count; ) {
            const unsigned length = words[i] >> 16, op = words[i] & 65535u;
            if (!length || length > count-i) return false;
            if (op == 15 && length >= 4) entry = true;
            if ((op == 32 || op == 39) && (length < 3 || words[i+2] == 9)) return false;
            if (op == 59 && (length < 4 || words[i+3] == 9)) return false;
            i += length;
        }
        return entry;
    }

    struct Stats
    {
        uint32_t loaded = 0;
        uint32_t failed = 0;
        uint64_t bytes  = 0;
    };
    void GetStats(Stats& out);
}
