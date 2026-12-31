#pragma once

// The shader that grows and sways the grass.


namespace mv {

// Grass: a field of blades grown around the camera, all made here from the blade's number (nothing is stored). Each
// stands on the ground (from the ground-height image), is as green as the land beneath it on the map (no grass where
// the map isn't green: paths, rock, sand, water, roofs), sways in the wind and bends away from the player's feet. It is
// shaded by the same lighting as everything else (kSceneFS), so it takes shadows, fog and the painterly finish.
inline constexpr const char* kGrassVS = R"(#version 460 core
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

} // namespace mv
