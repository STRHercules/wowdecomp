// A quad over the reach of every firefly: six vertices each, no vertex buffer. See HdFireflies.cpp.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Table;   // row 0 view position, glow; row 1 colour, reach (yards)
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[3]; };
layout(location = 0) flat out vec4 fly;
layout(location = 1) flat out vec4 light;

#define cProj c[1]      // the projection's _11 _22 _31 _32

const vec2 kCorner[6] = vec2[](vec2(0, 0), vec2(1, 0), vec2(0, 1), vec2(0, 1), vec2(1, 0), vec2(1, 1));

void main()
{
    int index = gl_VertexIndex / 6;
    fly = texelFetch(Table, ivec2(index, 0), 0);
    light = texelFetch(Table, ivec2(index, 1), 0);
    float reach = light.w;
    vec2 low = vec2(-1.0), high = vec2(1.0);
    // The box around its reach, projected; the whole screen when that comes up to the camera.
    float near = fly.z - reach;
    if (near > 0.2) {
        float far = fly.z + reach;
        vec2 a = fly.xy - reach, b = fly.xy + reach;
        low = clamp(min(a / near, a / far) * cProj.xy + cProj.zw, -1.0, 1.0);
        high = clamp(max(b / near, b / far) * cProj.xy + cProj.zw, -1.0, 1.0);
    }
    vec2 ndc = mix(low, high, kCorner[gl_VertexIndex % 6]);
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
