// A quad for each blossom, wing, leaf and speck: six vertices each, no vertex buffer. See HdNature.cpp, NatureLife.h.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Table;   // NatureLife::Sprite, a column each
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[2]; };
layout(location = 0) out vec3 place;            // -1..1 across the quad; view depth
layout(location = 1) flat out vec4 body;        // kind, opacity, a number of its own, its setting
layout(location = 2) flat out vec4 colour1;
layout(location = 3) flat out vec4 colour2;     // and half its height in yards

#define cProj c[0]      // the projection's _11 _22 _31 _32

const vec2 kCorner[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(-1, 1), vec2(1, -1), vec2(1, 1));

void main()
{
    int index = gl_VertexIndex / 6;
    vec4 at = texelFetch(Table, ivec2(index, 0), 0);
    vec4 right = texelFetch(Table, ivec2(index, 1), 0);
    vec4 up = texelFetch(Table, ivec2(index, 2), 0);
    colour1 = texelFetch(Table, ivec2(index, 3), 0);
    vec4 second = texelFetch(Table, ivec2(index, 4), 0);
    vec2 corner = kCorner[gl_VertexIndex % 6];
    vec3 view = at.xyz + right.xyz * corner.x + up.xyz * corner.y;
    view.z = max(view.z, 0.05);
    place = vec3(corner, view.z);
    body = vec4(at.w, right.w, up.w, second.w);
    colour2 = vec4(second.rgb, length(up.xyz));
    gl_Position = vec4(view.x * cProj.x + view.z * cProj.z, -(view.y * cProj.y + view.z * cProj.w), 0.0, view.z);
}
