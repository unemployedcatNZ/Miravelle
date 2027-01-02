#pragma once

// The shader that paints the map as an old parchment.


namespace mv {

inline constexpr const char* kVS = R"(#version 460 core
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

inline constexpr const char* kFSHead = R"(#version 460 core
out vec4 oColor;

uniform vec2 uScreen;
uniform int uIconsOnly;     // 1: draw only the icon list (for interface icons)
uniform vec4 uMapRect;      // min x, min y, max x, max y (pixels, top-left origin)
uniform vec2 uCenter;       // world XZ at the middle of the map
uniform float uZoom;        // pixels per metre
uniform float uScale;       // interface scale
uniform float uTime;
uniform mat4 uImageViewProj;
uniform sampler2D uImage;
uniform sampler2D uHeight;
uniform int uHasHeight;
uniform vec4 uHeightRect;   // world min x, min z, max x, max z
uniform float uSeaLevel;
uniform vec4 uPlayer;       // screen x, y, facing direction on screen
uniform vec3 uDestination;  // screen x, y, 1 when there is one
uniform vec3 uWaypoint;     // screen x, y, 1 when there is one
uniform vec4 uHighlight;    // screen x, y, radius, strength
uniform vec2 uCompass;      // screen position of the compass rose
uniform int uAreaCount;
uniform vec3 uAreas[8];     // quest objective areas: world XZ and radius
uniform int uIconCount;
uniform vec4 uIcons[48];    // screen x, y, symbol, radius (negative radius = hovered)
)";

inline constexpr const char* kFSMain = R"(
float Hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float Noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), u.x), mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), u.x), u.y);
}

float Fbm(vec2 p)
{
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * Noise(p);
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return v;
}

// Anti-aliased line through value v at every `spacing`, about `width` pixels wide.
// dv is fwidth(v), taken by the caller outside any branch.
float Lines(float v, float spacing, float width, float dv)
{
    float f = v / spacing;
    float d = abs(fract(f - 0.5) - 0.5) / max(dv / spacing, 1e-5);
    return 1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, d);
}

vec3 DrawIcon(vec3 col, vec2 px, vec4 icon)
{
    bool hovered = icon.w < 0.0;
    float radius = abs(icon.w) * (hovered ? 1.15 : 1.0);
    int type = int(icon.z + 0.5);
    vec2 u = (px - icon.xy) / radius;
    u.y = -u.y; // symbols are drawn y-up
    float pixel = 1.0 / radius;
    float r = length(u);
    if (r > 1.6) return col;

    vec3 symbolColor;
    float sd = Symbol(type, u * 1.25, symbolColor);
    bool bare = type >= 7 && type <= 10; // interface symbols (7 to 10) have no badge; places do

    if (!bare) {
        col = mix(col, vec3(0.25, 0.15, 0.07), (1.0 - smoothstep(0.85, 1.35, r)) * 0.35); // shadow
        col = mix(col, vec3(0.96, 0.9, 0.76), 1.0 - smoothstep(1.0 - pixel, 1.0, r));
        col = mix(col, vec3(0.24, 0.15, 0.08), 1.0 - smoothstep(pixel, 2.0 * pixel, abs(r - 0.94) - 0.04));
        if (hovered) {
            col = mix(col, vec3(0.62, 0.47, 0.24), 1.0 - smoothstep(pixel, 2.0 * pixel, abs(r - 1.12) - 0.06));
        }
        // Inked symbols: the castle in red, everything else in brown.
        symbolColor = type == 0 ? vec3(0.55, 0.13, 0.08) : vec3(0.24, 0.15, 0.08);
    }
    col = mix(col, symbolColor, 1.0 - smoothstep(0.0, 1.25 * pixel, sd));
    return col;
}

void main()
{
    vec2 px = vec2(gl_FragCoord.x, uScreen.y - gl_FragCoord.y);

    if (uIconsOnly == 1) {
        vec3 col = vec3(0.0);
        float alpha = 0.0;
        for (int i = 0; i < uIconCount; ++i) {
            float radius = abs(uIcons[i].w);
            vec2 u = (px - uIcons[i].xy) / radius;
            u.y = -u.y;
            vec3 symbolColor;
            float sd = Symbol(int(uIcons[i].z + 0.5), u * 1.25, symbolColor);
            float a = 1.0 - smoothstep(0.0, 1.25 / radius, sd);
            int t = int(uIcons[i].z + 0.5);
            if (t <= 7) symbolColor = t == 0 ? vec3(1.0, 0.48, 0.42) : vec3(0.95, 0.87, 0.68); // light, to show on dark glass
            if (t > 10) symbolColor = vec3(0.95, 0.87, 0.68);
            col = mix(col, symbolColor, a);
            alpha = max(alpha, a);
        }
        if (alpha <= 0.0) discard;
        oColor = vec4(col, alpha);
        return;
    }

    if (px.x < uMapRect.x || px.y < uMapRect.y || px.x > uMapRect.z || px.y > uMapRect.w) discard;
    vec2 mid = (uMapRect.xy + uMapRect.zw) * 0.5;
    // North is up and east is to the right (world -X), matching the minimap.
    vec2 world = uCenter - (px - mid) / uZoom;

    // Paper: a warm base with large stains and fine grain.
    vec3 paper = vec3(0.9, 0.81, 0.63);
    paper = mix(paper, vec3(0.8, 0.68, 0.48), smoothstep(0.45, 0.85, Fbm(world * 0.012)) * 0.6);
    paper *= 0.96 + 0.06 * Noise(px * 0.6) + 0.03 * Noise(px * 0.08);
    vec3 col = paper;

    // The surveyed image, turned into sepia ink washes.
    vec4 clip = uImageViewProj * vec4(world.x, 0.0, world.y, 1.0);
    vec2 uv = clip.xy * 0.5 + 0.5;
    bool inside = all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)));
    float height = uSeaLevel + 10.0;
    bool water = false;
    if (uHasHeight == 1) {
        vec2 huv = (world - uHeightRect.xy) / (uHeightRect.zw - uHeightRect.xy);
        height = texture(uHeight, huv).r;
        water = height < uSeaLevel;
    }

    // Screen-space rates of change, taken here where every pixel runs the same code.
    float dHeight = fwidth(height);
    vec2 dWorld = fwidth(world);
    float wave = world.y + sin(world.x * 0.09) * 2.5 + Fbm(world * 0.03) * 6.0;
    float dWave = fwidth(wave);

    if (inside && !water) {
        vec3 img = texture(uImage, uv).rgb;
        float lum = clamp(dot(img, vec3(0.3, 0.55, 0.15)) * 2.2, 0.0, 1.0);
        vec3 ink = mix(vec3(0.36, 0.22, 0.11), vec3(1.0), lum);
        col = paper * mix(vec3(1.0), ink, 0.62);
        // Keep a hint of the original colour (forests, fields, roofs) under the ink.
        vec3 hue = img / max(dot(img, vec3(0.333)), 0.02);
        col = mix(col, col * clamp(hue, 0.6, 1.5), 0.22);
    }

    if (uHasHeight == 1) {
        vec2 huv = (world - uHeightRect.xy) / (uHeightRect.zw - uHeightRect.xy);
        if (water) {
            // Sea: a muted blue-green wash, darker near the shore, with engraved wave lines.
            float nearShore = smoothstep(uSeaLevel - 25.0, uSeaLevel, textureLod(uHeight, huv, 4.0).r);
            col = paper * mix(vec3(0.66, 0.75, 0.74), vec3(0.52, 0.63, 0.64), nearShore);
            float hatch = Lines(wave, 7.0, 1.0, dWave) * smoothstep(0.35, 0.6, Noise(world * vec2(0.05, 0.2)));
            col = mix(col, vec3(0.3, 0.38, 0.4), hatch * 0.35);
        } else {
            // Hill shading from the height slope (light from the north-west).
            float e = (uHeightRect.z - uHeightRect.x) / float(textureSize(uHeight, 0).x);
            float hx = texture(uHeight, huv + vec2(1.0 / float(textureSize(uHeight, 0).x), 0.0)).r - height;
            float hz = texture(uHeight, huv + vec2(0.0, 1.0 / float(textureSize(uHeight, 0).y))).r - height;
            vec3 n = normalize(vec3(-hx, e, -hz));
            float light = dot(n, normalize(vec3(-0.5, 0.75, 0.45)));
            col *= mix(0.78, 1.08, clamp(light, 0.0, 1.0));

            // Contour lines every 5 m, stronger every 25 m; faded where they would crowd together.
            float density = dHeight / 5.0;
            float fade = 1.0 - smoothstep(0.25, 0.6, density);
            col = mix(col, vec3(0.45, 0.3, 0.16), Lines(height, 5.0, 0.8, dHeight) * 0.22 * fade);
            col = mix(col, vec3(0.4, 0.25, 0.12), Lines(height, 25.0, 1.2, dHeight) * 0.38 * (1.0 - smoothstep(0.5, 1.5, density)));
        }
        // Coastline: a firm ink line where land meets the sea.
        col = mix(col, vec3(0.2, 0.13, 0.07), Lines(height - uSeaLevel, 100000.0, 1.8, dHeight) * 0.9);
    }

    // A faint survey grid every 100 m.
    col = mix(col, vec3(0.35, 0.22, 0.12), max(Lines(world.x, 100.0, 1.0, dWorld.x), Lines(world.y, 100.0, 1.0, dWorld.y)) * 0.1);

    // Quest areas: an amber wash, hatched like a surveyor's mark, with an inked, slightly ragged edge.
    float metre = 1.0 / uZoom; // one pixel, in metres
    for (int i = 0; i < uAreaCount; ++i) {
        vec2 d = world - uAreas[i].xy;
        float a = atan(d.y, d.x);
        float edge = uAreas[i].z * (1.0 + 0.07 * sin(a * 5.0 + uAreas[i].x) + 0.04 * sin(a * 3.0 - uAreas[i].y));
        float dist = length(d) - edge;
        float inside = 1.0 - smoothstep(-metre, metre, dist);
        float hatch = 1.0 - smoothstep(0.0, 1.2, abs(mod(px.x + px.y, 9.0 * uScale) - 4.5 * uScale) - 0.6 * uScale);
        col = mix(col, vec3(0.95, 0.62, 0.16), inside * (0.28 + 0.22 * hatch));
        col = mix(col, vec3(0.62, 0.3, 0.06), (1.0 - smoothstep(1.0 * uScale, 2.4 * uScale, abs(dist / metre))) * 0.9);
    }

    // Landmarks, the destination and the player.
    if (uHighlight.w > 0.0) {
        float d = length(px - uHighlight.xy);
        float ring = 1.0 - smoothstep(1.0, 2.5, abs(d - uHighlight.z) - 1.5 * uScale);
        col = mix(col, vec3(0.75, 0.16, 0.1), ring * uHighlight.w);
    }
    for (int i = 0; i < uIconCount; ++i) {
        col = DrawIcon(col, px, uIcons[i]);
    }
    if (uDestination.z > 0.5) {
        float d = length(px - uDestination.xy);
        float pulse = (9.0 + 2.0 * sin(uTime * 5.0)) * uScale;
        col = mix(col, vec3(0.12, 0.35, 0.8), 1.0 - smoothstep(3.0 * uScale, 3.0 * uScale + 1.0, d));
        col = mix(col, vec3(0.12, 0.35, 0.8), (1.0 - smoothstep(0.8 * uScale, 0.8 * uScale + 1.0, abs(d - pulse))) * 0.9);
    }
    if (uWaypoint.z > 0.5) {
        float size = 15.0 * uScale;
        vec2 u = (px - uWaypoint.xy) / size;
        u.y = -u.y;
        vec3 unused;
        float sd = Symbol(10, u, unused) * size;
        col = mix(col, vec3(0.96, 0.9, 0.76), (1.0 - smoothstep(0.0, 1.0, sd - 2.6 * uScale)) * 0.9);
        col = mix(col, vec3(0.2, 0.12, 0.06), 1.0 - smoothstep(0.0, 1.0, sd - 1.2 * uScale));
        col = mix(col, vec3(0.88, 0.62, 0.12), 1.0 - smoothstep(0.0, 1.0, sd));
    }
    {
        vec2 f = uPlayer.zw;
        vec2 s = vec2(-f.y, f.x);
        vec2 q = px - uPlayer.xy;
        vec2 local = vec2(dot(q, s), dot(q, f)) / (13.0 * uScale); // symbol space: +y along the facing
        vec3 unused;
        float sd = Symbol(8, local, unused) * 13.0 * uScale;
        col = mix(col, vec3(0.96, 0.9, 0.76), (1.0 - smoothstep(0.0, 1.0, sd - 2.2 * uScale)) * 0.95); // paper halo
        col = mix(col, vec3(0.2, 0.12, 0.06), 1.0 - smoothstep(0.0, 1.0, sd - 1.1 * uScale));
        col = mix(col, vec3(0.78, 0.17, 0.1), 1.0 - smoothstep(0.0, 1.0, sd));
    }

    // Compass rose.
    {
        vec2 q = (px - uCompass) / (46.0 * uScale);
        q.y = -q.y;
        float r = length(q);
        if (r < 1.25) {
            float a = atan(q.y, q.x);
            float sector = 3.14159265 / 4.0;
            float k = floor(a / sector + 0.5);
            float ang = k * sector;
            vec2 dir = vec2(cos(ang), sin(ang));
            bool cardinal = mod(k, 2.0) < 0.5;
            float len = cardinal ? 1.0 : 0.62;
            vec2 side = vec2(-dir.y, dir.x);
            float star = Triangle(q, dir * len, side * 0.13, -side * 0.13);
            float rim = abs(r - 0.42) - 0.025;
            col = mix(col, vec3(0.24, 0.15, 0.08), (1.0 - smoothstep(0.0, 0.03, rim)) * 0.8);
            bool north = cardinal && abs(ang - 1.5708) < 0.1;
            // Each point is split into a light and a dark half, as on an engraved rose.
            bool darkHalf = dot(q, side) > 0.0;
            vec3 pointColor = north ? vec3(0.62, 0.14, 0.08) : (darkHalf ? vec3(0.24, 0.15, 0.08) : vec3(0.93, 0.86, 0.7));
            float edge = 1.0 - smoothstep(0.0, 0.03, star);
            float outline = 1.0 - smoothstep(0.0, 0.03, abs(star) - 0.012);
            col = mix(col, pointColor, edge);
            col = mix(col, vec3(0.24, 0.15, 0.08), outline * 0.9);
        }
    }

    // Burnt, darkened edges.
    vec2 toEdge = min(px - uMapRect.xy, uMapRect.zw - px);
    float edge = min(toEdge.x, toEdge.y) + (Fbm(px * 0.03) - 0.5) * 30.0 * uScale;
    float burn = 1.0 - smoothstep(0.0, 70.0 * uScale, edge);
    col = mix(col, vec3(0.45, 0.29, 0.14), burn * 0.55);
    col = mix(col, vec3(0.22, 0.13, 0.06), (1.0 - smoothstep(0.0, 10.0 * uScale, edge)) * 0.7);

    oColor = vec4(col, 1.0);
}
)";

} // namespace mv
