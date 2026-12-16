#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/text/TextField.h"

#include <SDL3/SDL_events.h>
#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// Reports (Mods and Admins only): every report players have sent, newest first, filtered by where they've got to.
// Choosing one shows what was said; staff set its status and keep a note, and Save sends that to the server.
class StaffReportsWindow {
public:
    explicit StaffReportsWindow(const std::string& assetsDirectory);

    void Open();
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    // How many reports are still open, in the newest list (for the menu button's badge).
    int OpenCount() const;

    // The newest list from the server. Keeps the chosen report chosen (and an unsaved note as it is).
    void SetReports(std::vector<net::ReportEntry> reports);

    bool Contains(glm::vec2 pixel) const;
    bool HandleClick(glm::vec2 pixel);
    bool HandleWheel(glm::vec2 pixel, float amount);
    bool HandleEvent(const SDL_Event& event);

    // A change to send to the server, once.
    std::optional<net::UpdateReport> TakeUpdate();
    // True once after Refresh is pressed (or the window opens): ask the server for the list.
    bool TakeRefresh();

    void Draw(Canvas& canvas, int screenWidth, int screenHeight, glm::vec2 mouse, double time);

private:
    enum class Filter { Open, InReview, Closed, All };
    void LoadFonts(float scale);
    std::vector<const net::ReportEntry*> Listed() const;
    const net::ReportEntry* Selected() const;
    void Select(const net::ReportEntry* entry);

    std::string m_assets;
    std::unique_ptr<Font> m_titleFont, m_headingFont, m_labelFont, m_bodyFont, m_buttonFont;
    float m_fontScale = 0.0f;

    bool m_open = false;
    bool m_loaded = false; // a list has arrived since opening
    std::vector<net::ReportEntry> m_reports;
    Filter m_filter = Filter::Open;
    std::int64_t m_selected = 0;
    game::ReportStatus m_status = game::ReportStatus::Open; // as being edited
    TextField m_note{500};
    bool m_noteFocus = false;
    bool m_dirty = false; // status or note changed since choosing it
    float m_scroll = 0.0f;
    std::optional<net::UpdateReport> m_update;
    bool m_refresh = false;

    struct Hit {
        glm::vec2 min, max;
    };
    glm::vec2 m_min{0.0f}, m_max{0.0f}, m_listMin{0.0f}, m_listMax{0.0f};
    Hit m_close{}, m_refreshButton{}, m_save{}, m_noteBox{};
    std::vector<Hit> m_filterTabs, m_statusPills;
    std::vector<std::pair<Hit, std::int64_t>> m_rows;
};

} // namespace mv
