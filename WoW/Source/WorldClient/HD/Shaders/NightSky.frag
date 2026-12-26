// The Milky Way and nebulae where the sky shows, from the map Nebula.frag made, added to it. See HdNightSky.cpp.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Map;
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[11]; };
layout(location = 0) out vec4 result;

void main()
{
    vec2 pixel = gl_FragCoord.xy;
    if (texelFetch(DepthTex, ivec2(pixel), 0).r < c[2].z) discard;
    vec2 ray = (pixel - c[0].xy) / c[0].zw * c[1].xy + c[1].zw;
    vec3 dir = normalize(ray.x * c[3].xyz + ray.y * c[4].xyz + c[5].xyz);
    float air = smoothstep(0.0, 0.35, dir.z);
    if (air <= 0.0) discard;
    vec3 sky = vec3(dot(dir, c[6].xyz), dot(dir, c[7].xyz), dot(dir, c[8].xyz));
    vec2 uv = vec2(atan(sky.y, sky.x) / 6.2831853, acos(clamp(sky.z, -1.0, 1.0)) / 3.14159265);
    vec3 light = textureLod(Map, uv, 0.0).rgb * (air * c[10].y);
    // It is faint and smooth: without the grain an 8-bit target would show steps.
    float grain = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
    result = vec4(max(light + grain / 255.0, 0.0), 0.0);
}
