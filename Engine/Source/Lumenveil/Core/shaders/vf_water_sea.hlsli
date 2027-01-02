// Not in Lumenveil: the open sea's swell, the same sum the ships ride and the sea's vertex shader draws
// (WoW/Source/WorldClient/HD/SeaSwell.h). World positions, yards.
float4 cSea[5] : register(c80);
float4 cSeaNodes[21] : register(c136);

float SeaNode(int n)
{
    return cSeaNodes[n / 4][n % 4];
}

// How much of the swell there is here (SeaSwell::Strength).
float SeaStrength(float2 p)
{
    float u = saturate((length(p - cSea[0].xy) - cSea[1].w) * cSea[0].w);
    float2 g = clamp((p - cSea[4].xy) * cSea[4].z, 0, 7.999);
    float2 cell = floor(g);
    float2 f = g - cell;
    f = f * f * (3 - 2 * f);
    int n = int(cell.x * 9 + cell.y);
    return lerp(lerp(SeaNode(n), SeaNode(n + 1), f.y), lerp(SeaNode(n + 9), SeaNode(n + 10), f.y), f.x) *
           (1 - u * u * (3 - 2 * u)) * cSea[0].z;
}

float SeaHeight(float2 p, float strength)
{
    float h = 1.5 * sin(dot(p, float2(0.0295695, 0.0295927)) - cSea[1].x) +
              0.7 * sin(dot(p, float2(0.0127952, 0.0727896)) - cSea[1].y) +
              0.2 * sin(dot(p, float2(0.1430881, -0.0436878)) - cSea[1].z);
    float crest = 0.5 + 0.5 * sin(dot(p, float2(0.0565643, 0.0565907)) - cSea[2].x);
    crest *= crest;
    crest *= crest;
    float along = 0.65 + 0.35 * sin(dot(p, float2(-0.0199730, 0.0199856)) + cSea[2].z);
    return (h + cSea[2].y * (crest * along - 0.18)) * strength;
}

// 1 on the sea itself, 0 on other water in reach: a river or lake does not lie at the swell's height.
float SeaShare(float z, float height, float strength)
{
    return 1 - saturate(abs(z - height) - 1 - 0.4 * strength);
}
