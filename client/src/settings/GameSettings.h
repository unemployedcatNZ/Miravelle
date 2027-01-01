#pragma once

#include "ui/HudLayout.h"

#include <string>

namespace mv {

// The player's settings, saved between sessions.
struct GameSettings {
    // Display
    bool fullscreen = false;
    bool vsync = true;
    float fieldOfView = 70.0f; // degrees

    // Graphics (each can be turned off on slower computers)
    bool ambientOcclusion = true; // soft shading where things meet
    bool bloom = true;            // glow around bright things
    bool outlines = true;         // soft inked edges
    bool lightShafts = true;      // rays of sunlight past trees and towers
    bool grass = true;            // swaying grass around you

    // Camera
    float mouseSensitivity = 1.0f; // multiplier
    float turnSpeed = 1.0f;        // arrow-key turning, multiplier
    bool invertTilt = false;

    // Interface
    ui::HudLayout layout;
    bool rotateMinimap = true; // the minimap turns with the camera (otherwise north is always up)
    bool showNames = true;     // names above characters
    bool showQuestTracker = true;

    // Sound
    float musicVolume = 0.5f; // 0 (off) to 1
    float soundVolume = 0.5f; // sound effects, 0 (off) to 1

    // Gameplay
    bool autoLoot = false; // looting a corpse takes everything on it, without opening the loot window

    // Reads settings saved earlier; anything missing or unreadable keeps its default.
    void Load(const std::string& path);
    void Save(const std::string& path) const;

    // Where settings are kept for this user (in their app-data folder).
    static std::string DefaultPath();
};

} // namespace mv
