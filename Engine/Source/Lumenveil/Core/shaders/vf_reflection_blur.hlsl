// Not in Lumenveil: spreads what wet ground reflects over the ground around it, as far as its roughness would, so a wall
// or a trunk leaves a soft shade and not its outline. The reflection's alpha is 1 + the spread in yards, 0 for none.
#include "vf_common.hlsli"

float4 cBlur : register(c9);

sampler2D sDepth : register(s0);
sampler2D sReflection : register(s1);
sampler2D sSmoothNormals : register(s2);

static const float kPlaneTolerance = 0.3;
static const float kMinSpreadPixels = 0.5;
static const float2 kTaps[8] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1),
                                 float2(1, 1), float2(-1, 1), float2(1, -1), float2(-1, -1) };

float2 UvAt(float2 pixel)
{
    return (pixel - ViewportOrigin()) / ViewportSize();
}

float4 main(float2 targetPixel : VPOS) : COLOR0
{
    float2 pixel = ViewportOrigin() + targetPixel + 0.5;
    float4 own = tex2Dlod(sReflection, float4(UvAt(pixel), 0, 0));
    float viewZ = LinearDepth(SampleDepth(sDepth, pixel));
    float yards = (own.a - 1) * cBlur.x;
    [branch] if (own.a <= 0 || yards * cBlur.y < kMinSpreadPixels * viewZ)
        return own;
    float3 surface = ViewRayAtUnitDepth(pixel) * viewZ;
    float3 normal = tex2Dlod(sSmoothNormals, float4(UvAt(pixel), 0, 0)).xyz;
    float3 side = normalize(cross(normal, abs(normal.z) < 0.9 ? float3(0, 0, 1) : float3(1, 0, 0)));
    float3 ahead = cross(normal, side);
    float3 sum = own.rgb * 4;
    float weights = 4;
    [unroll] for (int k = 0; k < 8; k++)
    {
        float3 aim = surface + (side * kTaps[k].x + ahead * kTaps[k].y) * yards;
        float2 tap = floor(ViewToPixel(aim)) + 0.5;
        [branch] if (aim.z > 0.1 && all(tap > ViewportOrigin()) && all(tap < ViewportOrigin() + ViewportSize()))
        {
            float4 other = tex2Dlod(sReflection, float4(UvAt(tap), 0, 0));
            float3 offset = ViewRayAtUnitDepth(tap) * LinearDepth(SampleDepth(sDepth, tap)) - surface;
            float off = abs(dot(offset, normal)) / (kPlaneTolerance * yards + 0.002 * viewZ);
            float weight = (other.a > 0 ? 1 : 0) * (k < 4 ? 2 : 1) * saturate(1 - off * off);
            sum += other.rgb * weight;
            weights += weight;
        }
    }
    return float4(sum / weights, own.a);
}
