// The Milky Way and the nebulae over the whole celestial sphere, once into a map: right ascension across, declination
// down. See HdNightSky.cpp.
#version 450
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[1]; };
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 result;

const float kPi = 3.14159265;

float Hash(vec3 p)
{
    uvec3 q = uvec3(ivec3(p)) * uvec3(1597334673u, 3812015801u, 2798796415u);
    uint n = (q.x ^ q.y ^ q.z) * 1597334673u;
    n = (n ^ (n >> 15)) * 2246822519u;
    return float(n ^ (n >> 13)) / 4294967295.0;
}

float Noise(vec3 p)
{
    vec3 i = floor(p), f = p - i;
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    return mix(mix(mix(Hash(i), Hash(i + vec3(1, 0, 0)), f.x), mix(Hash(i + vec3(0, 1, 0)), Hash(i + vec3(1, 1, 0)), f.x), f.y),
        mix(mix(Hash(i + vec3(0, 0, 1)), Hash(i + vec3(1, 0, 1)), f.x), mix(Hash(i + vec3(0, 1, 1)), Hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

float Fbm(vec3 p, int octaves)
{
    float sum = 0.0, share = 0.5;
    // c[0].x is 0: a count the driver cannot know keeps it from unrolling every loop, which took it seconds.
    octaves += int(c[0].x);
    for (int n = 0; n < octaves; ++n) {
        sum += share * Noise(p);
        p = mat3(0.0, 1.6, 1.2, -1.6, 0.72, -0.96, -1.2, -0.96, 1.28) * p + 17.3;
        share *= 0.5;
    }
    return sum / (1.0 - 2.0 * share);
}

vec3 At(float ascension, float declination)
{
    vec2 a = radians(vec2(ascension, declination));
    return vec3(cos(a.x) * cos(a.y), sin(a.x) * cos(a.y), sin(a.y));
}

// Thin bright threads where the noise crosses its middle.
float Threads(vec3 p, int octaves) { return pow(1.0 - abs(2.0 * Fbm(p, octaves) - 1.0), 7.0); }

// A cloud of gas: a soft body, brighter billows and threads in it and dark lanes across; one colour in its thin parts,
// another in its heart, a third where a second gas lies.
vec3 Nebula(vec3 dir, vec3 centre, float size, vec3 thin, vec3 heart, vec3 second, float seed)
{
    float near = acos(clamp(dot(dir, centre), -1.0, 1.0)) / radians(size);
    if (near > 1.9) return vec3(0.0);
    vec3 p = dir * (40.0 / size) + seed;
    vec3 warp = vec3(Fbm(p, 4), Fbm(p + 31.0, 4), Fbm(p + 67.0, 4)) - 0.5;
    float shape = near + 1.7 * (Fbm(p * 0.8 + warp + 7.0, 4) - 0.5);
    float body = exp(-2.4 * max(shape, 0.0) * max(shape, 0.0)) * smoothstep(1.9, 1.1, near);
    float gas = Fbm(p * 1.7 + warp * 3.0, 7);
    float billows = smoothstep(0.30, 0.78, gas);
    float threads = Threads(p * 1.5 + warp * 2.2 + 11.0, 6);
    float lanes = smoothstep(0.50, 0.70, Fbm(p * 2.1 + warp * 3.6 + 43.0, 6));
    float dense = body * (0.16 + 0.95 * billows * billows + 0.55 * threads * body) * (1.0 - 0.80 * lanes);
    vec3 colour = mix(thin, heart, smoothstep(0.10, 0.62, dense));
    colour = mix(colour, second, 0.65 * smoothstep(0.48, 0.66, Fbm(p * 0.9 + 91.0, 4)));
    return colour * dense;
}

struct Cloud {
    vec3 place;         // right ascension, declination, size: degrees
    vec2 look;          // seed, brightness
    vec3 thin, heart, second;
};
const Cloud kClouds[6] = Cloud[](
    Cloud(vec3(48.0, 8.0, 15.0), vec2(3.0, 0.36), vec3(0.45, 0.12, 0.42), vec3(1.0, 0.45, 0.55), vec3(0.95, 0.62, 0.30)),
    Cloud(vec3(128.0, 58.0, 17.0), vec2(19.0, 0.32), vec3(0.08, 0.30, 0.50), vec3(0.45, 0.95, 0.92), vec3(0.30, 0.42, 1.0)),
    Cloud(vec3(172.0, 14.0, 14.0), vec2(37.0, 0.36), vec3(0.28, 0.15, 0.62), vec3(0.76, 0.56, 1.0), vec3(0.95, 0.40, 0.75)),
    Cloud(vec3(256.0, 20.0, 17.0), vec2(53.0, 0.34), vec3(0.12, 0.22, 0.62), vec3(0.95, 0.52, 0.82), vec3(0.35, 0.75, 1.0)),
    Cloud(vec3(328.0, 6.0, 14.0), vec2(71.0, 0.33), vec3(0.05, 0.34, 0.30), vec3(0.62, 1.0, 0.66), vec3(0.25, 0.60, 0.95)),
    Cloud(vec3(292.0, 62.0, 13.0), vec2(89.0, 0.28), vec3(0.46, 0.16, 0.10), vec3(1.0, 0.74, 0.40), vec3(0.85, 0.30, 0.42)));

void main()
{
    vec3 dir = At(uv.x * 360.0, 90.0 - uv.y * 180.0);
    vec3 pole = normalize(vec3(0.48, -0.62, 0.62));      // NightSky::GalacticPole
    vec3 centre = normalize(cross(pole, vec3(0.2, 0.3, 1.0)));

    vec3 warp = vec3(Fbm(dir * 3.0, 5), Fbm(dir * 3.0 + 23.0, 5), Fbm(dir * 3.0 + 51.0, 5)) - 0.5;
    float off = dot(dir, pole) + 0.12 * warp.x;
    float bulge = smoothstep(0.45, 1.0, dot(dir, centre));
    float width = 0.11 + 0.10 * bulge;
    float band = exp(-off * off / (width * width));
    float haze = exp(-off * off / 0.10);
    float knots = smoothstep(0.30, 0.74, Fbm(dir * 8.0 + warp * 3.0, 7));
    // The dark rift along the middle, torn at its edges, with side arms.
    float torn = Fbm(dir * 7.0 + warp * 4.0 + 40.0, 7) - 0.5;
    float rift = smoothstep(0.052 + 0.02 * bulge, 0.0, abs(off + 0.35 * torn * 0.5) - 0.10 * torn) * smoothstep(0.36, 0.60, Fbm(dir * 3.5 + 71.0, 5) + 0.15 * bulge);
    float arms = smoothstep(0.52, 0.72, Fbm(dir * 11.0 + warp * 5.0 + 90.0, 7));
    float glow = (band * (0.30 + 1.05 * knots) + 0.13 * haze) * (0.70 + 0.80 * bulge) * (1.0 - 0.82 * rift) * (1.0 - 0.55 * arms);
    vec3 sky = glow * 0.30 * mix(vec3(0.58, 0.68, 1.0), vec3(1.0, 0.82, 0.64), clamp(0.15 + 0.85 * bulge * band, 0.0, 1.0));
    // Pink star nurseries strung along it.
    sky += vec3(0.42, 0.10, 0.20) * band * smoothstep(0.64, 0.80, Fbm(dir * 13.0 + 120.0, 6)) * (1.0 - rift);

    // One call in a loop: six in a row took the driver seconds to compile.
    for (int n = 0; n < 6 + int(c[0].x); ++n) {
        Cloud k = kClouds[n];
        sky += k.look.y * Nebula(dir, At(k.place.x, k.place.y), k.place.z, k.thin, k.heart, k.second, k.look.x);
    }
    result = vec4(sky, 1.0);
}
