#include <gtest/gtest.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>

#include "MapGen.h"
#include "game/AiPlayer.h"
#include "game/AiScript.h"
#include "game/Economy.h"
#include "game/GameState.h"
#include "game/Simulation.h"
#include "game/World.h"

namespace {
    std::string FindDir(const std::string& rel) {
        for (const char* prefix : { "", "../", "../../", "../../../" }) {
            if (std::filesystem::exists(prefix + rel)) return prefix + rel;
        }
        return "";
    }
    bool Parse(const std::string& text, AiScript& s, std::string* err = nullptr) {
        std::istringstream in(text);
        return s.LoadFromStream(in, err);
    }
    GameState Types() {
        GameState g;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        return g;
    }
    std::vector<AiScript> Shipped() {
        const GameState g = Types();
        const std::string dir = FindDir("Data/ai");
        std::vector<std::string> errors;
        std::vector<AiScript> s = LoadAiScripts(dir, g.unitTypes, g.buildingTypes, &errors);
        for (const auto& e : errors) ADD_FAILURE() << e;
        return s;
    }
    GameState RandomGame(const std::string& nation, std::uint32_t seed, MapTheme theme = MapTheme::Forest) {
        GameState g = Types();
        for (std::uint32_t k = 0; k < 8; ++k) {
            if (GenerateRandomMap(MakeMapGenParams(MapSize::Medium, theme, seed + k * 7919U), g.map)) break;
        }
        g.aiScripts = Shipped();
        g.aiNation = nation;
        InitializeWorld(g);
        return g;
    }
    // Nguoi choi khong lam gi; linh bat tu de tran khong ket thuc som.
    void Play(GameState& g, float seconds) {
        const int ticks = static_cast<int>(seconds / kTickDt);
        for (int i = 0; i < ticks; ++i) {
            for (auto& u : g.units) if (u.team == Team::Player) u.HpValue = u.HpMax;
            StepSimulation(g, kTickDt);
        }
    }
    int Units(const GameState& g, const char* type, Team team = Team::Enemy) {
        const int t = g.unitTypes.IndexOf(type);
        return static_cast<int>(std::count_if(g.units.begin(), g.units.end(), [&](const Unit& u) { return u.team == team && u.IsAlive() && u.typeId == t; }));
    }
    int Buildings(const GameState& g, const char* type) {
        const int t = g.buildingTypes.IndexOf(type);
        return static_cast<int>(std::count_if(g.buildings.begin(), g.buildings.end(), [&](const Building& b) { return b.team == Team::Enemy && b.complete && b.typeId == t; }));
    }
}

TEST(AiScript, ParsesSettingsAndTimedTasks) {
    AiScript s;
    std::string err;
    ASSERT_TRUE(Parse("# ghi chu\ntitle = My Nation\ndefenders = 3   # giu nha\nmaxpop = 30\nattackrepeat = 1:30\nautohouse = 0\n"
        "0:00 gather food=60 wood=40\n10 train Worker 6 # tho\n1:05 build House 2\n4:00 ageup 2\n6:30 attack 5\n", s, &err)) << err;
    EXPECT_EQ(s.DisplayName(), "My Nation");
    EXPECT_EQ(s.defenders, 3);
    EXPECT_EQ(s.maxPop, 30);
    EXPECT_FALSE(s.autoHouse);
    EXPECT_FLOAT_EQ(s.attackRepeat, 90.0f);
    ASSERT_EQ(s.tasks.size(), 5u);
    EXPECT_EQ(s.tasks[0].share[static_cast<int>(ResourceKind::Food)], 60);
    EXPECT_EQ(s.tasks[0].share[static_cast<int>(ResourceKind::Wood)], 40);
    EXPECT_FLOAT_EQ(s.tasks[1].time, 10.0f);
    EXPECT_EQ(s.tasks[2].action, AiAction::Build);
    EXPECT_EQ(s.tasks[2].type, "House");
    EXPECT_EQ(s.tasks[2].count, 2);
    EXPECT_FLOAT_EQ(s.tasks[2].time, 65.0f);
    EXPECT_EQ(s.tasks[3].count, 2);
    EXPECT_EQ(s.tasks[4].action, AiAction::Attack);
}

TEST(AiScript, RejectsBadLinesWithTheirNumberAndKeepsTheOldScript) {
    AiScript s;
    ASSERT_TRUE(Parse("0:00 train Worker 5\n", s));
    for (const char* bad : { "0:00 dance 3", "0:70 train Worker 3", "0:00 train Worker", "0:00 train Worker 0", "0:00 gather food=x",
        "0:00 gather iron=5", "0:00 gather food=0", "0:00 ageup 9", "0:00 attack", "speed = 3", "maxpop = -1", "title" }) {
        std::string err;
        EXPECT_FALSE(Parse(std::string("# dau file\n") + bad + "\n", s, &err)) << bad;
        EXPECT_NE(err.find("dong 2"), std::string::npos) << bad << " -> " << err;
    }
    std::string err;
    EXPECT_FALSE(Parse("1:00 attack 3\n0:30 attack 3\n", s, &err)) << "phải theo thứ tự thời gian";
    EXPECT_FALSE(Parse("title = A\n", s, &err)) << "không có nhiệm vụ";
    ASSERT_EQ(s.tasks.size(), 1u);
}

TEST(AiScript, ValidateCatchesUnknownTypes) {
    const GameState g = Types();
    std::string err;
    AiScript s;
    ASSERT_TRUE(Parse("0:00 train Dragon 1\n", s));
    EXPECT_FALSE(s.Validate(g.unitTypes, g.buildingTypes, &err));
    ASSERT_TRUE(Parse("0:00 train Grunt 1\n", s));
    EXPECT_FALSE(s.Validate(g.unitTypes, g.buildingTypes, &err)) << "Grunt không công trình nào huấn luyện";
    ASSERT_TRUE(Parse("0:00 build Castle 1\n", s));
    EXPECT_FALSE(s.Validate(g.unitTypes, g.buildingTypes, &err));
    EXPECT_TRUE(BuiltInAiScript().Validate(g.unitTypes, g.buildingTypes, &err)) << err;
}

TEST(AiScript, ShippedNationsAreValidAndPlayDifferently) {
    const std::vector<AiScript> s = Shipped();
    ASSERT_GE(s.size(), 3u);
    std::set<float> firstAttack;
    for (const auto& n : s) {
        for (const auto& t : n.tasks) if (t.action == AiAction::Attack) { firstAttack.insert(t.time); break; }
    }
    EXPECT_EQ(firstAttack.size(), s.size());
}

TEST(AiPlayer, WithoutATownhallOrAScriptTheEnemyOnlyGuards) {
    GameState g = RandomGame("Greek", 5);
    ASSERT_TRUE(g.enemyAi.active);
    g.map.buildings.erase(std::remove_if(g.map.buildings.begin(), g.map.buildings.end(), [](const BuildingSpawn& b) { return b.team == Team::Enemy; }), g.map.buildings.end());
    InitializeWorld(g);
    EXPECT_FALSE(g.enemyAi.active);
    EXPECT_EQ(g.Gold(Team::Enemy), 0);
    GameState h = RandomGame("Greek", 5);
    h.aiScripts.clear();
    InitializeWorld(h);
    EXPECT_FALSE(h.enemyAi.active);
}

TEST(AiPlayer, TheMapDirectiveBeatsTheRandomNation) {
    GameState g = RandomGame("Persian", 5);
    EXPECT_EQ(EnemyNationTitle(g), "Persian");
    g.map.enemyNation = "Egyptian";
    InitializeWorld(g);
    EXPECT_EQ(EnemyNationTitle(g), "Egyptian");
    EXPECT_EQ(g.Food(Team::Enemy), g.Food(Team::Player)) << "vốn ban đầu như người chơi";
}

namespace {
    void PlayNation(const std::string& nation) {
        for (std::uint32_t seed : { 11u, 42u, 77u }) {
            for (MapTheme theme : { MapTheme::Forest, MapTheme::Desert, MapTheme::Lakes }) {
                GameState g = RandomGame(nation, seed, theme);
                SCOPED_TRACE(nation + " seed " + std::to_string(seed) + " " + MapThemeName(theme));
                ASSERT_TRUE(g.enemyAi.active);
                int peakArmy = 0, peakWorkers = 0;
                float firstWave = 0.0f, ageAt = 0.0f;
                for (int step = 0; step < 90; ++step) {
                    Play(g, 10.0f);
                    for (ResourceKind k : { ResourceKind::Gold, ResourceKind::Wood, ResourceKind::Food }) ASSERT_GE(g.Stock(Team::Enemy, k), 0);
                    ASSERT_LE(SupplyUsed(g, Team::Enemy), std::max(SupplyCap(g, Team::Enemy), 14));
                    peakArmy = std::max(peakArmy, Units(g, "Soldier") + Units(g, "Archer"));
                    peakWorkers = std::max(peakWorkers, Units(g, "Worker"));
                    if (g.enemyAi.wavesSent > 0 && firstWave == 0.0f) firstWave = static_cast<float>(g.tickCount) * kTickDt;
                    if (g.Age(Team::Enemy) >= 2 && ageAt == 0.0f) ageAt = static_cast<float>(g.tickCount) * kTickDt;
                    if (std::getenv("AI_LOG") && step % 6 == 5) {
                        std::printf("   %2d:00 W%d S%d A%d age%d G%d W%d F%d waves%d | House%d Pit%d Gran%d Barr%d Arch%d Gov%d sites%zu\n", (step + 1) / 6, Units(g, "Worker"), Units(g, "Soldier"), Units(g, "Archer"),
                            g.Age(Team::Enemy), g.Gold(Team::Enemy), g.Wood(Team::Enemy), g.Food(Team::Enemy), g.enemyAi.wavesSent, Buildings(g, "House"), Buildings(g, "StoragePit"), Buildings(g, "Granary"),
                            Buildings(g, "Barracks"), Buildings(g, "Archery"), Buildings(g, "GovernmentCenter"), g.enemyAi.sites.size());
                    }
                }
                std::printf("   %s/%u/%s: workers %d army %d age2 %.0fs wave %.0fs waves %d\n", nation.c_str(), seed, MapThemeName(theme), peakWorkers, peakArmy, ageAt, firstWave, g.enemyAi.wavesSent);
                EXPECT_GE(peakWorkers, 6);
                EXPECT_GE(Buildings(g, "StoragePit"), 1);
                EXPECT_GE(Buildings(g, "Barracks"), 1);
                EXPECT_GE(Buildings(g, "House"), 1);
                EXPECT_GE(peakArmy, 8);
                EXPECT_GE(g.enemyAi.wavesSent, 1);
                EXPECT_EQ(g.Age(Team::Enemy), 2);
            }
        }
    }
}
TEST(AiPlayer, GreekGrowsAndAttacks) { PlayNation("Greek"); }
TEST(AiPlayer, EgyptianGrowsAndAttacks) { PlayNation("Egyptian"); }
TEST(AiPlayer, PersianGrowsAndAttacks) { PlayNation("Persian"); }

TEST(AiPlayer, AnIdlePlayerIsWipedOutByEveryNation) {
    for (const char* nation : { "Greek", "Egyptian", "Persian" }) {
        GameState g = RandomGame(nation, 42);
        float unitsGone = 0.0f;
        while (g.tickCount < 1500u * kTickRate && g.result == MatchResult::Playing) {
            StepSimulation(g, kTickDt);
            if (unitsGone == 0.0f && g.CountUnits(Team::Player, true) == 0) unitsGone = static_cast<float>(g.tickCount) * kTickDt;
        }
        std::printf("   %s: player units gone %.0fs, defeat %.0fs\n", nation, unitsGone, static_cast<float>(g.tickCount) * kTickDt);
        EXPECT_EQ(g.result, MatchResult::Defeat) << nation;
    }
}

TEST(AiPlayer, ALostTownhallIsRebuilt) {
    GameState g = RandomGame("Greek", 11);
    Play(g, 200.0f);
    for (auto& b : g.buildings) if (b.team == Team::Enemy && b.typeId == g.buildingTypes.IndexOf("Townhall")) b.HpValue = 0;
    Play(g, 1.0f);
    ASSERT_EQ(Buildings(g, "Townhall"), 0);
    Play(g, 180.0f);
    EXPECT_EQ(Buildings(g, "Townhall"), 1);
}

TEST(AiPlayer, WinningNeedsTheUnitsAndTheProductionBuildingsGone) {
    GameState g = RandomGame("Greek", 11);
    Play(g, 120.0f);
    for (auto& u : g.units) if (u.team == Team::Enemy) u.HpValue = 0;
    for (auto& b : g.buildings) if (b.team == Team::Enemy) b.HpValue = 0;
    Play(g, 1.0f);
    EXPECT_EQ(g.result, MatchResult::Victory);
}

TEST(AiPlayer, Map04EnemyBaseDevelops) {
    const std::string path = FindDir("Maps/Map04.txt");
    if (path.empty()) GTEST_SKIP();
    GameState g = Types();
    ASSERT_TRUE(LoadTileMap(path, g.map));
    g.aiScripts = Shipped();
    InitializeWorld(g);
    EXPECT_EQ(EnemyNationTitle(g), "Greek");
    Play(g, 480.0f);
    EXPECT_GE(Buildings(g, "Barracks"), 1);
    EXPECT_GE(g.enemyAi.wavesSent, 1);
}

TEST(AiPlayer, RestartingStartsTheScriptOver) {
    GameState g = RandomGame("Persian", 11);
    Play(g, 240.0f);
    ASSERT_GT(g.buildings.size(), 2u);
    InitializeWorld(g);
    EXPECT_EQ(g.buildings.size(), 2u);
    EXPECT_EQ(g.enemyAi.wavesSent, 0);
    EXPECT_TRUE(g.enemyAi.sites.empty());
    EXPECT_EQ(EnemyNationTitle(g), "Persian");
}
