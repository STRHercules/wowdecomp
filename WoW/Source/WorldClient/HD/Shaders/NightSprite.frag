// A star, streak or line of the night sky, added to it. See HdNightSky.cpp.
#version 450
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[11]; };
layout(location = 0) flat in vec4 ends;
layout(location = 1) flat in vec4 colour;
layout(location = 2) flat in vec2 radii;
layout(location = 0) out vec4 result;

const float kReach = 5.0;

void main()
{
    if (texelFetch(DepthTex, ivec2(gl_FragCoord.xy), 0).r < c[2].z) discard;
    vec2 streak = ends.zw - ends.xy, from = gl_FragCoord.xy - ends.xy;
    float size2 = dot(streak, streak);
    float t = size2 > 1.0e-4 ? clamp(dot(from, streak) / size2, 0.0, 1.0) : 0.0;
    float radius = mix(radii.x, radii.y, t);
    float off = length(from - streak * t) / radius;
    float window = max(1.0 - off * off / (kReach * kReach), 0.0);
    // The dot itself, and a faint glow that only the bright ones show.
    float light = exp(-off * off) + 0.09 * exp(-off * 0.8);
    float fade = 1.0 - t * colour.w;
    vec3 sum = colour.rgb * (light * window * window * fade * sqrt(fade));
    if (max(sum.r, max(sum.g, sum.b)) < 0.001) discard;
    result = vec4(sum, 0.0);
}
