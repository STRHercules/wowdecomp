// Lays the marched mist over the world. The march takes a few samples a pixel, each pixel's a little further on than its
// neighbours', so on its own it shows as a screen of dots: here they are averaged, with those that look as far only.
#version 450
layout(set = 0, binding = 0) uniform sampler2D Air;        // Mist.frag's, premultiplied
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[3]; };
layout(location = 0) out vec4 result;       // premultiplied

const int kReach = 2;
const float kFar = 620.0;       // as Mist.frag's: further off all is as far

float far(ivec2 pixel)
{
    float depth = texelFetch(DepthTex, pixel, 0).r;
    return depth >= c[2].z ? kFar : min(c[2].y / (depth - c[2].x), kFar);
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy), low = ivec2(c[0].xy), high = low + ivec2(c[0].zw) - 1;
    float own = far(pixel), near = 1.0 / (0.08 * own + 0.5), weights = 0.0;
    vec4 sum = vec4(0.0);
    for (int y = -kReach; y <= kReach; ++y) {
        for (int x = -kReach; x <= kReach; ++x) {
            ivec2 at = clamp(pixel + ivec2(x, y), low, high);
            float weight = float((kReach + 1 - abs(x)) * (kReach + 1 - abs(y))) * max(1.0 - abs(far(at) - own) * near, 0.0);
            sum += texelFetch(Air, at, 0) * weight;
            weights += weight;
        }
    }
    sum /= weights;
    if (sum.a < 0.002) discard;
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    result = vec4(max(sum.rgb + (grain - 0.5) / 255.0, 0.0), sum.a);
}
