#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include "MapGen.h"
inline const char* const kRandomMapPath = "<random>";
struct MapEntry {
    std::string name;
    std::string path;
};
struct MenuState {
    std::vector<MapEntry> maps;
    int selectedMap = -1;
    int mapScroll = 0;
    std::string message;
    bool settingsOpen = false;
    MapSize mapSize = MapSize::Medium;
    MapTheme mapTheme = MapTheme::Forest;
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
