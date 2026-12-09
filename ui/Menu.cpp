#include "ui/Menu.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include "Utils.h"
namespace {
    SDL_FRect GetMapRowRect(int index, int windowW) {
        const float width = std::min(620.0f, static_cast<float>(windowW) - 60.0f);
        const float x = (windowW - width) * 0.5f;
        return { x, 170.0f + index * 52.0f, width, 42.0f };
    }
    SDL_FRect GetStartButtonRect(int windowW, int windowH) {
        const float width = 220.0f;
        return { (windowW - width) * 0.5f, static_cast<float>(windowH) - 105.0f, width, 54.0f };
    }
    SDL_FRect GetSettingsButtonRect(int windowW, int windowH) {
        const SDL_FRect start = GetStartButtonRect(windowW, windowH);
        const float width = 160.0f;
        return { std::max(10.0f, start.x - 16.0f - width), start.y, width, start.h };
    }
    constexpr float kSetPanelW = 560.0f;
    constexpr float kSetPanelH = 250.0f;
    constexpr float kOptH = 36.0f;
    constexpr float kOptGap = 8.0f;
    SDL_FRect GetSettingsPanelRect(int windowW, int windowH) {
        const float w = std::min(kSetPanelW, static_cast<float>(windowW) - 20.0f);
        return { (windowW - w) * 0.5f, std::max(10.0f, (windowH - kSetPanelH) * 0.5f), w, kSetPanelH };
    }
    float OptionLeft(const SDL_FRect& panel) { return panel.x + 120.0f; }
    float OptionAreaW(const SDL_FRect& panel) { return std::max(0.0f, panel.x + panel.w - 20.0f - OptionLeft(panel)); }
    SDL_FRect GetSizeOptionRect(int index, const SDL_FRect& panel) {
        const float w = (OptionAreaW(panel) - kOptGap * (kMapSizeCount - 1)) / kMapSizeCount;
        return { OptionLeft(panel) + index * (w + kOptGap), panel.y + 60.0f, w, kOptH };
    }
    SDL_FRect GetThemeOptionRect(int index, const SDL_FRect& panel) {
        const float w = (OptionAreaW(panel) - kOptGap * (kMapThemeCount - 1)) / kMapThemeCount;
        return { OptionLeft(panel) + index * (w + kOptGap), panel.y + 120.0f, w, kOptH };
    }
    SDL_FRect GetSettingsOkRect(const SDL_FRect& panel) {
        const float w = 120.0f;
        return { panel.x + (panel.w - w) * 0.5f, panel.y + panel.h - 56.0f, w, 40.0f };
    }
    bool Hit(const SDL_FRect& rc, float mx, float my) {
        const SDL_FPoint p{ mx, my };
        return SDL_PointInRectFloat(&p, &rc);
    }
    void SelectRandomEntry(MenuState& menu) {
        for (size_t i = 0; i < menu.maps.size(); ++i) {
            if (menu.maps[i].path == kRandomMapPath) { menu.selectedMap = static_cast<int>(i); return; }
        }
    }
    void DrawOption(SDL_Renderer* r, const SDL_FRect& rc, const char* label, bool active) {
        SDL_SetRenderDrawColor(r, active ? 55 : 45, active ? 120 : 58, active ? 75 : 70, 255);
        SDL_RenderFillRect(r, &rc);
        SDL_SetRenderDrawColor(r, active ? 160 : 95, active ? 235 : 115, active ? 170 : 130, 255);
        SDL_RenderRect(r, &rc);
        SDL_SetRenderDrawColor(r, 240, 240, 240, 255);
        const float textW = static_cast<float>(std::strlen(label)) * 8.0f;
        SDL_RenderDebugText(r, rc.x + std::max(4.0f, (rc.w - textW) * 0.5f), rc.y + (rc.h - 8.0f) * 0.5f, label);
    }
    void DrawSettingsPanel(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH) {
        const SDL_FRect screen{ 0.0f, 0.0f, static_cast<float>(windowW), static_cast<float>(windowH) };
        SDL_SetRenderDrawColor(r, 0, 0, 0, 150);
        SDL_RenderFillRect(r, &screen);
        const SDL_FRect panel = GetSettingsPanelRect(windowW, windowH);
        SDL_SetRenderDrawColor(r, 30, 42, 52, 255);
        SDL_RenderFillRect(r, &panel);
        SDL_SetRenderDrawColor(r, 120, 170, 140, 255);
        SDL_RenderRect(r, &panel);
        SDL_SetRenderDrawColor(r, 230, 235, 240, 255);
        SDL_RenderDebugText(r, panel.x + 20.0f, panel.y + 22.0f, "GAME SETTINGS (random map)");
        SDL_SetRenderDrawColor(r, 175, 190, 200, 255);
        SDL_RenderDebugText(r, panel.x + 20.0f, panel.y + 60.0f + (kOptH - 8.0f) * 0.5f, "Map size");
        SDL_RenderDebugText(r, panel.x + 20.0f, panel.y + 120.0f + (kOptH - 8.0f) * 0.5f, "Map type");
        for (int i = 0; i < kMapSizeCount; ++i) {
            DrawOption(r, GetSizeOptionRect(i, panel), MapSizeName(static_cast<MapSize>(i)), static_cast<int>(menu.mapSize) == i);
        }
        for (int i = 0; i < kMapThemeCount; ++i) {
            DrawOption(r, GetThemeOptionRect(i, panel), MapThemeName(static_cast<MapTheme>(i)), static_cast<int>(menu.mapTheme) == i);
        }
        DrawOption(r, GetSettingsOkRect(panel), "OK", true);
    }
}
SDL_FRect MenuSettingsButtonRect(int windowW, int windowH) { return GetSettingsButtonRect(windowW, windowH); }
SDL_FRect MenuSizeOptionRect(int index, int windowW, int windowH) { return GetSizeOptionRect(index, GetSettingsPanelRect(windowW, windowH)); }
SDL_FRect MenuThemeOptionRect(int index, int windowW, int windowH) { return GetThemeOptionRect(index, GetSettingsPanelRect(windowW, windowH)); }
SDL_FRect MenuSettingsOkRect(int windowW, int windowH) { return GetSettingsOkRect(GetSettingsPanelRect(windowW, windowH)); }
std::string RandomMapLabel(const MenuState& menu) {
    return std::string("Random map: ") + MapSizeName(menu.mapSize) + ", " + MapThemeName(menu.mapTheme);
}
bool MenuHitSettingsButton(float mx, float my, int windowW, int windowH) {
    return Hit(GetSettingsButtonRect(windowW, windowH), mx, my);
}
void MenuHandleSettingsClick(MenuState& menu, float mx, float my, int windowW, int windowH) {
    const SDL_FRect panel = GetSettingsPanelRect(windowW, windowH);
    for (int i = 0; i < kMapSizeCount; ++i) {
        if (Hit(GetSizeOptionRect(i, panel), mx, my)) { menu.mapSize = static_cast<MapSize>(i); SelectRandomEntry(menu); return; }
    }
    for (int i = 0; i < kMapThemeCount; ++i) {
        if (Hit(GetThemeOptionRect(i, panel), mx, my)) { menu.mapTheme = static_cast<MapTheme>(i); SelectRandomEntry(menu); return; }
    }
    if (Hit(GetSettingsOkRect(panel), mx, my) || !Hit(panel, mx, my)) menu.settingsOpen = false;
}
int MenuVisibleRows(int windowH) {
    return std::max(0, (windowH - 300) / 52);
}
void MenuSelectNext(MenuState& menu, int windowH) {
    if (menu.maps.empty()) return;
    menu.selectedMap = std::min(menu.selectedMap + 1, static_cast<int>(menu.maps.size()) - 1);
    const int visible = std::max(1, MenuVisibleRows(windowH));
    if (menu.selectedMap >= menu.mapScroll + visible) menu.mapScroll = menu.selectedMap - visible + 1;
}
void MenuSelectPrev(MenuState& menu) {
    if (menu.maps.empty()) return;
    menu.selectedMap = std::max(0, menu.selectedMap - 1);
    if (menu.selectedMap < menu.mapScroll) menu.mapScroll = menu.selectedMap;
}
int MenuHitMapRow(const MenuState& menu, float mx, float my, int windowW, int windowH) {
    const int visible = MenuVisibleRows(windowH);
    const SDL_FPoint point{ mx, my };
    for (int rowIndex = 0; rowIndex < visible; ++rowIndex) {
        const int mapIndex = menu.mapScroll + rowIndex;
        if (mapIndex >= static_cast<int>(menu.maps.size())) break;
        const SDL_FRect row = GetMapRowRect(rowIndex, windowW);
        if (SDL_PointInRectFloat(&point, &row)) return mapIndex;
    }
    return -1;
}
bool MenuHitStartButton(float mx, float my, int windowW, int windowH) {
    const SDL_FPoint point{ mx, my };
    const SDL_FRect start = GetStartButtonRect(windowW, windowH);
    return SDL_PointInRectFloat(&point, &start);
}
void RefreshMapList(MenuState& menu) {
    namespace fs = std::filesystem;
    menu.maps.clear();
    const MapEntry randomEntry{ "Random map (new every time)", kRandomMapPath };
    const fs::path mapsDir = Utils::AssetPath("Maps");
    std::error_code ec;
    fs::create_directories(mapsDir, ec);
    if (ec) {
        menu.maps.push_back(randomEntry);
        menu.selectedMap = 0;
        menu.mapScroll = 0;
        menu.message = "Khong the tao/ truy cap thu muc Maps.";
        return;
    }
    for (fs::directory_iterator it(mapsDir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || ec) continue;
        std::string extension = it->path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (extension == ".txt") {
            menu.maps.push_back({ it->path().stem().string(), it->path().string() });
        }
    }
    std::sort(menu.maps.begin(), menu.maps.end(), [](const MapEntry& a, const MapEntry& b) {
        return a.name < b.name;
        });
    const bool hasMapFiles = !menu.maps.empty();
    menu.maps.push_back(randomEntry);
    menu.selectedMap = 0;
    menu.mapScroll = 0;
    if (!hasMapFiles) menu.message = "Khong tim thay map .txt trong thu muc Maps.";
    else menu.message.clear();
}
void DrawMenu(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH) {
    SDL_SetRenderDrawColor(r, 18, 25, 32, 255);
    SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, 35, 48, 58, 255);
    SDL_FRect panel{ (windowW - 760.0f) * 0.5f, 35.0f, 760.0f,
        static_cast<float>(windowH) - 70.0f };
    if (panel.x < 10.0f) panel.x = 10.0f;
    panel.w = std::min(760.0f, static_cast<float>(windowW) - 20.0f);
    SDL_RenderFillRect(r, &panel);
    SDL_SetRenderDrawColor(r, 230, 235, 240, 255);
    SDL_RenderDebugText(r, panel.x + 28.0f, 65.0f, "MINI RTS - SELECT MAP");
    SDL_SetRenderDrawColor(r, 175, 190, 200, 255);
    SDL_RenderDebugText(r, panel.x + 28.0f, 105.0f, "Choose a map in the Maps folder:");
    const int maxVisible = MenuVisibleRows(windowH);
    const int endIndex = std::min(static_cast<int>(menu.maps.size()), menu.mapScroll + maxVisible);
    for (int i = menu.mapScroll; i < endIndex; ++i) {
        const int visibleRow = i - menu.mapScroll;
        SDL_FRect row = GetMapRowRect(visibleRow, windowW);
        const bool selected = i == menu.selectedMap;
        SDL_SetRenderDrawColor(r, selected ? 65 : 48, selected ? 105 : 62,
            selected ? 75 : 78, 255);
        SDL_RenderFillRect(r, &row);
        SDL_SetRenderDrawColor(r, selected ? 150 : 95, selected ? 230 : 115,
            selected ? 165 : 130, 255);
        SDL_RenderRect(r, &row);
        SDL_SetRenderDrawColor(r, 240, 240, 240, 255);
        const MapEntry& entry = menu.maps[static_cast<size_t>(i)];
        const std::string label = (selected ? ">  " : "   ") + (entry.path == kRandomMapPath ? RandomMapLabel(menu) : entry.name);
        SDL_RenderDebugText(r, row.x + 16.0f, row.y + 15.0f, label.c_str());
    }
    if (!menu.message.empty()) {
        SDL_SetRenderDrawColor(r, 255, 190, 100, 255);
        SDL_RenderDebugText(r, panel.x + 28.0f, 135.0f, menu.message.c_str());
    }
    SDL_FRect start = GetStartButtonRect(windowW, windowH);
    const bool canStart = menu.selectedMap >= 0 && menu.selectedMap < static_cast<int>(menu.maps.size());
    SDL_SetRenderDrawColor(r, canStart ? 45 : 65, canStart ? 135 : 65,
        canStart ? 75 : 65, 255);
    SDL_RenderFillRect(r, &start);
    SDL_SetRenderDrawColor(r, 180, 230, 190, 255);
    SDL_RenderRect(r, &start);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_RenderDebugText(r, start.x + 78.0f, start.y + 22.0f, "START GAME");
    const SDL_FRect settings = GetSettingsButtonRect(windowW, windowH);
    SDL_SetRenderDrawColor(r, 48, 62, 78, 255);
    SDL_RenderFillRect(r, &settings);
    SDL_SetRenderDrawColor(r, 150, 180, 200, 255);
    SDL_RenderRect(r, &settings);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_RenderDebugText(r, settings.x + (settings.w - 8.0f * 8.0f) * 0.5f, settings.y + 22.0f, "SETTINGS");
    SDL_SetRenderDrawColor(r, 175, 190, 200, 255);
    SDL_RenderDebugText(r, panel.x + 28.0f, static_cast<float>(windowH) - 48.0f, "Click a map, then START. SETTINGS = random map size/type. Add .txt maps to Maps.");
    if (menu.settingsOpen) DrawSettingsPanel(r, menu, windowW, windowH);
    SDL_RenderPresent(r);
}
