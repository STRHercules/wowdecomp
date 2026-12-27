// Not in Lumenveil: the depth gives one direction per triangle, so light drew the triangles of the ground and of models.
// The first pass writes those directions; the next ones average them over the surface, except across sharp corners.
#include "vf_common.hlsli"
#include "vf_surface_normal.hlsli"

float4 cSmoothStep : register(c9);

sampler2D sNormals : register(s1);

static const float kCornerSine = 0.75;
static const float kDepthNoisePerViewZ = 0.0005;
static const float2 kTaps[8] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1),
                                 float2(1, 1), float2(-1, 1), float2(1, -1), float2(-1, -1) };

float StepYards()
{
    return cSmoothStep.x;
}

float4 NormalAt(float2 pixel)
{
    return tex2Dlod(sNormals, float4((pixel - ViewportOrigin()) / ViewportSize(), 0, 0));
}

float4 main(float2 targetPixel : VPOS) : COLOR0
{
    float2 pixel = ViewportOrigin() + targetPixel + 0.5;
    float depth = SampleDepth(sDepth, pixel);
    [branch] if (BeyondFarClip(depth))
        return 0;
    float3 surface = ViewRayAtUnitDepth(pixel) * LinearDepth(depth);
    [branch] if (StepYards() <= 0)
        return SurfaceNormal(pixel, surface);

    float4 own = NormalAt(pixel);
    [branch] if (own.w > 0)
        return own;
    float3 side = normalize(cross(own.xyz, abs(own.z) < 0.9 ? float3(0, 0, 1) : float3(1, 0, 0)));
    float3 ahead = cross(own.xyz, side);
    float3 sum = own.xyz * 4;
    [unroll] for (int k = 0; k < 8; k++)
    {
        float3 aim = surface + (side * kTaps[k].x + ahead * kTaps[k].y) * StepYards();
        float2 tap = floor(ViewToPixel(aim)) + 0.5;
        [branch] if (aim.z > 0.1 && all(tap > ViewportOrigin()) && all(tap < ViewportOrigin() + ViewportSize()))
        {
            float4 other = NormalAt(tap);
            float3 offset = ViewPositionAt(tap) - surface;
            // The sine of the bend between the two places, the same seen from either, so a smoothed edge meets in the middle.
            float bend = max(abs(dot(offset, own.xyz)) + abs(dot(offset, other.xyz)) - kDepthNoisePerViewZ * surface.z, 0) /
                         max(length(offset), 1e-3);
            float flat = saturate(1 - bend * bend / (kCornerSine * kCornerSine));
            sum += other.xyz * ((other.w > 0 ? 0 : 1) * (k < 4 ? 2 : 1) * flat * flat);
        }
    }
    return float4(normalize(sum), 0);
}
