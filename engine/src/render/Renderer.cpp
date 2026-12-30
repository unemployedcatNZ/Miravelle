#include "miravelle/engine/render/Renderer.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace mv {

namespace {

// ---------------------------------------------------------------------------------------------
// Shaders. Kept inline for now; they'll move to asset files once we have an asset pipeline.
// ---------------------------------------------------------------------------------------------

constexpr const char* kSceneVS = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;

void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorldPos = world.xyz;
    vNormal = transpose(inverse(mat3(uModel))) * aNormal;
    vColor = aColor;
    gl_Position = uViewProj * world;
}
)";

// Shared colour tools: fog colour (sky and scene must match exactly). Both write linear, unclamped colour;
// the composite pass tone maps it for the display.
constexpr const char* kCommonFS = R"(
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform vec3 uSkyAmbient;
uniform vec3 uCameraPos;
uniform float uFogDensity;
uniform float uTime;
uniform int uOcean;      // 1: the land stands in an ocean, at this height and of this colour
uniform float uSeaLevel;
uniform vec3 uSeaColor;
uniform vec2 uCoastMin;    // where this scene's own land is: surf breaks only there
uniform vec2 uCoastMax;
uniform int uSeaRockCount;
uniform vec3 uSeaRocks[12]; // x, z, radius (Renderer::kMaxSeaRocks)

vec3 FogColor(vec3 viewDir)
{
    // Haze glows warmer when looking toward the sun.
    float sunAmount = pow(max(dot(viewDir, uSunDir), 0.0), 6.0);
    return mix(uSkyHorizon, uSunColor * 0.6 + uSkyHorizon * 0.4, sunAmount);
}

float Hash(vec3 p)
{
    return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

// Smooth 3D value noise, 0..1: the slow wash of colour a painter's brush leaves.
float Noise(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = mix(mix(Hash(i), Hash(i + vec3(1, 0, 0)), f.x), mix(Hash(i + vec3(0, 1, 0)), Hash(i + vec3(1, 1, 0)), f.x), f.y);
    float b = mix(mix(Hash(i + vec3(0, 0, 1)), Hash(i + vec3(1, 0, 1)), f.x), mix(Hash(i + vec3(0, 1, 1)), Hash(i + vec3(1, 1, 1)), f.x), f.y);
    return mix(a, b, f.z);
}

// Water's moving surface: a couple of long swells and two drifting layers of ripples, as a height in metres.
float WaveHeight(vec2 p)
{
    float t = uTime;
    return sin(dot(p, vec2(0.8, 0.6)) * 0.9 + t * 1.1) * 0.35
         + sin(dot(p, vec2(-0.5, 0.85)) * 1.7 + t * 1.6) * 0.18
         + (Noise(vec3(p * 0.55, t * 0.3)) - 0.5) * 0.9
         + (Noise(vec3(p * 2.1 + 11.0, t * 0.75)) - 0.5) * 0.3;
}

// The colour of the sky seen in a direction (as the sky pass draws it, without the sun's disc).
vec3 SkyColor(vec3 dir)
{
    return mix(FogColor(dir), uSkyZenith, pow(clamp(dir.y, 0.0, 1.0), 0.55));
}

// ---- The ocean ----
// Shared by the scene (the water round the land) and the sky (everything beyond it, out to the horizon), so there's no
// telling where one ends and the other begins.

// How much haze lies over the sea this far off. In clear air it stays thin, so the sea meets the sky in a line rather
// than fading into it; real fog and smoke swallow it like everything else.
float SeaHaze(float dist)
{
    float thick = smoothstep(0.005, 0.013, uFogDensity);
    float haze = 1.0 - exp(-pow(dist * uFogDensity * mix(0.3, 1.0, thick), 2.0) * 1.4);
    return haze * mix(0.42, 1.0, thick);
}

// The sea without its waves: deep colour, and the sky lying on it. Real waves tilt toward you, so even far out they
// show sky from well above the horizon, which is why the sea looks darker than the sky behind it.
vec3 SeaBase(vec3 viewDir, vec3 n, float shadow)
{
    vec3 body = uSeaColor * (uSkyAmbient + uSunColor * max(uSunDir.y, 0.1) * mix(0.4, 1.0, shadow) * 0.8);
    vec3 r = reflect(viewDir, n);
    r = normalize(vec3(r.x, max(abs(r.y), 0.22), r.z));
    float fresnel = 0.03 + 0.97 * pow(1.0 - clamp(dot(n, -viewDir), 0.0, 1.0), 5.0);
    return mix(body, SkyColor(r), min(fresnel, 0.38));
}

vec3 SeaColor(vec3 pos, vec3 viewDir, float dist, float shadow)
{
    // How much sea one pixel covers here, stretched by the low angle. Waves smaller than that are left out: they'd
    // only shimmer.
    float pixel = dist * 0.0012 / max(-viewDir.y, 0.003);
    float ripples = 1.0 / (1.0 + pixel * pixel * 6.0);
    float swells = 1.0 / (1.0 + pixel * pixel * 0.03);
    float reach = 1.0 / (1.0 + pixel * pixel * 0.0006);

    vec2 p = pos.xz;
    vec3 n = vec3(0.0, 1.0, 0.0);
    float crest = 0.5;
    if (swells > 0.03) {
        // Rolling swells, long across the wind, riding in a drifting unevenness so no two rows match.
        vec2 q = vec2(dot(p, vec2(0.8, 0.6)), dot(p, vec2(-0.6, 0.8)));
        vec2 drift = vec2(uTime * 1.5, uTime * 0.2);
        const float e = 1.0;
        vec3 a = vec3((q + drift) * vec2(0.13, 0.045), uTime * 0.08);
        crest = Noise(a) * 0.65 + Noise(a * vec3(2.3, 2.3, 1.7) + 9.0) * 0.35;
        float along = Noise(a + vec3(e * 0.13, 0.0, 0.0)) * 0.65 + Noise((a + vec3(e * 0.13, 0.0, 0.0)) * vec3(2.3, 2.3, 1.7) + 9.0) * 0.35;
        float tilt = (along - crest) * 1.6 * swells;
        n = vec3(-tilt * 0.8, 1.0, -tilt * 0.6);
        if (ripples > 0.03) {
            const float s = 0.12;
            float h = WaveHeight(p);
            n.xz -= vec2(WaveHeight(p + vec2(s, 0.0)) - h, WaveHeight(p + vec2(0.0, s)) - h) / s * 0.2 * ripples;
        }
        n = normalize(n);
    }
    vec3 c = SeaBase(viewDir, n, shadow);

    // Broad darker and lighter reaches, as wind and depth change across it, and the backs of the swells darker than
    // their crests.
    float patches = Noise(vec3(p * 0.011, uTime * 0.01)) * 0.6 + Noise(vec3(p * 0.034 + 5.0, uTime * 0.015)) * 0.4;
    c *= 1.0 + (patches - 0.5) * 0.7 * reach;
    c *= 1.0 + (crest - 0.5) * 0.9 * swells;
    // White horses: here and there a crest breaks.
    float breaking = smoothstep(0.72, 0.88, crest + (patches - 0.5) * 0.25);
    if (breaking > 0.0) {
        // Torn into streaks along the crest, finer the closer you are.
        vec2 q = vec2(dot(p, vec2(0.8, 0.6)), dot(p, vec2(-0.6, 0.8)));
        float torn = Noise(vec3(q * vec2(1.5, 0.45), uTime * 0.4)) * 0.6 + Noise(vec3(q * vec2(5.0, 2.2), uTime * 0.7)) * 0.4;
        breaking *= smoothstep(0.42, 0.72, torn);
    }
    c = mix(c, (uSkyAmbient * 1.4 + uSunColor * 0.6) * vec3(0.86, 0.92, 0.95), breaking * 0.7 * swells);

    // The sun's path across the water.
    vec3 r = reflect(viewDir, n);
    r.y = abs(r.y);
    float toSun = max(dot(r, uSunDir), 0.0);
    c += uSunColor * (pow(toSun, 180.0) * 2.5 + pow(toSun, 16.0) * 0.16) * shadow;
    return c;
}

// What stands behind the world in a direction below the horizon, in few strokes: the far sea in its haze.
vec3 FarSea(vec3 viewDir)
{
    float dist = (uCameraPos.y - uSeaLevel) / max(-viewDir.y, 0.0005);
    return mix(SeaBase(viewDir, vec3(0.0, 1.0, 0.0), 1.0), FogColor(viewDir), SeaHaze(dist));
}
)";

constexpr const char* kSceneFS = R"(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;

out vec4 oColor;

const int kMaxPointLights = 16;

uniform vec3 uGroundAmbient;
uniform float uAlpha;
uniform int uCharacter;
uniform int uGhost;
uniform float uGhostFeet;
uniform float uWetness;

uniform mat4 uLightViewProj;
uniform sampler2DShadow uShadowMap;
uniform float uShadowTexel;

uniform int uPointCount;
uniform vec4 uPointPosRadius[kMaxPointLights];
uniform vec3 uPointColor[kMaxPointLights];

// The ground's height over the world, so water knows how shallow it is (for foam at the shore).
uniform sampler2D uGroundHeights;
uniform vec2 uGroundMin;
uniform vec2 uGroundSize;
uniform int uHasGround;

const vec2 kPoisson[12] = vec2[](
    vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
    vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893),
    vec2(0.507, 0.064), vec2(0.896, 0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

float SunShadow(vec3 worldPos, vec3 n, float nDotL)
{
    // Push the lookup point slightly along the normal to avoid "shadow acne".
    vec3 offsetPos = worldPos + n * (0.06 + 0.12 * (1.0 - nDotL));
    vec4 ls = uLightViewProj * vec4(offsetPos, 1.0);
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) {
        return 1.0;
    }
    // Soft edges: a disc of samples, turned a different way at every pixel so there's no banding.
    float angle = Hash(floor(gl_FragCoord.xyz)) * 6.2831853;
    mat2 turn = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
    float sum = 0.0;
    for (int i = 0; i < 12; ++i) {
        sum += texture(uShadowMap, vec3(p.xy + turn * kPoisson[i] * uShadowTexel * 2.2, p.z - 0.0005));
    }
    return sum / 12.0;
}

// Brush strokes: short streaks of lighter and darker paint, each patch of them laid at its own angle, on whichever
// face of the world the surface mostly looks along. Fades out with distance, where strokes would only shimmer.
float Strokes(vec3 p, vec3 n, float dist)
{
    vec3 a = abs(n);
    vec2 q = a.y > max(a.x, a.z) ? p.xz : (a.x > a.z ? p.zy : p.xy);
    float angle = Noise(vec3(q * 0.09, 3.0)) * 6.2831853;
    vec2 s = mat2(cos(angle), -sin(angle), sin(angle), cos(angle)) * q;
    float stroke = Noise(vec3(s.x * 0.8, s.y * 4.5, 1.0)) * 0.65 + Noise(vec3(s.x * 2.0, s.y * 10.0, 5.0)) * 0.35;
    return mix(stroke, 0.5, smoothstep(35.0, 90.0, dist));
}

vec3 WaterNormal(vec2 p, float dist)
{
    const float e = 0.12;
    float h = WaveHeight(p);
    vec2 slope = vec2(WaveHeight(p + vec2(e, 0.0)) - h, WaveHeight(p + vec2(0.0, e)) - h) / e;
    // Far away the ripples are smaller than a pixel: let the water lie calmer there instead of glittering.
    float calm = 0.22 / (1.0 + dist * 0.015);
    return normalize(vec3(-slope.x * calm, 1.0, -slope.y * calm));
}

bool IsSea() { return uOcean == 1 && vColor.a > 0.84 && abs(vWorldPos.y - uSeaLevel) < 0.2; }

// Surf: broken water wherever land stands within a few metres, surging in and drawing back.
vec3 WithSurf(vec3 c, float shadow)
{
    vec2 uv = (vWorldPos.xz - uGroundMin) / uGroundSize;
    if (any(lessThan(vWorldPos.xz, uCoastMin)) || any(greaterThan(vWorldPos.xz, uCoastMax))) return c;
    if (uHasGround == 0 || any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return c;
    float depth = uSeaLevel - texture(uGroundHeights, uv).r;
    float near = 0.0;
    for (int i = 0; i < 12; ++i) {
        // Nearer land counts for more.
        near += step(vWorldPos.y, texture(uGroundHeights, uv + kPoisson[i] * 10.0 / uGroundSize).r) * 0.6;
        near += step(vWorldPos.y, texture(uGroundHeights, uv + kPoisson[i] * 4.0 / uGroundSize).r) * 0.8;
    }
    near *= smoothstep(1.2, 3.0, depth) / 12.0; // against rocks, that is: beaches have waves of their own, below
    for (int i = 0; i < uSeaRockCount; ++i) {
        float off = distance(vWorldPos.xz, uSeaRocks[i].xy) - uSeaRocks[i].z;
        near = max(near, 0.7 * (1.0 - smoothstep(0.0, 6.0, off)));
    }
    if (near <= 0.0 && depth > 6.0) return c;
    float lace = Noise(vec3(vWorldPos.xz * 0.55, uTime * 0.35)) * 0.6 + Noise(vec3(vWorldPos.xz * 1.9, uTime * 0.7)) * 0.4;
    float surge = 0.5 + 0.5 * sin(uTime * 0.8 - near * 7.0 + Noise(vec3(vWorldPos.xz * 0.06, 0.0)) * 12.0);
    float foam = smoothstep(0.62, 0.95, lace * 0.8 + near * (0.45 + 0.4 * surge)) * smoothstep(0.0, 0.12, near);
    vec3 shallow = c * vec3(1.05, 1.3, 1.25); // paler and greener over the rocks
    c = mix(c, shallow, smoothstep(0.0, 0.5, near));
    // Over a beach the bottom shows through: sand at the very edge, then clear turquoise, deepening to the open sea.
    vec3 light = uSkyAmbient + uSunColor * max(uSunDir.y, 0.1) * mix(0.4, 1.0, shadow);
    float d = max(depth, 0.0);
    c = mix(c, light * vec3(0.05, 0.27, 0.28), exp(-d * 0.55) * 0.75);
    c = mix(c, light * vec3(0.27, 0.27, 0.19), exp(-d * 2.6) * 0.75);
    // Low waves rolling up it, one after another, each thinning to lace behind, and a wash that slides in and out.
    float uneven = Noise(vec3(vWorldPos.xz * 0.09, 3.0)) * 5.0;
    float roll = fract(depth * 0.75 + uTime * 0.11 + uneven * 0.35);
    float line = smoothstep(0.80, 0.97, roll) * (1.0 - smoothstep(0.985, 1.0, roll)) + smoothstep(0.35, 0.95, roll) * 0.35;
    line *= 1.0 - smoothstep(0.5, 1.9, depth);
    float wash = 1.0 - smoothstep(0.0, 0.17 + 0.09 * sin(uTime * 0.7 + uneven * 1.6), depth);
    float lacy = smoothstep(0.30, 0.68, lace);
    foam = max(foam, clamp(line * (0.25 + lacy) + wash * (0.2 + 0.7 * lacy), 0.0, 1.0));
    return mix(c, (uSkyAmbient * 1.5 + uSunColor * mix(0.35, 0.8, shadow)) * vec3(0.88, 0.93, 0.95), foam * 0.8);
}

vec3 ShadeWater(vec3 albedo, vec3 viewDir, float dist)
{
    vec3 n = WaterNormal(vWorldPos.xz, dist);
    float shadow = SunShadow(vWorldPos, vec3(0.0, 1.0, 0.0), max(uSunDir.y, 0.05));
    // What lies in the water: its own dark colour, lit faintly from above.
    vec3 body = albedo * (uSkyAmbient + uSunColor * max(dot(n, uSunDir), 0.0) * mix(0.3, 1.0, shadow) * 0.7);
    for (int i = 0; i < uPointCount; ++i) {
        vec3 toLight = uPointPosRadius[i].xyz - vWorldPos;
        float atten = clamp(1.0 - length(toLight) / uPointPosRadius[i].w, 0.0, 1.0);
        body += albedo * uPointColor[i] * atten * atten;
    }
    // What lies on it: the sky, more of it the lower you look across the water.
    vec3 r = reflect(viewDir, n);
    r.y = abs(r.y);
    float facing = clamp(dot(n, -viewDir), 0.0, 1.0);
    float fresnel = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
    vec3 c = mix(body, SkyColor(r), clamp(fresnel * 0.85 + 0.06, 0.0, 1.0));
    // The sun dancing on the ripples: a sharp glint and a broad sheen.
    float toSun = max(dot(r, uSunDir), 0.0);
    c += uSunColor * (pow(toSun, 260.0) * 7.0 + pow(toSun, 20.0) * 0.18) * shadow;
    for (int i = 0; i < uPointCount; ++i) {
        vec3 toLight = uPointPosRadius[i].xyz - vWorldPos;
        float d = length(toLight);
        float atten = clamp(1.0 - d / (uPointPosRadius[i].w * 1.6), 0.0, 1.0);
        c += uPointColor[i] * pow(max(dot(r, toLight / max(d, 0.0001)), 0.0), 60.0) * atten * 0.8;
    }

    // Foam: lacy white where open water runs shallow against the shore, lapping in and out.
    if (uHasGround == 1 && vColor.a > 0.84) {
        vec2 uv = (vWorldPos.xz - uGroundMin) / uGroundSize;
        if (all(greaterThan(uv, vec2(0.0))) && all(lessThan(uv, vec2(1.0)))) {
            float depth = vWorldPos.y - texture(uGroundHeights, uv).r;
            // Where the ground rises above the surface the water is hidden or only a sheet over the bank: no foam.
            float shore = (1.0 - smoothstep(0.0, 0.35, depth)) * smoothstep(-0.12, 0.02, depth);
            float lap = 0.5 + 0.5 * sin(depth * 7.0 - uTime * 1.8 + Noise(vec3(vWorldPos.xz * 0.4, 0.0)) * 6.0);
            float lace = Noise(vec3(vWorldPos.xz * 1.7, uTime * 0.45)) * 0.6 + Noise(vec3(vWorldPos.xz * 4.3, uTime * 0.9)) * 0.4;
            float foam = smoothstep(0.42, 0.7, lace * (0.55 + 0.45 * lap) + shore * 0.5 - 0.15) * shore;
            foam = max(foam, smoothstep(0.93, 1.0, shore) * 0.45); // a thin bright line right at the water's edge
            vec3 foamColor = (uSkyAmbient * 1.6 + uSunColor * mix(0.35, 0.95, shadow)) * vec3(0.86, 0.9, 0.92);
            c = mix(c, foamColor, clamp(foam, 0.0, 1.0) * 0.8);
        }
    }
    return c;
}

void main()
{
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) {
        n = -n;
    }
    vec3 albedo = vColor.rgb;
    // Painted, not printed: colour drifts a little across every surface, in broad and fine strokes.
    // World-space brushwork would slide across an animated face.
    bool actor = uCharacter != 0;
    float wash = actor ? 0.5 : Noise(vWorldPos * 0.35) * 0.6 + Noise(vWorldPos * 1.8 + 7.0) * 0.4;
    albedo *= 0.82 + 0.36 * wash;
    albedo = mix(albedo, albedo * vec3(1.12, 1.0, 0.82), (wash - 0.5) * 1.2);
    vec3 toCamera = uCameraPos - vWorldPos;
    float dist = length(toCamera);
    vec3 viewDir = -toCamera / max(dist, 0.0001);
    if (!actor && vColor.a > 0.92) {
        float stroke = Strokes(vWorldPos, n, dist);
        albedo *= 0.88 + 0.24 * stroke;
        albedo = mix(albedo, albedo * vec3(0.94, 1.0, 1.08), (0.5 - stroke) * 0.5); // the dark strokes lean cool
    }

    vec3 color;
    if (!actor && vColor.a > 0.78 && vColor.a < 0.92 && n.y > 0.5) {
        // Water (its sides, where a box of it shows any, are shaded as plain surfaces below).
        if (IsSea()) {
            float shadow = SunShadow(vWorldPos, vec3(0.0, 1.0, 0.0), max(uSunDir.y, 0.05));
            // Shadows are only known near the player: let them thin out before that runs out, not end in a line.
            vec3 known = abs((uLightViewProj * vec4(vWorldPos, 1.0)).xyz);
            shadow = mix(shadow, 1.0, smoothstep(0.55, 0.95, max(known.x, known.y)));
            color = WithSurf(SeaColor(vWorldPos, viewDir, dist, shadow), shadow);
            oColor = vec4(mix(color, FogColor(viewDir), SeaHaze(dist)), uAlpha);
            return;
        }
        color = ShadeWater(vColor.rgb * (0.9 + 0.2 * wash), viewDir, dist);
    } else if (vColor.a > 0.25 && vColor.a < (actor ? 0.6 : 0.75)) {
        // Steady glow (markers): full brightness, no lighting.
        color = albedo * 1.3;
    } else if (vColor.a <= 0.25) {
        // Self-glowing surface (fire, embers): flicker per spot, unaffected by lighting.
        float seed = Hash(floor(vWorldPos * 2.0));
        float flicker = 0.75 + 0.25 * sin(uTime * (7.0 + seed * 6.0) + seed * 40.0)
                             + 0.10 * sin(uTime * 23.0 + seed * 11.0);
        color = albedo * flicker * 2.2; // bright enough to bloom
    } else {
        float rawNDotL = dot(n, uSunDir);
        float nDotL = max(rawNDotL, 0.0);
        float shadow = nDotL > 0.0 ? SunShadow(vWorldPos, n, nDotL) : 0.0;
        // Light wraps softly round forms, as in a painting, instead of stopping hard at the terminator.
        float wrapped = clamp((rawNDotL + 0.3) / 1.3, 0.0, 1.0);
        float sun = wrapped * wrapped * mix(0.35, 1.0, shadow) * (nDotL > 0.0 ? 1.0 : 0.6);

        vec3 ambient = mix(uGroundAmbient, uSkyAmbient, n.y * 0.5 + 0.5);
        vec3 light = ambient + uSunColor * sun * mix(0.25, 1.0, shadow);
        if (actor) {
            // Broad bands of light keep small faces readable at the orbit camera distance.
            float key = 0.55 * smoothstep(-0.22, 0.13, rawNDotL) + 0.38 * smoothstep(0.53, 0.82, rawNDotL);
            light = mix(ambient, uSkyAmbient, 0.46) * vec3(1.12, 1.16, 1.26)
                  + uSunColor * key * mix(0.22, 1.0, shadow);
        }
        // A soft rim of sky light on edges turned away from us.
        float rim = pow(1.0 - clamp(dot(n, -viewDir), 0.0, 1.0), 3.0);
        light += uSkyHorizon * rim * 0.35;

        for (int i = 0; i < uPointCount; ++i) {
            vec3 toLight = uPointPosRadius[i].xyz - vWorldPos;
            float d = length(toLight);
            float atten = clamp(1.0 - d / uPointPosRadius[i].w, 0.0, 1.0);
            atten *= atten;
            float diffuse = max(dot(n, toLight / max(d, 0.0001)), 0.0) * 0.8 + 0.2;
            light += uPointColor[i] * diffuse * atten;
        }
        color = albedo * light;
        if (actor) {
            color += rim * (0.08 + 0.16 * max(n.y, 0.0)) * uSkyHorizon;
        }
        if (uWetness > 0.0 && vColor.a > 0.92) {
            // Rain: open ground darkens and takes a sheen of the sky, with puddles where it lies flat.
            float level = smoothstep(0.55, 0.9, n.y);
            float puddle = smoothstep(0.55, 0.7, Noise(vWorldPos * 0.18)) * smoothstep(0.93, 0.99, n.y);
            if (actor) puddle = 0.0;
            float wet = uWetness * level * (actor ? 0.4 : 1.0);
            color *= mix(1.0, 0.62, wet);
            vec3 r = reflect(viewDir, n);
            float fresnel = pow(1.0 - clamp(dot(n, -viewDir), 0.0, 1.0), 4.0);
            vec3 sheen = SkyColor(r) * mix(0.05, 0.6, fresnel) * mix(0.5, 1.0, puddle);
            for (int i = 0; i < uPointCount; ++i) {
                vec3 toLight = uPointPosRadius[i].xyz - vWorldPos;
                float d = length(toLight);
                float atten = clamp(1.0 - d / (uPointPosRadius[i].w * 2.0), 0.0, 1.0);
                float spec = pow(max(dot(r, toLight / max(d, 0.0001)), 0.0), mix(24.0, 120.0, puddle));
                sheen += uPointColor[i] * spec * atten * atten * mix(0.6, 2.0, puddle);
            }
            color += sheen * wet * mix(0.5, 1.0, puddle);
        }
    }

    // Exponential-squared distance fog, thicker near the ground (smoke settles low).
    float heightFactor = exp(-max(vWorldPos.y, 0.0) * 0.02);
    float fogAmount = 1.0 - exp(-pow(dist * uFogDensity, 2.0) * (0.6 + 0.8 * heightFactor));
    fogAmount = clamp(fogAmount, 0.0, 1.0);
    // (Above the horizon, out at sea, it melts into the sky it stands against.)
    vec3 haze = uOcean == 1 ? mix(FogColor(viewDir), SkyColor(viewDir), smoothstep(0.5, 1.0, fogAmount)) : FogColor(viewDir);
    // Land almost lost to the haze has the sea behind it, not sky, wherever it lies below the horizon.
    if (uOcean == 1 && viewDir.y < 0.0 && fogAmount > 0.35 && uCameraPos.y > uSeaLevel) {
        haze = mix(haze, FarSea(viewDir), smoothstep(0.35, 0.95, fogAmount));
    }
    color = mix(color, haze, fogAmount);

    float alpha = uAlpha;
    if (uGhost != 0) {
        // Its lower edge frays and wavers like smoke.
        float fray = (Noise(vec3(vWorldPos.xz * 7.0, vWorldPos.y * 3.0 - uTime * 0.9)) - 0.5) * 0.4;
        float edge = pow(1.0 - clamp(dot(n, -viewDir), 0.0, 1.0), 3.0);
        alpha *= smoothstep(0.08, 0.8, vWorldPos.y - uGhostFeet + fray);
        if (vColor.a > 0.6) {
            float tone = sqrt(clamp(dot(vColor.rgb, vec3(0.3, 0.55, 0.15)), 0.0, 1.0));
            float form = 0.55 + 0.45 * clamp(dot(n, -viewDir) * 0.6 + n.y * 0.4, 0.0, 1.0);
            color = mix(vec3(0.03, 0.10, 0.15), vec3(0.42, 0.72, 0.80), tone) * form + vec3(0.16, 0.48, 0.58) * edge;
            color = mix(color, FogColor(viewDir), clamp(fogAmount, 0.0, 1.0));
            alpha *= mix(0.62, 1.0, edge);
        }
        if (alpha < 0.03) discard;
    }
    oColor = vec4(color, alpha);
}
)";

constexpr const char* kShadowVS = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
uniform mat4 uLightViewProj;
uniform mat4 uModel;
void main()
{
    gl_Position = uLightViewProj * uModel * vec4(aPosition, 1.0);
}
)";

constexpr const char* kShadowFS = R"(#version 460 core
void main() {}
)";

constexpr const char* kSkyVS = R"(#version 460 core
out vec2 vNdc;
void main()
{
    // One triangle that covers the whole screen.
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vNdc = p;
    gl_Position = vec4(p, 1.0, 1.0);
}
)";

constexpr const char* kSkyFS = R"(
in vec2 vNdc;
out vec4 oColor;
uniform mat4 uInvViewProj;

void main()
{
    vec4 world = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 dir = normalize(world.xyz / world.w - uCameraPos);

    float up = clamp(dir.y, 0.0, 1.0);
    vec3 sky = mix(FogColor(dir), uSkyZenith, pow(up, 0.55));

    // Sun: a soft disc dimmed by the smoky air, plus a wide glow.
    float s = max(dot(dir, uSunDir), 0.0);
    sky += uSunColor * (pow(s, 900.0) * 3.0 + pow(s, 40.0) * 0.25);

    if (uOcean == 1 && dir.y < 0.0 && uCameraPos.y > uSeaLevel) {
        // Below the horizon the ocean goes on, past the last of the water drawn with the land.
        float dist = (uCameraPos.y - uSeaLevel) / max(-dir.y, 0.0005);
        vec3 sea = mix(SeaColor(uCameraPos + dir * dist, dir, dist, 1.0), FogColor(dir), SeaHaze(dist));
        sky = mix(sky, sea, smoothstep(0.0, 0.003, -dir.y));
    }
    oColor = vec4(sky, 1.0);
}
)";

// ---- The finish ----------------------------------------------------------------------------

constexpr const char* kFullscreenVS = R"(#version 460 core
out vec2 vUV;
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Ambient occlusion from the depth image: how much nearby geometry hides each point from the sky.
constexpr const char* kAoFS = R"(#version 460 core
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
constexpr const char* kBloomDownFS = R"(#version 460 core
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
constexpr const char* kBloomUpFS = R"(#version 460 core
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
constexpr const char* kCompositeFS = R"(#version 460 core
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
constexpr const char* kShaftFS = R"(#version 460 core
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

// Grass: a field of blades grown around the camera, all made here from the blade's number (nothing is stored). Each
// stands on the ground (from the ground-height image), is as green as the land beneath it on the map (no grass where
// the map isn't green: paths, rock, sand, water, roofs), sways in the wind and bends away from the player's feet. It is
// shaded by the same lighting as everything else (kSceneFS), so it takes shadows, fog and the painterly finish.
constexpr const char* kGrassVS = R"(#version 460 core
uniform mat4 uViewProj;
uniform vec3 uCameraPos;
uniform float uSpacing;
uniform int uGrid;
uniform sampler2D uGroundHeightsVS;
uniform vec2 uGroundMinVS;
uniform vec2 uGroundSizeVS;
uniform sampler2D uGrassMap;
uniform mat4 uMapViewProj;
uniform float uTimeVS;
uniform vec3 uPush;
out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;

float H(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

// A blade is three tapering sections: (side, height along it) for each of its 15 corners.
const vec2 kBlade[15] = vec2[](
    vec2(-1, 0), vec2(1, 0), vec2(-1, 0.45), vec2(1, 0), vec2(1, 0.45), vec2(-1, 0.45),
    vec2(-1, 0.45), vec2(1, 0.45), vec2(-1, 0.8), vec2(1, 0.45), vec2(1, 0.8), vec2(-1, 0.8),
    vec2(-1, 0.8), vec2(1, 0.8), vec2(0, 1));

void main()
{
    ivec2 cell = ivec2(gl_InstanceID % uGrid, gl_InstanceID / uGrid) - uGrid / 2;
    // Anchored to the world, not the camera, so blades stay put as you walk.
    vec2 home = (floor(uCameraPos.xz / uSpacing) + vec2(cell)) * uSpacing;
    vec2 p = home + (vec2(H(home), H(home + 17.31)) - 0.5) * uSpacing * 1.6;

    vec4 m = uMapViewProj * vec4(p.x, 0.0, p.y, 1.0);
    vec3 land = textureLod(uGrassMap, m.xy * 0.5 + 0.5, 0.0).rgb;
    float green = smoothstep(1.12, 1.3, land.g / max(max(land.r, land.b), 0.01)) * smoothstep(0.08, 0.16, land.g);
    float dist = length(p - uCameraPos.xz);
    float height = (0.22 + 0.28 * H(home + 5.7)) * green * (1.0 - smoothstep(18.0, 40.0, dist));
    if (height < 0.03) { gl_Position = vec4(0.0, 0.0, 2.0, 1.0); return; } // nothing grows here: off the screen

    vec2 corner = kBlade[gl_VertexID];
    float t = corner.y;
    float yaw = H(home + 3.1) * 6.2831853;
    vec2 across = vec2(cos(yaw), sin(yaw));
    float width = 0.045 * (1.0 - t * 0.85);
    vec2 g = (p - uGroundMinVS) / uGroundSizeVS;
    float ground = textureLod(uGroundHeightsVS, g, 0.0).r;

    // The wind, in gusts rolling across the field, and the player's feet pushing the blades aside.
    float gust = sin(uTimeVS * 1.7 + p.x * 0.35 + p.y * 0.21) * 0.5 + 0.5;
    vec2 bend = vec2(0.55, 0.25) * (0.15 + 0.35 * gust) + across.yx * sin(uTimeVS * 3.1 + H(home) * 20.0) * 0.05;
    vec2 away = p - uPush.xz;
    float near = (1.0 - smoothstep(0.2, 1.3, length(away))) * (1.0 - smoothstep(0.5, 2.5, abs(uPush.y - ground)));
    bend += normalize(away + 1e-4) * near * 1.1;
    float lean = t * t * height;
    vec3 world = vec3(p.x + across.x * corner.x * width + bend.x * lean,
                      ground - 0.04 + t * height * (1.0 - near * 0.5),
                      p.y + across.y * corner.x * width + bend.y * lean);

    vWorldPos = world;
    // Mostly up-facing, so a field reads as a soft surface rather than thousands of slivers.
    vNormal = normalize(mix(vec3(0.0, 1.0, 0.0), vec3(-across.y, 0.0, across.x), 0.35));
    vec3 linear = pow(land, vec3(2.2));
    vColor = vec4(linear * mix(0.6, 1.05, t) * (0.88 + 0.24 * H(home + 9.0)), 1.0);
    gl_Position = uViewProj * vec4(world, 1.0);
}
)";

// Particles: soft discs turned to face the camera, one quad per particle, from a buffer of instances.
constexpr const char* kParticleVS = R"(#version 460 core
layout(location = 0) in vec4 aPositionSize;
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aGlowSoftness;
layout(location = 3) in vec3 aStreak;
uniform mat4 uViewProj;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec3 uCameraPos;
out float vStreak;
out vec2 vCorner;
out vec4 vColor;
out vec3 vWorldPos;
out vec2 vGlowSoftness;
out float vSize;
const vec2 kCorners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
void main()
{
    vCorner = kCorners[gl_VertexID];
    vColor = aColor;
    vGlowSoftness = aGlowSoftness;
    vSize = aPositionSize.w;
    vStreak = 0.0;
    if (dot(aStreak, aStreak) > 0.0) {
        // A streak: as long as it says, its thin side turned to the camera.
        vec3 side = cross(aStreak, uCameraPos - aPositionSize.xyz);
        side = dot(side, side) > 0.0 ? normalize(side) : uRight;
        vWorldPos = aPositionSize.xyz + side * vCorner.x * aPositionSize.w * 0.5 + aStreak * vCorner.y * 0.5;
        vStreak = 1.0;
    } else {
        vWorldPos = aPositionSize.xyz + (uRight * vCorner.x + uUp * vCorner.y) * aPositionSize.w * 0.5;
    }
    gl_Position = uViewProj * vec4(vWorldPos, 1.0);
}
)";

constexpr const char* kParticleFS = R"(
in vec2 vCorner;
in vec4 vColor;
in vec3 vWorldPos;
in vec2 vGlowSoftness;
in float vSize;
in float vStreak;
out vec4 oColor;
void main()
{
    float r = vStreak > 0.5 ? max(abs(vCorner.x), smoothstep(0.3, 1.0, abs(vCorner.y))) : length(vCorner);
    if (r >= 1.0) discard;
    float crisp = 1.0 - smoothstep(0.6, 1.0, r);
    float soft = pow(1.0 - r, 1.6);
    float shape = mix(crisp, soft, vGlowSoftness.y);

    vec3 toCamera = uCameraPos - vWorldPos;
    float dist = length(toCamera);
    vec3 viewDir = -toCamera / max(dist, 0.0001);
    // Big soft ones (mist, smoke) thin out as the camera comes into them, instead of filling the screen.
    shape *= vStreak > 0.5 ? smoothstep(0.4, 1.5, dist) : smoothstep(max(vSize * 0.25, 0.3), max(vSize * 1.2, 1.2), dist);
    float heightFactor = exp(-max(vWorldPos.y, 0.0) * 0.02);
    float fog = clamp(1.0 - exp(-pow(dist * uFogDensity, 2.0) * (0.6 + 0.8 * heightFactor)), 0.0, 1.0);
    if (vGlowSoftness.x > 0.5) {
        // Light: added on, fading into the fog.
        oColor = vec4(vColor.rgb * vColor.a * shape * (1.0 - fog), 1.0);
    } else {
        vec3 lit = vColor.rgb * (uSkyAmbient * 1.3 + uSunColor * 0.5);
        oColor = vec4(mix(lit, FogColor(viewDir), fog), vColor.a * shape);
    }
}
)";

std::string WithHeader(const char* body)
{
    return std::string("#version 460 core\n") + kCommonFS + body;
}

void APIENTRY GlDebugCallback(GLenum /*source*/, GLenum type, GLuint id, GLenum severity, GLsizei /*length*/,
    const GLchar* message, const void* /*user*/)
{
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }
    if (type == GL_DEBUG_TYPE_ERROR) {
        MV_ERROR("OpenGL error {}: {}", id, message);
    } else {
        MV_DEBUG("OpenGL {}: {}", id, message);
    }
}

} // namespace

Renderer::Renderer()
{
    GLint contextFlags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &contextFlags);
    if (contextFlags & GL_CONTEXT_FLAG_DEBUG_BIT) {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(GlDebugCallback, nullptr);
        MV_DEBUG("OpenGL debug output enabled");
    }

    m_sceneShader = std::make_unique<Shader>(kSceneVS, WithHeader(kSceneFS), "scene");
    m_shadowShader = std::make_unique<Shader>(kShadowVS, kShadowFS, "shadow");
    m_skyShader = std::make_unique<Shader>(kSkyVS, WithHeader(kSkyFS), "sky");
    m_aoShader = std::make_unique<Shader>(kFullscreenVS, kAoFS, "ambient occlusion");
    m_bloomDownShader = std::make_unique<Shader>(kFullscreenVS, kBloomDownFS, "bloom down");
    m_bloomUpShader = std::make_unique<Shader>(kFullscreenVS, kBloomUpFS, "bloom up");
    m_compositeShader = std::make_unique<Shader>(kFullscreenVS, kCompositeFS, "composite");
    m_shaftShader = std::make_unique<Shader>(kFullscreenVS, kShaftFS, "light shafts");
    m_particleShader = std::make_unique<Shader>(kParticleVS, WithHeader(kParticleFS), "particles");
    m_grassShader = std::make_unique<Shader>(kGrassVS, WithHeader(kSceneFS), "grass");

    // Particle instances: position and size, colour, then glow and softness (see Particle).
    glCreateVertexArrays(1, &m_particleVao);
    glCreateBuffers(1, &m_particleBuffer);
    m_particleCapacity = 1024;
    glNamedBufferData(m_particleBuffer, static_cast<GLsizeiptr>(m_particleCapacity * sizeof(float) * 13), nullptr, GL_STREAM_DRAW);
    glVertexArrayVertexBuffer(m_particleVao, 0, m_particleBuffer, 0, sizeof(float) * 13);
    glVertexArrayBindingDivisor(m_particleVao, 0, 1);
    for (GLuint a = 0; a < 4; ++a) {
        const GLuint offsets[] = {0, 4, 8, 10};
        glEnableVertexArrayAttrib(m_particleVao, a);
        glVertexArrayAttribFormat(m_particleVao, a, a == 2 ? 2 : (a == 3 ? 3 : 4), GL_FLOAT, GL_FALSE, offsets[a] * sizeof(float));
        glVertexArrayAttribBinding(m_particleVao, a, 0);
    }
    GLint maxSamples = 4;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    m_samples = std::clamp(maxSamples, 1, 4);

    // Shadow map: a depth texture the sun "sees", compared in hardware for soft edges.
    glCreateTextures(GL_TEXTURE_2D, 1, &m_shadowTexture);
    glTextureStorage2D(m_shadowTexture, 1, GL_DEPTH_COMPONENT32F, kShadowMapSize, kShadowMapSize);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTextureParameterfv(m_shadowTexture, GL_TEXTURE_BORDER_COLOR, border);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTextureParameteri(m_shadowTexture, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glCreateFramebuffers(1, &m_shadowFramebuffer);
    glNamedFramebufferTexture(m_shadowFramebuffer, GL_DEPTH_ATTACHMENT, m_shadowTexture, 0);
    glNamedFramebufferDrawBuffer(m_shadowFramebuffer, GL_NONE);
    glNamedFramebufferReadBuffer(m_shadowFramebuffer, GL_NONE);
    if (glCheckNamedFramebufferStatus(m_shadowFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Shadow framebuffer is incomplete; shadows will be wrong");
    }

    glCreateVertexArrays(1, &m_emptyVao);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_MULTISAMPLE);

    MV_INFO("Renderer ready ({}x{} shadow map)", kShadowMapSize, kShadowMapSize);
}

Renderer::~Renderer()
{
    for (auto& t : m_targets) Release(*t);
    glDeleteFramebuffers(1, &m_shadowFramebuffer);
    glDeleteTextures(1, &m_shadowTexture);
    glDeleteVertexArrays(1, &m_emptyVao);
    glDeleteVertexArrays(1, &m_particleVao);
    glDeleteBuffers(1, &m_particleBuffer);
    if (m_groundHeights) glDeleteTextures(1, &m_groundHeights);
}

void Renderer::SetGroundHeights(const std::vector<float>& heights, int width, int depth, glm::vec2 min, glm::vec2 max)
{
    if (m_groundHeights) glDeleteTextures(1, &m_groundHeights);
    m_groundHeights = 0;
    if (width <= 0 || depth <= 0 || heights.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(depth)) return;
    glCreateTextures(GL_TEXTURE_2D, 1, &m_groundHeights);
    glTextureStorage2D(m_groundHeights, 1, GL_R32F, width, depth);
    glTextureSubImage2D(m_groundHeights, 0, 0, 0, width, depth, GL_RED, GL_FLOAT, heights.data());
    glTextureParameteri(m_groundHeights, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(m_groundHeights, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m_groundMin = min;
    m_groundMax = max;
}

void Renderer::SetGrassMap(unsigned texture, const glm::mat4& worldToMap)
{
    m_grassMap = texture;
    m_grassMapViewProj = worldToMap;
}

void Renderer::DrawParticles(const RenderView& view, const SceneLighting& lighting, std::span<const Particle> particles)
{
    if (particles.empty()) return;
    // Blended ones furthest first, so nearer ones lie over them; then the glowing ones, whose order doesn't matter.
    std::vector<const Particle*> blended, glowing;
    for (const Particle& p : particles) (p.glow ? glowing : blended).push_back(&p);
    const auto far = [&](const Particle* a, const Particle* b) {
        return glm::distance(a->position, view.cameraPosition) > glm::distance(b->position, view.cameraPosition);
    };
    std::sort(blended.begin(), blended.end(), far);
    std::vector<float> data;
    data.reserve(particles.size() * 13);
    for (const auto* list : {&blended, &glowing}) {
        for (const Particle* p : *list) {
            data.insert(data.end(), {p->position.x, p->position.y, p->position.z, p->size, p->color.r, p->color.g, p->color.b, p->color.a,
                                        p->glow ? 1.0f : 0.0f, std::clamp(p->softness, 0.0f, 1.0f), p->streak.x, p->streak.y, p->streak.z});
        }
    }
    if (particles.size() > m_particleCapacity) {
        m_particleCapacity = particles.size() * 2;
        glNamedBufferData(m_particleBuffer, static_cast<GLsizeiptr>(m_particleCapacity * sizeof(float) * 13), nullptr, GL_STREAM_DRAW);
    }
    glNamedBufferSubData(m_particleBuffer, 0, static_cast<GLsizeiptr>(data.size() * sizeof(float)), data.data());

    Shader& s = *m_particleShader;
    s.Bind();
    s.Set("uViewProj", view.projection * view.view);
    s.Set("uRight", glm::vec3(view.view[0][0], view.view[1][0], view.view[2][0]));
    s.Set("uUp", glm::vec3(view.view[0][1], view.view[1][1], view.view[2][1]));
    s.Set("uCameraPos", view.cameraPosition);
    s.Set("uSunDir", glm::normalize(lighting.sunDirection));
    s.Set("uSunColor", lighting.sunColor);
    s.Set("uSkyHorizon", lighting.skyHorizon);
    s.Set("uSkyZenith", lighting.skyZenith);
    s.Set("uSkyAmbient", lighting.skyAmbient);
    s.Set("uFogDensity", lighting.fogDensity);
    glBindVertexArray(m_particleVao);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    if (!blended.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArraysInstancedBaseInstance(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(blended.size()), 0);
    }
    if (!glowing.empty()) {
        glBlendFunc(GL_ONE, GL_ONE);
        glDrawArraysInstancedBaseInstance(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(glowing.size()), static_cast<GLuint>(blended.size()));
    }
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::Render(const RenderView& view, const SceneLighting& lighting, const std::vector<DrawItem>& items,
    std::span<const Particle> particles)
{
    const glm::vec3 sunDir = glm::normalize(lighting.sunDirection);

    // --- 1. Shadow pass: render depth from the sun's point of view ---------------------------
    // The light looks from a fixed direction; only its position follows shadowCenter. Depth range is
    // generous so tall cliffs and towers outside the square still cast into it.
    const float extent = lighting.shadowExtent;
    const float depthRange = 600.0f;
    const glm::vec3 lightUp = std::abs(sunDir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::mat4 lightView = glm::lookAt(lighting.shadowCenter + sunDir * (depthRange * 0.5f), lighting.shadowCenter, lightUp);
    glm::mat4 lightProj = glm::ortho(-extent, extent, -extent, extent, 0.1f, depthRange);

    // Snap the shadow map to whole texels so shadow edges don't shimmer as the player moves.
    {
        glm::vec4 origin = lightProj * lightView * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
        const float half = static_cast<float>(kShadowMapSize) * 0.5f;
        const glm::vec2 texel = glm::vec2(origin) * half;
        const glm::vec2 offset = (glm::round(texel) - texel) / half;
        lightProj[3][0] += offset.x;
        lightProj[3][1] += offset.y;
    }
    const glm::mat4 lightViewProj = lightProj * lightView;

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFramebuffer);
    glViewport(0, 0, kShadowMapSize, kShadowMapSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE); // thin walls and planks must still cast shadows from both sides
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 3.0f);

    m_shadowShader->Bind();
    m_shadowShader->Set("uLightViewProj", lightViewProj);
    for (const DrawItem& item : items) {
        if (item.castsShadow && item.alpha >= 1.0f) {
            m_shadowShader->Set("uModel", item.transform);
            item.mesh->Draw();
        }
    }

    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_CULL_FACE);

    // --- 2. Main pass -------------------------------------------------------------------------
    Targets& targets = TargetsFor(view.width, view.height);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.msaaFramebuffer);
    glViewport(0, 0, view.width, view.height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const glm::mat4 viewProj = view.projection * view.view;

    auto setCommon = [&](Shader& shader) {
        shader.Set("uSunDir", sunDir);
        shader.Set("uSunColor", lighting.sunColor);
        shader.Set("uSkyZenith", lighting.skyZenith);
        shader.Set("uSkyHorizon", lighting.skyHorizon);
        shader.Set("uCameraPos", view.cameraPosition);
        shader.Set("uSkyAmbient", lighting.skyAmbient);
        shader.Set("uFogDensity", lighting.fogDensity);
        shader.Set("uTime", lighting.time);
        // Portraits and maps, which have no haze, have no horizon either.
        shader.Set("uOcean", lighting.ocean && lighting.fogDensity > 0.0f ? 1 : 0);
        shader.Set("uSeaLevel", lighting.seaLevel);
        shader.Set("uSeaColor", lighting.seaColor);
        shader.Set("uCoastMin", lighting.coastMin);
        shader.Set("uCoastMax", lighting.coastMax);
        const int seaRocks = std::min(static_cast<int>(lighting.seaRocks.size()), kMaxSeaRocks);
        shader.Set("uSeaRockCount", seaRocks);
        for (int i = 0; i < seaRocks; ++i) shader.Set("uSeaRocks[" + std::to_string(i) + "]", lighting.seaRocks[static_cast<std::size_t>(i)]);
    };

    // Sky: drawn first at maximum depth, without writing depth.
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    m_skyShader->Bind();
    setCommon(*m_skyShader);
    m_skyShader->Set("uInvViewProj", glm::inverse(viewProj));
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);

    // Scene
    Shader& scene = *m_sceneShader;
    scene.Bind();
    setCommon(scene);
    scene.Set("uViewProj", viewProj);
    scene.Set("uSkyAmbient", lighting.skyAmbient);
    scene.Set("uGroundAmbient", lighting.groundAmbient);
    scene.Set("uFogDensity", lighting.fogDensity);
    scene.Set("uWetness", std::clamp(lighting.wetness, 0.0f, 1.0f));
    scene.Set("uTime", lighting.time);
    scene.Set("uLightViewProj", lightViewProj);
    scene.Set("uShadowTexel", 1.0f / static_cast<float>(kShadowMapSize));
    scene.Set("uShadowMap", 0);
    glBindTextureUnit(0, m_shadowTexture);
    scene.Set("uGroundHeights", 1);
    scene.Set("uHasGround", m_groundHeights ? 1 : 0);
    scene.Set("uGroundMin", m_groundMin);
    scene.Set("uGroundSize", m_groundMax - m_groundMin);
    if (m_groundHeights) glBindTextureUnit(1, m_groundHeights);

    // The lights that reach nearest the camera (a light does nothing beyond its radius).
    std::vector<const PointLight*> lights;
    lights.reserve(lighting.pointLights.size());
    for (const PointLight& light : lighting.pointLights) lights.push_back(&light);
    const auto reach = [&](const PointLight* l) { return glm::distance(l->position, view.cameraPosition) - l->radius; };
    if (lights.size() > static_cast<std::size_t>(kMaxPointLights)) {
        std::partial_sort(lights.begin(), lights.begin() + kMaxPointLights, lights.end(),
            [&](const PointLight* a, const PointLight* b) { return reach(a) < reach(b); });
    }
    const int count = std::min(static_cast<int>(lights.size()), kMaxPointLights);
    scene.Set("uPointCount", count);
    for (int i = 0; i < count; ++i) {
        const PointLight& light = *lights[static_cast<size_t>(i)];
        const std::string index = "[" + std::to_string(i) + "]";
        scene.Set("uPointPosRadius" + index, glm::vec4(light.position, light.radius));
        scene.Set("uPointColor" + index, light.color);
    }

    scene.Set("uAlpha", 1.0f);
    bool character = false, ghost = false;
    scene.Set("uCharacter", 0);
    scene.Set("uGhost", 0);
    const auto setMaterial = [&](const DrawItem& item) {
        if (item.character != character) {
            character = item.character;
            scene.Set("uCharacter", character ? 1 : 0);
        }
        if (item.ghost != ghost) {
            ghost = item.ghost;
            scene.Set("uGhost", ghost ? 1 : 0);
        }
        if (ghost) scene.Set("uGhostFeet", item.ghostFeet);
    };
    for (const DrawItem& item : items) {
        if (!item.visible || item.alpha < 1.0f) {
            continue;
        }
        setMaterial(item);
        scene.Set("uModel", item.transform);
        item.mesh->Draw();
    }

    // See-through items last, blended over the scene. They don't write depth, and are pulled
    // slightly toward the camera so ground markers never flicker into the terrain.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-2.0f, -4.0f);
    for (const DrawItem& item : items) {
        if (!item.visible || item.ghost || item.alpha >= 1.0f) {
            continue;
        }
        setMaterial(item);
        scene.Set("uModel", item.transform);
        scene.Set("uAlpha", item.alpha);
        item.mesh->Draw();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // Grass, grown around the camera.
    if (view.grass && m_grassMap && m_groundHeights) {
        constexpr int kGrid = 150;
        Shader& g = *m_grassShader;
        g.Bind();
        setCommon(g);
        g.Set("uViewProj", viewProj);
        g.Set("uSkyAmbient", lighting.skyAmbient);
        g.Set("uGroundAmbient", lighting.groundAmbient);
        g.Set("uFogDensity", lighting.fogDensity);
        g.Set("uWetness", 0.0f);
        g.Set("uTime", lighting.time);
        g.Set("uTimeVS", lighting.time);
        g.Set("uAlpha", 1.0f);
        g.Set("uLightViewProj", lightViewProj);
        g.Set("uShadowTexel", 1.0f / static_cast<float>(kShadowMapSize));
        g.Set("uShadowMap", 0);
        g.Set("uHasGround", 0);
        g.Set("uPointCount", 0);
        g.Set("uSpacing", 0.3f);
        g.Set("uGrid", kGrid);
        g.Set("uGroundHeightsVS", 1);
        g.Set("uGroundHeights", 1);
        g.Set("uGroundMinVS", m_groundMin);
        g.Set("uGroundSizeVS", m_groundMax - m_groundMin);
        g.Set("uGrassMap", 2);
        g.Set("uMapViewProj", m_grassMapViewProj);
        g.Set("uPush", view.grassPush);
        glBindTextureUnit(0, m_shadowTexture);
        glBindTextureUnit(1, m_groundHeights);
        glBindTextureUnit(2, m_grassMap);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(m_emptyVao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 15, kGrid * kGrid);
        glEnable(GL_CULL_FACE);
    }
    // The depth the finish works from is taken before any ghosts are drawn: no outlines or shading in corners for them.
    glBlitNamedFramebuffer(targets.msaaFramebuffer, targets.framebuffer, 0, 0, view.width, view.height, 0, 0, view.width, view.height,
        GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    // Ghosts: twice over, first only leaving their depth behind, so that only their nearest surface is then blended.
    if (std::any_of(items.begin(), items.end(), [](const DrawItem& item) { return item.ghost; })) {
        scene.Bind();
        const auto drawGhosts = [&] {
            for (const DrawItem& item : items) {
                if (!item.visible || !item.ghost) continue;
                setMaterial(item);
                scene.Set("uModel", item.transform);
                scene.Set("uAlpha", item.alpha);
                item.mesh->Draw();
            }
        };
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawGhosts();
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        drawGhosts();
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    DrawParticles(view, lighting, particles);

    // --- 3. The finish ------------------------------------------------------------------------
    glBlitNamedFramebuffer(targets.msaaFramebuffer, targets.framebuffer, 0, 0, view.width, view.height, 0, 0, view.width, view.height,
        GL_COLOR_BUFFER_BIT, GL_NEAREST);
    PostProcess(view, lighting, targets);
}

Renderer::Targets& Renderer::TargetsFor(int width, int height)
{
    for (auto& t : m_targets) {
        if (t->width == width && t->height == height) return *t;
    }
    if (m_targets.size() >= 4) { // sizes that are no longer used (the window was resized)
        Release(*m_targets.front());
        m_targets.erase(m_targets.begin());
    }
    auto t = std::make_unique<Targets>();
    t->width = width;
    t->height = height;
    t->samples = m_samples;

    glCreateRenderbuffers(1, &t->msaaColor);
    glNamedRenderbufferStorageMultisample(t->msaaColor, t->samples, GL_RGBA16F, width, height);
    glCreateRenderbuffers(1, &t->msaaDepth);
    glNamedRenderbufferStorageMultisample(t->msaaDepth, t->samples, GL_DEPTH_COMPONENT32F, width, height);
    glCreateFramebuffers(1, &t->msaaFramebuffer);
    glNamedFramebufferRenderbuffer(t->msaaFramebuffer, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t->msaaColor);
    glNamedFramebufferRenderbuffer(t->msaaFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t->msaaDepth);

    const auto texture = [](unsigned& id, GLenum format, int w, int h) {
        glCreateTextures(GL_TEXTURE_2D, 1, &id);
        glTextureStorage2D(id, 1, format, w, h);
        glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    texture(t->color, GL_RGBA16F, width, height);
    texture(t->depth, GL_DEPTH_COMPONENT32F, width, height);
    glTextureParameteri(t->depth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(t->depth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glCreateFramebuffers(1, &t->framebuffer);
    glNamedFramebufferTexture(t->framebuffer, GL_COLOR_ATTACHMENT0, t->color, 0);
    glNamedFramebufferTexture(t->framebuffer, GL_DEPTH_ATTACHMENT, t->depth, 0);

    texture(t->ao, GL_R8, std::max(1, width / 2), std::max(1, height / 2));
    glCreateFramebuffers(1, &t->aoFramebuffer);
    glNamedFramebufferTexture(t->aoFramebuffer, GL_COLOR_ATTACHMENT0, t->ao, 0);
    texture(t->shafts, GL_R11F_G11F_B10F, std::max(1, width / 2), std::max(1, height / 2));
    glCreateFramebuffers(1, &t->shaftFramebuffer);
    glNamedFramebufferTexture(t->shaftFramebuffer, GL_COLOR_ATTACHMENT0, t->shafts, 0);

    // Bloom: each level half the last, down to about 16 pixels.
    glm::ivec2 size(width / 2, height / 2);
    for (int level = 0; level < 6 && size.x >= 16 && size.y >= 16; ++level) {
        unsigned tex = 0, fb = 0;
        texture(tex, GL_R11F_G11F_B10F, size.x, size.y);
        glCreateFramebuffers(1, &fb);
        glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, tex, 0);
        t->bloom.push_back(tex);
        t->bloomFramebuffers.push_back(fb);
        t->bloomSizes.push_back(size);
        size /= 2;
    }
    if (glCheckNamedFramebufferStatus(t->msaaFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE ||
        glCheckNamedFramebufferStatus(t->framebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        MV_ERROR("Render images for {}x{} are incomplete", width, height);
    }
    MV_DEBUG("Render images for {}x{} ({}x anti-aliasing, {} bloom levels)", width, height, t->samples, t->bloom.size());
    m_targets.push_back(std::move(t));
    return *m_targets.back();
}

void Renderer::Release(Targets& t)
{
    const unsigned fbs[] = {t.msaaFramebuffer, t.framebuffer, t.aoFramebuffer, t.shaftFramebuffer};
    glDeleteFramebuffers(4, fbs);
    const unsigned rbs[] = {t.msaaColor, t.msaaDepth};
    glDeleteRenderbuffers(2, rbs);
    const unsigned texs[] = {t.color, t.depth, t.ao, t.shafts};
    glDeleteTextures(4, texs);
    if (!t.bloom.empty()) {
        glDeleteTextures(static_cast<GLsizei>(t.bloom.size()), t.bloom.data());
        glDeleteFramebuffers(static_cast<GLsizei>(t.bloomFramebuffers.size()), t.bloomFramebuffers.data());
    }
    t = {};
}

void Renderer::PostProcess(const RenderView& view, const SceneLighting& lighting, Targets& t)
{
    const SceneLighting::Grade& grade = lighting.grade;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(m_emptyVao);
    const glm::vec2 texel(1.0f / static_cast<float>(t.width), 1.0f / static_cast<float>(t.height));
    const bool ortho = view.projection[3][3] > 0.5f;

    // Ambient occlusion, at half size.
    const bool ao = view.ambientOcclusion && grade.ambientOcclusion > 0.0f && !ortho;
    if (ao) {
        glBindFramebuffer(GL_FRAMEBUFFER, t.aoFramebuffer);
        glViewport(0, 0, std::max(1, t.width / 2), std::max(1, t.height / 2));
        m_aoShader->Bind();
        m_aoShader->Set("uDepth", 0);
        m_aoShader->Set("uInvProj", glm::inverse(view.projection));
        m_aoShader->Set("uProjScale", view.projection[1][1] * 0.5f * static_cast<float>(t.height / 2));
        m_aoShader->Set("uTexel", texel * 2.0f);
        m_aoShader->Set("uRadius", 0.9f);
        m_aoShader->Set("uWideRadius", 3.5f);
        glBindTextureUnit(0, t.depth);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    // Bloom: shrink, keeping the bright parts, then grow back adding each level on.
    const bool bloom = view.bloom && grade.bloom > 0.0f && !t.bloom.empty();
    if (bloom) {
        m_bloomDownShader->Bind();
        m_bloomDownShader->Set("uSource", 0);
        for (std::size_t i = 0; i < t.bloom.size(); ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.bloomFramebuffers[i]);
            glViewport(0, 0, t.bloomSizes[i].x, t.bloomSizes[i].y);
            const glm::ivec2 source = i == 0 ? glm::ivec2(t.width, t.height) : t.bloomSizes[i - 1];
            m_bloomDownShader->Set("uTexel", glm::vec2(1.0f) / glm::vec2(source));
            m_bloomDownShader->Set("uThreshold", i == 0 ? grade.bloomThreshold : -1.0f);
            glBindTextureUnit(0, i == 0 ? t.color : t.bloom[i - 1]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        m_bloomUpShader->Bind();
        m_bloomUpShader->Set("uSource", 0);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (std::size_t i = t.bloom.size() - 1; i > 0; --i) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.bloomFramebuffers[i - 1]);
            glViewport(0, 0, t.bloomSizes[i - 1].x, t.bloomSizes[i - 1].y);
            m_bloomUpShader->Set("uTexel", glm::vec2(1.0f) / glm::vec2(t.bloomSizes[i]));
            glBindTextureUnit(0, t.bloom[i]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glDisable(GL_BLEND);
    }

    // Light shafts, at half size: only while the sun is up and somewhere near the view.
    float shaftStrength = 0.0f;
    if (view.lightShafts && grade.lightShafts > 0.0f && !ortho) {
        const glm::vec3 sunDir = glm::normalize(lighting.sunDirection);
        const glm::vec4 clip = view.projection * view.view * glm::vec4(view.cameraPosition + sunDir * 1000.0f, 1.0f);
        if (clip.w > 0.0f) {
            const glm::vec2 sunUV = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
            // Fade as the sun leaves the screen, and as it sinks below the horizon.
            const glm::vec2 outside = glm::max(glm::abs(sunUV - 0.5f) - 0.5f, glm::vec2(0.0f));
            const float onScreen = 1.0f - glm::smoothstep(0.0f, 0.6f, glm::length(outside));
            const float up = glm::smoothstep(-0.02f, 0.12f, sunDir.y);
            shaftStrength = grade.lightShafts * onScreen * up;
            if (shaftStrength > 0.001f) {
                glBindFramebuffer(GL_FRAMEBUFFER, t.shaftFramebuffer);
                glViewport(0, 0, std::max(1, t.width / 2), std::max(1, t.height / 2));
                m_shaftShader->Bind();
                m_shaftShader->Set("uScene", 0);
                m_shaftShader->Set("uDepth", 1);
                m_shaftShader->Set("uSunUV", sunUV);
                m_shaftShader->Set("uAspect", static_cast<float>(t.width) / static_cast<float>(t.height));
                m_shaftShader->Set("uSunColor", lighting.sunColor);
                glBindTextureUnit(0, t.color);
                glBindTextureUnit(1, t.depth);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            } else {
                shaftStrength = 0.0f;
            }
        }
    }

    // Everything together, into the view's own framebuffer.
    glBindFramebuffer(GL_FRAMEBUFFER, view.framebuffer);
    glViewport(0, 0, view.width, view.height);
    Shader& c = *m_compositeShader;
    c.Bind();
    c.Set("uScene", 0);
    c.Set("uDepth", 1);
    c.Set("uAo", 2);
    c.Set("uBloom", 3);
    c.Set("uShafts", 4);
    glBindTextureUnit(4, t.shafts);
    c.Set("uShaftStrength", shaftStrength);
    glBindTextureUnit(0, t.color);
    glBindTextureUnit(1, t.depth);
    glBindTextureUnit(2, t.ao);
    glBindTextureUnit(3, t.bloom.empty() ? t.color : t.bloom[0]);
    c.Set("uTexel", texel);
    c.Set("uExposure", lighting.exposure);
    c.Set("uProjA", view.projection[2][2]);
    c.Set("uProjB", view.projection[3][2]);
    c.Set("uOrtho", ortho ? 1 : 0);
    c.Set("uAoStrength", ao ? grade.ambientOcclusion : 0.0f);
    c.Set("uBloomStrength", bloom ? grade.bloom : 0.0f);
    c.Set("uOutline", view.outlines ? grade.outline : 0.0f);
    c.Set("uVignette", view.vignette ? grade.vignette : 0.0f);
    c.Set("uSaturation", grade.saturation);
    c.Set("uContrast", grade.contrast);
    c.Set("uShadowTint", grade.shadowTint);
    c.Set("uHighlightTint", grade.highlightTint);
    c.Set("uPixelScale", std::max(1.0f, static_cast<float>(t.height) / 1080.0f) * 1.5f);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

} // namespace mv
