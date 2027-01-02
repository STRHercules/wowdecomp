// A soft-edged piece of a speed streak, hidden behind whatever is nearer. See HdSpeedLines.cpp.
#version 450
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[2]; };
layout(location = 0) in float across;
layout(location = 1) in float depth;
layout(location = 2) flat in float strength;
layout(location = 0) out vec4 colour;

#define cDepth c[0]     // depth = x + y / view depth; from z on there is only sky
#define cColour c[1]

void main()
{
    float d = texelFetch(DepthTex, ivec2(gl_FragCoord.xy), 0).r;
    if (d < cDepth.z && depth > cDepth.y / min(d - cDepth.x, -1.0e-7)) discard;
    float a = strength * (1.0 - across * across);
    if (a <= 0.002) discard;
    colour = vec4(cColour.rgb, a);
}
