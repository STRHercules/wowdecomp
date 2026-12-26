// A quad around every star, streak and line of the night sky: six vertices each, no vertex buffer. See HdNightSky.cpp.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Table;   // NightSky::Sprite: three texels, 1024 to a block of three rows
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[11]; };
layout(location = 0) flat out vec4 ends;        // head and tail, target pixels
layout(location = 1) flat out vec4 colour;      // w: 1 fades toward the tail, 0 even
layout(location = 2) flat out vec2 radii;       // at the head and the tail, pixels

#define cView c[0]      // the world's viewport in target pixels
#define cRay c[1]       // viewport 0..1 to the view ray's xy: scale, offset
#define cTime c[2].w
#define cRect c[9]      // the part of the viewport this pass draws, target pixels
#define cLight c[10].x
#define cPerDegree c[10].z

const vec2 kCorner[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(-1, 1), vec2(1, -1), vec2(1, 1));
const float kReach = 5.0;       // radii; NightSprite.frag has the same

vec3 ToWorld(vec3 v) { return v.x * c[6].xyz + v.y * c[7].xyz + v.z * c[8].xyz; }

// Target pixel of a world direction; z not over 0 when it is behind the camera.
vec3 Project(vec3 dir)
{
    vec3 view = vec3(dot(dir, c[3].xyz), dot(dir, c[4].xyz), dot(dir, c[5].xyz));
    vec2 uv = (view.xy / max(view.z, 1.0e-4) - cRay.zw) / cRay.xy;
    return vec3(cView.xy + uv * cView.zw, view.z);
}

void main()
{
    int index = gl_VertexIndex / 6;
    ivec2 at = ivec2(index % 1024, index / 1024 * 3);
    vec4 head = texelFetch(Table, at, 0);
    vec4 tail = texelFetch(Table, at + ivec2(0, 1), 0);
    vec4 look = texelFetch(Table, at + ivec2(0, 2), 0);
    vec3 world = ToWorld(head.xyz);
    vec3 a = Project(world), b = Project(ToWorld(tail.xyz));
    ends = vec4(a.xy, b.xy);
    colour = vec4(0.0);
    radii = vec2(1.0);
    gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
    if (a.z < 0.05 || b.z < 0.05 || world.z < 0.0) return;

    // Under a pixel wide it would flicker as the camera turns: it keeps that size and dims instead.
    vec2 wanted = vec2(head.w, tail.w) * cPerDegree;
    radii = max(wanted, vec2(0.75));
    float light = cLight * min(wanted.x / radii.x * 1.15, 1.0);
    // The air near the horizon dims it, and makes it sparkle more.
    light *= smoothstep(0.0, 0.24, world.z);
    if (look.w > 0.0) {
        float phase = float(index) * 2.399;
        float wave = 0.6 * sin(cTime * (2.1 + fract(phase) * 3.0) + phase) + 0.4 * sin(cTime * (5.3 + fract(phase * 1.7) * 4.0) + phase * 3.1);
        light *= 1.0 + look.w * mix(0.62, 0.30, smoothstep(0.1, 0.8, world.z)) * wave;
    }
    colour = vec4(look.rgb * light, look.w < 0.0 ? 0.0 : 1.0);

    vec2 along = a.xy - b.xy;
    float size = length(along);
    along = size > 0.01 ? along / size : vec2(1.0, 0.0);
    vec2 corner = kCorner[gl_VertexIndex % 6];
    float reach = kReach * max(radii.x, radii.y);
    vec2 pixel = 0.5 * (a.xy + b.xy) + along * corner.x * (0.5 * size + reach) + vec2(-along.y, along.x) * corner.y * reach;
    gl_Position = vec4((pixel - cRect.xy) / cRect.zw * 2.0 - 1.0, 0.0, 1.0);
}
