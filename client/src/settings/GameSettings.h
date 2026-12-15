#pragma once

#include <string>

namespace mv {

// The player's settings, saved between sessions.
struct GameSettings {
    // Display
    bool fullscreen = false;
    bool vsync = true;
    float fieldOfView = 70.0f; // degrees

    // Camera
    float mouseSensitivity = 1.0f; // multiplier
    float turnSpeed = 1.0f;        // arrow-key turning, multiplier
    bool invertTilt = false;

    // Interface
    bool rotateMinimap = true; // the minimap turns with the camera (otherwise north is always up)
    bool showNames = true;     // names above characters
    bool showQuestTracker = true;

    // Reads settings saved earlier; anything missing or unreadable keeps its default.
    void Load(const std::string& path);
    void Save(const std::string& path) const;

    // Where settings are kept for this user (in their app-data folder).
    static std::string DefaultPath();
};

} // namespace mv
