#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include "MapGen.h"
#include "entity/Team.h"
inline const char* const kRandomMapPath = "<random>";
struct MapEntry {
    std::string name;
    std::string path;
};
struct NationEntry {
    std::string name;
    std::string title;
    std::string bonus;
};
struct MenuState {
    std::vector<MapEntry> maps;
    int selectedMap = -1;
    int mapScroll = 0;
    std::string message;
    bool settingsOpen = false;
    MapSize mapSize = MapSize::Medium;
    MapTheme mapTheme = MapTheme::Forest;
    std::vector<NationEntry> nations;
    int playerNation = 0;
    std::vector<int> allies;
    int enemyCount = 1;
    std::string nationNotice;
};
void RefreshMapList(MenuState& menu);
void DrawMenu(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH);
int MenuVisibleRows(int windowH);
void MenuSelectNext(MenuState& menu, int windowH);
void MenuSelectPrev(MenuState& menu);
int MenuHitMapRow(const MenuState& menu, float mx, float my, int windowW, int windowH);
bool MenuHitStartButton(float mx, float my, int windowW, int windowH);
bool MenuHitSettingsButton(float mx, float my, int windowW, int windowH);
void MenuHandleSettingsClick(MenuState& menu, float mx, float my, int windowW, int windowH);
std::string RandomMapLabel(const MenuState& menu);
SDL_FRect MenuSettingsButtonRect(int windowW, int windowH);
SDL_FRect MenuSizeOptionRect(int index, int windowW, int windowH);
SDL_FRect MenuThemeOptionRect(int index, int windowW, int windowH);
SDL_FRect MenuSettingsOkRect(int windowW, int windowH);
// ----- Man hinh chon nuoc va dong minh -----
enum class NationClick { None, Start, Back };
void SetMenuNations(MenuState& menu, std::vector<NationEntry> nations);
// Chon nuoc cho nguoi choi; nuoc do dang la dong minh thi bi rut khoi danh sach dong minh.
bool MenuSelectNation(MenuState& menu, int index);
// Them / bot mot dong minh. Tu choi nuoc cua nguoi choi va dong minh thu 5.
bool MenuToggleAlly(MenuState& menu, int index);
NationClick MenuHandleNationClick(MenuState& menu, float mx, float my, int windowW, int windowH);
SDL_FRect MenuNationRect(const MenuState& menu, int index, int windowW, int windowH);
SDL_FRect MenuAllyRect(const MenuState& menu, int index, int windowW, int windowH);
// So phe dich, 1..kMaxEnemies.
bool MenuSetEnemyCount(MenuState& menu, int count);
SDL_FRect MenuEnemyCountRect(const MenuState& menu, int count, int windowW, int windowH);
SDL_FRect MenuNationStartRect(int windowW, int windowH);
SDL_FRect MenuNationBackRect(int windowW, int windowH);
void DrawNationMenu(SDL_Renderer* r, const MenuState& menu, int windowW, int windowH);
