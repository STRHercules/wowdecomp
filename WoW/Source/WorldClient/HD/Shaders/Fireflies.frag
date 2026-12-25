// One firefly: its body and halo in the air, and its light on the surface behind the pixel, added to the world.
// See HdFireflies.cpp.
#version 450
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(set = 0, binding = 2) uniform sampler2D SceneTex;    // the world before the fireflies
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[3]; };
layout(location = 0) flat in vec4 fly;      // view position, glow
layout(location = 1) flat in vec4 light;    // colour, reach (yards)
layout(location = 0) out vec4 colour;

#define cView c[0]      // the world's viewport in target pixels
#define cProj c[1]      // the projection's _11 _22 _31 _32
#define cDepth c[2]     // depth = x + y / view depth; from z on there is only sky

const float kBody = 0.035;          // yards
const float kHalo = 0.9;
const float kLight = 0.30;

vec3 Ray(vec2 pixel)
{
    vec2 ndc = (pixel - cView.xy) / cView.zw * vec2(2.0, -2.0) + vec2(-1.0, 1.0);
    return vec3((ndc - cProj.zw) / cProj.xy, 1.0);
}

vec3 Surface(vec2 pixel)
{
    pixel = clamp(pixel, cView.xy + 0.5, cView.xy + cView.zw - 0.5);
    float depth = texelFetch(DepthTex, ivec2(pixel), 0).r;
    return Ray(pixel) * (depth >= cDepth.z ? 1.0e5 : cDepth.y / min(depth - cDepth.x, -1.0e-7));
}

// The side of the pixel whose surface runs on, so an edge does not bend the normal.
vec3 Along(vec3 centre, vec2 pixel, vec2 side)
{
    vec3 ahead = Surface(pixel + side) - centre;
    vec3 behind = centre - Surface(pixel - side);
    return abs(ahead.z) < abs(behind.z) ? ahead : behind;
}

void main()
{
    vec2 pixel = gl_FragCoord.xy;
    vec3 ray = Ray(pixel);
    vec3 surface = Surface(pixel);
    vec3 sum = vec3(0.0);

    // In the air: how far the pixel's ray passes from the firefly, at its depth.
    if (fly.z > 0.1) {
        float off = length(ray.xy * fly.z - fly.xy);
        float window = max(1.0 - off * off / (kHalo * kHalo), 0.0);
        if (window > 0.0) {
            // A far body keeps the size of a pixel and dims instead, or it would flicker.
            float perPixel = 2.0 * fly.z / (abs(cProj.y) * cView.w);
            float size = max(kBody, 0.8 * perPixel);
            float body = exp(-off * off / (size * size)) * (kBody / size);
            float halo = 0.22 * exp(-off * off / 0.03) + 0.07 * exp(-off / 0.22);
            float seen = smoothstep(-0.15, 0.10, surface.z - fly.z) * smoothstep(0.1, 0.8, fly.z);
            sum += (light.rgb * halo + mix(light.rgb, vec3(1.0), 0.45) * body) * (window * window * seen);
        }
    }

    // On the surface behind the pixel.
    vec3 toFly = fly.xyz - surface;
    float reach2 = light.w * light.w;
    float d2 = dot(toFly, toFly);
    if (d2 < reach2) {
        vec3 normal = cross(Along(surface, pixel, vec2(1, 0)), Along(surface, pixel, vec2(0, 1)));
        normal *= inversesqrt(max(dot(normal, normal), 1.0e-20));
        if (dot(normal, surface) > 0.0) normal = -normal;
        float facing = clamp((dot(normal, toFly) * inversesqrt(max(d2, 1.0e-6)) + 0.3) / 1.3, 0.0, 1.0);
        float window = 1.0 - d2 / reach2;
        // The surface's own colour, with most of the night's darkness taken out.
        vec3 scene = texelFetch(SceneTex, ivec2(pixel), 0).rgb;
        vec3 albedo = scene / (max(scene.r, max(scene.g, scene.b)) + 0.10);
        // The light goes out with the reach far ones lose (HdFireflies.cpp).
        float near = clamp((light.w - kHalo) / 2.6, 0.0, 1.0);
        sum += light.rgb * albedo * (kLight * near * facing * window * window / (1.0 + 0.7 * d2));
    }

    sum *= fly.w;
    if (max(sum.r, sum.g) <= 0.0002) discard;
    // Faint light is less than one step of an 8-bit target: spread the rounding, differently for each firefly.
    float grain = fract(52.9829189 * fract(dot(pixel + fly.xy * 37.0, vec2(0.06711056, 0.00583715)))) - 0.5;
    colour = vec4(max(sum + grain / 255.0, 0.0), 0.0);
}
