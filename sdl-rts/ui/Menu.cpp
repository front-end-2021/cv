#include "ui/Menu.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include "Color.h"
#include "Utils.h"
#include "entity/TeamColors.h"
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
        SetDrawColor(r, active ? colors::menu::kOptionActive : colors::menu::kOption);
        SDL_RenderFillRect(r, &rc);
        SetDrawColor(r, active ? colors::menu::kOptionFrameActive : colors::menu::kOptionFrame);
        SDL_RenderRect(r, &rc);
        SetDrawColor(r, colors::menu::kText);
        const float textW = static_cast<float>(std::strlen(label)) * 8.0f;
        SDL_RenderDebugText(r, rc.x + std::max(4.0f, (rc.w - textW) * 0.5f), rc.y + (rc.h - 8.0f) * 0.5f, label);
    }
    void DrawSettingsPanel(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH) {
        const SDL_FRect screen{ 0.0f, 0.0f, static_cast<float>(windowW), static_cast<float>(windowH) };
        SetDrawColor(r, colors::menu::kOverlay);
        SDL_RenderFillRect(r, &screen);
        const SDL_FRect panel = GetSettingsPanelRect(windowW, windowH);
        SetDrawColor(r, colors::menu::kPanel);
        SDL_RenderFillRect(r, &panel);
        SetDrawColor(r, colors::menu::kPanelFrame);
        SDL_RenderRect(r, &panel);
        SetDrawColor(r, colors::menu::kTitle);
        SDL_RenderDebugText(r, panel.x + 20.0f, panel.y + 22.0f, "GAME SETTINGS (random map)");
        SetDrawColor(r, colors::menu::kSubtitle);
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
    SetDrawColor(r, colors::menu::kBackground);
    SDL_RenderClear(r);
    SetDrawColor(r, colors::menu::kTitleBar);
    SDL_FRect panel{ (windowW - 760.0f) * 0.5f, 35.0f, 760.0f,
        static_cast<float>(windowH) - 70.0f };
    if (panel.x < 10.0f) panel.x = 10.0f;
    panel.w = std::min(760.0f, static_cast<float>(windowW) - 20.0f);
    SDL_RenderFillRect(r, &panel);
    SetDrawColor(r, colors::menu::kTitle);
    SDL_RenderDebugText(r, panel.x + 28.0f, 65.0f, "MINI RTS - SELECT MAP");
    SetDrawColor(r, colors::menu::kSubtitle);
    SDL_RenderDebugText(r, panel.x + 28.0f, 105.0f, "Choose a map in the Maps folder:");
    const int maxVisible = MenuVisibleRows(windowH);
    const int endIndex = std::min(static_cast<int>(menu.maps.size()), menu.mapScroll + maxVisible);
    for (int i = menu.mapScroll; i < endIndex; ++i) {
        const int visibleRow = i - menu.mapScroll;
        SDL_FRect row = GetMapRowRect(visibleRow, windowW);
        const bool selected = i == menu.selectedMap;
        SetDrawColor(r, selected ? colors::menu::kRowSelected : colors::menu::kRow);
        SDL_RenderFillRect(r, &row);
        SetDrawColor(r, selected ? colors::menu::kRowFrameSelected : colors::menu::kRowFrame);
        SDL_RenderRect(r, &row);
        SetDrawColor(r, colors::menu::kText);
        const MapEntry& entry = menu.maps[static_cast<size_t>(i)];
        const std::string label = (selected ? ">  " : "   ") + (entry.path == kRandomMapPath ? RandomMapLabel(menu) : entry.name);
        SDL_RenderDebugText(r, row.x + 16.0f, row.y + 15.0f, label.c_str());
    }
    if (!menu.message.empty()) {
        SetDrawColor(r, colors::menu::kWarning);
        SDL_RenderDebugText(r, panel.x + 28.0f, 135.0f, menu.message.c_str());
    }
    SDL_FRect start = GetStartButtonRect(windowW, windowH);
    const bool canStart = menu.selectedMap >= 0 && menu.selectedMap < static_cast<int>(menu.maps.size());
    SetDrawColor(r, canStart ? colors::menu::kStart : colors::menu::kStartDisabled);
    SDL_RenderFillRect(r, &start);
    SetDrawColor(r, colors::menu::kStartFrame);
    SDL_RenderRect(r, &start);
    SetDrawColor(r, colors::menu::kButtonText);
    SDL_RenderDebugText(r, start.x + (start.w - 12.0f * 8.0f) * 0.5f, start.y + 22.0f, "NEXT: ARMY >");
    const SDL_FRect settings = GetSettingsButtonRect(windowW, windowH);
    SetDrawColor(r, colors::menu::kSettings);
    SDL_RenderFillRect(r, &settings);
    SetDrawColor(r, colors::menu::kSettingsFrame);
    SDL_RenderRect(r, &settings);
    SetDrawColor(r, colors::menu::kButtonText);
    SDL_RenderDebugText(r, settings.x + (settings.w - 8.0f * 8.0f) * 0.5f, settings.y + 22.0f, "SETTINGS");
    SetDrawColor(r, colors::menu::kSubtitle);
    SDL_RenderDebugText(r, panel.x + 28.0f, static_cast<float>(windowH) - 48.0f, "Click a map, then NEXT. SETTINGS = random map size/type. Add .txt maps to Maps.");
    if (menu.settingsOpen) DrawSettingsPanel(r, menu, windowW, windowH);
    SDL_RenderPresent(r);
}
namespace {
    constexpr int kNationCols = 4;
    constexpr float kNationTop = 125.0f;
    constexpr float kSectionHeader = 28.0f;
    SDL_FRect GetMenuPanelRect(int windowW, int windowH) {
        const float w = std::min(760.0f, static_cast<float>(windowW) - 20.0f);
        return { std::max(10.0f, (windowW - w) * 0.5f), 35.0f, w, static_cast<float>(windowH) - 70.0f };
    }
    // Ba phan xep doc: nuoc cua minh, dong minh, so phe dich.
    struct NationLayout { float pitch; float sectionTop[3]; };
    NationLayout GetNationLayout(int count, int windowW, int windowH) {
        const int rows = std::max(1, (count + kNationCols - 1) / kNationCols);
        const float avail = GetStartButtonRect(windowW, windowH).y - 32.0f - kNationTop;
        NationLayout l{};
        l.pitch = std::clamp((avail - 3.0f * kSectionHeader) / static_cast<float>(rows * 2 + 1), 14.0f, 56.0f);
        const float section = kSectionHeader + static_cast<float>(rows) * l.pitch;
        const float spare = std::clamp((avail - 2.0f * section - kSectionHeader - l.pitch) * 0.5f, 0.0f, 24.0f);
        for (int i = 0; i < 3; ++i) l.sectionTop[i] = kNationTop + static_cast<float>(i) * (section + spare);
        return l;
    }
    SDL_FRect GetNationCell(int section, int index, int count, int windowW, int windowH) {
        const SDL_FRect panel = GetMenuPanelRect(windowW, windowH);
        const NationLayout l = GetNationLayout(count, windowW, windowH);
        const float w = (panel.w - 56.0f - kOptGap * (kNationCols - 1)) / kNationCols;
        return { panel.x + 28.0f + static_cast<float>(index % kNationCols) * (w + kOptGap),
            l.sectionTop[section] + kSectionHeader + static_cast<float>(index / kNationCols) * l.pitch, w, l.pitch - std::min(kOptGap, l.pitch * 0.2f) };
    }
    int AllySlot(const MenuState& menu, int nation) {
        const auto it = std::find(menu.allies.begin(), menu.allies.end(), nation);
        return it == menu.allies.end() ? -1 : static_cast<int>(it - menu.allies.begin());
    }
    void DrawSwatch(SDL_Renderer* r, const SDL_FRect& cell, Color color) {
        const SDL_FRect swatch{ cell.x + 4.0f, cell.y + 4.0f, 8.0f, std::max(2.0f, cell.h - 8.0f) };
        SetDrawColor(r, color);
        SDL_RenderFillRect(r, &swatch);
    }
}
void SetMenuNations(MenuState& menu, std::vector<NationEntry> nations) {
    menu.nations = std::move(nations);
    menu.playerNation = 0;
    menu.allies.clear();
    menu.nationNotice.clear();
}
bool MenuSelectNation(MenuState& menu, int index) {
    if (index < 0 || index >= static_cast<int>(menu.nations.size())) return false;
    menu.playerNation = index;
    menu.allies.erase(std::remove(menu.allies.begin(), menu.allies.end(), index), menu.allies.end());
    menu.nationNotice.clear();
    return true;
}
bool MenuToggleAlly(MenuState& menu, int index) {
    if (index < 0 || index >= static_cast<int>(menu.nations.size())) return false;
    menu.nationNotice.clear();
    const int slot = AllySlot(menu, index);
    if (slot >= 0) { menu.allies.erase(menu.allies.begin() + slot); return true; }
    if (index == menu.playerNation) { menu.nationNotice = "That is your own nation."; return false; }
    if (static_cast<int>(menu.allies.size()) >= kMaxAllies) {
        menu.nationNotice = "You can have at most " + std::to_string(kMaxAllies) + " allies.";
        return false;
    }
    menu.allies.push_back(index);
    return true;
}
bool MenuSetEnemyCount(MenuState& menu, int count) {
    if (count < 1 || count > kMaxEnemies) return false;
    menu.enemyCount = count;
    menu.nationNotice.clear();
    return true;
}
SDL_FRect MenuEnemyCountRect(const MenuState& menu, int count, int windowW, int windowH) {
    return GetNationCell(2, count - 1, static_cast<int>(menu.nations.size()), windowW, windowH);
}
SDL_FRect MenuNationRect(const MenuState& menu, int index, int windowW, int windowH) {
    return GetNationCell(0, index, static_cast<int>(menu.nations.size()), windowW, windowH);
}
SDL_FRect MenuAllyRect(const MenuState& menu, int index, int windowW, int windowH) {
    return GetNationCell(1, index, static_cast<int>(menu.nations.size()), windowW, windowH);
}
SDL_FRect MenuNationStartRect(int windowW, int windowH) { return GetStartButtonRect(windowW, windowH); }
SDL_FRect MenuNationBackRect(int windowW, int windowH) { return GetSettingsButtonRect(windowW, windowH); }
NationClick MenuHandleNationClick(MenuState& menu, float mx, float my, int windowW, int windowH) {
    if (Hit(MenuNationStartRect(windowW, windowH), mx, my)) return NationClick::Start;
    if (Hit(MenuNationBackRect(windowW, windowH), mx, my)) return NationClick::Back;
    for (int i = 0; i < static_cast<int>(menu.nations.size()); ++i) {
        if (Hit(MenuNationRect(menu, i, windowW, windowH), mx, my)) { MenuSelectNation(menu, i); break; }
        if (Hit(MenuAllyRect(menu, i, windowW, windowH), mx, my)) { MenuToggleAlly(menu, i); break; }
    }
    for (int n = 1; n <= kMaxEnemies; ++n) if (Hit(MenuEnemyCountRect(menu, n, windowW, windowH), mx, my)) MenuSetEnemyCount(menu, n);
    return NationClick::None;
}
void DrawNationMenu(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH) {
    SetDrawColor(r, colors::menu::kBackground);
    SDL_RenderClear(r);
    const SDL_FRect panel = GetMenuPanelRect(windowW, windowH);
    SetDrawColor(r, colors::menu::kTitleBar);
    SDL_RenderFillRect(r, &panel);
    const float left = panel.x + 28.0f;
    SetDrawColor(r, colors::menu::kTitle);
    SDL_RenderDebugText(r, left, 60.0f, "MINI RTS - CHOOSE YOUR ARMY");
    if (menu.selectedMap >= 0 && menu.selectedMap < static_cast<int>(menu.maps.size())) {
        const MapEntry& entry = menu.maps[static_cast<size_t>(menu.selectedMap)];
        SetDrawColor(r, colors::menu::kSubtitle);
        SDL_RenderDebugText(r, left, 85.0f, (entry.path == kRandomMapPath ? RandomMapLabel(menu) : "Map: " + entry.name).c_str());
    }
    // Diem manh cua nuoc dang tro chuot, khong tro vao nuoc nao thi cua nuoc dang chon.
    float mx = 0.0f, my = 0.0f;
    SDL_GetMouseState(&mx, &my);
    int shown = menu.playerNation;
    for (int i = 0; i < static_cast<int>(menu.nations.size()); ++i) {
        if (Hit(MenuNationRect(menu, i, windowW, windowH), mx, my) || Hit(MenuAllyRect(menu, i, windowW, windowH), mx, my)) shown = i;
    }
    if (shown >= 0 && shown < static_cast<int>(menu.nations.size())) {
        const NationEntry& nation = menu.nations[static_cast<size_t>(shown)];
        SetDrawColor(r, colors::menu::kWarning);
        SDL_RenderDebugText(r, left, 108.0f, (nation.title + ": " + (nation.bonus.empty() ? "no bonus" : nation.bonus)).c_str());
    }
    const NationLayout layout = GetNationLayout(static_cast<int>(menu.nations.size()), windowW, windowH);
    SetDrawColor(r, colors::menu::kTitle);
    SDL_RenderDebugText(r, left, layout.sectionTop[0] + 8.0f, "YOUR NATION (keys 1-8)");
    const std::string header = "ALLIES " + std::to_string(menu.allies.size()) + "/" + std::to_string(kMaxAllies) + " (Shift + 1-8, click again to remove)";
    SDL_RenderDebugText(r, left, layout.sectionTop[1] + 8.0f, header.c_str());
    const std::string versus = "ENEMIES (key E) - your side " + std::to_string(menu.allies.size() + 1) + " vs " + std::to_string(menu.enemyCount);
    SDL_RenderDebugText(r, left, layout.sectionTop[2] + 8.0f, versus.c_str());
    for (int n = 1; n <= kMaxEnemies; ++n) {
        DrawOption(r, MenuEnemyCountRect(menu, n, windowW, windowH), (std::to_string(n) + (n == 1 ? " enemy" : " enemies")).c_str(), n == menu.enemyCount);
    }
    for (int i = 0; i < static_cast<int>(menu.nations.size()); ++i) {
        const std::string& title = menu.nations[static_cast<size_t>(i)].title;
        const bool mine = i == menu.playerNation;
        const SDL_FRect nation = MenuNationRect(menu, i, windowW, windowH);
        DrawOption(r, nation, title.c_str(), mine);
        if (mine) DrawSwatch(r, nation, colors::unit::kPlayerBody);
        const SDL_FRect ally = MenuAllyRect(menu, i, windowW, windowH);
        const int slot = AllySlot(menu, i);
        if (mine) {
            SetDrawColor(r, colors::menu::kStartDisabled);
            SDL_RenderFillRect(r, &ally);
            SetDrawColor(r, colors::menu::kRowFrame);
            SDL_RenderDebugText(r, ally.x + std::max(4.0f, (ally.w - 24.0f) * 0.5f), ally.y + (ally.h - 8.0f) * 0.5f, "You");
            continue;
        }
        DrawOption(r, ally, title.c_str(), slot >= 0);
        if (slot >= 0) DrawSwatch(r, ally, AllyColor(slot));
    }
    const SDL_FRect start = MenuNationStartRect(windowW, windowH);
    if (!menu.nationNotice.empty()) {
        SetDrawColor(r, colors::menu::kWarning);
        SDL_RenderDebugText(r, left, start.y - 24.0f, menu.nationNotice.c_str());
    }
    DrawOption(r, start, "START GAME", true);
    DrawOption(r, MenuNationBackRect(windowW, windowH), "< BACK", false);
    SetDrawColor(r, colors::menu::kSubtitle);
    SDL_RenderDebugText(r, left, static_cast<float>(windowH) - 48.0f, "Enter: start    Esc: back to maps    Allies build and fight on their own.");
    SDL_RenderPresent(r);
}
