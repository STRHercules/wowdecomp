#include "vf_common.hlsli"
#include "vf_water_surface.hlsli"
#include "vf_water_sea.hlsli"

// Not in Lumenveil: white water on a moving sea, as Azeroth Remastered draws it (HdWaterShaders.h): the breaking
// crests, the splash at a ship's bow, the boil under her stern and the wake where she has sailed (ShipWake.h).
// rgb = the scene's light (linear), w = 1 when the client's own fog is on the scene
float4 cFoamLight : register(c85);
float4 cHulls[48] : register(c88);

sampler2D sWake : register(s3);

static const float kFoamWaterMargin = 0.01;

float FoamHash(float2 i)
{
    i = frac(i / 289) * 289;
    return frac(sin(dot(i, float2(12.9898, 78.233))) * 43758.5453);
}

float FoamValue(float2 p)
{
    float2 i = floor(p);
    float2 f = p - i;
    f = f * f * (3 - 2 * f);
    return lerp(lerp(FoamHash(i), FoamHash(i + float2(1, 0)), f.x),
                lerp(FoamHash(i + float2(0, 1)), FoamHash(i + float2(1, 1)), f.x), f.y);
}

float FoamNoise(float2 p, float t)
{
    float2 w = p + float2(FoamValue(p * 0.23 + 7), FoamValue(p * 0.23 + 31)) * 2.4;
    return FoamValue(w * 0.55 + t * 0.07) * 0.5 + FoamValue(w * 1.35 - t * 0.11) * 0.32 +
           FoamValue(w * 3.4 + t * 0.19) * 0.18;
}

// The water a moving ship throws up at her bow and under her stern.
float ShipWater(int ship, float2 p)
{
    float4 place = cHulls[ship * 6];
    float4 span = cHulls[ship * 6 + 1];
    float speed = saturate(span.w - 1);
    float2 off = p - place.xy;
    float ahead = dot(off, place.zw);
    float side = abs(off.y * place.z - off.x * place.w - span.z);
    float len = 11 / max(span.y, 0.001);
    float beam = cHulls[ship * 6 + 2].w + 0.6;
    float fromBow = span.x + len - ahead;
    float astern = span.x - ahead;
    float boil = saturate(1.6 - 1.6 * side / (beam * 0.75 + max(astern, 0) * 0.1)) * saturate(astern * 0.25 + 1) *
                 exp(-max(astern, 0) / 7);
    float taper = saturate(fromBow / (0.35 * len));
    float splash = saturate(1 - (side - beam * taper) / (0.8 + 2.4 * speed)) * saturate(fromBow + 2) *
                   saturate(1 - (fromBow - 0.3 * len) / (0.55 * len));
    return max(boil, splash) * saturate(speed * 2.5);
}

float4 main(float2 vpos : VPOS) : COLOR0
{
    float2 pixel = vpos + 0.5;
    [branch] if (!(ViewZBefore(pixel) > ViewZAfter(pixel) + kFoamWaterMargin))
        return 0;
    WaterSurface s = ReadGeometry(pixel);
    float2 p = CameraPositionWorld().xy + s.relative.xy;
    float share = SeaShare(CameraPositionWorld().z + s.relative.z, SeaHeight(p));
    [branch] if (share <= 0)
        return 0;
    float t = cSea[2].w;

    float made = max(max(max(ShipWater(0, p), ShipWater(1, p)), max(ShipWater(2, p), ShipWater(3, p))),
                     max(max(ShipWater(4, p), ShipWater(5, p)), max(ShipWater(6, p), ShipWater(7, p))));
    float4 trail = 0;
    float2 wakeUv = (p + cSea[3].xy) * cSea[3].z;
    [branch] if (cSea[3].w > 0.5 && all(saturate(wakeUv) == wakeUv))
        trail = tex2Dlod(sWake, float4(wakeUv, 0, 0));

    float crest = 0.5 + 0.5 * sin(dot(p, float2(0.0565643, 0.0565907)) - cSea[2].x);
    crest *= crest;
    crest *= crest;
    crest *= 0.65 + 0.35 * sin(dot(p, float2(-0.0199730, 0.0199856)) + cSea[2].z);
    float away = saturate((length(p - cSea[0].xy) - cSea[1].w) * cSea[0].w);
    float cap = saturate((crest - 0.62) * 3) * saturate(cSea[2].y * 0.5 - 0.9) * (1 - away);
    [branch] if (made + trail.r + trail.g + cap <= 0.01)
        return 0;

    // foam breaks into patches as it thins: dense water is solid white, old water only a lace
    float froth = FoamNoise(p, t);
    made = saturate((made * 1.5 + froth - 1.05) * 2.2) * saturate(made * 3);
    float churn = saturate((trail.r * 1.25 + froth - 1.02) * 2) * saturate(trail.r * 2.5);
    float arms = saturate((trail.g * 1.1 + froth - 0.98) * 2) * saturate(trail.g * 2.5);
    made = max(made, max(churn, arms * 0.85));
    float2 lines = p * 2.1 + float2(sin(p.y * 0.9 + t * 0.6283185), cos(p.x * 0.8 - t * 0.6283185)) * 1.4;
    float web = (sin(lines.x + 1.3 * sin(lines.y * 0.7)) + sin(lines.y * 1.1 - t * 0.9424778 + 1.3 * sin(lines.x * 0.6))) * 0.5;
    float lace = saturate(1 - abs(web) * 2.2);
    float amount = max(made * (0.55 + 0.45 * froth), cap * (0.3 + 0.7 * lace)) * share;

    float3 white = pow(saturate(cFoamLight.rgb * 1.6 + 0.01), 1 / 2.2);
    white = lerp(white, cSkyHorizon.rgb, cFoamLight.w * StockFogShare(s.surfaceZ * s.rayLength));
    return float4(white * amount, amount);
}
