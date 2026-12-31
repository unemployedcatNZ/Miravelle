#include "miravelle/engine/ui/WorldMap.h"

#include "WorldMapParts.h"

#include "miravelle/shared/text/TextSearch.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

// Using the world map: searching, clicking, dragging and placing waypoints.
namespace mv {

WorldMap::Button WorldMap::ButtonAt(glm::vec2 p) const
{
    if (m_layout.close.Contains(p)) return Button::Close;
    if (m_layout.zoomIn.Contains(p)) return Button::ZoomIn;
    if (m_layout.zoomOut.Contains(p)) return Button::ZoomOut;
    if (m_layout.recenter.Contains(p)) return Button::Recenter;
    if (!m_search.Empty() && m_layout.searchClear.Contains(p)) return Button::ClearSearch;
    return Button::None;
}

int WorldMap::ResultAt(glm::vec2 p, bool* onWaypointButton) const
{
    if (!m_showResults || m_results.empty()) {
        return -1;
    }
    const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
    const Box list{m_layout.results.min, {m_layout.results.max.x, m_layout.results.min.y + m_layout.rowHeight * static_cast<float>(rows)}};
    if (!list.Contains(p)) {
        return -1;
    }
    const int row = static_cast<int>((p.y - list.min.y) / m_layout.rowHeight);
    if (onWaypointButton) {
        *onWaypointButton = p.x > list.max.x - 92.0f * m_layout.scale;
    }
    return std::clamp(row, 0, rows - 1);
}

int WorldMap::LandmarkAt(glm::vec2 p) const
{
    int best = -1;
    float bestDistance = 1e30f;
    for (int i = 0; i < static_cast<int>(m_landmarks.size()); ++i) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(i)];
        const float radius = (l.major ? 17.0f : 13.0f) * m_layout.scale;
        const float d = glm::distance(WorldToScreen(l.position), p);
        if (d < radius && d < bestDistance) {
            best = i;
            bestDistance = d;
        }
    }
    return best;
}

void WorldMap::RefreshResults()
{
    m_results = SearchRank(m_search.Text(), m_landmarkNames);
    m_selectedResult = 0;
}

void WorldMap::FocusSearch(bool focus)
{
    m_searchFocused = focus;
    m_showResults = focus && !m_search.Empty();
    m_caretTime = 0.0f;
}

bool WorldMap::IsWaypoint(const MapLandmark& landmark) const
{
    return m_waypoint && m_waypoint->name == landmark.name && glm::distance(m_waypoint->position, landmark.position) < 0.5f;
}

void WorldMap::PlaceWaypointAt(glm::vec2 screen)
{
    // Right-clicking the current waypoint removes it.
    if (m_waypoint && glm::distance(WorldToScreen(m_waypoint->position) - glm::vec2(0.0f, 9.0f * m_layout.scale), screen) < 16.0f * m_layout.scale) {
        m_waypoint.reset();
        return;
    }
    // On a landmark, the waypoint takes its name; anywhere else it's just a marked spot.
    const int landmark = LandmarkAt(screen);
    if (landmark >= 0) {
        const MapLandmark& l = m_landmarks[static_cast<std::size_t>(landmark)];
        m_waypoint = Waypoint{l.position, l.name};
    } else {
        const glm::vec2 world = ScreenToWorld(screen);
        if (world.x >= m_worldMin.x && world.y >= m_worldMin.y && world.x <= m_worldMax.x && world.y <= m_worldMax.y) {
            m_waypoint = Waypoint{world, "Marked spot"};
        }
    }
}

void WorldMap::ChooseResult(int resultIndex, bool toggleWaypoint)
{
    if (resultIndex < 0 || resultIndex >= static_cast<int>(m_results.size())) {
        return;
    }
    const int index = m_results[static_cast<std::size_t>(resultIndex)];
    const MapLandmark& landmark = m_landmarks[static_cast<std::size_t>(index)];
    m_targetCenter = landmark.position;
    m_targetZoom = std::max(m_targetZoom, 3.0f * m_layout.scale);
    ClampTarget();
    m_highlight = index;
    m_highlightTime = 0.0f;
    if (toggleWaypoint) {
        if (IsWaypoint(landmark)) {
            m_waypoint.reset();
        } else {
            m_waypoint = Waypoint{landmark.position, landmark.name};
        }
    }
    m_searchFocused = false;
    m_showResults = false;
}

bool WorldMap::HandleSearchKey(const SDL_Event& event)
{
    const SDL_Keycode key = event.key.key;
    const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
    bool edited = false;
    switch (key) {
    case SDLK_ESCAPE:
        if (!m_search.Empty()) {
            m_search.Clear();
            edited = true;
        } else {
            FocusSearch(false);
        }
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (!m_results.empty() && m_showResults) {
            ChooseResult(m_selectedResult, (event.key.mod & SDL_KMOD_SHIFT) != 0);
        }
        break;
    case SDLK_DOWN:
        if (!m_results.empty()) {
            m_selectedResult = (m_selectedResult + 1) % std::min(static_cast<int>(m_results.size()), kMaxResults);
        }
        break;
    case SDLK_UP:
        if (!m_results.empty()) {
            const int rows = std::min(static_cast<int>(m_results.size()), kMaxResults);
            m_selectedResult = (m_selectedResult + rows - 1) % rows;
        }
        break;
    case SDLK_BACKSPACE: edited = ctrl ? m_search.BackspaceWord() : m_search.Backspace(); break;
    case SDLK_DELETE: edited = m_search.Delete(); break;
    case SDLK_LEFT: ctrl ? m_search.MoveWordLeft() : m_search.MoveLeft(); break;
    case SDLK_RIGHT: ctrl ? m_search.MoveWordRight() : m_search.MoveRight(); break;
    case SDLK_HOME: m_search.MoveHome(); break;
    case SDLK_END: m_search.MoveEnd(); break;
    case SDLK_V:
        if (ctrl) {
            if (char* clip = SDL_GetClipboardText()) {
                edited = m_search.Insert(clip);
                SDL_free(clip);
            }
        }
        break;
    default:
        break;
    }
    if (edited) {
        RefreshResults();
        m_showResults = !m_search.Empty();
    }
    m_caretTime = 0.0f;
    return true;
}

bool WorldMap::HandleEvent(const SDL_Event& event, float pixelScale)
{
    if (!m_open) {
        return false;
    }
    switch (event.type) {
    case SDL_EVENT_TEXT_INPUT:
        if (m_searchFocused && m_search.Insert(event.text.text)) {
            RefreshResults();
            m_showResults = true;
            m_caretTime = 0.0f;
        }
        return true;

    case SDL_EVENT_KEY_DOWN: {
        if (m_searchFocused) {
            return HandleSearchKey(event);
        }
        const SDL_Keycode key = event.key.key;
        const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
        if ((key == SDLK_M || key == SDLK_ESCAPE) && !event.key.repeat) {
            Close();
        } else if ((key == SDLK_F && ctrl) || key == SDLK_SLASH) {
            FocusSearch(true);
        } else if (key == SDLK_EQUALS || key == SDLK_PLUS || key == SDLK_KP_PLUS) {
            ZoomAt(m_layout.map.Center(), 1.4f);
        } else if (key == SDLK_MINUS || key == SDLK_KP_MINUS) {
            ZoomAt(m_layout.map.Center(), 1.0f / 1.4f);
        } else if (key == SDLK_C || key == SDLK_HOME) {
            m_targetCenter = m_player;
            ClampTarget();
        }
        return true;
    }
    case SDL_EVENT_KEY_UP:
        return true;

    case SDL_EVENT_MOUSE_MOTION: {
        const glm::vec2 p = glm::vec2(event.motion.x, event.motion.y) * pixelScale;
        if (m_dragging) {
            const glm::vec2 delta = p - m_mouse;
            if (glm::distance(p, m_dragStart) > 5.0f * m_layout.scale) {
                m_dragMoved = true;
            }
            if (m_dragMoved) {
                m_center += delta / m_zoom;
                m_targetCenter = m_center;
                ClampTarget();
                m_center = m_targetCenter;
            }
        }
        m_mouse = p;
        if (m_showResults) {
            if (const int row = ResultAt(p, nullptr); row >= 0) {
                m_selectedResult = row;
            }
        }
        return true;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        const glm::vec2 p = glm::vec2(event.wheel.mouse_x, event.wheel.mouse_y) * pixelScale;
        if (!(m_showResults && ResultAt(p, nullptr) >= 0)) {
            ZoomAt(m_layout.map.Contains(p) ? p : m_layout.map.Center(), std::pow(1.2f, event.wheel.y));
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const glm::vec2 p = glm::vec2(event.button.x, event.button.y) * pixelScale;
        m_mouse = p;
        if (event.button.button == SDL_BUTTON_RIGHT) {
            m_rightDown = m_layout.map.Contains(p) && ResultAt(p, nullptr) < 0 && ButtonAt(p) == Button::None && !m_layout.search.Contains(p) &&
                !m_layout.legend.Contains(p);
            m_rightDownAt = p;
            return true;
        }
        if (event.button.button != SDL_BUTTON_LEFT) {
            return true;
        }
        bool onWaypointButton = false;
        if (const int row = ResultAt(p, &onWaypointButton); row >= 0) {
            ChooseResult(row, onWaypointButton);
            return true;
        }
        if (m_waypoint && m_waypointBarClear.Contains(p)) {
            m_waypoint.reset();
            return true;
        }
        if (m_waypoint && m_waypointBar.Contains(p)) {
            m_targetCenter = m_waypoint->position; // show where it is
            ClampTarget();
            return true;
        }
        switch (ButtonAt(p)) {
        case Button::Close: Close(); return true;
        case Button::ZoomIn: ZoomAt(m_layout.map.Center(), 1.4f); return true;
        case Button::ZoomOut: ZoomAt(m_layout.map.Center(), 1.0f / 1.4f); return true;
        case Button::Recenter: m_targetCenter = m_player; ClampTarget(); return true;
        case Button::ClearSearch:
            m_search.Clear();
            RefreshResults();
            FocusSearch(true);
            return true;
        case Button::None: break;
        }
        if (m_layout.search.Contains(p)) {
            FocusSearch(true);
            m_showResults = !m_search.Empty();
            // Put the caret where the box was clicked.
            if (m_fonts.ui) {
                const float textX = m_layout.search.min.x + 40.0f * m_layout.scale;
                const std::size_t at = m_fonts.ui->OffsetAt(m_search.Text(), p.x - textX);
                m_search.MoveHome();
                while (m_search.Caret() < at) {
                    m_search.MoveRight();
                }
            }
            return true;
        }
        FocusSearch(false);
        if (m_layout.legend.Contains(p)) {
            return true;
        }
        if (m_layout.map.Contains(p)) {
            m_dragging = true;
            m_dragMoved = false;
            m_dragStart = p;
        } else if (!m_layout.panel.Contains(p)) {
            Close(); // clicked the dimmed game around the map
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const glm::vec2 p = glm::vec2(event.button.x, event.button.y) * pixelScale;
        if (event.button.button == SDL_BUTTON_RIGHT && m_rightDown) {
            m_rightDown = false;
            if (glm::distance(p, m_rightDownAt) < 6.0f * m_layout.scale) {
                PlaceWaypointAt(p);
            }
        }
        if (event.button.button == SDL_BUTTON_LEFT) {
            m_dragging = false; // left-click only pans the map
        }
        return true;
    }
    default:
        return false;
    }
}

} // namespace mv
