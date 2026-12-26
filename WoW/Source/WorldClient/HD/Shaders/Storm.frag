// The far storms: dark cloud with rain hanging under it, lit from inside by its lightning, and the bolts. Over the
// finished world, hidden by its depth. See HdStorm.cpp; StormView.h lays out the constants from row 6.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Noise;
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[108]; };
layout(location = 0) out vec4 result;       // premultiplied

#define cFog c[6].rgb
#define cStorms int(c[6].w)
#define cLight c[7].rgb
#define cBolts int(c[7].w)
#define cTint c[8].rgb
#define cBase c[8].w
#define cTime c[2].w
#define cEye c[107]         // a hurricane's: its middle, its radius
const int kFirstStorm = 9, kFirstBolt = 17, kJoints = 29, kSteps = 20;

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
    vec3 colour = vec3(0.0);
    float through = 1.0;

    for (int n = 0; n < cStorms; ++n) {
        vec4 where = c[kFirstStorm + 2 * n], how = c[kFirstStorm + 2 * n + 1];
        float wide = where.z * 1.25, top = cBase + how.y;
        // The ray's way through the storm's cylinder.
        float a = max(dot(dir.xy, dir.xy), 1.0e-6), b = dot(dir.xy, where.xy), d = b * b - a * (dot(where.xy, where.xy) - wide * wide);
        if (d <= 0.0) continue;
        d = sqrt(d);
        float from = max((b - d) / a, 0.0), to = min((b + d) / a, solid);
        if (dir.z > 1.0e-4) to = min(to, top / dir.z);
        else if (dir.z < -1.0e-4) to = min(to, (cBase - 420.0) / dir.z);
        if (dot(cEye.xy, cEye.xy) < cEye.z * cEye.z) {
            // From inside it one sees the wall, not what is behind that.
            float e = dot(dir.xy, cEye.xy);
            from = max(from, (e + sqrt(max(e * e - a * (dot(cEye.xy, cEye.xy) - cEye.z * cEye.z), 0.0))) / a * 0.92);
            to = min(to, from + 900.0);
        }
        if (to <= from) continue;
        float pace = (to - from) / float(kSteps);
        vec3 light = vec3(0.0);
        float left = 1.0;
        for (int s = 0; s < kSteps && left > 0.02; ++s) {
            float t = from + (float(s) + grain) * pace;
            vec3 p = dir * t;
            vec2 off = p.xy - where.xy;
            float out1 = length(off) / where.z, h = (p.z - cBase) / how.y;
            vec3 q = vec3(off, p.z - cBase);
            float big = noise(q / 330.0 + vec3(how.zw, cTime * 0.006));
            float body = 1.0 - smoothstep(0.50, 1.00, out1 + (big - 0.5) * 0.5);
            if (cEye.z > 0.0) body *= smoothstep(0.92, 1.35, length(p.xy - cEye.xy) / cEye.z + (big - 0.5) * 0.35);
            if (body <= 0.0) continue;
            vec3 fine = q / 125.0 + vec3(how.wz, cTime * 0.012);
            float middle = noise(fine), lump = big * 0.48 + middle * 0.34 + noise(q / 47.0 + how.zwz) * 0.18;
            // A heap, flat below and domed above, that the noise eats into from outside: hard-edged billows.
            float dome = body * (1.0 - smoothstep(0.35, 0.95, h + out1 * 0.30));
            float cloud = smoothstep(0.0, 0.16, dome - (1.0 - lump) * 0.62) * smoothstep(-0.05, 0.02, h + (lump - 0.5) * 0.10);
            // Rain falls in shafts, thinner towards the ground.
            float shaft = noise(vec3(off / 95.0 + p.z * 0.0012, how.z)) * 0.7 + noise(vec3(off / 31.0 + p.z * 0.003, how.w)) * 0.3;
            float rain = how.x * (1.0 - smoothstep(0.45, 0.95, out1 + (big - 0.5) * 0.3)) * smoothstep(0.2, 0.75, shaft) * (1.0 - smoothstep(-0.02, 0.10, h));
            float cloudy = cloud * 0.0075, wet = rain * 0.0021;
            float thick = cloudy + wet;
            if (thick <= 0.0) continue;
            float keep = exp(-thick * pace);
            vec3 cloudColour = mix(cFog * 0.30, cFog * 0.55 + cLight * 0.38, clamp(smoothstep(-0.05, 0.75, h) + (middle - noise(fine + vec3(0.25, 0.15, 0.55))) * 0.85, 0.0, 1.0));
            vec3 body3 = (cloudColour * cloudy + cFog * 0.62 * wet) / thick * cTint;
            for (int k = 0; k < cBolts; ++k) {
                vec4 bolt = c[kFirstBolt + k * (1 + kJoints)];
                vec3 e = (p - bolt.xyz) / vec3(260.0, 260.0, 200.0);
                body3 += vec3(0.72, 0.80, 1.0) * (abs(bolt.w) * 0.9 * exp(-dot(e, e)) * (0.35 + 0.9 * lump));
            }
            body3 = mix(cFog, body3, exp(-t / 9000.0));             // the air between
            light += left * (1.0 - keep) * body3;
            left *= keep;
        }
        float shown = where.w;
        colour = colour * (1.0 - (1.0 - left) * shown) + light * shown;
        through *= 1.0 - (1.0 - left) * shown;
    }

    // The bolts to the ground: a thin white channel in a blue glow.
    for (int k = 0; k < cBolts; ++k) {
        int first = kFirstBolt + k * (1 + kJoints);
        float bright = c[first].w;
        if (bright <= 0.0) continue;
        float glow = 0.0, core = 0.0;
        for (int j = 1; j < kJoints; ++j) {
            float piece = c[first + j].w;
            if (piece <= 0.0) continue;
            vec3 a = c[first + j].xyz, e = c[first + j + 1].xyz - a;
            // Where the ray and the piece of the bolt pass closest.
            float de = dot(dir, e), da = dot(dir, a), ee = dot(e, e), ea = dot(e, a);
            float s = clamp((de * da - ea) / max(ee - de * de, 1.0e-3), 0.0, 1.0);
            vec3 p = a + e * s;
            float t = dot(p, dir);
            if (t <= 1.0 || t > solid) continue;
            float off = length(p - dir * t), size = max(0.55, t * c[1].w * 1.5 / c[0].w);
            size *= 0.4 + 0.6 * piece;
            core = max(core, piece * (1.0 - smoothstep(size * 0.5, size * 1.4, off)));
            float halo = off / (7.0 + t * 0.008);
            glow = max(glow, piece * (exp(-halo * halo * 2.0) * 0.22 + exp(-halo) * 0.12));
        }
        colour += (vec3(1.0, 0.98, 1.0) * core + vec3(0.50, 0.60, 1.0) * glow) * bright;
    }
    if (through > 0.9995 && dot(colour, colour) == 0.0) discard;
    result = vec4(max(colour + (grain - 0.5) / 255.0, 0.0), 1.0 - through);
}
