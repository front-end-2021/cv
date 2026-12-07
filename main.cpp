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
    std::string randomNotice;   // chỉ có khi chơi map ngẫu nhiên: báo seed để biết đường tạo lại đúng map đó
    if (selected.path == kRandomMapPath) {
        MapGenParams params;
        params.seed = std::random_device{}() ^ static_cast<std::uint32_t>(SDL_GetTicks());
        if (!GenerateRandomMap(params, app.game.map)) {
            menu.message = "Khong tao duoc map ngau nhien.";
            return false;
        }
        randomNotice = "Random map, seed " + std::to_string(params.seed);
        SDL_Log("%s (%d x %d)", randomNotice.c_str(), params.rows, params.cols);
    }
    else if (!LoadTileMap(selected.path, app.game.map)) {
        menu.message = "Map khong hop le: " + selected.name;
        return false;
    }
    InitializeWorld(app.game);
    if (!randomNotice.empty()) app.game.Notify(randomNotice);   // sau InitializeWorld vì nó xoá thông báo cũ
    app.lastTicks = SDL_GetTicks();
    app.screen = AppScreen::Game;
    SDL_SetWindowMouseGrab(app.window, true); // Khóa chuột vào cửa sổ khi bắt đầu chơi
    return true;
}

// Nạp bảng loại đơn vị từ Data/units.txt; thiếu hoặc lỗi thì dùng bảng dự phòng và báo trên menu.
static void LoadUnitTypes(App& app) {
    const std::filesystem::path path = std::filesystem::path(Utils::AssetPath("Data")) / "units.txt";
    std::string error;
    if (app.game.unitTypes.LoadFromFile(path.string(), &error)) return;

    SDL_Log("Khong doc duoc %s (%s) -> dung bang chi so mac dinh.", path.string().c_str(), error.c_str());
    app.game.unitTypes.LoadBuiltInDefaults();
    if (app.menu.message.empty()) app.menu.message = "Data/units.txt loi: " + error + " (dung chi so mac dinh)";
}

// Nạp bảng loại công trình từ Data/buildings.txt; thiếu hoặc lỗi (kể cả nhắc tới loại đơn vị không có) thì dùng bảng dự phòng. Phải gọi SAU LoadUnitTypes vì cần đối chiếu tên loại đơn vị.
static void LoadBuildingTypes(App& app) {
    const std::filesystem::path path = std::filesystem::path(Utils::AssetPath("Data")) / "buildings.txt";
    std::string error;
    if (app.game.buildingTypes.LoadFromFile(path.string(), &error) &&
        app.game.buildingTypes.Validate(app.game.unitTypes, &error)) return;

    SDL_Log("Khong doc duoc %s (%s) -> dung bang cong trinh mac dinh.", path.string().c_str(), error.c_str());
    app.game.buildingTypes.LoadBuiltInDefaults();
    if (app.menu.message.empty()) app.menu.message = "Data/buildings.txt loi: " + error + " (dung chi so mac dinh)";
}

SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    SDL_SetAppMetadata("Mini RTS", "0.4", "com.example.minirts");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    App* app = new App();
    *appstate = app;
    app->game.fog.enabled = true; // sương mù chiến trường bật khi chơi thật (game/Fog.h); mặc định của GameState là tắt nên test không bị ảnh hưởng
    app->game.camera.topInset = kHudHeaderHeight; // header che đỉnh cửa sổ: InitializeWorld đặt camera sao cho hàng ô đầu tiên nằm ngay dưới nó

    int windowW = 1280, windowH = 720;
    if (!SDL_CreateWindowAndRenderer("Mini RTS - Tilemap & Free Camera",
        windowW, windowH, SDL_WINDOW_RESIZABLE,
        &app->window, &app->renderer)) {
        SDL_Log("Create window/renderer failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_SetRenderDrawBlendMode(app->renderer, SDL_BLENDMODE_BLEND); // Bật Blend Mode để vẽ khung quét chuột trong suốt

    SDL_SetRenderVSync(app->renderer, 1);
    app->lastTicks = SDL_GetTicks();

    RefreshMapList(app->menu);
    LoadUnitTypes(*app);
    LoadBuildingTypes(*app);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) {
    App* app = static_cast<App*>(appstate);
    if (event->type == SDL_EVENT_QUIT) return SDL_APP_SUCCESS;
    if (!app) return SDL_APP_CONTINUE;

    if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) {
        if (app->screen == AppScreen::Game) {
            if (app->game.settingsOpen) { // Esc đóng bảng cài đặt trước (bảng thống kê chỉ là thông tin, đóng bằng nút Stats)
                app->game.settingsOpen = false;
                return SDL_APP_CONTINUE;
            }
            if (app->game.placement.active) { // Esc thoát chế độ đặt nhà trước đã
                CancelPlacement(app->game);
                return SDL_APP_CONTINUE;
            }
            if (app->game.attackMoveArmed) { // rồi tới chế độ chờ chọn điểm Attack-move
                CancelAttackMoveMode(app->game);
                return SDL_APP_CONTINUE;
            }
            if (SDL_GetWindowMouseGrab(app->window)) { // Nếu chuột đang bị khóa -> thả chuột ra ngoài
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
            int windowW = 0, windowH = 0;
            SDL_GetWindowSize(app->window, &windowW, &windowH);
            const int hit = MenuHitMapRow(app->menu, event->button.x, event->button.y, windowW, windowH);
            if (hit >= 0) app->menu.selectedMap = hit;
            if (MenuHitStartButton(event->button.x, event->button.y, windowW, windowH)) StartSelectedMap(*app);
        }
        return SDL_APP_CONTINUE;
    }

    GameState& g = app->game;
    if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_R) {
        InitializeWorld(g); // chơi lại map hiện tại
        return SDL_APP_CONTINUE;
    }
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
        // Kinh tế & xây dựng (xem game/Commands.h).
        const SDL_Keycode key = event->key.key;
        // Đang đặt nhà: n / e / b chọn loại công trình (Townhall / House / Barracks). Phải xét TRƯỚC B / D / A bên dưới:
        // lúc này B chọn Barracks chứ không thoát chế độ đặt nhà, còn A bị HandleAttackMoveKey bỏ qua (D / S bị HandleHoldKey / HandleStopKey bỏ qua). Thoát chế độ bằng Esc / chuột phải / Delete.
        // Mã phím của chữ cái trong SDL chính là mã ASCII chữ thường.
        if (g.placement.active && key >= 0x20 && key <= 0x7E && HandleBuildingHotkey(g, static_cast<char>(key))) return SDL_APP_CONTINUE;
        // Đang chọn công trình huấn luyện được: B / A / C huấn luyện lính đánh gần / lính bắn xa / thợ (xem HandleTrainHotkey). Phải xét TRƯỚC B (Build) và A (Attack-move) bên dưới:
        // không chọn công trình nào thì HandleTrainHotkey trả false và hai phím đó làm việc cũ. Ctrl + phím (vd Ctrl+C) không huấn luyện.
        if (!(event->key.mod & SDL_KMOD_CTRL) && key >= 0x20 && key <= 0x7E && HandleTrainHotkey(g, static_cast<char>(key))) return SDL_APP_CONTINUE;
        if (key == SDLK_B) { HandleBuildKey(g); return SDL_APP_CONTINUE; }
        if (key == SDLK_DELETE || key == SDLK_BACKSPACE) { HandleCancelKey(g); return SDL_APP_CONTINUE; }
        // Lệnh cho lính (xem game/Commands.h): S = Stop, D = Hold position (kHoldHotkey), A = Attack-move (rồi bấm chuột trái chọn điểm).
        if (key == SDLK_S) { HandleStopKey(g); return SDL_APP_CONTINUE; }
        if (key == static_cast<SDL_Keycode>(kHoldHotkey)) { HandleHoldKey(g); return SDL_APP_CONTINUE; }
        if (key == SDLK_A) { HandleAttackMoveKey(g); return SDL_APP_CONTINUE; }
        // H (kHomeHotkey): đưa camera về nhà chính. Chỉ dời camera nên dùng được cả khi đang đặt nhà / Attack-move (HandleBuildingHotkey ở trên không giữ phím này).
        if (key == static_cast<SDL_Keycode>(kHomeHotkey)) {
            int windowW = 0, windowH = 0;
            SDL_GetWindowSize(app->window, &windowW, &windowH);
            HandleHomeKey(g, windowW, windowH);
            return SDL_APP_CONTINUE;
        }
        // Tab: đưa camera tới chỗ phe ta bị đánh gần nhất (xem game/Alerts.h).
        if (key == SDLK_TAB) {
            int windowW = 0, windowH = 0;
            SDL_GetWindowSize(app->window, &windowW, &windowH);
            FocusCameraOnLastAlert(g, windowW, windowH);
            return SDL_APP_CONTINUE;
        }
        // F (chỉ khi đang bật debug bằng \): bật / tắt sương mù để xem cả bản đồ.
        if (key == SDLK_F && g.debugMode) {
            SetFogEnabled(g, !g.fog.enabled);
            g.Notify(g.fog.enabled ? "Fog of war: on" : "Fog of war: off");
            return SDL_APP_CONTINUE;
        }
        if (key >= SDLK_1 && key <= SDLK_9) {
            const int number = static_cast<int>(key - SDLK_1) + 1;
            // Ctrl+số: lưu nhóm điều khiển (lính, hoặc công trình nếu không chọn lính nào). Số một mình: gọi nhóm (xem HandleNumberKey; huấn luyện dùng B / A / C ở trên); đang đặt nhà thì bị bỏ qua (chọn loại nhà bằng n / e / b).
            // Sau khi gọi nhóm, giữ Space để camera nhảy tới thành viên đầu nhóm (UpdateGameFrame).
            if (event->key.mod & SDL_KMOD_CTRL) HandleSaveGroupKey(g, number);
            else HandleNumberKey(g, number);
            return SDL_APP_CONTINUE;
        }
    }
    if (event->type == SDL_EVENT_KEY_UP && event->key.key == SDLK_BACKSLASH) {
        g.debugMode = !g.debugMode;
        return SDL_APP_CONTINUE;
    }
    switch (event->type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event->button.button == SDL_BUTTON_LEFT) {
                if (!SDL_GetWindowMouseGrab(app->window)) {
                    SDL_SetWindowMouseGrab(app->window, true); // Khóa chuột trở lại khi người chơi bấm vào cửa sổ game
                }
                int windowW = 0, windowH = 0;
                SDL_GetWindowSize(app->window, &windowW, &windowH);
                const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
                if (HandleHudClick(g, windowW, windowH, event->button.x, event->button.y, shift)) {
                    // HUD nhận cú bấm (nút lệnh, ô lính, nhóm, minimap hoặc nền bảng): không đặt nhà / Attack-move / kéo chọn.
                }
                else if (g.placement.active) {
                    UpdatePlacement(g, event->button.x, event->button.y);
                    ConfirmPlacement(g); // đặt móng tại bóng mờ (không bắt đầu kéo chọn quân)
                }
                else if (g.attackMoveArmed) {
                    // Attack-move tới điểm vừa bấm (không bắt đầu kéo chọn quân, nếu không sẽ bỏ chọn mất lính).
                    ConfirmAttackMove(g, event->button.x + g.camera.x, event->button.y + g.camera.y);
                }
                else if (event->button.clicks >= 2 &&
                    SelectSameTypeOnScreen(g, event->button.x, event->button.y, windowW, windowH, shift) > 0) {
                    // Bấm đúp lên lính / công trình phe ta: đã chọn mọi thứ cùng loại đang hiện trên màn hình. Không bắt đầu kéo chọn,
                    // nếu không khung kéo sẽ tính lại vùng chọn chỉ còn thứ dưới con trỏ. Bấm đúp lên chỗ trống thì rơi xuống nhánh dưới như bấm thường.
                }
                else {
                    // Giữ Shift: cộng thêm vào vùng chọn (bấm lên thứ đã chọn thì bỏ chọn thứ đó) thay vì thay thế.
                    BeginSelection(g, event->button.x, event->button.y, shift);
                }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button == SDL_BUTTON_LEFT) {
                EndSelection(g);
                EndMinimapDrag(g);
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
                    // Chuột phải trên HUD không ra lệnh cho thế giới nằm dưới bảng (riêng minimap: ra lệnh tới điểm tương ứng, xem HandleHudRightClick).
                    if (!HandleHudRightClick(g, windowW, windowH, event->button.x, event->button.y)) {
                        // Tấn công / đào / xây / nộp hàng / đi / đặt điểm tập kết tùy thứ nằm dưới con trỏ (xem IssueSmartOrder).
                        IssueSmartOrder(g, event->button.x + g.camera.x, event->button.y + g.camera.y);
                    }
                }
            }
            break;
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

    Input input; // Gom input của khung hình này.
    input.keys = SDL_GetKeyboardState(nullptr);
    SDL_GetMouseState(&input.mouseX, &input.mouseY);

    // Chỉ cuộn bằng mép khi chuột đang ở trong vùng nội dung của cửa sổ.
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
