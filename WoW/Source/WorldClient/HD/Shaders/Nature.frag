// The shapes of HdNature.cpp: blossoms, butterfly wings, leaves, pollen, dragonflies, birds, hail. Colour times opacity, over the
// world where nothing stands before them; a halo only adds.
#version 450
layout(set = 0, binding = 1) uniform sampler2D DepthTex;
layout(std140, set = 0, binding = 16) uniform Constants { vec4 c[2]; };
layout(location = 0) in vec3 place;
layout(location = 1) flat in vec4 body;
layout(location = 2) flat in vec4 colour1;
layout(location = 3) flat in vec4 colour2;
layout(location = 0) out vec4 colour;

#define cDepth c[1]     // depth = x + y / view depth; from z on there is only sky

const float kTurn = 6.2831853;

// Distance to an ellipse's edge, about; inside it is below 0.
float Ellipse(vec2 p, vec2 centre, vec2 radius, float lean)
{
    p -= centre;
    p = vec2(p.x * cos(lean) + p.y * sin(lean), p.y * cos(lean) - p.x * sin(lean));
    return (length(p / radius) - 1.0) * min(radius.x, radius.y);
}

void main()
{
    vec2 p = place.xy;
    float soft = max(length(fwidth(p)), 1.0e-4);      // a pixel, in the quad's own measure
    int kind = int(body.x + 0.5);
    float own = body.z;
    vec3 rgb = colour1.rgb;
    float cover = 0.0;

    if (kind == 0) {                // a blossom
        float petals = floor(body.w), width = fract(body.w);
        float r = length(p), lobe = abs(cos(atan(p.y, p.x) * petals * 0.5));
        float edge = 0.34 + 0.62 * pow(lobe, mix(1.6, 0.30, width));
        cover = smoothstep(soft, -soft, r - edge);
        rgb *= (0.66 + 0.40 * smoothstep(0.15, 0.85, r)) * mix(0.80, 1.04, smoothstep(0.0, 0.55, lobe));
        rgb = mix(colour2.rgb * (1.08 - 0.9 * r), rgb, smoothstep(-soft, soft, r - 0.25));
    } else if (kind == 1) {         // a butterfly's two wings of one side: x from the body out, y forward
        vec2 q = vec2(p.x * 0.5 + 0.5, p.y);
        float fore = Ellipse(q, vec2(0.50, 0.40), vec2(0.56, 0.33), 0.50);
        float hind = Ellipse(q, vec2(0.36, -0.40), vec2(0.42, 0.42), 0.0);
        float edge = min(fore, hind);
        cover = smoothstep(soft, -soft, edge);
        float dark = smoothstep(-0.13, -0.07, edge) * smoothstep(0.12, 0.30, q.x);
        dark = max(dark, 0.55 * smoothstep(0.03, 0.0, abs(fract(atan(p.y, q.x + 0.05) * 2.2) - 0.5) - 0.02) * smoothstep(0.1, 0.3, q.x));
        rgb = mix(rgb, colour2.rgb, dark);
        float spot = length(q - vec2(0.42, -0.45)) - 0.09;
        rgb = mix(rgb, colour2.rgb, 0.8 * smoothstep(soft, -soft, spot));
        // pale dots along the dark edge
        float dots = length(vec2(fract(q.y * 5.0) - 0.5, (edge + 0.055) * 9.0)) - 0.22;
        rgb = mix(rgb, vec3(max(rgb.r, max(rgb.g, rgb.b)) + 0.45) * 0.8, smoothstep(0.1, -0.1, dots) * step(0.25, q.x) * 0.7);
    } else if (kind == 2) {         // a leaf, its stalk at the bottom
        float half_ = 0.92 * pow(max(1.0 - p.y * p.y, 0.0), 0.75) * (0.86 - 0.26 * p.y);
        half_ *= 1.0 + 0.07 * sin(p.y * 22.0 + own * 9.0);
        cover = smoothstep(soft, -soft, abs(p.x) - half_ * 0.95);
        cover = max(cover, smoothstep(soft, -soft, abs(p.x) - 0.05) * step(p.y, -0.8));
        float vein = min(abs(p.x), abs(fract((p.y - abs(p.x) * 0.7) * 3.0) - 0.5) * 0.33 + 0.02);
        rgb = mix(rgb, colour2.rgb, 0.75 * smoothstep(0.07, 0.02, vein));
        rgb *= 0.88 + 0.2 * p.x * sign(own - 0.5);
    } else if (kind == 3) {         // pollen
        float r = dot(p, p);
        cover = exp(-3.0 * r) * smoothstep(1.0, 0.6, r);
    } else if (kind == 4) {         // a dandelion's seed under its parachute
        vec2 q = p - vec2(0.0, 0.18);
        float r = length(q), angle = atan(q.y, q.x);
        float hair = smoothstep(0.55, 0.95, abs(cos(angle * 7.0 + own * 6.0)));
        float fade = smoothstep(0.78, 0.55, r);
        cover = fade * mix(0.28, 0.95, max(hair, smoothstep(0.16, 0.05, r))) * (0.75 + 0.25 * r);
        float stalk = max(abs(p.x) - 0.035, max(p.y - 0.15, -0.85 - p.y));
        cover = max(cover, 0.8 * smoothstep(soft, -soft, stalk));
        float grain = Ellipse(p, vec2(0.0, -0.86), vec2(0.07, 0.13), 0.0);
        rgb = mix(rgb, rgb * vec3(0.45, 0.33, 0.20), smoothstep(soft, -soft, grain));
        cover = max(cover, smoothstep(soft, -soft, grain));
    } else if (kind == 5) {         // a dragonfly's body, head up
        float thick = p.y > 0.25 ? 0.75 * sqrt(max(1.0 - pow((p.y - 0.52) / 0.36, 2.0), 0.0)) : 0.32;
        thick = max(thick, 0.85 * sqrt(max(1.0 - pow((p.y - 0.88) / 0.12, 2.0), 0.0)));
        cover = smoothstep(soft, -soft, abs(p.x) - thick);
        rgb = mix(rgb, colour2.rgb, p.y > 0.76 ? 0.7 : 0.55 * step(0.72, fract(p.y * 6.0)));
        rgb += 0.25 * smoothstep(0.35, 0.0, abs(p.x + 0.2)) * rgb;
    } else if (kind == 6) {         // its four wings, x across
        float x = abs(p.x);
        float fore = Ellipse(vec2(x, p.y), vec2(0.50, 0.42), vec2(0.50, 0.17), 0.10);
        float hind = Ellipse(vec2(x, p.y), vec2(0.45, -0.22), vec2(0.45, 0.24), -0.12);
        float edge = min(fore, hind);
        cover = smoothstep(soft, -soft, edge) * 0.55;
        float vein = smoothstep(-0.05, -0.01, edge) + smoothstep(0.09, 0.0, length(vec2(x, p.y) - vec2(0.86, 0.50)));
        rgb = mix(rgb, colour2.rgb, min(vein, 1.0) * 0.8);
        cover = min(cover * (1.0 + 0.7 * vein), 1.0);
    } else if (kind == 7) {         // a stem, or a butterfly's body
        cover = smoothstep(1.0, 0.45, abs(p.x)) * smoothstep(1.0, 0.94, abs(p.y));
    } else if (kind == 9) {         // a bird's wing: x from the body out, y forward
        float x = p.x * 0.5 + 0.5;
        float broad = body.w;       // 0 long and pointed, 1 broad with fingers at the tip
        float bend = 0.55 - 1.5 * abs(x - 0.42);                                // the wrist is forward
        float lead = mix(bend, 0.62 - 0.55 * x * x, broad * 0.7);
        float deep = mix(1.25 * (1.0 - pow(x, 1.7)) + 0.05, 1.35 - 0.42 * x, broad);
        float trail = lead - deep;
        float end = 1.0 - broad * (0.05 + 0.20 * smoothstep(0.35, 0.75, abs(fract((lead - p.y) / max(deep, 0.05) * 4.5) - 0.5) * 2.0)) * step(0.55, x);
        float edge = max(max(p.y - lead, trail - p.y), (x - end) * 1.5);
        cover = smoothstep(soft, -soft, edge);
        rgb = mix(rgb, colour2.rgb, max(smoothstep(0.62, 0.88, x), 0.75 * smoothstep(0.30, 0.0, p.y - trail) * step(x, 0.95)));
        rgb *= 0.92 + 0.16 * smoothstep(-0.2, 0.5, p.y - trail);
    } else if (kind == 10) {        // its body, beak up, tail down
        float y = p.y;
        float wide = y > 0.55 ? mix(0.62, 0.0, smoothstep(0.80, 1.0, y)) : y > -0.45 ? 0.62 + 0.38 * sqrt(max(1.0 - pow((y - 0.05) / 0.52, 2.0), 0.0)) : mix(0.62, 1.0, (-0.45 - y) / 0.55);
        cover = smoothstep(soft, -soft, abs(p.x) - wide);
        rgb = mix(rgb, colour2.rgb, smoothstep(-0.50, -0.75, y) * 0.8);
        rgb *= 1.0 - 0.3 * abs(p.x);
    } else if (kind == 11) {        // a hailstone
        float r = length(p);
        cover = smoothstep(1.0, 1.0 - max(soft, 0.12), r);
        rgb *= 0.72 + 0.45 * smoothstep(0.9, 0.0, length(p - vec2(-0.25, 0.35)));
    } else {                        // the light around a blossom at night
        float r = min(length(p), 1.0);
        cover = pow(1.0 - r, 2.6) + 0.12 * (1.0 - r) * (1.0 - r);
    }

    cover *= body.y;
    if (cover <= 0.003) discard;

    // Behind what stands there; blossoms sit among the blades, so they come a little forward, and a halo goes softly.
    float depth = texelFetch(DepthTex, ivec2(gl_FragCoord.xy), 0).r;
    float behind = depth >= cDepth.z ? 1.0e5 : cDepth.y / min(depth - cDepth.x, -1.0e-7);
    float gap = behind - place.z;
    if (kind == 8) cover *= smoothstep(-colour2.a, colour2.a * 0.5, gap);
    else if (gap < (kind == 0 || kind == 7 ? -0.07 : -0.005 * place.z)) discard;

    float light = colour1.a;
    vec3 sum = rgb * cover;
    if (light > 0.0) {
        // Faint light is less than one step of an 8-bit target: spread the rounding.
        float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy + own * 91.0, vec2(0.06711056, 0.00583715)))) - 0.5;
        sum = max(sum + grain / 255.0, 0.0);
    }
    colour = vec4(sum, cover * (1.0 - light));
}
