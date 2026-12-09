#include <gtest/gtest.h>
#include <string>
#include "MapGen.h"
#include "ui/Menu.h"

namespace {
    constexpr int kW = 1280;
    constexpr int kH = 720;
    SDL_FPoint Mid(const SDL_FRect& r) { return { r.x + r.w * 0.5f, r.y + r.h * 0.5f }; }
    MenuState MakeMenu() {
        MenuState m;
        m.maps = { { "Map01", "Maps/Map01.txt" }, { "Map02", "Maps/Map02.txt" }, { "Random map", kRandomMapPath } };
        m.selectedMap = 0;
        return m;
    }
    void ClickAt(MenuState& m, const SDL_FRect& r, int w = kW, int h = kH) {
        const SDL_FPoint p = Mid(r);
        MenuHandleSettingsClick(m, p.x, p.y, w, h);
    }
}

TEST(MenuSettings, DefaultsAreMediumForest) {
    const MenuState m;
    EXPECT_FALSE(m.settingsOpen);
    EXPECT_EQ(m.mapSize, MapSize::Medium);
    EXPECT_EQ(m.mapTheme, MapTheme::Forest);
    EXPECT_EQ(RandomMapLabel(m), std::string("Random map: Medium, Forest"));
}

TEST(MenuSettings, SettingsButtonIsHitAndDoesNotOverlapStart) {
    const SDL_FRect s = MenuSettingsButtonRect(kW, kH);
    const SDL_FPoint p = Mid(s);
    EXPECT_TRUE(MenuHitSettingsButton(p.x, p.y, kW, kH));
    EXPECT_FALSE(MenuHitStartButton(p.x, p.y, kW, kH));
    EXPECT_FALSE(MenuHitSettingsButton(kW * 0.5f, p.y, kW, kH));
    EXPECT_TRUE(MenuHitStartButton(kW * 0.5f, p.y, kW, kH));
}

TEST(MenuSettings, EverySizeAndThemeOptionCanBeChosen) {
    for (int sz : { 800, 1280, 1920 }) {
        const int h = sz * 9 / 16;
        for (int i = 0; i < kMapSizeCount; ++i) {
            MenuState m = MakeMenu();
            m.settingsOpen = true;
            ClickAt(m, MenuSizeOptionRect(i, sz, h), sz, h);
            EXPECT_EQ(m.mapSize, static_cast<MapSize>(i)) << sz;
            EXPECT_TRUE(m.settingsOpen);
        }
        for (int i = 0; i < kMapThemeCount; ++i) {
            MenuState m = MakeMenu();
            m.settingsOpen = true;
            ClickAt(m, MenuThemeOptionRect(i, sz, h), sz, h);
            EXPECT_EQ(m.mapTheme, static_cast<MapTheme>(i)) << sz;
            EXPECT_TRUE(m.settingsOpen);
        }
    }
}

TEST(MenuSettings, ChoosingAnOptionSelectsTheRandomMapEntry) {
    MenuState m = MakeMenu();
    m.settingsOpen = true;
    ClickAt(m, MenuThemeOptionRect(static_cast<int>(MapTheme::Lakes), kW, kH));
    EXPECT_EQ(m.selectedMap, 2);
    EXPECT_EQ(RandomMapLabel(m), std::string("Random map: Medium, Rivers & lakes"));
}

TEST(MenuSettings, OkOrClickingOutsideClosesThePanel) {
    MenuState m = MakeMenu();
    m.settingsOpen = true;
    ClickAt(m, MenuSettingsOkRect(kW, kH));
    EXPECT_FALSE(m.settingsOpen);
    m.settingsOpen = true;
    MenuHandleSettingsClick(m, 5.0f, 5.0f, kW, kH);
    EXPECT_FALSE(m.settingsOpen);
    EXPECT_EQ(m.mapSize, MapSize::Medium);
}

TEST(MenuSettings, ClickingInsideThePanelBetweenOptionsKeepsItOpen) {
    MenuState m = MakeMenu();
    m.settingsOpen = true;
    const SDL_FRect a = MenuSizeOptionRect(0, kW, kH);
    MenuHandleSettingsClick(m, a.x - 30.0f, a.y + a.h * 0.5f, kW, kH);
    EXPECT_TRUE(m.settingsOpen);
}
