#include <gtest/gtest.h>
#include <cmath>
#include <string>
#include <vector>

#include "Common.h"
#include "game/Alerts.h"
#include "game/Construction.h"
#include "game/Fog.h"
#include "game/GameState.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Production.h"
#include "game/Simulation.h"
#include "game/World.h"

namespace {
    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }
    GameState MakeGame() {
        GameState g;
        g.map.rows = 20;
        g.map.cols = 30;
        g.map.data.assign(600, Tile::Grass);
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        return g;
    }
    EntityId Add(GameState& g, Team team, int row, int col, const char* type = "Soldier") {
        const Waypoint p = Center(row, col);
        return g.AddUnit(p.x, p.y, team, g.unitTypes.IndexOf(type)).id;
    }
    EntityId Put(GameState& g, Team team, int row, int col, const char* type) {
        const Building* b = PlaceBuilding(g, g.buildingTypes.IndexOf(type), row, col, team, true);
        return b ? b->id : kNoEntity;
    }
    void Play(GameState& g, float seconds) { for (int i = 0; i < static_cast<int>(seconds * kTickRate); ++i) StepSimulation(g, kTickDt); }
    void Select(GameState& g, const std::vector<EntityId>& ids) { for (auto& u : g.units) u.selected = false; for (EntityId id : ids) g.FindUnit(id)->selected = true; }
}

TEST(Siege, RightClickMakesEveryUnitTypeDamageTheBuildingFromEverySide) {
    for (const char* type : { "Soldier", "Archer", "Worker", "Grunt" }) {
        for (const char* target : { "House", "Barracks", "StoragePit" }) {
            for (const auto& from : std::vector<std::pair<int, int>>{ { 2, 11 }, { 17, 11 }, { 9, 2 }, { 9, 25 }, { 3, 4 }, { 17, 24 } }) {
                GameState g = MakeGame();
                const EntityId b = Put(g, Team::Enemy, 9, 11, target);
                const EntityId u = Add(g, Team::Player, from.first, from.second, type);
                Select(g, { u });
                const Building& bd = *g.FindBuilding(b);
                IssueSmartOrder(g, bd.x, bd.y);
                EXPECT_EQ(g.FindUnit(u)->attackTargetId, b);
                Play(g, 14.0f);
                const Building* after = g.FindBuilding(b);
                EXPECT_TRUE(!after || after->HpValue < after->HpMax) << type << " -> " << target << " from " << from.first << "," << from.second;
            }
        }
    }
}

TEST(Siege, AGroupRazesABuildingAndTheGroundOpensUp) {
    GameState g = MakeGame();
    const EntityId b = Put(g, Team::Enemy, 9, 14, "Barracks");
    Put(g, Team::Enemy, 1, 26, "Townhall");
    std::vector<EntityId> army;
    for (int i = 0; i < 8; ++i) army.push_back(Add(g, Team::Player, 7 + i % 4, 3 + i / 4));
    Select(g, army);
    ASSERT_FALSE(g.map.IsWalkableTile(10, 15));
    IssueSmartOrder(g, g.FindBuilding(b)->x, g.FindBuilding(b)->y);
    Play(g, 8.0f);
    ASSERT_NE(g.FindBuilding(b), nullptr);
    int hitting = 0;
    for (EntityId id : army) hitting += g.FindUnit(id)->InAttackRange(*g.FindBuilding(b));
    EXPECT_GE(hitting, 7) << "lính phải chia nhau quanh nhà chứ không xếp hàng";
    Play(g, 20.0f);
    EXPECT_EQ(g.FindBuilding(b), nullptr);
    EXPECT_TRUE(g.map.IsWalkableTile(10, 15));
    for (EntityId id : army) EXPECT_FALSE(g.FindUnit(id)->HasTarget());
    EXPECT_TRUE(g.projectiles.empty());
}

TEST(Siege, AttackMoveRazesBuildingsOnTheWayButIdleUnitsDoNot) {
    GameState g = MakeGame();
    const EntityId b = Put(g, Team::Enemy, 9, 14, "House");
    const EntityId u = Add(g, Team::Player, 9, 12);
    Play(g, 4.0f);
    EXPECT_EQ(g.FindBuilding(b)->HpValue, g.FindBuilding(b)->HpMax) << "đứng yên thì không tự phá nhà";
    Select(g, { u });
    IssueAttackMoveOrder(g, Center(9, 25).x, Center(9, 25).y);
    Play(g, 70.0f);
    EXPECT_EQ(g.FindBuilding(b), nullptr);
    EXPECT_GT(g.FindUnit(u)->x, Center(9, 22).x) << "phá xong thì đi tiếp";
}

TEST(Siege, SoldiersComeBeforeBuildings) {
    GameState g = MakeGame();
    const EntityId b = Put(g, Team::Enemy, 9, 14, "Barracks");
    const EntityId u = Add(g, Team::Player, 9, 12);
    OrderAttackMoveTo(g, *g.FindUnit(u), Center(9, 25).x, Center(9, 25).y);
    Play(g, 3.0f);
    ASSERT_EQ(g.FindUnit(u)->attackTargetId, b);
    const EntityId foe = Add(g, Team::Enemy, 11, 12);
    Play(g, 1.5f);
    EXPECT_EQ(g.FindUnit(u)->attackTargetId, foe);
    Select(g, { u });
    IssueAttackOrder(g, b);
    Play(g, 1.0f);
    EXPECT_EQ(g.FindUnit(u)->attackTargetId, b) << "lệnh trực tiếp thì giữ nguyên mục tiêu";
}

TEST(Siege, ClickRespectsFogAndOwnBuildings) {
    GameState g = MakeGame();
    const EntityId enemy = Put(g, Team::Enemy, 9, 25, "House");
    const EntityId mine = Put(g, Team::Player, 2, 2, "House");
    Add(g, Team::Enemy, 18, 28);
    Add(g, Team::Player, 4, 4);
    ResetFog(g);
    SetFogEnabled(g, true);
    const Building& e = *g.FindBuilding(enemy);
    EXPECT_EQ(FindEnemyBuildingAt(g, e.x, e.y), nullptr) << "chưa thấy thì không nhắm được";
    g.FindBuilding(enemy)->seenByPlayer = true;
    EXPECT_NE(FindEnemyBuildingAt(g, e.x, e.y), nullptr);
    EXPECT_EQ(FindEnemyBuildingAt(g, g.FindBuilding(mine)->x, g.FindBuilding(mine)->y), nullptr);
}

TEST(Siege, ThePlayerIsWarnedAndToldWhenABuildingFalls) {
    GameState g = MakeGame();
    const EntityId b = Put(g, Team::Player, 9, 14, "House");
    Put(g, Team::Player, 1, 1, "Townhall");
    const EntityId foe = Add(g, Team::Enemy, 9, 12);
    OrderAttackMoveTo(g, *g.FindUnit(foe), Center(9, 25).x, Center(9, 25).y);
    Play(g, 4.0f);
    ASSERT_FALSE(g.alerts.empty());
    EXPECT_TRUE(g.alerts[0].building);
    EXPECT_TRUE(IsPlayerUnderAttack(g));
    g.FindBuilding(b)->HpValue = 1;
    Play(g, 2.0f);
    EXPECT_EQ(g.FindBuilding(b), nullptr);
    EXPECT_EQ(g.notice, "House destroyed");
}

TEST(Siege, BuildingOnDoesNotHealBattleDamage) {
    GameState g = MakeGame();
    Building* b = PlaceBuilding(g, g.buildingTypes.IndexOf("House"), 5, 5, Team::Player, true);
    Building site(g.buildingTypes.Get(b->typeId), b->typeId, 5, 5, 64.0f, Team::Player, false);
    site.HpValue -= 10;
    for (int i = 0; i < 100; ++i) site.AdvanceConstruction(0.011f);
    EXPECT_TRUE(site.complete);
    EXPECT_EQ(site.HpValue, site.HpMax - 10);
    Building clean(g.buildingTypes.Get(b->typeId), b->typeId, 5, 5, 64.0f, Team::Player, false);
    for (int i = 0; i < 100; ++i) clean.AdvanceConstruction(0.011f);
    EXPECT_EQ(clean.HpValue, clean.HpMax);
}

TEST(Siege, AnUnreachableBuildingIsGivenUp) {
    GameState g = MakeGame();
    const EntityId b = Put(g, Team::Enemy, 9, 14, "House");
    for (int r = 8; r <= 10; ++r) for (int c = 13; c <= 15; ++c) if (r != 9 || c != 14) g.map.data[static_cast<size_t>(r * 30 + c)] = Tile::Water;
    const EntityId u = Add(g, Team::Player, 9, 5);
    Select(g, { u });
    IssueAttackOrder(g, b);
    Play(g, 5.0f);
    EXPECT_FALSE(g.FindUnit(u)->HasTarget());
    const EntityId archer = Add(g, Team::Player, 9, 5, "Archer");
    Select(g, { archer });
    IssueAttackOrder(g, b);
    Play(g, 12.0f);
    EXPECT_LT(g.FindBuilding(b)->HpValue, g.FindBuilding(b)->HpMax) << "cung thủ bắn qua nước được";
}

TEST(Siege, AWarshipShellsABuildingOnTheShore) {
    GameState g = MakeGame();
    for (int r = 0; r < 20; ++r) for (int c = 0; c < 10; ++c) g.map.data[static_cast<size_t>(r * 30 + c)] = Tile::Water;
    const EntityId b = Put(g, Team::Enemy, 9, 11, "House");
    const EntityId ship = Add(g, Team::Player, 3, 3, "Warship");
    Select(g, { ship });
    IssueAttackOrder(g, b);
    Play(g, 15.0f);
    EXPECT_LT(g.FindBuilding(b)->HpValue, g.FindBuilding(b)->HpMax);
}

TEST(Siege, VictoryNeedsTheProductionBuildingsGoneToo) {
    GameState g = MakeGame();
    const EntityId barracks = Put(g, Team::Enemy, 9, 14, "Barracks");
    Put(g, Team::Enemy, 2, 14, "House");
    Add(g, Team::Player, 9, 5);
    const EntityId foe = Add(g, Team::Enemy, 18, 28);
    g.startCount[static_cast<int>(Team::Enemy)] = 1;
    g.FindUnit(foe)->HpValue = 0;
    Play(g, 1.0f);
    EXPECT_EQ(g.result, MatchResult::Playing);
    g.FindBuilding(barracks)->HpValue = 0;
    Play(g, 0.1f);
    EXPECT_EQ(g.result, MatchResult::Victory) << "House không huấn luyện nên không cản";
}
