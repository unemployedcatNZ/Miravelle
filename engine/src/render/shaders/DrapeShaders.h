#pragma once

// Cloth draped over a walking pair of legs: shared by the scene and its shadows, so they always match.


namespace mv {

// Goes before a vertex shader's own code (after its #version line). Everything is in the garment's own space: y up
// from the hips, +z forward.
inline constexpr const char* kDrapeVS = R"(
// See Drape in Renderer.h. Each leg: hip, knee, ankle, toes, each with how thick the leg is there.
uniform int uDraped;
uniform mat4 uDrapeLeft;
uniform mat4 uDrapeRight;
uniform vec3 uDrapeHang; // how far the cloth drifts (x, z) for each metre it hangs; the height of the floor

// How far out, going along n, a cloth must hang at height y to clear one joint of a leg. Above it the cloth slopes in
// toward the waist, as if stretched from there; below it, it hangs nearly straight down.
float JointReach(vec4 joint, float y, vec2 n)
{
    return dot(joint.xz, n) + joint.w - 0.85 * max(y - joint.y - 0.05, 0.0) - 0.06 * max(joint.y - y, 0.0);
}

// The same for the part of a leg between two joints, where it passes that height.
float LimbReach(vec4 a, vec4 b, float y, vec2 n)
{
    vec3 d = b.xyz - a.xyz;
    float t = abs(d.y) < 0.001 ? -1.0 : (y - a.y) / d.y;
    if (t < 0.0 || t > 1.0) return -10.0;
    float slant = dot(d.xz, n) / d.y; // cut across at a slant, it's thicker
    return dot(mix(a.xz, b.xz, t), n) + mix(a.w, b.w, t) * min(sqrt(1.0 + slant * slant), 1.5);
}

float LegReach(mat4 leg, float y, vec2 n)
{
    float joints = max(max(JointReach(leg[0], y, n), JointReach(leg[1], y, n)), max(JointReach(leg[2], y, n), JointReach(leg[3], y, n)));
    float limbs = max(max(LimbReach(leg[0], leg[1], y, n), LimbReach(leg[1], leg[2], y, n)), LimbReach(leg[2], leg[3], y, n));
    return max(joints, limbs);
}

float SmoothMax(float a, float b, float k)
{
    float h = max(k - abs(a - b), 0.0) / k;
    return max(a, b) + h * h * k * 0.25;
}

vec3 Drape(vec3 p)
{
    float deep = -p.y;
    float from = length(p.xz);
    if (uDraped == 0 || deep <= 0.0 || from < 0.0001) return p;

    vec2 n = normalize(p.xz / vec2(0.109, 0.055)); // straight out from a body, wider than it's deep
    vec2 drift = uDrapeHang.xy * deep;
    float out_ = dot(p.xz, n);
    float body = length((vec2(0.23, 0.15) + 0.07 * deep) * n); // nothing worn hangs closer in than this
    float legs = SmoothMax(LegReach(uDrapeLeft, p.y, n), LegReach(uDrapeRight, p.y, n), 0.05);
    // Cloth worn over cloth keeps its order as the legs push both outward, only closer together.
    float want = legs + 0.012 + 0.8 * max(out_ - body, 0.0);
    float now = out_ + dot(drift, n);
    float push = (SmoothMax(now, want, 0.03) - now) * smoothstep(0.0, 0.07, deep) * smoothstep(0.35, 0.8, out_ / body);

    // Legs swing forward and back, so that's mostly the way cloth is carried, rather than spreading at the sides.
    vec2 along = vec2(n.x * 0.25, n.y);
    vec2 carried = along * (push / dot(along, n));
    vec3 q = vec3(p.x + drift.x + carried.x, p.y, p.z + drift.y + carried.y);
    // What goes outward is taken from its length, so a hem rises as a leg lifts it.
    float taken = min(push * 0.6, deep * 0.75);
    q.y += deep - sqrt(deep * deep - taken * taken);
    // Too long for a seat or a crouch: it gathers on the floor.
    if (q.y < uDrapeHang.z) q.y = uDrapeHang.z + (q.y - uDrapeHang.z) * 0.08;
    return q;
}

vec3 DrapeNormal(vec3 p, vec3 n)
{
    if (uDraped == 0 || p.y > 0.0) return n;
    vec3 a = normalize(cross(n, abs(n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 b = cross(n, a);
    vec3 at = Drape(p);
    vec3 bent = cross(Drape(p + a * 0.01) - at, Drape(p + b * 0.01) - at);
    float size = length(bent);
    return size > 1e-9 ? bent / size : n;
}
)";

} // namespace mv
