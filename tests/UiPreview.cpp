#include "ui/AccountScreen.h"
#include "ui/BagWindow.h"
#include "ui/DialogueBox.h"
#include "ui/Hud.h"
#include "ui/MenuBar.h"
#include "ui/Theme.h"
#include "ui/QuestJournal.h"
#include "ui/SettingsWindow.h"
#include "miravelle/engine/render/RenderTarget.h"
#include "miravelle/shared/game/Combat.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <filesystem>
#include <stdexcept>

namespace {
using namespace mv;

void Capture(int w, int h)
{
    RenderTarget target;
    target.Resize(w, h);
    Canvas canvas(target.Framebuffer());
    const auto shot = [&](const std::string& name, auto draw) {
        glBindFramebuffer(GL_FRAMEBUFFER, target.Framebuffer());
        glClearColor(0.12f, 0.16f, 0.2f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        draw();
        std::vector<unsigned char> pixels(static_cast<std::size_t>(w) * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const auto path = "ui-preview/" + std::to_string(w) + "-" + name + ".png";
        if (glGetError() != GL_NO_ERROR || !stbi_write_png(path.c_str(), w, h, 4, pixels.data(), w * 4))
            throw std::runtime_error(path);
    };
    const std::string assets = MV_PREVIEW_ASSETS;
    const std::string name(20, 'W');
    const std::string message = "The road to Dreadmere is closed.\nAsk the guard for another route. " + std::string(120, 'W');
    AccountScreen account(assets);
    account.ShowLogin(message, true);
    const auto drawAccount = [&] { account.Draw(canvas, w, h, {}, 0); };
    shot("login", drawAccount);
    account.ShowCharacters({{1, name}, {2, "Elin"}, {3, "Corin"}, {4, "Maeve"}});
    shot("characters", drawAccount);
    account.BeginDelete();
    shot("account", drawAccount);
    account.Back();
    account.ShowCharacters({});
    account.BeginCreation();
    shot("create", drawAccount);
    MenuBar menu(assets);
    menu.Find("quests")->highlighted = true;
    const auto regular = Font::Load(assets + "fonts/" + ui::kFontMedium, 14.5f);
    const auto bold = Font::Load(assets + "fonts/" + ui::kFontSemiBold, 14.5f);
    const auto plate = Font::Load(assets + "fonts/" + ui::kFontSemiBold, 13.5f);
    if (!regular || !bold || !plate) throw std::runtime_error("Missing HUD font");
    const ui::Hud hud{canvas, *regular, *bold, plate.get()};
    const Experience xp(2450);
    shot("hud", [&] {
        canvas.Begin(w, h);
        hud.Frame({w * 0.5f - 290, 18}, 0, name, xp.Level(), 37, 60, false, false, 23, 40);
        hud.Frame({w * 0.5f + 8, 18}, 0, "Dreadmere wolf", 9, 15, 30, false, true);
        canvas.End();
        menu.Draw(canvas, w, h, {}, 0);
        hud.ExperienceBar(w, h, menu.BarMin().x, {}, xp, xp.Level() + xp.Progress());
    });
    DialogueBox dialogue(assets);
    std::vector<game::QuestQuestion> choices;
    for (int i = 0; i < 14; ++i)
        choices.push_back({std::to_string(i + 1) + ". " + (i == 13 ? message : "Who else has crossed the bridge?"),
            {"@" + std::to_string(i) + ": An answer."}});
    dialogue.Open(name + name, {message}, choices);
    dialogue.Advance();
    const auto drawDialogue = [&] { dialogue.Draw(canvas, w, h, {}); };
    shot("questions", drawDialogue);
    dialogue.Scroll(-1000);
    shot("last-question", drawDialogue);
    // Select from the bottom up by hitting the rendered rows, including the wrapped final row.
    for (int i = 13; i >= 0; --i) {
        // Returning from an answer changes the available choices. Lay them out before scrolling.
        drawDialogue();
        dialogue.Scroll(-1000);
        drawDialogue();
        for (int y = h - 1; y >= 0; --y) {
            if (dialogue.AskAt({w * 0.5f, y})) break;
        }
        if (dialogue.CurrentTag() != std::to_string(i))
            throw std::runtime_error("Unreachable question " + std::to_string(i + 1) + " at width " + std::to_string(w));
        dialogue.Advance();
        dialogue.Advance();
    }
    drawDialogue();
    dialogue.Advance();
    if (!dialogue.Finished()) throw std::runtime_error("Cannot finish dialogue");
    QuestLog log;
    Quest quest;
    quest.id = "sample";
    quest.title = "The last travellers on the road to Dreadmere";
    quest.giver = name;
    quest.location = "Kingsreach";
    quest.description = message;
    quest.stage = QuestStage::Active;
    quest.xpReward = 120;
    quest.objectives.resize(12, {"Find the travellers and escort them safely across the river."});
    log.Add(quest);
    QuestJournal journal(assets);
    journal.Open(log);
    const auto drawJournal = [&] { journal.Draw(canvas, w, h, {}, log); };
    shot("journal", drawJournal);
    journal.HandleWheel({w * 0.6f, h * 0.5f}, -1000);
    shot("reward", drawJournal);
    game::Character wearer;
    auto& inventory = wearer.bag;
    SetItems({{"sample", name, message, ItemIcon::Bread, true}});
    inventory.Add("sample", 42);
    BagWindow bag(assets);
    bag.Open();
    const glm::vec2 anchor(w - 20, h - 50);
    const auto point = anchor - bag.Size() + glm::vec2(32, 70);
    const auto drawBag = [&] { bag.Draw(canvas, w, h, anchor, point, inventory, 456789, 0); };
    shot("bag", drawBag);
    bag.SetBanking(true);
    bag.OpenMenu(0, {w - 1, h - 1});
    shot("menu", drawBag);
    if (bag.MenuChoiceAt({w - 48, h - 32}, inventory) != BagWindow::Choice::DepositAll)
        throw std::runtime_error("Last menu action is unreachable");
    // Keep the same open bag and equipped slot while the catalogue is replaced.
    wearer.gear.Set(EquipSlot::Head, "cap");
    for (int i = 1; i <= 8; ++i) {
        ItemDef cap{"cap", "Cap", message, ItemIcon::StoneHelmet, false, EquipSlot::Head};
        cap.armour = i;
        SetItems({{"sample", name + std::to_string(i), message, ItemIcon::Bread, true}, cap});
        drawBag();
        if (game::Armour(wearer) != i || inventory.Count("sample") != 42)
            throw std::runtime_error("Open inventory lost items or retained stale equipment");
    }
    SettingsWindow settings(assets);
    settings.Open();
    const auto drawSettings = [&] { settings.Draw(canvas, w, h, {}, GameSettings{}); };
    shot("settings", drawSettings);
    settings.ShowTab(1); // the longest
    shot("settings-graphics", drawSettings);
}
} // namespace

int CompareScreenshots();

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--compare") return CompareScreenshots();
    const bool software = argc == 2 && std::string_view(argv[1]) == "--software";
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    if (software && !SDL_GL_LoadLibrary("./opengl32.dll")) {
        std::fprintf(stderr, "Loading software OpenGL failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    auto* window = SDL_CreateWindow("UI preview", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    auto context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context || !gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress))) {
        std::fprintf(stderr, "Creating OpenGL context failed: %s\n", SDL_GetError());
        return 1;
    }
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    std::printf("UI renderer: %s\n", renderer);
    if (software && !std::string_view(renderer).starts_with("llvmpipe")) return 1;
    std::filesystem::create_directories("ui-preview");
    stbi_flip_vertically_on_write(1);
    int result = 0;
    try {
        if (!software) Capture(800, 600);
        Capture(1280, 720);
        Capture(1920, 1080);
        Capture(3440, 1440);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        result = 1;
    }
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
