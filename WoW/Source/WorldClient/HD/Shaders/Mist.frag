// Morning mist, banks of rolling fog, and the white air of a blizzard: a march through what lies on the land, over the
// finished world and hidden by its depth. See HdMist.cpp; MistView.h lays out the constants from row 6.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Noise;
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(set = 0, binding = 2) uniform sampler2D Land;       // HdLand.h
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[17]; };
layout(location = 0) out vec4 result;       // premultiplied

#define cFog c[6].rgb
#define cMist c[6].w
#define cLight c[7].rgb
#define cHaze c[7].w
#define cSun c[8].xyz
#define cBanks int(c[8].w)
#define cEye c[9].xyz           // in the world
#define cSpan c[9].w            // yards the land's map repeats after
#define cDrift c[10].xy
#define cTop c[10].z            // nothing lies above this, world
#define cNear c[10].w           // yards around the camera kept clear, as inside a house
#define cTime c[2].w
const int kFirstBank = 11, kSteps = 18;
const float kFar = 620.0;

float noise(vec3 p)
{
    vec3 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    vec2 two = textureLod(Noise, (i.xy + vec2(37.0, 17.0) * i.z + f.xy + 0.5) / 256.0, 0.0).rg;
    return mix(two.x, two.y, f.z);
}

void main()
{
    vec2 pixel = gl_FragCoord.xy;
    vec2 at = (pixel - c[0].xy) / c[0].zw * c[1].xy + c[1].zw;
    vec3 dir = at.x * c[3].xyz + at.y * c[4].xyz + c[5].xyz;
    float stretch = length(dir);
    dir /= stretch;
    float depth = texelFetch(DepthTex, ivec2(pixel), 0).r;
    float solid = depth >= c[2].z ? 1.0e9 : c[2].y / (depth - c[2].x) * stretch;    // yards to what is there
    float grain = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
    float from = cNear, to = min(solid, kFar), over = cTop - cEye.z;
    if (dir.z > 1.0e-4) to = min(to, over / dir.z);
    else if (dir.z < -1.0e-4) from = max(from, over / dir.z);
    else if (over < 0.0) discard;
    if (to <= from) discard;

    float toward = max(dot(dir, cSun), 0.0);
    vec3 lit = cFog * 0.90 + cLight * (0.12 + 0.24 * pow(toward, 5.0) * exp(-cHaze * 200.0));
    vec3 light = vec3(0.0);
    float left = 1.0, before = from;
    for (int s = 0; s < kSteps && left > 0.02; ++s) {
        // Finer steps near by, where one sees them.
        float part = (float(s) + 1.0) / float(kSteps), end = from + (to - from) * part * sqrt(part), pace = end - before;
        float t = before + pace * grain;
        before = end;
        vec3 p = cEye + dir * t;
        vec4 land = textureLod(Land, p.xy / cSpan, 0.0);
        float h = p.z - land.x;
        if (h < -5.0) continue;                                 // under the ground: a cave
        float up = max(h, 0.0);
        // Most of the air has none: know it before the noise is looked up.
        float bank = 0.0;
        if (up < 70.0) {
            for (int n = 0; n < cBanks; ++n) {
                vec4 b = c[kFirstBank + n];                     // about the camera; radius, amount
                bank = max(bank, b.w * (1.0 - smoothstep(0.70, 1.0, length(p.xy - cEye.xy - b.xy) / b.z - 0.225)));
            }
        }
        bool low = cMist > 0.0 && up < 21.0;
        if (bank <= 0.0 && !low && (cHaze <= 0.0 || up > 230.0)) continue;
        vec2 carried = p.xy - cDrift;
        float big = noise(vec3(carried / 46.0, p.z / 17.0 + cTime * 0.030));
        float lump = big * 0.64 + noise(vec3((carried - cDrift * 0.35) / 14.0, p.z / 7.0 - cTime * 0.055)) * 0.36;
        float sound = land.w * smoothstep(-5.0, -1.0, h);
        float pool = clamp(land.y * 0.80 + land.z * 0.85 + 0.10, 0.0, 1.0);
        // It lies in patches with clear air between them, each with a top of its own that billows.
        float patches = smoothstep(0.30, 0.62, noise(vec3(carried / 95.0, 3.7 + cTime * 0.012)) + 0.12 * pool);
        float brim = mix(0.8, 8.5, pool) * (0.10 + 1.9 * lump * lump) * (0.35 + 0.90 * patches);
        float lies = 1.0 - smoothstep(brim * 0.35, brim, up);
        float thick = cMist * sound * pool * patches * lies * (0.35 + 1.3 * lump) * 0.075;
        float crest = cMist * patches * smoothstep(0.0, 1.0, up / max(brim, 0.1)) * lies;
        if (bank > 0.0) {
            bank = 0.0;                                         // again, its edge ragged
            for (int n = 0; n < cBanks; ++n) {
                vec4 b = c[kFirstBank + n];
                bank = max(bank, b.w * (1.0 - smoothstep(0.70, 1.0, length(p.xy - cEye.xy - b.xy) / b.z + (big - 0.5) * 0.45)));
            }
            // Its top billows and it thins out toward it; hills stand out of it.
            float top = (5.0 + 30.0 * bank) * (0.12 + 1.9 * lump * lump) * (0.70 + 0.30 * land.y);
            float rolls = 1.0 - smoothstep(top * 0.50, top, up);
            thick += sound * bank * rolls * (0.25 + 1.5 * lump) * 0.045;
            crest = max(crest, bank * smoothstep(0.0, 1.0, up / max(top, 0.1)) * rolls);
        }
        thick += cHaze * (1.0 - smoothstep(70.0, 230.0, up)) * (0.45 + 1.1 * lump);
        if (thick <= 0.0) continue;
        thick *= smoothstep(0.0, 9.0, t - cNear * 0.6);         // not on the lens
        float keep = exp(-thick * pace);
        light += left * (1.0 - keep) * lit * (0.80 + 0.22 * lump + 0.42 * crest);
        left *= keep;
    }
    if (left > 0.998) discard;
    result = vec4(max(light + (grain - 0.5) / 255.0, 0.0), 1.0 - left);
}
