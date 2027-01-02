// Faint streaks in the air around a fast ship: six vertices to a piece, already placed on screen by the CPU.
// See HdSpeedLines.cpp.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Table;   // per vertex: ndc xy, view depth, strength (signed: which edge)
layout(location = 0) out float across;
layout(location = 1) out float depth;
layout(location = 2) flat out float strength;

void main()
{
    vec4 v = texelFetch(Table, ivec2(gl_VertexIndex, 0), 0);
    across = v.w < 0.0 ? -1.0 : 1.0;
    strength = abs(v.w);
    depth = v.z;
    gl_Position = vec4(v.x, -v.y, 0.0, 1.0);
}
