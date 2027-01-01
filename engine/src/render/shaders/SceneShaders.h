#pragma once

// Shaders for the scene itself: lighting, materials, water and shadows.


namespace mv {

// ---------------------------------------------------------------------------------------------
// Shaders. Kept inline for now; they'll move to asset files once we have an asset pipeline.
// ---------------------------------------------------------------------------------------------

inline constexpr const char* kSceneVS = R"(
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
    vec4 world = uModel * vec4(Drape(aPosition), 1.0);
    vWorldPos = world.xyz;
    vNormal = transpose(inverse(mat3(uModel))) * DrapeNormal(aPosition, aNormal);
    vColor = aColor;
    gl_Position = uViewProj * world;
}
)";

// Shared colour tools: fog colour (sky and scene must match exactly). Both write linear, unclamped colour;
// the composite pass tone maps it for the display.
inline constexpr const char* kCommonFS = R"(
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

inline constexpr const char* kSceneFS = R"(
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

inline constexpr const char* kShadowVS = R"(
layout(location = 0) in vec3 aPosition;
uniform mat4 uLightViewProj;
uniform mat4 uModel;
void main()
{
    gl_Position = uLightViewProj * uModel * vec4(Drape(aPosition), 1.0);
}
)";

inline constexpr const char* kShadowFS = R"(#version 460 core
void main() {}
)";

inline constexpr const char* kSkyVS = R"(#version 460 core
out vec2 vNdc;
void main()
{
    // One triangle that covers the whole screen.
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vNdc = p;
    gl_Position = vec4(p, 1.0, 1.0);
}
)";

inline constexpr const char* kSkyFS = R"(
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

} // namespace mv
