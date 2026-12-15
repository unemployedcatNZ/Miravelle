#include "MiravelleClient.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // lets SDL provide the correct entry point on each platform

#include <exception>

int main(int /*argc*/, char* /*argv*/[])
{
    mv::log::Init("client");
    MV_INFO("{} client v{}", mv::kGameName, mv::kVersion);

    int exitCode = 0;
    try {
        mv::MiravelleClient client;
        exitCode = client.Run();
    } catch (const std::exception& e) {
        MV_FATAL("Fatal error: {}", e.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Miravelle", e.what(), nullptr);
        exitCode = 1;
    }

    mv::log::Shutdown();
    return exitCode;
}
