#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>

#include "MapGen.h"
#include "game/Ai.h"
#include "game/Fog.h"
#include "game/Orders.h"
#include "game/Wildlife.h"
#include "game/AiPlayer.h"
#include "game/AiScript.h"
#include "game/Ages.h"
#include "game/Economy.h"
#include "game/Production.h"
#include "game/Work.h"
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
    ASSERT_GE(s.size(), 8u);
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
TEST(AiPlayer, AssyrianGrowsAndAttacks) { PlayNation("Assyrian"); }
TEST(AiPlayer, BabylonianGrowsAndAttacks) { PlayNation("Babylonian"); }
TEST(AiPlayer, HittiteGrowsAndAttacks) { PlayNation("Hittite"); }
TEST(AiPlayer, PhoenicianGrowsAndAttacks) { PlayNation("Phoenician"); }
TEST(AiPlayer, YamatoGrowsAndAttacks) { PlayNation("Yamato"); }

TEST(AiPlayer, AnIdlePlayerIsWipedOutByEveryNation) {
    for (const char* nation : { "Greek", "Egyptian", "Persian", "Assyrian", "Babylonian", "Hittite", "Phoenician", "Yamato" }) {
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

// ----- Dong minh -----
namespace {
    const std::vector<std::string> kFourAllies = { "Egyptian", "Persian", "Hittite", "Yamato" };
    const std::vector<std::string> kThreeMoreEnemies = { "Babylonian", "Phoenician", "Persian" };
    GameState AlliedGame(MapSize size, MapTheme theme, std::uint32_t seed, const std::vector<std::string>& allies = kFourAllies,
        const std::vector<std::string>& extraEnemies = {}) {
        GameState g = Types();
        for (std::uint32_t k = 0; k < 8; ++k) {
            if (GenerateRandomMap(MakeMapGenParams(size, theme, seed + k * 7919U), g.map)) break;
        }
        g.aiScripts = Shipped();
        g.aiNation = "Greek";
        g.playerNation = "Assyrian";
        g.allyNations = allies;
        g.extraEnemyNations = extraEnemies;
        InitializeWorld(g);
        return g;
    }
    // So vung di duoc khi tinh ca cong trinh, mo va cay da dat trong van.
    int OccupiedRegions(const GameState& g) {
        std::vector<char> seen(static_cast<size_t>(g.map.rows * g.map.cols), 0);
        int regions = 0;
        for (int i = 0; i < g.map.rows * g.map.cols; ++i) {
            if (seen[static_cast<size_t>(i)] || !g.map.IsWalkableTile(i / g.map.cols, i % g.map.cols)) continue;
            ++regions;
            std::vector<int> stack{ i };
            seen[static_cast<size_t>(i)] = 1;
            while (!stack.empty()) {
                const int r = stack.back() / g.map.cols, c = stack.back() % g.map.cols;
                stack.pop_back();
                const int next[4][2] = { { r - 1, c }, { r + 1, c }, { r, c - 1 }, { r, c + 1 } };
                for (const auto& n : next) {
                    if (!g.map.IsWalkableTile(n[0], n[1])) continue;
                    char& s = seen[static_cast<size_t>(n[0] * g.map.cols + n[1])];
                    if (!s) { s = 1; stack.push_back(n[0] * g.map.cols + n[1]); }
                }
            }
        }
        return regions;
    }
}

TEST(Allies, TeamRelations) {
    EXPECT_TRUE(AreAllied(Team::Player, Team::Ally1));
    EXPECT_TRUE(AreAllied(Team::Ally1, Team::Ally4));
    EXPECT_TRUE(AreAllied(Team::Enemy, Team::Enemy));
    EXPECT_FALSE(AreAllied(Team::Enemy, Team::Ally2));
    EXPECT_FALSE(AreAllied(Team::Player, Team::Enemy));
    EXPECT_FALSE(AreAllied(Team::Player, Team::Neutral));
    EXPECT_FALSE(AreAllied(Team::Ally1, Team::Neutral));
}

TEST(Allies, EveryRandomMapHasRoomForFourBases) {
    for (int size = 0; size < kMapSizeCount; ++size) {
        for (int theme = 0; theme < kMapThemeCount; ++theme) {
            for (std::uint32_t seed = 1; seed <= 8; ++seed) {
                SCOPED_TRACE(std::string(MapSizeName(static_cast<MapSize>(size))) + " " + MapThemeName(static_cast<MapTheme>(theme)) + " seed " + std::to_string(seed));
                const GameState g = AlliedGame(static_cast<MapSize>(size), static_cast<MapTheme>(theme), seed);
                ASSERT_EQ(g.allyAis.size(), 4u);
                for (const auto& ai : g.allyAis) {
                    EXPECT_EQ(g.CountUnits(ai.team, true), 3);
                    EXPECT_EQ(g.Food(ai.team), g.Food(Team::Player));
                }
                EXPECT_EQ(OccupiedRegions(g), 1) << "can cu dong minh khong duoc bit duong";
            }
        }
    }
}

TEST(Allies, NoAlliesLeavesTheWorldAsBefore) {
    const GameState g = AlliedGame(MapSize::Medium, MapTheme::Forest, 11, {});
    EXPECT_TRUE(g.allyAis.empty());
    for (const auto& u : g.units) EXPECT_FALSE(IsAllyTeam(u.team));
    EXPECT_EQ(g.buildings.size(), 2u);
}

TEST(Allies, MoreThanFourAreIgnoredAndRestartKeepsTheChoice) {
    GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 11, { "Egyptian", "Persian", "Hittite", "Yamato", "Babylonian" });
    EXPECT_EQ(g.allyAis.size(), 4u);
    InitializeWorld(g);
    EXPECT_EQ(g.allyAis.size(), 4u);
    EXPECT_EQ(g.buildings.size(), 6u);
}

TEST(Allies, ShippedMapsNeverCrashAndReportMissingBases) {
    for (const char* name : { "Default", "Map01", "Map02", "Map03", "Map04" }) {
        const std::string path = FindDir(std::string("Maps/") + name + ".txt");
        if (path.empty()) GTEST_SKIP();
        GameState g = Types();
        ASSERT_TRUE(LoadTileMap(path, g.map));
        g.aiScripts = Shipped();
        g.allyNations = kFourAllies;
        g.extraEnemyNations = kThreeMoreEnemies;
        InitializeWorld(g);
        std::printf("   %s: %zu/4 allies, %zu/3 more enemies\n", name, g.allyAis.size(), g.extraEnemyAis.size());
        Play(g, 30.0f);
    }
}

TEST(Allies, NobodyOnOurSideTargetsEachOther) {
    GameState g = AlliedGame(MapSize::Medium, MapTheme::Forest, 11, { "Persian" });
    const Unit* hallMate = nullptr;
    for (const auto& u : g.units) if (u.team == Team::Ally1) hallMate = &u;
    ASSERT_NE(hallMate, nullptr);
    const float x = hallMate->x, y = hallMate->y;
    const EntityId ally = hallMate->id;
    const int soldier = g.unitTypes.IndexOf("Soldier");
    const EntityId mine = g.AddUnit(x + 40.0f, y, Team::Player, soldier).id;
    UpdateFog(g);
    EXPECT_EQ(FindNearestFoe(g, *g.FindUnit(mine), 300.0f, kNoEntity), nullptr);
    EXPECT_EQ(FindNearestFoeBuilding(g, *g.FindUnit(mine), 300.0f, kNoEntity), nullptr);
    EXPECT_NE(FindEnemyAt(g, x, y) ? FindEnemyAt(g, x, y)->id : kNoEntity, ally) << "chuot phai len dong minh khong phai lenh danh";
    const EntityId foe = g.AddUnit(x + 80.0f, y, Team::Enemy, soldier).id;
    EXPECT_TRUE(IsPrey(*g.FindUnit(foe), *g.FindUnit(ally)));
    EXPECT_TRUE(IsPrey(*g.FindUnit(ally), *g.FindUnit(foe)));
}

TEST(Allies, TheirVisionIsShared) {
    GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 11, { "Persian" });
    g.fog.enabled = true;
    ResetFog(g);
    int seen = 0;
    for (const auto& u : g.units) if (u.team == Team::Ally1) { EXPECT_TRUE(IsPointVisible(g, u.x, u.y)); ++seen; }
    EXPECT_EQ(seen, 3);
}

TEST(Allies, TheyGrowAndFightTheEnemyWithoutHurtingUs) {
    for (MapTheme theme : { MapTheme::Forest, MapTheme::Desert, MapTheme::Lakes }) {
        GameState g = AlliedGame(MapSize::Large, theme, 42);
        SCOPED_TRACE(MapThemeName(theme));
        ASSERT_EQ(g.allyAis.size(), 4u);
        int peakWorkers[kMaxAllies] = {}, peakArmy[kMaxAllies] = {};
        for (int i = 0; i < 900 * kTickRate && g.result == MatchResult::Playing; ++i) {
            for (auto& u : g.units) if (u.team == Team::Player) u.HpValue = u.HpMax;
            StepSimulation(g, kTickDt);
            if (i % kTickRate) continue;
            for (int k = 0; k < kMaxAllies; ++k) {
                peakWorkers[k] = std::max(peakWorkers[k], Units(g, "Worker", AllyTeam(k)));
                peakArmy[k] = std::max(peakArmy[k], Units(g, "Soldier", AllyTeam(k)) + Units(g, "Archer", AllyTeam(k)));
            }
            for (const auto& u : g.units) {
                if (!IsPlayerSide(u.team) || !u.HasTarget()) continue;
                const Entity* t = g.FindTarget(u.attackTargetId);
                ASSERT_FALSE(t && IsPlayerSide(t->team)) << "phe ta danh nhau";
            }
        }
        std::printf("   %s: %.0fs result %d\n", MapThemeName(theme), static_cast<float>(g.tickCount) * kTickDt, static_cast<int>(g.result));
        for (const auto& ai : g.allyAis) {
            const int k = AllyIndex(ai.team);
            std::printf("     ally %d: peak workers %d army %d age %d waves %d\n", k + 1, peakWorkers[k], peakArmy[k], g.Age(ai.team), ai.wavesSent);
            EXPECT_GE(peakWorkers[k], 6);
            EXPECT_GE(peakArmy[k], 4);
        }
        EXPECT_NE(g.result, MatchResult::Defeat);
        EXPECT_TRUE(std::any_of(g.allyAis.begin(), g.allyAis.end(), [](const AiPlayer& a) { return a.wavesSent > 0; }));
    }
}

// ----- Nhieu phe dich -----
TEST(Enemies, TeamRelations) {
    for (int i = 0; i < kMaxEnemies; ++i) {
        EXPECT_TRUE(IsEnemyTeam(EnemyTeam(i)));
        EXPECT_EQ(EnemyIndex(EnemyTeam(i)), i);
        EXPECT_TRUE(AreAllied(EnemyTeam(i), Team::Enemy));
        EXPECT_FALSE(AreAllied(EnemyTeam(i), Team::Player));
        EXPECT_FALSE(AreAllied(EnemyTeam(i), Team::Neutral));
        for (int k = 0; k < kMaxAllies; ++k) EXPECT_FALSE(AreAllied(EnemyTeam(i), AllyTeam(k)));
    }
    EXPECT_FALSE(IsEnemyTeam(Team::Neutral));
}

TEST(Enemies, EveryRandomMapHasRoomForFiveAgainstFour) {
    for (int size = 0; size < kMapSizeCount; ++size) {
        for (int theme = 0; theme < kMapThemeCount; ++theme) {
            for (std::uint32_t seed = 1; seed <= 8; ++seed) {
                SCOPED_TRACE(std::string(MapSizeName(static_cast<MapSize>(size))) + " " + MapThemeName(static_cast<MapTheme>(theme)) + " seed " + std::to_string(seed));
                const GameState g = AlliedGame(static_cast<MapSize>(size), static_cast<MapTheme>(theme), seed, kFourAllies, kThreeMoreEnemies);
                EXPECT_EQ(g.allyAis.size(), 4u);
                EXPECT_EQ(g.extraEnemyAis.size(), 3u);
                for (const auto& ai : g.extraEnemyAis) EXPECT_EQ(g.CountUnits(ai.team, true), 3);
                EXPECT_EQ(OccupiedRegions(g), 1);
            }
        }
    }
}

TEST(Enemies, VictoryNeedsEveryEnemySideGone) {
    GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 11, {}, kThreeMoreEnemies);
    ASSERT_EQ(g.extraEnemyAis.size(), 3u);
    for (int i = 0; i < kMaxEnemies; ++i) {
        ASSERT_EQ(g.result, MatchResult::Playing) << i;
        for (auto& u : g.units) if (u.team == EnemyTeam(i)) u.HpValue = 0;
        for (auto& b : g.buildings) if (b.team == EnemyTeam(i)) b.HpValue = 0;
        Play(g, 1.0f);
        EXPECT_TRUE(IsTeamDefeated(g, EnemyTeam(i)));
    }
    EXPECT_EQ(g.result, MatchResult::Victory);
}

TEST(Enemies, TheirBuildingsCanBeAttackedByRightClick) {
    GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 11, {}, { "Persian" });
    const Building* hall = nullptr;
    for (const auto& b : g.buildings) if (b.team == Team::Enemy2) hall = &b;
    ASSERT_NE(hall, nullptr);
    EXPECT_EQ(FindEnemyBuildingAt(g, hall->x, hall->y), hall);
}

TEST(Enemies, MoreEnemySidesMakeAHarderMatchAndNeverFightEachOther) {
    for (size_t extra : { size_t{ 0 }, size_t{ 1 }, size_t{ 3 } }) {
        GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 42, { "Egyptian", "Persian" }, { kThreeMoreEnemies.begin(), kThreeMoreEnemies.begin() + static_cast<std::ptrdiff_t>(extra) });
        ASSERT_EQ(g.extraEnemyAis.size(), extra);
        int peak[kMaxEnemies] = {};
        for (int i = 0; i < 900 * kTickRate && g.result == MatchResult::Playing; ++i) {
            StepSimulation(g, kTickDt);
            if (i % kTickRate) continue;
            for (int k = 0; k < kMaxEnemies; ++k) peak[k] = std::max(peak[k], g.CountUnits(EnemyTeam(k), true));
            for (const auto& u : g.units) {
                const Entity* t = u.HasTarget() ? g.FindTarget(u.attackTargetId) : nullptr;
                ASSERT_FALSE(t && t->team != Team::Neutral && AreAllied(u.team, t->team)) << "cung phia ma danh nhau";
            }
        }
        std::printf("   3 vs %zu: %.0fs result %d, enemy units %d, peaks %d %d %d %d\n", extra + 1, static_cast<float>(g.tickCount) * kTickDt, static_cast<int>(g.result), g.CountEnemyUnits(true), peak[0], peak[1], peak[2], peak[3]);
        for (size_t k = 1; k <= extra; ++k) EXPECT_GE(peak[k], 8);
    }
}

// ----- Diem manh cua nuoc -----
TEST(NationBonus, ParsesAndRejectsBadValues) {
    AiScript s;
    std::string err;
    ASSERT_TRUE(Parse("bonus.meleehp = 20\nbonus.gather.food = 15\n0:00 train Worker 1\n", s, &err)) << err;
    EXPECT_EQ(s.bonus.meleeHp, 20);
    EXPECT_EQ(s.bonus.gather[static_cast<int>(ResourceKind::Food)], 15);
    EXPECT_EQ(DescribeBonus(s.bonus), "+15% food gathering, +20% melee HP");
    EXPECT_EQ(DescribeBonus(NationBonus{}), "");
    for (const char* bad : { "bonus.magic = 5", "bonus.meleehp = -1", "bonus.meleehp = 101", "bonus.meleehp = x", "bonus. = 5" }) {
        EXPECT_FALSE(Parse(std::string(bad) + "\n0:00 train Worker 1\n", s, &err)) << bad;
    }
}

TEST(NationBonus, EveryShippedNationHasItsOwn) {
    std::set<std::string> seen;
    const auto scripts = Shipped();
    for (const auto& s : scripts) {
        EXPECT_FALSE(DescribeBonus(s.bonus).empty()) << s.name;
        seen.insert(DescribeBonus(s.bonus));
    }
    EXPECT_EQ(seen.size(), scripts.size());
}

namespace {
    GameState BonusGame(const std::string& bonus) {
        GameState g = Types();
        g.map.rows = g.map.cols = 24;
        g.map.data.assign(24 * 24, Tile::Grass);
        AiScript s;
        s.name = "Test";
        EXPECT_TRUE(Parse(bonus + "\n0:00 train Worker 1\n", s));
        g.aiScripts = { s };
        g.playerNation = "Test";
        g.map.spawns = { { { 96.0f, 96.0f }, "Worker" } };
        InitializeWorld(g);
        return g;
    }
}

TEST(NationBonus, UnitsAndBuildingsGetTheirStatsOnlyForThatTeam) {
    GameState g = BonusGame("bonus.meleehp = 20\nbonus.meleedamage = 10\nbonus.rangeddamage = 20\nbonus.rangedrange = 10\nbonus.movespeed = 10\nbonus.carry = 30\nbonus.buildinghp = 30");
    const int soldier = g.unitTypes.IndexOf("Soldier"), archer = g.unitTypes.IndexOf("Archer"), worker = g.unitTypes.IndexOf("Worker");
    const UnitType& st = g.unitTypes.Get(soldier);
    const UnitType& at = g.unitTypes.Get(archer);
    const Unit s = g.AddUnit(300, 300, Team::Player, soldier), a = g.AddUnit(400, 300, Team::Player, archer);
    const Unit w = g.AddUnit(500, 300, Team::Player, worker), foe = g.AddUnit(600, 300, Team::Enemy, soldier);
    EXPECT_EQ(s.HpMax, static_cast<int>(std::lround(st.hpMax * 1.2f)));
    EXPECT_EQ(s.HpValue, s.HpMax);
    EXPECT_EQ(s.Damage, static_cast<int>(std::lround(st.damage * 1.1f)));
    EXPECT_FLOAT_EQ(s.Range, st.range);
    EXPECT_FLOAT_EQ(s.MoveSpeed, st.moveSpeed * 1.1f);
    EXPECT_EQ(a.HpMax, at.hpMax);
    EXPECT_EQ(a.Damage, static_cast<int>(std::lround(at.damage * 1.2f)));
    EXPECT_FLOAT_EQ(a.Range, at.range * 1.1f);
    EXPECT_EQ(w.carryCapacity, static_cast<int>(std::lround(g.unitTypes.Get(worker).carry * 1.3f)));
    EXPECT_FLOAT_EQ(w.MoveSpeed, g.unitTypes.Get(worker).moveSpeed);
    EXPECT_EQ(foe.HpMax, st.hpMax);
    const int house = g.buildingTypes.IndexOf("House");
    const int hp = g.buildingTypes.Get(house).hpMax;
    EXPECT_EQ(g.AddBuilding(house, 10, 10, Team::Player, true).HpValue, static_cast<int>(std::lround(hp * 1.3f)));
    EXPECT_EQ(g.AddBuilding(house, 14, 10, Team::Enemy, true).HpValue, hp);
}

TEST(NationBonus, WorkGoesFaster) {
    auto gathered = [](const std::string& bonus) {
        GameState g = BonusGame(bonus);
        const EntityId mine = g.AddResource(1, 2, 1500, ResourceKind::Gold).id;
        g.units.front().carryCapacity = 1000;
        OrderGather(g.units.front(), mine);
        for (int i = 0; i < 60 * kTickRate; ++i) StepSimulation(g, kTickDt);
        return g.units.front().carrying;
    };
    const int plain = gathered("bonus.carry = 0"), fast = gathered("bonus.gather.gold = 50");
    EXPECT_GT(plain, 100);
    EXPECT_NEAR(static_cast<float>(fast) / static_cast<float>(plain), 1.5f, 0.03f);
    auto buildTicks = [](const std::string& bonus) {
        GameState g = BonusGame(bonus);
        const EntityId site = g.AddBuilding(g.buildingTypes.IndexOf("House"), 1, 3, Team::Player, false).id;
        OrderBuild(g.units.front(), site);
        int t = 0;
        while (!g.FindBuilding(site)->complete && t < 10000) { StepSimulation(g, kTickDt); ++t; }
        return t;
    };
    const int slow = buildTicks("bonus.carry = 0"), quick = buildTicks("bonus.buildspeed = 50");
    EXPECT_LT(slow, 10000);
    EXPECT_LT(static_cast<float>(quick), static_cast<float>(slow) * 0.75f);
}

TEST(NationBonus, TrainingAndAgeUpAreShorter) {
    GameState g = BonusGame("bonus.trainspeed = 25\nbonus.agespeed = 50");
    const EntityId hall = g.AddBuilding(g.buildingTypes.IndexOf("Townhall"), 10, 10, Team::Player, true).id;
    g.AddBuilding(g.buildingTypes.IndexOf("StoragePit"), 16, 4, Team::Player, true);
    g.AddBuilding(g.buildingTypes.IndexOf("Barracks"), 16, 10, Team::Player, true);
    g.Food(Team::Player) = g.Wood(Team::Player) = g.Gold(Team::Player) = 5000;
    const int worker = g.unitTypes.IndexOf("Worker");
    ASSERT_EQ(EnqueueUnit(g, hall, worker), EnqueueResult::Ok);
    EXPECT_FLOAT_EQ(g.FindBuilding(hall)->queue.front().totalTime, g.unitTypes.Get(worker).trainTime / 1.25f);
    ASSERT_TRUE(CancelQueuedUnit(g, hall, 0));
    ASSERT_EQ(StartAgeUp(g, hall), AgeUpResult::Ok);
    EXPECT_FLOAT_EQ(g.FindBuilding(hall)->ageTotalTime, g.ages.Find(2)->time / 1.5f);
}

TEST(NationBonus, EverySideGetsItsNationAndRestartDoesNotStack) {
    GameState g = AlliedGame(MapSize::Large, MapTheme::Forest, 11, { "Egyptian" }, { "Yamato" });
    for (int round = 0; round < 2; ++round) {
        EXPECT_EQ(g.Bonus(Team::Player).trainSpeed, 25);
        EXPECT_EQ(g.Bonus(Team::Ally1).gather[static_cast<int>(ResourceKind::Gold)], 25);
        EXPECT_EQ(g.Bonus(Team::Enemy).meleeHp, 20);
        EXPECT_EQ(g.Bonus(Team::Enemy2).ageSpeed, 50);
        EXPECT_EQ(g.Bonus(Team::Neutral).meleeHp, 0);
        InitializeWorld(g);
    }
    g.playerNation.clear();
    InitializeWorld(g);
    EXPECT_EQ(g.Bonus(Team::Player).trainSpeed, 0);
}
