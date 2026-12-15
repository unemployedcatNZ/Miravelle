#pragma once

#include "miravelle/engine/Application.h"

namespace mv {

// The Miravelle game client.
class MiravelleClient final : public Application {
public:
    MiravelleClient();

protected:
    void OnStart() override;
    void OnEvent(const SDL_Event& event) override;
    void OnUpdate(float deltaSeconds) override;
    void OnRender() override;
    void OnShutdown() override;

private:
    float m_time = 0.0f;
};

} // namespace mv
