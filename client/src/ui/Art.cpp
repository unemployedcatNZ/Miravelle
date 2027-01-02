#include "Art.h"

#include "miravelle/shared/Log.h"

#include <fstream>

namespace mv::ui {

const Art* Art::s_current = nullptr;

Art::Art(const std::string& assetsDirectory)
{
    const std::string dir = assetsDirectory + "ui/";
    frames = Picture::Load(dir + "glass.png");
    quarry = Picture::Load(dir + "quarry.png", Picture::Wrap::Repeat);
    window = Picture::Load(dir + "window.jpg", Picture::Wrap::Clamp, dir + "window-order.png");
    icons = Picture::Load(dir + "icons.png");
    std::ifstream list(dir + "icons.txt");
    list >> m_iconGrid.x >> m_iconGrid.y;
    std::string name;
    for (int i = 0; list >> name; ++i) m_iconIndex.emplace(std::move(name), i);
    if (m_iconIndex.empty() || m_iconGrid.x < 1 || m_iconGrid.y < 1) {
        MV_ERROR("Missing or invalid icon list in {}", dir);
        m_iconIndex.clear();
        m_iconGrid = glm::ivec2(1);
    }
    s_current = this;
}

Art::~Art()
{
    if (s_current == this) s_current = nullptr;
}

void Art::Icon(Canvas& canvas, std::string_view name, glm::vec2 centre, float size, const glm::vec4& tint) const
{
    const auto it = m_iconIndex.find(std::string(name));
    if (it == m_iconIndex.end() || !icons.Texture()) return;
    const glm::vec2 cell = 1.0f / glm::vec2(m_iconGrid);
    const glm::vec2 uv = glm::vec2(it->second % m_iconGrid.x, it->second / m_iconGrid.x) * cell;
    const glm::vec2 min = glm::round(centre - size * 0.5f);
    canvas.Image(min, min + size, icons.Texture(), uv, uv + cell, tint);
}

void DrawIcon(Canvas& canvas, std::string_view name, glm::vec2 centre, float size, const glm::vec4& tint)
{
    if (const Art* art = Art::Current()) art->Icon(canvas, name, centre, size, tint);
}

void DrawGreatWindow(Canvas& canvas, glm::vec2 screen, float progress)
{
    const Art* art = Art::Current();
    if (!art || !art->window.Texture()) return;
    // Fill the screen and crop what's over, keeping the castle (right of centre, above the middle) in view.
    const glm::vec2 size = art->window.Size();
    const glm::vec2 part = screen / size / std::max(screen.x / size.x, screen.y / size.y);
    const glm::vec2 from = (glm::vec2(1.0f) - part) * glm::vec2(0.72f, 0.4f);
    canvas.Reveal({0.0f, 0.0f}, screen, art->window.Texture(), from, from + part, progress);
}

} // namespace mv::ui
