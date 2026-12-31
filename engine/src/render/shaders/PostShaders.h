#pragma once

// Shaders for what happens to the picture after it's drawn.


namespace mv {

// ---- The finish ----------------------------------------------------------------------------

inline constexpr const char* kFullscreenVS = R"(#version 460 core
out vec2 vUV;
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Ambient occlusion from the depth image: how much nearby geometry hides each point from the sky.
inline constexpr const char* kAoFS = R"(#version 460 core
in vec2 vUV;
out float oAo;
uniform sampler2D uDepth;
uniform mat4 uInvProj;
uniform float uProjScale; // pixels per metre at 1 m away
uniform vec2 uTexel;
uniform float uRadius;
uniform float uWideRadius; // a second, wider reach: the darkening near walls, trunks and under eaves

vec3 ViewPos(vec2 uv)
{
    float d = texture(uDepth, uv).r;
    vec4 p = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

void main()
{
    float d = texture(uDepth, vUV).r;
    if (d >= 1.0) { oAo = 1.0; return; }
    vec3 p = ViewPos(vUV);
    vec3 n = normalize(cross(ViewPos(vUV + vec2(uTexel.x, 0.0)) - p, ViewPos(vUV + vec2(0.0, uTexel.y)) - p));
    float spin = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
    float screenRadius = uRadius * uProjScale / max(-p.z, 0.1);
    screenRadius = min(screenRadius, 80.0);
    float occlusion = 0.0;
    const int kSamples = 12;
    for (int i = 0; i < kSamples; ++i) {
        float t = (float(i) + 0.5) / float(kSamples);
        float a = spin + t * 6.2831853 * 3.0;
        vec2 offset = vec2(cos(a), sin(a)) * t * screenRadius * uTexel;
        vec3 v = ViewPos(vUV + offset) - p;
        float vv = dot(v, v);
        float falloff = max(0.0, 1.0 - vv / (uRadius * uRadius * 4.0));
        occlusion += max(0.0, dot(v, n) - 0.02 * -p.z) / (vv + 0.01) * falloff;
    }
    float fine = clamp(1.0 - 1.6 * occlusion / float(kSamples), 0.0, 1.0);

    // The same again over a few metres, gently, so a tree or a house grounds the earth around it.
    float wideScreen = min(uWideRadius * uProjScale / max(-p.z, 0.1), 220.0);
    float wide = 0.0;
    const int kWideSamples = 10;
    for (int i = 0; i < kWideSamples; ++i) {
        float t = (float(i) + 0.5) / float(kWideSamples);
        float a = spin * 1.7 + t * 6.2831853 * 2.0 + 0.9;
        vec2 offset = vec2(cos(a), sin(a)) * sqrt(t) * wideScreen * uTexel;
        vec3 v = ViewPos(vUV + offset) - p;
        float vv = dot(v, v);
        float falloff = max(0.0, 1.0 - vv / (uWideRadius * uWideRadius * 2.0));
        wide += max(0.0, dot(v, n) - 0.04 * -p.z) / (sqrt(vv) * (sqrt(vv) + 0.3)) * falloff;
    }
    wide = clamp(1.0 - 0.9 * wide / float(kWideSamples), 0.0, 1.0);
    oAo = fine * mix(1.0, wide, 0.8);
}
)";

// Bloom, shrinking: four soft taps per pixel. The first step keeps only what's bright.
inline constexpr const char* kBloomDownFS = R"(#version 460 core
in vec2 vUV;
out vec3 oColor;
uniform sampler2D uSource;
uniform vec2 uTexel; // of the source
uniform float uThreshold; // < 0: no threshold
vec3 Bright(vec3 c)
{
    if (uThreshold < 0.0) return c;
    float b = max(c.r, max(c.g, c.b));
    float knee = uThreshold * 0.5;
    float soft = clamp(b - uThreshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 1e-4);
    return c * max(soft, b - uThreshold) / max(b, 1e-4);
}
void main()
{
    vec3 c = texture(uSource, vUV + uTexel * vec2(-1.0, -1.0)).rgb + texture(uSource, vUV + uTexel * vec2(1.0, -1.0)).rgb
           + texture(uSource, vUV + uTexel * vec2(-1.0, 1.0)).rgb + texture(uSource, vUV + uTexel * vec2(1.0, 1.0)).rgb;
    oColor = Bright(min(c * 0.25, vec3(60.0)));
}
)";

// Bloom, growing back: a soft tent of the smaller image, added on.
inline constexpr const char* kBloomUpFS = R"(#version 460 core
in vec2 vUV;
out vec3 oColor;
uniform sampler2D uSource;
uniform vec2 uTexel;
void main()
{
    vec3 c = texture(uSource, vUV).rgb * 4.0;
    c += (texture(uSource, vUV + vec2(uTexel.x, 0)).rgb + texture(uSource, vUV - vec2(uTexel.x, 0)).rgb
        + texture(uSource, vUV + vec2(0, uTexel.y)).rgb + texture(uSource, vUV - vec2(0, uTexel.y)).rgb) * 2.0;
    c += texture(uSource, vUV + uTexel).rgb + texture(uSource, vUV - uTexel).rgb
       + texture(uSource, vUV + vec2(uTexel.x, -uTexel.y)).rgb + texture(uSource, vUV + vec2(-uTexel.x, uTexel.y)).rgb;
    oColor = c / 16.0;
}
)";

// Everything together, for the display.
inline constexpr const char* kCompositeFS = R"(#version 460 core
in vec2 vUV;
out vec4 oColor;
uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform sampler2D uAo;
uniform sampler2D uBloom;
uniform sampler2D uShafts;
uniform float uShaftStrength;
uniform vec2 uTexel;
uniform float uExposure;
uniform float uProjA, uProjB; // to turn depth into distance
uniform int uOrtho;
uniform float uAoStrength, uBloomStrength, uOutline, uVignette, uSaturation, uContrast;
uniform vec3 uShadowTint, uHighlightTint;
uniform float uPixelScale; // outline width follows the screen size

float Distance(vec2 uv)
{
    float z = texture(uDepth, uv).r * 2.0 - 1.0;
    return uOrtho == 1 ? -(z - uProjB) / uProjA : uProjB / (z + uProjA);
}

void main()
{
    vec3 c = texture(uScene, vUV).rgb;
    float depth = texture(uDepth, vUV).r;
    float dist = Distance(vUV);

    if (uAoStrength > 0.0 && depth < 1.0) {
        // A small blur that doesn't spread across edges.
        float sum = 0.0, weight = 0.0;
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec2 o = vec2(x, y) * uTexel * 2.0;
                float w = 1.0 / (1.0 + abs(Distance(vUV + o) - dist) * 4.0);
                sum += texture(uAo, vUV + o).r * w;
                weight += w;
            }
        }
        float ao = sum / weight;
        c *= mix(1.0, ao, uAoStrength);
    }

    if (uOutline > 0.0 && depth < 1.0 && uOrtho == 0) {
        // Where something much further away is next door, this is the edge of a shape: ink it in softly.
        float edge = 0.0;
        vec2 o = uTexel * uPixelScale;
        float n0 = Distance(vUV + vec2(o.x, 0)), n1 = Distance(vUV - vec2(o.x, 0));
        float n2 = Distance(vUV + vec2(0, o.y)), n3 = Distance(vUV - vec2(0, o.y));
        float far = max(max(n0, n1), max(n2, n3));
        edge = smoothstep(0.025, 0.12, (far - dist) / dist);
        edge *= 1.0 - smoothstep(40.0, 140.0, dist); // the far distance stays soft
        c = mix(c, c * vec3(0.32, 0.27, 0.3), edge * uOutline);
    }

    c += texture(uBloom, vUV).rgb * uBloomStrength;
    if (uShaftStrength > 0.0) c += texture(uShafts, vUV).rgb * uShaftStrength;
    c *= uExposure;

    // Grade: cool shadows, warm highlights, a little more colour.
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c *= mix(uShadowTint, uHighlightTint, smoothstep(0.05, 0.7, lum));
    c = max(mix(vec3(lum), c, uSaturation), 0.0);

    // ACES filmic tone mapping (Narkowicz), then gamma for the display.
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    c = pow(c, vec3(1.0 / 2.2));
    c = clamp((c - 0.5) * uContrast + 0.5, 0.0, 1.0);

    if (uVignette > 0.0) {
        vec2 q = vUV - 0.5;
        c *= 1.0 - uVignette * smoothstep(0.35, 0.95, length(q * vec2(1.1, 1.0)) * 1.25);
    }
    // A touch of noise so smooth gradients (the sky) don't band.
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}
)";

// Light shafts: from each pixel, step toward the sun on screen, gathering the open sky seen along the way. Where trees,
// walls or towers stand in front of the sun the gathered light is broken into rays.
inline constexpr const char* kShaftFS = R"(#version 460 core
in vec2 vUV;
out vec3 oColor;
uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform vec2 uSunUV;
uniform float uAspect;
uniform vec3 uSunColor;
void main()
{
    const int kSteps = 40;
    vec2 toSun = uSunUV - vUV;
    vec2 stepUV = toSun / float(kSteps);
    float jitter = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    vec2 uv = vUV + stepUV * jitter;
    float light = 0.0, decay = 1.0;
    for (int i = 0; i < kSteps; ++i) {
        uv += stepUV;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) { decay *= 0.96; continue; }
        float sky = texture(uDepth, uv).r >= 1.0 ? 1.0 : 0.0;
        // Mostly the sky right around the sun, so the rays spring from it rather than from every bit of sky.
        float nearSun = exp(-length((uv - uSunUV) * vec2(uAspect, 1.0)) * 3.2);
        float bright = min(dot(texture(uScene, uv).rgb, vec3(0.33)), 3.0);
        light += sky * nearSun * (0.35 + bright) * decay;
        decay *= 0.96;
    }
    oColor = uSunColor * light / float(kSteps);
}
)";

} // namespace mv
