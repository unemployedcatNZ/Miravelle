#include "GameSettings.h"

#include "miravelle/shared/Log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

namespace mv {

namespace {

std::string Trim(const std::string& s)
{
    const auto begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

void Read(const std::string& value, bool& out)
{
    out = value == "1" || value == "true" || value == "yes" || value == "on";
}

// A number from the file, kept within the range the settings window allows, so a hand-edited file can't set something
// silly (a field of view of 500). A value that isn't a number leaves the default in place.
void Read(const std::string& value, float& out, float min, float max)
{
    try {
        out = std::clamp(std::stof(value), min, max);
    } catch (...) {
        // keep the default
    }
}

} // namespace

// SDL's per-user folder for the game (AppData\Roaming\Miravelle\Miravelle on Windows), so settings survive updates.
std::string GameSettings::DefaultPath()
{
    std::string path;
    if (char* dir = SDL_GetPrefPath("Miravelle", "Miravelle")) {
        path = dir;
        SDL_free(dir);
    }
    return path + "settings.ini";
}

// Reads settings.ini: "key = value" lines, with [section] headers and # comments ignored. A key that's missing or
// unknown keeps its default, so older and newer settings files both still load.
void GameSettings::Load(const std::string& path)
{
    std::ifstream file(path);
    if (!file) {
        MV_INFO("No saved settings yet ({}); using defaults", path);
        return;
    }
    std::string line;
    while (std::getline(file, line)) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || line[0] == '[' || eq == std::string::npos) {
            continue;
        }
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key.starts_with("hud_")) {
            std::istringstream pair(value);
            glm::vec2 p;
            std::string extra;
            if (!(pair >> p.x >> p.y) || pair >> extra || !std::isfinite(p.x) || !std::isfinite(p.y) ||
                p.x < 0 || p.x > 1 || p.y < 0 || p.y > 1) continue;
            for (std::size_t i = 0; i < ui::kLayoutKeys.size(); ++i)
                if (key.substr(4) == ui::kLayoutKeys[i]) layout.positions[i] = p;
        }
        else if (key == "fullscreen") Read(value, fullscreen);
        else if (key == "vsync") Read(value, vsync);
        else if (key == "field_of_view") Read(value, fieldOfView, 60.0f, 100.0f);
        else if (key == "ambient_occlusion") Read(value, ambientOcclusion);
        else if (key == "bloom") Read(value, bloom);
        else if (key == "outlines") Read(value, outlines);
        else if (key == "light_shafts") Read(value, lightShafts);
        else if (key == "grass") Read(value, grass);
        else if (key == "mouse_sensitivity") Read(value, mouseSensitivity, 0.25f, 3.0f);
        else if (key == "turn_speed") Read(value, turnSpeed, 0.25f, 3.0f);
        else if (key == "invert_tilt") Read(value, invertTilt);
        else if (key == "rotate_minimap") Read(value, rotateMinimap);
        else if (key == "show_names") Read(value, showNames);
        else if (key == "show_quest_tracker") Read(value, showQuestTracker);
        else if (key == "auto_loot") Read(value, autoLoot);
        else if (key == "music_volume") Read(value, musicVolume, 0.0f, 1.0f);
        else if (key == "sound_volume") Read(value, soundVolume, 0.0f, 1.0f);
    }
    MV_INFO("Settings loaded from {}", path);
}

void GameSettings::Save(const std::string& path) const
{
    std::ofstream file(path, std::ios::trunc);
    if (!file) {
        MV_WARN("Could not save settings to {}", path);
        return;
    }
    auto b = [](bool v) { return v ? "true" : "false"; };
    file << "# Miravelle settings\n"
         << "[display]\n"
         << "fullscreen = " << b(fullscreen) << "\n"
         << "vsync = " << b(vsync) << "\n"
         << "field_of_view = " << fieldOfView << "\n"
         << "[graphics]\n"
         << "ambient_occlusion = " << b(ambientOcclusion) << "\n"
         << "bloom = " << b(bloom) << "\n"
         << "outlines = " << b(outlines) << "\n"
         << "light_shafts = " << b(lightShafts) << "\n"
         << "grass = " << b(grass) << "\n"
         << "[camera]\n"
         << "mouse_sensitivity = " << mouseSensitivity << "\n"
         << "turn_speed = " << turnSpeed << "\n"
         << "invert_tilt = " << b(invertTilt) << "\n"
         << "[interface]\n"
         << "rotate_minimap = " << b(rotateMinimap) << "\n"
         << "show_names = " << b(showNames) << "\n"
         << "show_quest_tracker = " << b(showQuestTracker) << "\n"
         << "[gameplay]\n"
         << "auto_loot = " << b(autoLoot) << "\n"
         << "music_volume = " << musicVolume << "\n"
         << "sound_volume = " << soundVolume << "\n";
    file << "[layout]\n";
    for (std::size_t i = 0; i < ui::kLayoutKeys.size(); ++i) {
        if (const auto& pos = layout.positions[i])
            file << "hud_" << ui::kLayoutKeys[i] << " = " << pos->x << ' ' << pos->y << '\n';
    }
}

} // namespace mv
