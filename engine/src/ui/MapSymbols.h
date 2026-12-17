#pragma once

namespace mv {

// GLSL shared by the minimap and world map shaders: distance functions and the landmark symbols.
// Symbol types match mv::MapIcon.
inline constexpr const char* kMapSymbolsGlsl = R"(
// Signed distance to a triangle (for the player arrow).
float Triangle(vec2 p, vec2 a, vec2 b, vec2 c)
{
    vec2 e0 = b - a, e1 = c - b, e2 = a - c;
    vec2 v0 = p - a, v1 = p - b, v2 = p - c;
    vec2 pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    vec2 pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    vec2 pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    float s = sign(e0.x * e2.y - e0.y * e2.x);
    vec2 d = min(min(vec2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                     vec2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                     vec2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}

float Box(vec2 p, vec2 halfSize)
{
    vec2 d = abs(p) - halfSize;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// Signed distance to an icon's symbol, in badge units (badge radius = 1). Also gives its colour.
float Symbol(int type, vec2 u, out vec3 color)
{
    if (type == 0) { // castle: a tower with battlements
        color = vec3(0.95, 0.78, 0.35);
        float d = Box(u - vec2(0.0, -0.2), vec2(0.5, 0.32));
        d = min(d, Box(u - vec2(-0.4, 0.25), vec2(0.1, 0.16)));
        d = min(d, Box(u - vec2(0.0, 0.25), vec2(0.1, 0.16)));
        d = min(d, Box(u - vec2(0.4, 0.25), vec2(0.1, 0.16)));
        return max(d, -Box(u - vec2(0.0, -0.36), vec2(0.13, 0.17))); // gate
    }
    if (type == 1) { // village: a house
        color = vec3(0.92, 0.72, 0.5);
        float d = Box(u - vec2(0.0, -0.22), vec2(0.36, 0.28));
        return min(d, Triangle(u, vec2(0.0, 0.55), vec2(-0.55, 0.05), vec2(0.55, 0.05)));
    }
    if (type == 2) { // chapel: a cross
        color = vec3(0.95, 0.95, 0.9);
        return min(Box(u, vec2(0.11, 0.55)), Box(u - vec2(0.0, 0.17), vec2(0.38, 0.11)));
    }
    if (type == 3) { // graveyard: a headstone
        color = vec3(0.72, 0.74, 0.78);
        float d = min(Box(u - vec2(0.0, -0.15), vec2(0.32, 0.35)), length(u - vec2(0.0, 0.2)) - 0.32);
        return max(d, -u.y - 0.5);
    }
    if (type == 4) { // well: a ring of water
        color = vec3(0.35, 0.7, 1.0);
        return min(abs(length(u) - 0.38) - 0.11, length(u) - 0.12);
    }
    if (type == 5) { // camp: a tent
        color = vec3(0.9, 0.45, 0.35);
        float d = Triangle(u, vec2(0.0, 0.5), vec2(-0.55, -0.42), vec2(0.55, -0.42));
        return max(d, -Triangle(u, vec2(0.0, 0.02), vec2(-0.16, -0.43), vec2(0.16, -0.43)));
    }
    if (type == 6) { // market: a coin
        color = vec3(1.0, 0.85, 0.3);
        return max(length(u) - 0.45, -(abs(length(u) - 0.25) - 0.05));
    }
    if (type == 11) { // mine: a pickaxe
        color = vec3(0.8, 0.7, 0.6);
        vec2 r = vec2(u.x + u.y, u.y - u.x) * 0.7071; // turned 45 degrees
        float d = Box(r - vec2(0.0, -0.05), vec2(0.09, 0.52)); // the haft
        vec2 h = r - vec2(0.0, -0.45);
        float head = abs(length(h) - 0.9) - 0.1;          // the curved head, the top of a ring
        head = max(head, -(r.y - 0.2));
        head = max(head, abs(r.x) - 0.55);
        return min(d, head);
    }
    if (type == 12) { // tower: a slim tower under a pointed, leaning hat of a roof
        color = vec3(0.3, 0.25, 0.5);
        float shaft = Box(u - vec2(0.0, -0.28), vec2(0.2, 0.42));
        float roof = Triangle(u, vec2(0.1, 0.72), vec2(-0.36, 0.12), vec2(0.36, 0.12));
        return min(shaft, roof);
    }
    if (type == 13) { // guild: a shield with a sword upright behind it
        color = vec3(0.95, 0.8, 0.4);
        float blade = Box(u - vec2(0.0, 0.2), vec2(0.07, 0.5));
        float guard = Box(u - vec2(0.0, 0.42), vec2(0.3, 0.06));
        float shield = Box(u - vec2(0.0, -0.02), vec2(0.36, 0.3));
        shield = min(shield, Triangle(u, vec2(-0.36, -0.3), vec2(0.36, -0.3), vec2(0.0, -0.62)));
        return min(min(blade, guard), shield);
    }
    if (type == 14) { // tavern: a foaming tankard
        color = vec3(0.85, 0.6, 0.3);
        float mug = Box(u - vec2(-0.08, -0.1), vec2(0.3, 0.38));
        float handle = max(abs(length(u - vec2(0.28, -0.08)) - 0.2) - 0.07, -(u.x - 0.24));
        float foam = length(u - vec2(-0.2, 0.32)) - 0.17;
        foam = min(foam, length(u - vec2(0.05, 0.34)) - 0.15);
        return min(min(mug, handle), foam);
    }
    if (type == 15) { // bank: a pillared front under a pediment
        color = vec3(0.95, 0.78, 0.3);
        float pediment = Triangle(u, vec2(0.0, 0.6), vec2(-0.55, 0.28), vec2(0.55, 0.28));
        float base = Box(u - vec2(0.0, -0.5), vec2(0.55, 0.08));
        float pillars = min(Box(u - vec2(-0.36, -0.1), vec2(0.08, 0.32)), Box(u - vec2(0.0, -0.1), vec2(0.08, 0.32)));
        pillars = min(pillars, Box(u - vec2(0.36, -0.1), vec2(0.08, 0.32)));
        return min(min(pediment, base), pillars);
    }
    // Interface symbols (world map only).
    if (type == 7) { // search: a magnifying glass
        color = vec3(0.3, 0.2, 0.1);
        float ring = abs(length(u - vec2(-0.12, 0.12)) - 0.34) - 0.09;
        vec2 h = u - vec2(0.36, -0.36);
        float handle = Box(vec2(h.x + h.y, h.x - h.y) * 0.7071, vec2(0.11, 0.3));
        return min(ring, handle);
    }
    if (type == 8) { // you: an arrow pointing up
        color = vec3(0.75, 0.16, 0.1);
        return max(Triangle(u, vec2(0.0, 0.65), vec2(-0.5, -0.55), vec2(0.5, -0.55)),
                   -Triangle(u, vec2(0.0, -0.18), vec2(-0.5, -0.6), vec2(0.5, -0.6)));
    }
    if (type == 10) { // waypoint: a flag on a pole
        color = vec3(1.0, 0.8, 0.2);
        float pole = Box(u - vec2(-0.3, -0.05), vec2(0.07, 0.6));
        float flag = Triangle(u, vec2(-0.25, 0.55), vec2(-0.25, 0.0), vec2(0.55, 0.28));
        float foot = Box(u - vec2(-0.3, -0.62), vec2(0.25, 0.06));
        return min(min(pole, flag), foot);
    }
    // destination: a ring with a dot
    color = vec3(0.15, 0.42, 0.85);
    return min(abs(length(u) - 0.45) - 0.1, length(u) - 0.14);
}
)";

} // namespace mv
