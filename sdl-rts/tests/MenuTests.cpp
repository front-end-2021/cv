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

namespace {
    MenuState NationMenu() {
        MenuState m = MakeMenu();
        std::vector<NationEntry> n;
        for (const char* name : { "Assyrian", "Babylonian", "Egyptian", "Greek", "Hittite", "Persian", "Phoenician", "Yamato" }) n.push_back({ name, name });
        SetMenuNations(m, n);
        return m;
    }
    NationClick ClickNation(MenuState& m, const SDL_FRect& r, int w = kW, int h = kH) {
        const SDL_FPoint p = Mid(r);
        return MenuHandleNationClick(m, p.x, p.y, w, h);
    }
}

TEST(MenuNations, EachOfTheEightNationsCanBeChosen) {
    for (int w : { 800, 1280, 1920 }) {
        const int h = w * 9 / 16;
        MenuState m = NationMenu();
        for (int i = 7; i >= 0; --i) {
            EXPECT_EQ(ClickNation(m, MenuNationRect(m, i, w, h), w, h), NationClick::None);
            EXPECT_EQ(m.playerNation, i) << w;
        }
        EXPECT_EQ(ClickNation(m, MenuNationStartRect(w, h), w, h), NationClick::Start);
        EXPECT_EQ(ClickNation(m, MenuNationBackRect(w, h), w, h), NationClick::Back);
    }
}

TEST(MenuNations, ButtonsNeverOverlap) {
    for (int w : { 800, 1280, 1920 }) {
        const int h = w * 9 / 16;
        const MenuState m = NationMenu();
        std::vector<SDL_FRect> all = { MenuNationStartRect(w, h), MenuNationBackRect(w, h) };
        for (int i = 0; i < 8; ++i) { all.push_back(MenuNationRect(m, i, w, h)); all.push_back(MenuAllyRect(m, i, w, h)); }
        for (int n = 1; n <= kMaxEnemies; ++n) all.push_back(MenuEnemyCountRect(m, n, w, h));
        for (size_t a = 0; a < all.size(); ++a) {
            EXPECT_GE(all[a].x, 0.0f);
            EXPECT_LE(all[a].x + all[a].w, static_cast<float>(w));
            for (size_t b = a + 1; b < all.size(); ++b) EXPECT_FALSE(SDL_HasRectIntersectionFloat(&all[a], &all[b])) << w << ": " << a << "," << b;
        }
    }
}

TEST(MenuNations, AtMostFourAlliesAndAClickRemovesOne) {
    MenuState m = NationMenu();
    for (int i = 1; i <= 5; ++i) ClickNation(m, MenuAllyRect(m, i, kW, kH));
    EXPECT_EQ(m.allies, (std::vector<int>{ 1, 2, 3, 4 }));
    EXPECT_FALSE(m.nationNotice.empty());
    ClickNation(m, MenuAllyRect(m, 2, kW, kH));
    EXPECT_EQ(m.allies, (std::vector<int>{ 1, 3, 4 }));
    EXPECT_TRUE(m.nationNotice.empty());
    EXPECT_TRUE(MenuToggleAlly(m, 5));
}

TEST(MenuNations, YourOwnNationCannotBeAnAlly) {
    MenuState m = NationMenu();
    EXPECT_FALSE(MenuToggleAlly(m, 0));
    EXPECT_TRUE(m.allies.empty());
    ASSERT_TRUE(MenuToggleAlly(m, 3));
    ASSERT_TRUE(MenuSelectNation(m, 3));
    EXPECT_TRUE(m.allies.empty()) << "chon nuoc dang la dong minh thi rut no khoi dong minh";
    EXPECT_FALSE(MenuSelectNation(m, 8));
    EXPECT_FALSE(MenuToggleAlly(m, -1));
}

TEST(MenuNations, OneToFourEnemies) {
    for (int w : { 800, 1280, 1920 }) {
        const int h = w * 9 / 16;
        MenuState m = NationMenu();
        EXPECT_EQ(m.enemyCount, 1);
        for (int n = kMaxEnemies; n >= 1; --n) {
            ClickNation(m, MenuEnemyCountRect(m, n, w, h), w, h);
            EXPECT_EQ(m.enemyCount, n);
        }
        EXPECT_FALSE(MenuSetEnemyCount(m, 0));
        EXPECT_FALSE(MenuSetEnemyCount(m, kMaxEnemies + 1));
        EXPECT_EQ(m.enemyCount, 1);
    }
}
