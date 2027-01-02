#pragma once

#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Font.h"

#include <memory>
#include <string>
#include <string_view>

namespace mv::ui {

// The great window, lighting up pane by pane as the game gets ready, over a plaque that says what's being done.
// It ends fully lit, which is how the login screen begins.
class LoadingScreen {
public:
    explicit LoadingScreen(const std::string& assetsDirectory);

    // `progress` from 0 to 1; below zero means there's no telling, so there's no bar.
    void Draw(Canvas& canvas, int screenWidth, int screenHeight, float lit, float progress, std::string_view title, std::string_view doing);

private:
    void LoadFonts(float scale);

    std::string m_assets;
    float m_fontScale = 0.0f;
    std::unique_ptr<Font> m_titleFont, m_bodyFont;
};

} // namespace mv::ui
