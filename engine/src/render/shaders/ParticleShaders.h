#pragma once

// Shaders for particles.


namespace mv {

// Particles: soft discs turned to face the camera, one quad per particle, from a buffer of instances.
inline constexpr const char* kParticleVS = R"(#version 460 core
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

inline constexpr const char* kParticleFS = R"(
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

} // namespace mv
