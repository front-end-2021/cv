#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <random>
#include <string>
#include "MapGen.h"
#include "Utils.h"
#include "camera/camera.h"
#include "game/AiPlayer.h"
#include "game/AiScript.h"
#include "game/Alerts.h"
#include "game/Commands.h"
#include "game/Fog.h"
#include "game/Game.h"
#include "game/Hud.h"
#include "game/GameState.h"
#include "game/Minimap.h"
#include "game/Orders.h"
#include "game/Render.h"
#include "game/Selection.h"
#include "game/World.h"
#include "ui/Menu.h"
enum class AppScreen { MapMenu, Game };
struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    Uint64 lastTicks = 0;
    GameState game;
    AppScreen screen = AppScreen::MapMenu;
    MenuState menu;
};
static bool StartSelectedMap(App& app) {
    MenuState& menu = app.menu;
    if (menu.selectedMap < 0 || menu.selectedMap >= static_cast<int>(menu.maps.size())) return false;
    const MapEntry& selected = menu.maps[static_cast<size_t>(menu.selectedMap)];
    std::string randomNotice;
    if (selected.path == kRandomMapPath) {
        const std::uint32_t baseSeed = std::random_device{}() ^ static_cast<std::uint32_t>(SDL_GetTicks());
        MapGenParams params;
        bool generated = false;
        for (std::uint32_t attempt = 0; attempt < 8 && !generated; ++attempt) {
            params = MakeMapGenParams(menu.mapSize, menu.mapTheme, baseSeed + attempt * 7919U);
            generated = GenerateRandomMap(params, app.game.map);
        }
        if (!generated) {
            menu.message = "Khong tao duoc map ngau nhien.";
            return false;
        }
        randomNotice = std::string("Random map: ") + MapSizeName(menu.mapSize) + ", " + MapThemeName(menu.mapTheme) + " (seed " + std::to_string(params.seed) + ")";
        SDL_Log("%s (%d x %d)", randomNotice.c_str(), params.rows, params.cols);
    }
    else if (!LoadTileMap(selected.path, app.game.map)) {
        menu.message = "Map khong hop le: " + selected.name;
        return false;
    }
    if (!app.game.aiScripts.empty()) app.game.aiNation = app.game.aiScripts[std::random_device{}() % app.game.aiScripts.size()].name;
    InitializeWorld(app.game);
    const std::string nation = EnemyNationTitle(app.game);
    if (!nation.empty()) randomNotice += (randomNotice.empty() ? "Enemy: " : " - Enemy: ") + nation;
    if (!randomNotice.empty()) app.game.Notify(randomNotice);
    app.lastTicks = SDL_GetTicks();
    app.screen = AppScreen::Game;
    SDL_SetWindowMouseGrab(app.window, true);
    return true;
}
static void LoadUnitTypes(App& app) {
    const std::filesystem::path path = std::filesystem::path(Utils::AssetPath("Data")) / "units.txt";
    std::string error;
    if (app.game.unitTypes.LoadFromFile(path.string(), &error)) return;
    SDL_Log("Khong doc duoc %s (%s) -> dung bang chi so mac dinh.", path.string().c_str(), error.c_str());
    app.game.unitTypes.LoadBuiltInDefaults();
    if (app.menu.message.empty()) app.menu.message = "Data/units.txt loi: " + error + " (dung chi so mac dinh)";
}
static void LoadBuildingTypes(App& app) {
    const std::filesystem::path path = std::filesystem::path(Utils::AssetPath("Data")) / "buildings.txt";
    std::string error;
    if (app.game.buildingTypes.LoadFromFile(path.string(), &error) &&
        app.game.buildingTypes.Validate(app.game.unitTypes, &error)) return;
    SDL_Log("Khong doc duoc %s (%s) -> dung bang cong trinh mac dinh.", path.string().c_str(), error.c_str());
    app.game.buildingTypes.LoadBuiltInDefaults();
    if (app.menu.message.empty()) app.menu.message = "Data/buildings.txt loi: " + error + " (dung chi so mac dinh)";
}
static void LoadAgeTable(App& app) {
    const std::filesystem::path path = std::filesystem::path(Utils::AssetPath("Data")) / "ages.txt";
    std::string error;
    if (app.game.ages.LoadFromFile(path.string(), &error) &&
        app.game.ages.Validate(app.game.buildingTypes, &error)) return;
    SDL_Log("Khong doc duoc %s (%s) -> dung bang doi mac dinh.", path.string().c_str(), error.c_str());
    app.game.ages.LoadBuiltInDefaults();
    if (app.menu.message.empty()) app.menu.message = "Data/ages.txt loi: " + error + " (dung chi so mac dinh)";
}
static void LoadNations(App& app) {
    const std::filesystem::path dir = std::filesystem::path(Utils::AssetPath("Data")) / "ai";
    std::vector<std::string> errors;
    app.game.aiScripts = LoadAiScripts(dir.string(), app.game.unitTypes, app.game.buildingTypes, &errors);
    for (const auto& e : errors) {
        SDL_Log("Bo qua kich ban Data/ai/%s", e.c_str());
        if (app.menu.message.empty()) app.menu.message = "Data/ai/" + e + " (bo qua nuoc nay)";
    }
    if (!app.game.aiScripts.empty()) return;
    SDL_Log("Khong co kich ban nao trong %s -> dung kich ban mac dinh.", dir.string().c_str());
    app.game.aiScripts.push_back(BuiltInAiScript());
}
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    SDL_SetAppMetadata("Mini RTS", "0.5", "com.example.minirts");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    App* app = new App();
    *appstate = app;
    app->game.fog.enabled = true;
    app->game.camera.topInset = kHudHeaderHeight;
    int windowW = 1280, windowH = 720;
    if (!SDL_CreateWindowAndRenderer("Mini RTS - Tilemap & Free Camera",
        windowW, windowH, SDL_WINDOW_RESIZABLE,
        &app->window, &app->renderer)) {
        SDL_Log("Create window/renderer failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderVSync(app->renderer, 1);
    app->lastTicks = SDL_GetTicks();
    RefreshMapList(app->menu);
    LoadUnitTypes(*app);
    LoadBuildingTypes(*app);
    LoadAgeTable(*app);
    LoadNations(*app);
    return SDL_APP_CONTINUE;
}
SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) {
    App* app = static_cast<App*>(appstate);
    if (event->type == SDL_EVENT_QUIT) return SDL_APP_SUCCESS;
    if (!app) return SDL_APP_CONTINUE;
    if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) {
        if (app->screen == AppScreen::MapMenu && app->menu.settingsOpen) {
            app->menu.settingsOpen = false;
            return SDL_APP_CONTINUE;
        }
        if (app->screen == AppScreen::Game) {
            if (app->game.settingsOpen) {
                app->game.settingsOpen = false;
                return SDL_APP_CONTINUE;
            }
            if (app->game.placement.active) {
                CancelPlacement(app->game);
                return SDL_APP_CONTINUE;
            }
            if (app->game.attackMoveArmed) {
                CancelAttackMoveMode(app->game);
                return SDL_APP_CONTINUE;
            }
            if (SDL_GetWindowMouseGrab(app->window)) {
                SDL_SetWindowMouseGrab(app->window, false);
                EndSelection(app->game);
                EndMinimapDrag(app->game);
            }
            else {
                app->screen = AppScreen::MapMenu;
                RefreshMapList(app->menu);
            }
            return SDL_APP_CONTINUE;
        }
        return SDL_APP_SUCCESS;
    }
    if (app->screen == AppScreen::MapMenu) {
        if (app->menu.settingsOpen) {
            if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT) {
                int ww = 0, wh = 0;
                SDL_GetWindowSize(app->window, &ww, &wh);
                MenuHandleSettingsClick(app->menu, event->button.x, event->button.y, ww, wh);
            }
            else if (event->type == SDL_EVENT_KEY_DOWN && (event->key.key == SDLK_RETURN || event->key.key == SDLK_KP_ENTER)) {
                app->menu.settingsOpen = false;
            }
            return SDL_APP_CONTINUE;
        }
        if (event->type == SDL_EVENT_KEY_DOWN) {
            if (event->key.key == SDLK_DOWN) {
                int w = 0, h = 0; SDL_GetWindowSize(app->window, &w, &h);
                MenuSelectNext(app->menu, h);
            } else if (event->key.key == SDLK_UP) {
                MenuSelectPrev(app->menu);
            } else if (event->key.key == SDLK_RETURN || event->key.key == SDLK_KP_ENTER) {
                StartSelectedMap(*app);
            } else if (event->key.key == SDLK_R) {
                RefreshMapList(app->menu);
            }
        } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app->window, &ww, &wh);
            const int hit = MenuHitMapRow(app->menu, event->button.x, event->button.y, ww, wh);
            if (hit >= 0) app->menu.selectedMap = hit;
            if (MenuHitStartButton(event->button.x, event->button.y, ww, wh)) StartSelectedMap(*app);
            else if (MenuHitSettingsButton(event->button.x, event->button.y, ww, wh)) app->menu.settingsOpen = true;
        }
        return SDL_APP_CONTINUE;
    }
    GameState& g = app->game;
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat && event->key.key == SDLK_R && HandleRestartKey(g)) {
        return SDL_APP_CONTINUE;
    }
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
        const SDL_Keycode key = event->key.key;
        if (g.placement.active && key >= 0x20 && key <= 0x7E && HandleBuildingHotkey(g, static_cast<char>(key)))
            return SDL_APP_CONTINUE;

        if (!(event->key.mod & SDL_KMOD_CTRL) && key >= 0x20 && key <= 0x7E && HandleTrainHotkey(g, static_cast<char>(key)))
            return SDL_APP_CONTINUE;

        if (key == SDLK_B) { HandleBuildKey(g); return SDL_APP_CONTINUE; }
        if (key == SDLK_BACKSPACE) { HandleCancelKey(g); return SDL_APP_CONTINUE; }
        if (key == SDLK_S) { HandleStopKey(g); return SDL_APP_CONTINUE; }
        if (key == static_cast<SDL_Keycode>(kHoldHotkey)) { HandleHoldKey(g); return SDL_APP_CONTINUE; }
        if (key == SDLK_A) { HandleAttackMoveKey(g); return SDL_APP_CONTINUE; }
        if (key == static_cast<SDL_Keycode>(kAgeUpHotkey) && HandleAgeUpKey(g)) return SDL_APP_CONTINUE;
        if (key == static_cast<SDL_Keycode>(kHomeHotkey)) {
            HandleHomeKey(g);
            return SDL_APP_CONTINUE;
        }
        if (key == SDLK_TAB) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app->window, &ww, &wh);
            HandleTabKey(g, ww, wh);
            return SDL_APP_CONTINUE;
        }
        if (key == SDLK_F && g.debugMode) {
            SetFogEnabled(g, !g.fog.enabled);
            g.Notify(g.fog.enabled ? "Fog of war: on" : "Fog of war: off");
            return SDL_APP_CONTINUE;
        }
        if (key == SDLK_EQUALS || key == SDLK_PLUS || key == SDLK_KP_PLUS ||
            key == SDLK_MINUS || key == SDLK_KP_MINUS || key == SDLK_0 || key == SDLK_KP_0) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app->window, &ww, &wh);
            const int step = (key == SDLK_MINUS || key == SDLK_KP_MINUS) ? -1 : ((key == SDLK_0 || key == SDLK_KP_0) ? 0 : 1);
            HandleZoomKey(g, step, ww, wh);
            return SDL_APP_CONTINUE;
        }
        if (SDLK_1 <= key && key <= SDLK_9) {
            const int number = static_cast<int>(key - SDLK_1) + 1;
            if (event->key.mod & SDL_KMOD_CTRL) HandleSaveGroupKey(g, number);
            else HandleNumberKey(g, number);
            return SDL_APP_CONTINUE;
        }
    }
    if (event->type == SDL_EVENT_KEY_UP && event->key.key == SDLK_DELETE) {
        HandleDeleteKey(g);
        return SDL_APP_CONTINUE;
    }
    if (event->type == SDL_EVENT_KEY_UP && event->key.key == SDLK_BACKSLASH) {
        g.debugMode = !g.debugMode;
        return SDL_APP_CONTINUE;
    }
    switch (event->type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event->button.button == SDL_BUTTON_LEFT) {
                if (!SDL_GetWindowMouseGrab(app->window)) {
                    SDL_SetWindowMouseGrab(app->window, true);
                }
                int windowW = 0, windowH = 0;
                SDL_GetWindowSize(app->window, &windowW, &windowH);
                const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
                if (HandleHudClick(g, windowW, windowH, event->button.x, event->button.y, shift)) {
                }
                else if (g.placement.active) {
                    UpdatePlacement(g, event->button.x, event->button.y);
                    ConfirmPlacement(g);
                }
                else if (g.attackMoveArmed) {
                    ConfirmAttackMove(g, g.camera.ToWorldX(event->button.x), g.camera.ToWorldY(event->button.y));
                }
                else if (event->button.clicks >= 2 &&
                    SelectSameTypeOnScreen(g, event->button.x, event->button.y, windowW, windowH, shift) > 0) {
                }
                else {
                    BeginSelection(g, event->button.x, event->button.y, shift);
                }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button == SDL_BUTTON_LEFT) {
                EndSelection(g);
                EndMinimapDrag(g);
                EndHudSliderDrag(g);
            } else if (event->button.button == SDL_BUTTON_RIGHT) {
                if (g.placement.active) {
                    CancelPlacement(g);
                }
                else if (g.attackMoveArmed) {
                    CancelAttackMoveMode(g);
                }
                else {
                    int windowW = 0, windowH = 0;
                    SDL_GetWindowSize(app->window, &windowW, &windowH);
                    if (!HandleHudRightClick(g, windowW, windowH, event->button.x, event->button.y)) {
                        IssueSmartOrder(g, g.camera.ToWorldX(event->button.x), g.camera.ToWorldY(event->button.y));
                    }
                }
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            int windowW = 0, windowH = 0;
            SDL_GetWindowSize(app->window, &windowW, &windowH);
            float wy = event->wheel.y;
            if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
            HandleZoomWheel(g, wy, event->wheel.mouse_x, event->wheel.mouse_y, windowW, windowH);
            break;
        }
        default: break;
    }
    return SDL_APP_CONTINUE;
}
SDL_AppResult SDL_AppIterate(void* appstate) {
    App* app = static_cast<App*>(appstate);
    if (!app) return SDL_APP_FAILURE;
    int windowW = 0, windowH = 0;
    SDL_GetWindowSize(app->window, &windowW, &windowH);
    if (app->screen == AppScreen::MapMenu) {
        DrawMenu(app->renderer, app->menu, windowW, windowH);
        return SDL_APP_CONTINUE;
    }
    const Uint64 now = SDL_GetTicks();
    const float frameDt = static_cast<float>(now - app->lastTicks) / 1000.0f;
    app->lastTicks = now;
    Input input;
    input.keys = SDL_GetKeyboardState(nullptr);
    SDL_GetMouseState(&input.mouseX, &input.mouseY);
    const bool isMouseGrabbed = SDL_GetWindowMouseGrab(app->window);
    const bool hasMouseFocus = (SDL_GetWindowFlags(app->window) & SDL_WINDOW_MOUSE_FOCUS) != 0;
    input.mouseInWindow = isMouseGrabbed && hasMouseFocus &&
        input.mouseX >= 0.0f && input.mouseY >= 0.0f &&
        input.mouseX < static_cast<float>(windowW) &&
        input.mouseY < static_cast<float>(windowH);
    UpdateGameFrame(app->game, input, frameDt, windowW, windowH);
    RenderGame(app->renderer, app->game, windowW, windowH);
    return SDL_APP_CONTINUE;
}
void SDL_AppQuit(void* appstate, SDL_AppResult result) {
    (void)result;
    App* app = static_cast<App*>(appstate);
    if (app) {
        if (app->renderer) SDL_DestroyRenderer(app->renderer);
        if (app->window) SDL_DestroyWindow(app->window);
        delete app;
    }
}
