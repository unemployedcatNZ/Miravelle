#include "miravelle/engine/ui/WorldMap.h"

#include "WorldMapParts.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <format>

// Drawing the world map: parchment, icons and everything over the top.
namespace mv {

namespace {

constexpr int kSymbolSearch = 7;
constexpr int kSymbolPlayer = 8;
constexpr int kSymbolDestination = 9;
constexpr int kSymbolWaypoint = 10;
constexpr int kMaxIcons = 48;

// Ink and paper.
constexpr glm::vec4 kInk{0.24f, 0.15f, 0.08f, 1.0f};
constexpr glm::vec4 kInkFaded{0.24f, 0.15f, 0.08f, 0.55f};
constexpr glm::vec4 kRedInk{0.55f, 0.13f, 0.08f, 1.0f};
constexpr glm::vec4 kPaperLight{0.97f, 0.92f, 0.8f, 1.0f};
// The controls over the map: light frosted chips in the interface's minimal style.
constexpr glm::vec4 kChip{0.090f, 0.102f, 0.129f, 0.95f};
constexpr glm::vec4 kChipHover{0.235f, 0.263f, 0.322f, 0.97f};
constexpr glm::vec4 kChipText{0.957f, 0.961f, 0.976f, 1.0f};
constexpr glm::vec4 kChipDim{0.690f, 0.725f, 0.784f, 1.0f};
constexpr glm::vec4 kChipBorder{0.66f, 0.72f, 0.81f, 0.62f};
constexpr glm::vec4 kChipShadow{0.0f, 0.0f, 0.016f, 0.3f};
constexpr glm::vec4 kAccentGold{1.0f, 0.800f, 0.380f, 1.0f};
constexpr glm::vec4 kFrame{0.039f, 0.047f, 0.063f, 0.98f};
constexpr glm::vec4 kFrameBorder{0.66f, 0.72f, 0.81f, 0.8f};

// The frame's border of sea-coloured panes, between the panel's edge and the map's, with a gold one at each corner.
void DrawFramePanes(Canvas& canvas, glm::vec2 outerMin, glm::vec2 outerMax, glm::vec2 innerMin, glm::vec2 innerMax, float scale)
{
    const float lead = 1.5f * scale, edge = 2.5f * scale;
    const auto run = [&](bool across, float from, float to, float near, float far) {
        const int count = std::max(1, static_cast<int>((to - from) / (54.0f * scale)));
        const float step = (to - from) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            const float a = from + step * static_cast<float>(i) + lead, b = from + step * static_cast<float>(i + 1) - lead;
            const float light = 0.72f + 0.14f * static_cast<float>((i * 7 + 3) % 5) * 0.5f;
            const glm::vec4 glass(0.10f * light, 0.66f * light, 0.72f * light, 1.0f);
            if (across) canvas.Rect({a, near}, {b, far}, glass);
            else canvas.Rect({near, a}, {far, b}, glass);
        }
    };
    const float corner = 14.0f * scale;
    run(true, outerMin.x + corner, outerMax.x - corner, outerMin.y + edge, innerMin.y - lead);
    run(true, outerMin.x + corner, outerMax.x - corner, innerMax.y + lead, outerMax.y - edge);
    run(false, outerMin.y + corner, outerMax.y - corner, outerMin.x + edge, innerMin.x - lead);
    run(false, outerMin.y + corner, outerMax.y - corner, innerMax.x + lead, outerMax.x - edge);
}

// A pleasant round length for the scale bar, about `targetMetres` long.
float NiceLength(float targetMetres)
{
    static constexpr float kSteps[] = {1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000};
    float best = kSteps[0];
    for (float s : kSteps) {
        if (s <= targetMetres) {
            best = s;
        }
    }
    return best;
}

} // namespace

void WorldMap::Draw(Canvas& canvas, int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time)
{
    if (!m_open) {
        return;
    }
    const bool resized = screenWidth != m_screenWidth || screenHeight != m_screenHeight;
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;
    m_layout = ComputeLayout(screenWidth, screenHeight);
    if (std::abs(m_layout.scale - m_fontScale) > 0.04f) {
        LoadFonts(m_layout.scale);
    }
    if (m_needsInitialView) {
        m_needsInitialView = false;
        m_zoom = m_targetZoom = 2.2f * m_layout.scale;
        m_targetCenter = m_player;
        ClampTarget();
        m_center = m_targetCenter;
        m_zoom = m_targetZoom;
    } else if (resized) {
        ClampTarget();
    }

    // Dim the game and draw the leather frame.
    canvas.Begin(screenWidth, screenHeight);
    canvas.Rect({0.0f, 0.0f}, {static_cast<float>(screenWidth), static_cast<float>(screenHeight)}, {0.0f, 0.0f, 0.0f, 0.55f});
    canvas.Shadow(m_layout.panel.min + glm::vec2(0.0f, 6.0f), m_layout.panel.max + glm::vec2(0.0f, 6.0f), {0.0f, 0.0f, 0.0f, 0.45f},
        14.0f * m_layout.scale, 18.0f * m_layout.scale);
    canvas.Rect(m_layout.panel.min, m_layout.panel.max, kFrame, 14.0f * m_layout.scale, 1.0f * m_layout.scale, kFrameBorder);
    DrawFramePanes(canvas, m_layout.panel.min, m_layout.panel.max, m_layout.map.min, m_layout.map.max, m_layout.scale);
    canvas.End();

    DrawParchment(screenWidth, screenHeight, playerYaw, destination, time);

    std::vector<Icon> uiIcons;
    canvas.Begin(screenWidth, screenHeight);
    DrawOverlay(canvas, uiIcons);
    canvas.End();
    DrawIcons(screenWidth, screenHeight, uiIcons, time);
}

void WorldMap::DrawParchment(int screenWidth, int screenHeight, float playerYaw, std::optional<glm::vec2> destination, float time)
{
    const float s = m_layout.scale;
    m_shader->Bind();
    m_shader->Set("uScreen", glm::vec2(static_cast<float>(screenWidth), static_cast<float>(screenHeight)));
    m_shader->Set("uIconsOnly", 0);
    m_shader->Set("uMapRect", glm::vec4(m_layout.map.min, m_layout.map.max));
    m_shader->Set("uCenter", m_center);
    m_shader->Set("uZoom", m_zoom);
    m_shader->Set("uScale", s);
    m_shader->Set("uTime", time);
    m_shader->Set("uImageViewProj", m_imageViewProj);
    m_shader->Set("uImage", 0);
    m_shader->Set("uHeight", 1);
    const unsigned heightTexture = m_terrain ? m_terrain->texture : 0;
    m_shader->Set("uHasHeight", heightTexture ? 1 : 0);
    m_shader->Set("uHeightRect", glm::vec4(m_worldMin, m_worldMax));
    m_shader->Set("uSeaLevel", m_seaLevel);

    // Player arrow: character yaw 0 faces +Z (north = screen up); +X is screen left.
    const glm::vec2 facingWorld(std::sin(playerYaw), std::cos(playerYaw));
    const glm::vec2 facingScreen(-facingWorld.x, -facingWorld.y);
    m_shader->Set("uPlayer", glm::vec4(WorldToScreen(m_player), facingScreen));
    m_shader->Set("uDestination", destination ? glm::vec3(WorldToScreen(*destination), 1.0f) : glm::vec3(0.0f));
    // The flag stands on its foot, so lift it to sit just above the spot.
    m_shader->Set("uWaypoint", m_waypoint ? glm::vec3(WorldToScreen(m_waypoint->position) - glm::vec2(0.0f, 9.0f * s), 1.0f) : glm::vec3(0.0f));

    if (m_highlight >= 0 && m_highlightTime < 4.0f) {
        const float fade = 1.0f - glm::smoothstep(2.5f, 4.0f, m_highlightTime);
        const float radius = (24.0f + 6.0f * std::sin(m_highlightTime * 6.0f)) * s;
        m_shader->Set("uHighlight", glm::vec4(WorldToScreen(m_landmarks[static_cast<std::size_t>(m_highlight)].position), radius, fade));
    } else {
        m_shader->Set("uHighlight", glm::vec4(0.0f));
    }
    m_shader->Set("uCompass", glm::vec2(m_layout.map.max.x - 78.0f * s, m_layout.map.max.y - 92.0f * s));
    int areaCount = 0;
    for (const MapQuestArea& area : m_questAreas) {
        if (areaCount >= Minimap::kMaxQuestAreas) break;
        m_shader->Set(std::format("uAreas[{}]", areaCount++), glm::vec3(area.center, area.radius));
    }
    m_shader->Set("uAreaCount", areaCount);

    const int hovered = (m_dragging && m_dragMoved) ? -1 : LandmarkAt(m_mouse);
    int count = 0;
    for (int i = 0; i < static_cast<int>(m_landmarks.size()) && count < kMaxIcons; ++i) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(i)];
        const glm::vec2 p = WorldToScreen(l.position);
        const float radius = (l.major ? 17.0f : 13.0f) * s;
        if (p.x < m_layout.map.min.x - radius || p.y < m_layout.map.min.y - radius || p.x > m_layout.map.max.x + radius ||
            p.y > m_layout.map.max.y + radius) {
            continue;
        }
        m_shader->Set(std::format("uIcons[{}]", count), glm::vec4(p, static_cast<float>(l.icon), i == hovered ? -radius : radius));
        ++count;
    }
    m_shader->Set("uIconCount", count);

    glBindTextureUnit(0, m_image);
    glBindTextureUnit(1, heightTexture);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void WorldMap::DrawIcons(int screenWidth, int screenHeight, const std::vector<Icon>& icons, float time)
{
    if (icons.empty()) {
        return;
    }
    m_shader->Bind();
    m_shader->Set("uScreen", glm::vec2(static_cast<float>(screenWidth), static_cast<float>(screenHeight)));
    m_shader->Set("uIconsOnly", 1);
    m_shader->Set("uTime", time);
    const int count = std::min(static_cast<int>(icons.size()), kMaxIcons);
    for (int i = 0; i < count; ++i) {
        const Icon& icon = icons[static_cast<std::size_t>(i)];
        m_shader->Set(std::format("uIcons[{}]", i), glm::vec4(icon.position, static_cast<float>(icon.symbol), icon.radius));
    }
    m_shader->Set("uIconCount", count);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenWidth, screenHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void WorldMap::DrawOverlay(Canvas& canvas, std::vector<Icon>& uiIcons)
{
    const Layout& l = m_layout;
    const float s = l.scale;
    const Fonts& f = m_fonts;
    const bool haveFonts = f.title && f.heading && f.major && f.label && f.ui && f.small;
    const Button hoveredButton = m_dragging ? Button::None : ButtonAt(m_mouse);

    // Landmark labels: major places first; a label that would overlap one already placed is skipped.
    if (haveFonts) {
        canvas.PushClip(l.map.min, l.map.max);
        std::vector<Box> placed;
        const glm::vec4 halo = kPaperLight;
        for (int pass = 0; pass < 2; ++pass) {
            for (const MapLandmark& landmark : m_landmarks) {
                if (landmark.major != (pass == 0)) {
                    continue;
                }
                if (!landmark.major && m_zoom < 1.1f * s) {
                    continue; // too far out for small places
                }
                const Font& font = landmark.major ? *f.major : *f.label;
                const glm::vec2 p = WorldToScreen(landmark.position);
                const float radius = (landmark.major ? 17.0f : 13.0f) * s;
                const float width = font.Measure(landmark.name);
                const Box box{{p.x - width * 0.5f - 3.0f * s, p.y + radius + 2.0f * s},
                    {p.x + width * 0.5f + 3.0f * s, p.y + radius + 2.0f * s + font.LineHeight()}};
                const bool overlaps = std::any_of(placed.begin(), placed.end(),
                    [&](const Box& o) { return box.min.x < o.max.x && box.max.x > o.min.x && box.min.y < o.max.y && box.max.y > o.min.y; });
                if (overlaps || !Box{l.map.min - 200.0f, l.map.max + 200.0f}.Contains(p)) {
                    continue;
                }
                placed.push_back(box);
                canvas.TextHalo(font, {box.min.x + 3.0f * s, box.min.y}, landmark.name, landmark.major ? kRedInk : kInk, halo, 1.6f * s);
            }
        }
        // Quest markers over everything else on the paper: a gold "!" to pick one up, a gold "?" to hand one in,
        // a grey "?" where one will be handed in once it's done.
        for (const MapQuestMarker& q : m_questMarkers) {
            const glm::vec2 p = WorldToScreen(q.position) - glm::vec2(0.0f, 16.0f * s); // above the spot, clear of labels
            const float r = 13.0f * s;
            const glm::vec4 fill = q.turnIn && !q.ready ? glm::vec4(0.62f, 0.6f, 0.56f, 1.0f) : glm::vec4(0.98f, 0.78f, 0.2f, 1.0f);
            canvas.Shadow(p - r, p + r + glm::vec2(0.0f, 2.0f * s), {0.0f, 0.0f, 0.0f, 0.35f}, r, 4.0f * s);
            canvas.Rect(p - r, p + r, fill, r, 1.5f * s, {0.18f, 0.1f, 0.03f, 1.0f});
            const std::string mark = q.turnIn ? "?" : "!";
            const float mw = f.heading->Measure(mark);
            canvas.Text(*f.heading, {p.x - mw * 0.5f, p.y - f.heading->LineHeight() * 0.5f}, mark, {0.18f, 0.1f, 0.03f, 1.0f});
        }
        canvas.PopClip();
    }

    // Title cartouche.
    if (haveFonts && !m_title.empty()) {
        const float width = f.title->Measure(m_title) + 90.0f * s;
        const float height = 50.0f * s;
        const glm::vec2 mid(l.map.Center().x, l.map.min.y + 14.0f * s + height * 0.5f);
        // Keep clear of the search box on narrow windows.
        if (mid.x - width * 0.5f > l.search.max.x + 10.0f * s) {
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f + 3.0f * s, mid + glm::vec2(width, height) * 0.5f + 3.0f * s, {0.2f, 0.12f, 0.05f, 0.25f},
                8.0f * s);
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f, mid + glm::vec2(width, height) * 0.5f, kPaperLight, 8.0f * s, 2.0f * s, kInk);
            canvas.Rect(mid - glm::vec2(width, height) * 0.5f + 5.0f * s, mid + glm::vec2(width, height) * 0.5f - 5.0f * s, {0, 0, 0, 0}, 5.0f * s,
                1.0f * s, kInkFaded);
            const float tw = f.title->Measure(m_title);
            canvas.Text(*f.title, {mid.x - tw * 0.5f, mid.y - f.title->LineHeight() * 0.5f - 1.0f * s}, m_title, kInk);
        }
    }

    // Current waypoint: a bar under the title (click to show it on the map, x to remove it),
    // and a label beside the flag when it isn't on a named landmark (those are labelled already).
    m_waypointBar = {};
    m_waypointBarClear = {};
    if (m_waypoint && haveFonts) {
        const float distance = glm::distance(m_waypoint->position, m_player);
        const std::string text = std::format("{}  \xC2\xB7  {:.0f} m", m_waypoint->name, distance);
        const float height = 32.0f * s;
        const float width = 30.0f * s + f.ui->Measure(text) + 40.0f * s;
        const glm::vec2 min(l.map.Center().x - width * 0.5f, l.map.min.y + 14.0f * s + 50.0f * s + 8.0f * s);
        m_waypointBar = {min, min + glm::vec2(width, height)};
        m_waypointBarClear = {{m_waypointBar.max.x - 30.0f * s, min.y + 3.0f * s}, {m_waypointBar.max.x - 3.0f * s, m_waypointBar.max.y - 3.0f * s}};
        const bool barHovered = m_waypointBar.Contains(m_mouse) && !m_waypointBarClear.Contains(m_mouse);
        canvas.Rect(m_waypointBar.min + 2.0f * s, m_waypointBar.max + 2.0f * s, kChipShadow, 16.0f * s);
        canvas.Rect(m_waypointBar.min, m_waypointBar.max, barHovered ? kChipHover : kChip, 16.0f * s, 1.0f * s, kChipBorder);
        uiIcons.push_back({{min.x + 17.0f * s, m_waypointBar.Center().y}, kSymbolWaypoint, 10.0f * s, false});
        canvas.Text(*f.ui, {min.x + 30.0f * s, m_waypointBar.Center().y - f.ui->LineHeight() * 0.5f}, text, kChipText);
        if (m_waypointBarClear.Contains(m_mouse)) {
            canvas.Rect(m_waypointBarClear.min, m_waypointBarClear.max, kChipHover, 12.0f * s);
        }
        const float xw = f.ui->Measure("\xC3\x97");
        canvas.Text(*f.ui, {m_waypointBarClear.Center().x - xw * 0.5f, m_waypointBarClear.Center().y - f.ui->LineHeight() * 0.5f}, "\xC3\x97", kChipText);

        const bool onLandmark = std::any_of(m_landmarks.begin(), m_landmarks.end(), [&](const MapLandmark& lm) { return IsWaypoint(lm); });
        if (!onLandmark) {
            const glm::vec2 p = WorldToScreen(m_waypoint->position);
            canvas.PushClip(l.map.min, l.map.max);
            canvas.TextHalo(*f.label, {p.x + 12.0f * s, p.y - 18.0f * s - f.label->LineHeight() * 0.5f}, m_waypoint->name, kInk, kPaperLight, 1.6f * s);
            canvas.PopClip();
        }
    }

    // Search box.
    {
        const Box& b = l.search;
        canvas.Rect(b.min + 2.0f * s, b.max + 2.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, kChip, 9.0f * s, (m_searchFocused ? 1.5f : 1.0f) * s, m_searchFocused ? kAccentGold : kChipBorder);
        uiIcons.push_back({{b.min.x + 21.0f * s, b.Center().y}, kSymbolSearch, 11.0f * s, false});
        if (haveFonts) {
            const glm::vec2 textPos(b.min.x + 40.0f * s, b.Center().y - f.ui->LineHeight() * 0.5f);
            const float room = b.Size().x - 40.0f * s - 40.0f * s;
            canvas.PushClip(b.min, {b.max.x - 36.0f * s, b.max.y});
            if (m_search.Empty()) {
                canvas.Text(*f.ui, textPos, "Search places\xE2\x80\xA6", kChipDim);
            } else {
                // Scroll long text so the caret stays visible.
                const float caretX = f.ui->Measure(std::string_view(m_search.Text()).substr(0, m_search.Caret()));
                const float scroll = std::max(0.0f, caretX - room);
                canvas.Text(*f.ui, textPos - glm::vec2(scroll, 0.0f), m_search.Text(), kChipText);
                if (m_searchFocused && std::fmod(m_caretTime, 1.0f) < 0.55f) {
                    const float x = textPos.x + caretX - scroll;
                    canvas.Rect({x, b.min.y + 9.0f * s}, {x + 1.5f * s, b.max.y - 9.0f * s}, kChipText);
                }
            }
            if (m_searchFocused && m_search.Empty() && std::fmod(m_caretTime, 1.0f) < 0.55f) {
                canvas.Rect({textPos.x, b.min.y + 9.0f * s}, {textPos.x + 1.5f * s, b.max.y - 9.0f * s}, kChipText);
            }
            canvas.PopClip();
            if (!m_search.Empty()) {
                const Box& c = l.searchClear;
                if (hoveredButton == Button::ClearSearch) {
                    canvas.Rect(c.min, c.max, kChipHover, 5.0f * s);
                }
                const float w = f.ui->Measure("\xC3\x97");
                canvas.Text(*f.ui, {c.Center().x - w * 0.5f, c.Center().y - f.ui->LineHeight() * 0.5f}, "\xC3\x97", kChipText);
            } else if (!m_searchFocused) {
                const float w = f.small->Measure("Ctrl+F");
                canvas.Text(*f.small, {b.max.x - 12.0f * s - w, b.Center().y - f.small->LineHeight() * 0.5f}, "Ctrl+F", kChipDim);
            }
        }
    }

    // Search results.
    if (m_showResults && haveFonts) {
        const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
        const float height = l.rowHeight * static_cast<float>(std::max(rows, 1));
        const Box list{l.results.min, {l.results.max.x, l.results.min.y + height}};
        canvas.Rect(list.min + 3.0f * s, list.max + 3.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(list.min, list.max, kChip, 9.0f * s, 1.0f * s, kChipBorder);
        if (rows == 0) {
            canvas.TextFit(*f.ui, {list.min.x + 14.0f * s, list.Center().y - f.ui->LineHeight() * 0.5f},
                std::format("No places match \xE2\x80\x9C{}\xE2\x80\x9D", m_search.Text()), kChipDim, list.Size().x - 28.0f * s);
        }
        for (int row = 0; row < rows; ++row) {
            const MapLandmark& landmark = m_landmarks[static_cast<std::size_t>(m_results[static_cast<std::size_t>(row)])];
            const float y0 = list.min.y + l.rowHeight * static_cast<float>(row);
            const Box r{{list.min.x + 3.0f * s, y0 + 2.0f * s}, {list.max.x - 3.0f * s, y0 + l.rowHeight - 2.0f * s}};
            const bool selected = row == m_selectedResult;
            if (selected) {
                canvas.Rect(r.min, r.max, kChipHover, 5.0f * s);
            }
            uiIcons.push_back({{r.min.x + 17.0f * s, r.Center().y}, static_cast<int>(landmark.icon), 11.0f * s, false});
            const float distance = glm::distance(landmark.position, m_player);
            const std::string distanceText = distance < 1000.0f ? std::format("{:.0f} m", distance) : std::format("{:.1f} km", distance / 1000.0f);
            const float walkWidth = 84.0f * s;
            const float distanceWidth = f.small->Measure(distanceText);
            const float nameRoom = r.Size().x - 36.0f * s - walkWidth - distanceWidth - 18.0f * s;
            canvas.TextFit(*f.ui, {r.min.x + 34.0f * s, r.Center().y - f.ui->LineHeight() * 0.5f}, landmark.name, kChipText, nameRoom);
            canvas.Text(*f.small, {r.max.x - walkWidth - 10.0f * s - distanceWidth, r.Center().y - f.small->LineHeight() * 0.5f}, distanceText,
                kChipDim);
            // Waypoint button (Remove when this place is already the waypoint).
            const Box button{{r.max.x - walkWidth, r.min.y + 4.0f * s}, {r.max.x - 4.0f * s, r.max.y - 4.0f * s}};
            const bool buttonHovered = selected && button.Contains(m_mouse);
            const std::string_view buttonText = IsWaypoint(landmark) ? "Remove" : "Waypoint";
            canvas.Rect(button.min, button.max, buttonHovered ? kAccentGold : glm::vec4(0.0f), 6.0f * s, 1.0f * s,
                selected ? kAccentGold : kChipBorder);
            const float bw = f.small->Measure(buttonText);
            canvas.Text(*f.small, {button.Center().x - bw * 0.5f, button.Center().y - f.small->LineHeight() * 0.5f}, buttonText,
                buttonHovered ? kChip : (selected ? kChipText : kChipDim));
        }
    }

    // Buttons with tooltips.
    const auto button = [&](const Box& b, Button id, std::string_view label, int symbol, std::string_view tooltip) {
        const bool hovered = hoveredButton == id;
        canvas.Rect(b.min + 2.0f * s, b.max + 2.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, hovered ? kChipHover : kChip, 9.0f * s, 1.0f * s, kChipBorder);
        if (symbol >= 0) {
            uiIcons.push_back({b.Center(), symbol, 12.0f * s, false});
        } else if (haveFonts) {
            const float w = f.ui->Measure(label);
            canvas.Text(*f.ui, {b.Center().x - w * 0.5f, b.Center().y - f.ui->LineHeight() * 0.5f}, label, kChipText);
        }
        if (hovered && haveFonts) {
            const float w = f.small->Measure(tooltip) + 16.0f * s;
            const glm::vec2 tip(b.min.x - 8.0f * s - w, b.Center().y - 14.0f * s);
            canvas.Rect(tip, tip + glm::vec2(w, 28.0f * s), kFrame, 7.0f * s);
            canvas.Text(*f.small, {tip.x + 8.0f * s, tip.y + 14.0f * s - f.small->LineHeight() * 0.5f}, tooltip, {0.925f, 0.91f, 0.882f, 1.0f});
        }
    };
    button(l.close, Button::Close, "\xC3\x97", -1, "Close map (M)");
    button(l.zoomIn, Button::ZoomIn, "+", -1, "Zoom in (+)");
    button(l.zoomOut, Button::ZoomOut, "\xE2\x88\x92", -1, "Zoom out (\xE2\x88\x92)");
    button(l.recenter, Button::Recenter, "", kSymbolPlayer, "Centre on you (C)");

    // Compass letter.
    if (haveFonts) {
        const glm::vec2 compass(l.map.max.x - 78.0f * s, l.map.max.y - 92.0f * s);
        const float w = f.heading->Measure("N");
        canvas.TextHalo(*f.heading, {compass.x - w * 0.5f, compass.y - 50.0f * s - f.heading->LineHeight()}, "N", kRedInk, kPaperLight,
            1.4f * s);
    }

    // Legend.
    if (haveFonts) {
        const Box& b = l.legend;
        canvas.Rect(b.min + 3.0f * s, b.max + 3.0f * s, kChipShadow, 7.0f * s);
        canvas.Rect(b.min, b.max, kChip, 10.0f * s, 1.0f * s, kChipBorder);
        canvas.Text(*f.heading, {b.min.x + 14.0f * s, b.min.y + 9.0f * s}, "LEGEND", kChipDim);
        struct Entry {
            int symbol;
            const char* name;
        };
        static constexpr Entry kEntries[] = {
            {kSymbolPlayer, "You"},
            {kSymbolDestination, "Destination"},
            {kSymbolWaypoint, "Waypoint"},
            {static_cast<int>(MapIcon::Castle), "Castle"},
            {static_cast<int>(MapIcon::Village), "Village"},
            {static_cast<int>(MapIcon::Market), "Market"},
            {static_cast<int>(MapIcon::Chapel), "Chapel"},
            {static_cast<int>(MapIcon::Graveyard), "Graveyard"},
            {static_cast<int>(MapIcon::Camp), "Camp"},
            {static_cast<int>(MapIcon::Mine), "Mine"},
            {static_cast<int>(MapIcon::Tower), "Tower"},
            {static_cast<int>(MapIcon::Guild), "Guild"},
            {static_cast<int>(MapIcon::Tavern), "Tavern"},
            {static_cast<int>(MapIcon::Bank), "Bank"},
        };
        float y = b.min.y + 34.0f * s;
        for (const Entry& e : kEntries) {
            uiIcons.push_back({{b.min.x + 24.0f * s, y + 12.0f * s}, e.symbol, 10.0f * s, false});
            canvas.Text(*f.small, {b.min.x + 44.0f * s, y + 12.0f * s - f.small->LineHeight() * 0.5f}, e.name, kChipText);
            y += 25.0f * s;
        }
    }

    // Scale bar.
    if (haveFonts) {
        const float metres = NiceLength(150.0f * s / m_zoom);
        const float length = metres * m_zoom;
        const glm::vec2 start(l.legend.max.x + 26.0f * s, l.map.max.y - 30.0f * s);
        const float h = 6.0f * s;
        canvas.Rect(start - glm::vec2(1.5f * s), start + glm::vec2(length, h) + 1.5f * s, kInk);
        for (int i = 0; i < 4; ++i) {
            const float x0 = start.x + length * static_cast<float>(i) / 4.0f;
            canvas.Rect({x0, start.y}, {x0 + length / 4.0f, start.y + h}, i % 2 == 0 ? kInk : kPaperLight);
        }
        canvas.Text(*f.small, {start.x, start.y - f.small->LineHeight() - 3.0f * s}, "0", kInk);
        const std::string label = metres >= 1000.0f ? std::format("{:g} km", metres / 1000.0f) : std::format("{:g} m", metres);
        canvas.Text(*f.small, {start.x + length - f.small->Measure(label) * 0.5f, start.y - f.small->LineHeight() - 3.0f * s}, label, kInk);
    }

    // Controls hint.
    if (haveFonts) {
        const std::string_view hint = "Drag to move  \xC2\xB7  Scroll to zoom  \xC2\xB7  M to close  \xC2\xB7  Right-click to set a waypoint";
        const float w = f.small->Measure(hint);
        const glm::vec2 p(l.map.Center().x - w * 0.5f, l.map.max.y - 24.0f * s - f.small->LineHeight() * 0.5f);
        if (p.x > l.legend.max.x + 190.0f * s && p.x + w < l.map.max.x - 150.0f * s) {
            canvas.Rect(p - glm::vec2(12.0f * s, 4.0f * s), p + glm::vec2(w + 12.0f * s, f.small->LineHeight() + 4.0f * s), kChip,
                (f.small->LineHeight() + 8.0f * s) * 0.5f);
            canvas.Text(*f.small, p, hint, kChipDim);
        }
    }
}

} // namespace mv
