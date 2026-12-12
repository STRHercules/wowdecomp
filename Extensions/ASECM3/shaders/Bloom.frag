// M3 HDR bloom passes on the GxEffects fragment interface (Vulkan only). tools/generate_bloom_shader.py builds one
// module per BLOOM_PASS: 0 zero, 1 copy, 2 blur, 3 composite. The replayed M3 draws write their light above 1,
// scaled by 1/4, into the world target; it is blurred at half and quarter size and added back.
#version 450
layout(location = 0) in vec2 uv;
layout(set = 0, binding = 0) uniform sampler2D t0;
layout(set = 0, binding = 1) uniform sampler2D t1;
layout(set = 0, binding = 16) uniform Constants { vec4 c[4]; };
layout(location = 0) out vec4 colour;

void main()
{
#if BLOOM_PASS == 0
    colour = vec4(0);
#elif BLOOM_PASS == 1
    colour = texelFetch(t0, ivec2(gl_FragCoord.xy), 0);
#elif BLOOM_PASS == 2
    // 9-tap Gaussian through 5 linear fetches; c[0].xy one source texel along the blur axis times the spread.
    vec3 sum = textureLod(t0, uv, 0).rgb * .2270270;
    sum += (textureLod(t0, uv + c[0].xy * 1.3846154, 0).rgb + textureLod(t0, uv - c[0].xy * 1.3846154, 0).rgb) * .3162162;
    sum += (textureLod(t0, uv + c[0].xy * 3.2307692, 0).rgb + textureLod(t0, uv - c[0].xy * 3.2307692, 0).rgb) * .0702703;
    colour = vec4(sum, 1);
#else
    // c[0].x: strength times the replay's 1/4 encoding undone.
    colour = vec4((textureLod(t0, uv, 0).rgb + textureLod(t1, uv, 0).rgb) * c[0].x, 1);
#endif
}
