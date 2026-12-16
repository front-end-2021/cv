#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "TileMap.h"
#include "entity/UnitType.h"
#include "game/Ai.h"
#include "game/Construction.h"
#include "game/PathService.h"
#include "Pathfinder.h"
#include "game/GameState.h"
#include "game/Orders.h"
#include "game/Selection.h"
#include "game/Simulation.h"
#include "game/Wildlife.h"
#include "game/Work.h"
#include "game/World.h"

namespace {
    TileMap MakeMap(int rows, int cols) {
        TileMap m;
        m.rows = rows;
        m.cols = cols;
        m.tileSize = 64.0f;
        m.data.assign(static_cast<size_t>(rows) * static_cast<size_t>(cols), Tile::Grass);
        return m;
    }

    GameState OpenGame(int rows = 20, int cols = 30) {
        GameState g;
        g.map = MakeMap(rows, cols);
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.economyActive = true;
        return g;
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

    EntityId Spawn(GameState& g, Team team, Waypoint p, const char* type) {
        const int idx = g.unitTypes.IndexOf(type);
        EXPECT_GE(idx, 0) << type;
        Unit& u = g.AddUnit(p.x, p.y, team, idx);
        if (team != Team::Player) { u.hasHome = true; u.home = p; }
        return u.id;
    }
    EntityId Animal(GameState& g, Waypoint p, const char* type) { return Spawn(g, Team::Neutral, p, type); }

    Unit& U(GameState& g, EntityId id) { return *g.FindUnit(id); }
    bool Alive(const GameState& g, EntityId id) { const Unit* u = g.FindUnit(id); return u && u->IsAlive(); }
    bool Untouched(const GameState& g, EntityId id) { const Unit* u = g.FindUnit(id); return u && u->IsAlive() && u->HpValue == u->HpMax; }
    float DistToId(const GameState& g, EntityId id, Waypoint p) { const Unit* u = g.FindUnit(id); return u ? std::hypot(u->x - p.x, u->y - p.y) : 1e9f; }

    void Step(GameState& g, int ticks) { for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt); }
    void RunSeconds(GameState& g, float s) { Step(g, static_cast<int>(s * static_cast<float>(kTickRate))); }
    float RunUntil(GameState& g, float maxSeconds, const std::function<bool()>& pred) {
        const int maxTicks = static_cast<int>(maxSeconds * static_cast<float>(kTickRate));
        for (int t = 0; t < maxTicks; ++t) {
            if (pred()) return static_cast<float>(t) * kTickDt;
            StepSimulation(g, kTickDt);
        }
        return pred() ? maxSeconds : -1.0f;
    }

    const ResourceNode* FirstCarcass(const GameState& g) {
        for (const auto& n : g.resources) if (n.carcass) return &n;
        return nullptr;
    }

    int UnitsInsideWalls(const GameState& g) {
        int n = 0;
        for (const auto& u : g.units) if (u.IsAlive() && !g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++n;
        return n;
    }

    std::string FindDataFile(const std::string& rel) {
        for (const char* prefix : { "", "../", "../../", "../../../" }) {
            const std::string p = std::string(prefix) + rel;
            if (std::ifstream(p).good()) return p;
        }
        return "";
    }

    std::string WriteTempMap(const std::string& name, const std::string& text) {
        const std::string path = "wildlife_test_" + name + ".txt";
        std::ofstream(path) << text;
        return path;
    }
}

TEST(WildlifeData, ParsesFoodDecayTemperAndColor) {
    std::istringstream in("[Boar]\nfood = 300\ndecay = 1.5\ntemper = defend\ncolor = 10, 20 30\n[Rat]\n");
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    const UnitType& b = t.Get(t.IndexOf("Boar"));
    EXPECT_EQ(b.food, 300);
    EXPECT_FLOAT_EQ(b.foodDecay, 1.5f);
    EXPECT_EQ(b.temper, Temper::Defend);
    EXPECT_TRUE(b.hasColor);
    EXPECT_EQ(b.colorR, 10); EXPECT_EQ(b.colorG, 20); EXPECT_EQ(b.colorB, 30);
    const UnitType& r = t.Get(t.IndexOf("Rat"));    EXPECT_EQ(r.food, 0);
    EXPECT_EQ(r.temper, Temper::Normal);
    EXPECT_FALSE(r.hasColor);
}

TEST(WildlifeData, RejectsBadValues) {
    const char* bad[] = { "[A]\nfood = -1\n", "[A]\ndecay = -2\n", "[A]\ntemper = angry\n", "[A]\ncolor = 1, 2\n",
                          "[A]\ncolor = 1, 2, 300\n", "[A]\ncolor = 1, 2, 3, 4\n", "[A]\ncolor = red\n" };
    for (const char* text : bad) {
        UnitTypeTable t;
        std::istringstream in(text);
        std::string err;
        EXPECT_FALSE(t.LoadFromStream(in, &err)) << text;
        EXPECT_FALSE(err.empty()) << text;
    }
}

TEST(WildlifeData, ShippedFileHasTheThreeAnimalsLikeTheBuiltIns) {
    const std::string path = FindDataFile("Data/units.txt");
    if (path.empty()) { std::printf("      (skip: Data/units.txt not found)\n"); return; }
    UnitTypeTable file, builtin;
    std::string err;
    ASSERT_TRUE(file.LoadFromFile(path, &err)) << err;
    builtin.LoadBuiltInDefaults();
    struct Want { const char* name; int food; Temper temper; };
    for (const Want& w : { Want{ "Deer", 250, Temper::Flee }, Want{ "Lion", 100, Temper::Normal }, Want{ "Elephant", 500, Temper::Defend } }) {
        for (const UnitTypeTable* t : { &file, &builtin }) {
            const int idx = t->IndexOf(w.name);
            ASSERT_GE(idx, 0) << w.name;
            const UnitType& u = t->Get(idx);
            EXPECT_EQ(u.food, w.food) << w.name;
            EXPECT_EQ(u.temper, w.temper) << w.name;
            EXPECT_GT(u.foodDecay, 0.0f) << w.name << ": thịt phải hao theo thời gian";
            EXPECT_EQ(u.supply, 0) << w.name;
        }
    }
    const UnitType& lion = file.Get(file.IndexOf("Lion"));
    const UnitType& elephant = file.Get(file.IndexOf("Elephant"));
    const UnitType& deer = file.Get(file.IndexOf("Deer"));
    EXPECT_LT(elephant.moveSpeed, lion.moveSpeed);
    EXPECT_LT(elephant.moveSpeed, deer.moveSpeed);
    EXPECT_GT(elephant.hpMax, lion.hpMax);
    EXPECT_GT(lion.damage, 0);
    EXPECT_GT(elephant.damage, 0);
    EXPECT_EQ(deer.damage, 0);
}

TEST(WildlifeMap, AnimalDirectiveSpawnsNeutralUnitsAndSkipsUnknownTypes) {
    std::string text = "@spawn 1.5 1.5 Soldier\n@animal 5.5 5.5 Deer\n@animal 7.5 5.5 Lion\n@animal 9.5 5.5 Dragon\n";
    for (int r = 0; r < 12; ++r) text += "0 0 0 0 0 0 0 0 0 0 0 0\n";
    const std::string path = WriteTempMap("ok", text);
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(path, g.map));
    ASSERT_EQ(g.map.animalSpawns.size(), 3u);
    InitializeWorld(g);
    EXPECT_EQ(g.CountUnits(Team::Neutral, true), 2) << "loại không có thật bị bỏ qua";
    EXPECT_EQ(g.CountUnits(Team::Player, true), 1);
    for (const auto& u : g.units) if (u.team == Team::Neutral) { EXPECT_TRUE(u.IsAnimal()); EXPECT_TRUE(u.hasHome); }
    std::remove(path.c_str());

    const std::string withElephant = WriteTempMap("elephant", "@animal 5.5 5.5 Elephant\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n0 0 0 0 0 0 0 0\n");
    GameState e;
    e.unitTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(withElephant, e.map));
    InitializeWorld(e);
    ASSERT_EQ(e.CountUnits(Team::Neutral, true), 1);
    for (const auto& u : e.units) if (u.team == Team::Neutral) EXPECT_FALSE(u.hasHome) << "voi không nhớ chỗ sinh ra";
    std::remove(withElephant.c_str());

    const std::string bad = WriteTempMap("bad", "@animal 1 1\n0 0\n0 0\n");    TileMap m;
    EXPECT_FALSE(LoadTileMap(bad, m));
    std::remove(bad.c_str());
}

TEST(WildlifeMap, ShippedEconomyMapsHaveAnimalsAtTheirSpots) {
    for (const char* name : { "Maps/Map03.txt", "Maps/Map04.txt" }) {
        const std::string path = FindDataFile(name);
        if (path.empty()) { std::printf("      (skip: %s not found)\n", name); continue; }
        GameState g;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        ASSERT_TRUE(LoadTileMap(path, g.map)) << name;
        InitializeWorld(g);
        int deer = 0, lion = 0, elephant = 0;
        for (const auto& u : g.units) {
            if (u.team != Team::Neutral) continue;
            const std::string& type = g.unitTypes.Get(u.typeId).name;
            deer += type == "Deer"; lion += type == "Lion"; elephant += type == "Elephant";
        }
        EXPECT_GE(deer, 2) << name;
        EXPECT_GE(lion, 1) << name;
        EXPECT_GE(elephant, 1) << name;
        for (const auto& sp : g.map.animalSpawns) {
            bool placed = false;            for (const auto& u : g.units) placed = placed || (u.team == Team::Neutral && std::hypot(u.x - sp.pos.x, u.y - sp.pos.y) < 1.0f);
            EXPECT_TRUE(placed) << name << " " << sp.unitType << " at " << sp.pos.x << "," << sp.pos.y;
        }
        EXPECT_EQ(UnitsInsideWalls(g), 0) << name;
    }
}

TEST(WildlifeTemper, SoldiersDoNotPickFightsWithDeerOrElephants) {
    GameState g = OpenGame();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 8), "Soldier");
    const EntityId grunt = Spawn(g, Team::Enemy, Center(12, 20), "Grunt");
    const EntityId deer = Animal(g, Center(8, 9), "Deer");
    const EntityId elephant = Animal(g, Center(12, 21), "Elephant");
    RunSeconds(g, 3.0f);
    EXPECT_FALSE(U(g, soldier).HasTarget());
    EXPECT_FALSE(U(g, grunt).HasTarget());
    EXPECT_TRUE(Untouched(g, deer));
    EXPECT_TRUE(Untouched(g, elephant));
    EXPECT_TRUE(Untouched(g, soldier)) << "thú hiền không tự gây sự";
}

TEST(WildlifeTemper, ALionHuntsUnitsOfEveryTeam) {
    GameState g = OpenGame();
    const EntityId lion1 = Animal(g, Center(5, 5), "Lion");
    const EntityId worker = Spawn(g, Team::Player, Center(5, 7), "Worker");
    const EntityId lion2 = Animal(g, Center(14, 20), "Lion");
    const EntityId grunt = Spawn(g, Team::Enemy, Center(14, 22), "Grunt");
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return U(g, lion1).attackTargetId == worker && U(g, lion2).attackTargetId == grunt; }), 0.0f);
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return !Untouched(g, worker) && !Untouched(g, grunt); }), 0.0f);
    EXPECT_TRUE(g.hasLastAlert) << "sư tử cắn lính ta cũng là bị tấn công";
}

TEST(WildlifeTemper, SoldiersDefendThemselvesAgainstALion) {
    GameState g = OpenGame();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 8), "Soldier");
    const EntityId lion = Animal(g, Center(8, 11), "Lion");
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return U(g, soldier).attackTargetId == lion; }), 0.0f) << "sư tử không phải thú hiền: lính tự đánh";
}

TEST(WildlifeTemper, AHitDeerRunsAwayAndNeverFightsBack) {
    GameState g = OpenGame(20, 40);
    const Waypoint start = Center(10, 20);
    const EntityId deer = Animal(g, start, "Deer");
    const EntityId archer = Spawn(g, Team::Player, Center(10, 17), "Archer");
    U(g, archer).OrderAttack(deer, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !Untouched(g, deer); }), 0.0f);
    U(g, archer).OrderStop();
    RunSeconds(g, 3.0f);
    ASSERT_TRUE(Alive(g, deer));
    EXPECT_GT(DistToId(g, deer, start), kFleeDistance * 0.6f) << "chạy ra xa";
    EXPECT_GT(U(g, deer).x, start.x) << "chạy về phía ngược với kẻ bắn";
    EXPECT_FALSE(U(g, deer).HasTarget());
    EXPECT_TRUE(Untouched(g, archer));
    const float x = U(g, deer).x;
    RunSeconds(g, 5.0f);
    EXPECT_NEAR(U(g, deer).x, x, 20.0f);
}

namespace {
    bool DeerStartedRunning(GameState& g, EntityId deer) {
        const Unit& d = U(g, deer);
        return d.hasMoveGoal || d.pathPending || !d.path.empty();
    }
}

TEST(WildlifeSpook, ADeerRunsFromAnApproachingUnitAfterARandomDelay) {
    GameState g = OpenGame(20, 40);
    const Waypoint start = Center(10, 20);
    const EntityId deer = Animal(g, start, "Deer");
    Spawn(g, Team::Player, Center(10, 18), "Worker");
    const float t = RunUntil(g, 5.0f, [&] { return DeerStartedRunning(g, deer); });
    ASSERT_GE(t, 0.0f) << "nai phải bỏ chạy khi có unit lại gần";
    EXPECT_GE(t, kSpookDelayMin - 0.01f) << "phản ứng không được sớm hơn " << kSpookDelayMin << "s";
    EXPECT_LE(t, kSpookDelayMax + 0.1f) << "phản ứng không được muộn hơn " << kSpookDelayMax << "s";
    RunSeconds(g, 3.0f);
    EXPECT_GT(U(g, deer).x, start.x + kSpookRadius * 0.5f) << "chạy về phía ngược với unit";
    EXPECT_FALSE(U(g, deer).HasTarget());
}

TEST(WildlifeSpook, TheReactionTimeIsRandomWithinTheRange) {
    std::vector<float> times;
    for (unsigned seed = 1; seed <= 8; ++seed) {
        GameState g = OpenGame(20, 40);
        g.rng.seed(seed);
        const EntityId deer = Animal(g, Center(10, 20), "Deer");
        Spawn(g, Team::Enemy, Center(10, 22), "Grunt");
        const float t = RunUntil(g, 5.0f, [&] { return DeerStartedRunning(g, deer); });
        ASSERT_GE(t, 0.0f) << "seed " << seed;
        EXPECT_GE(t, kSpookDelayMin - 0.01f) << "seed " << seed;
        EXPECT_LE(t, kSpookDelayMax + 0.1f) << "seed " << seed;
        times.push_back(t);
    }
    const auto [lo, hi] = std::minmax_element(times.begin(), times.end());
    EXPECT_GT(*hi - *lo, 0.2f) << "thời gian phản ứng phải ngẫu nhiên, không cố định";
}

TEST(WildlifeSpook, AUnitFarAwayDoesNotSpookTheDeer) {
    GameState g = OpenGame(20, 40);
    const Waypoint start = Center(10, 20);
    const EntityId deer = Animal(g, start, "Deer");
    Spawn(g, Team::Player, Center(10, 16), "Soldier");
    RunSeconds(g, 5.0f);
    EXPECT_FALSE(DeerStartedRunning(g, deer));
    EXPECT_LT(DistToId(g, deer, start), 2.0f);
}

TEST(WildlifeSpook, OtherHarmlessAnimalsDoNotSpookTheDeer) {
    GameState g = OpenGame(20, 40);
    const Waypoint start = Center(10, 20);
    const EntityId deer = Animal(g, start, "Deer");
    Animal(g, Center(10, 21), "Deer");
    Animal(g, Center(11, 20), "Elephant");
    RunSeconds(g, 5.0f);
    EXPECT_FALSE(DeerStartedRunning(g, deer));
    EXPECT_LT(DistToId(g, deer, start), 2.0f);
}

TEST(WildlifeSpook, IfTheUnitLeavesBeforeTheDeerReactsItStaysPut) {
    GameState g = OpenGame(20, 40);
    const Waypoint start = Center(10, 20);
    const EntityId deer = Animal(g, start, "Deer");
    const EntityId w = Spawn(g, Team::Player, Center(10, 18), "Worker");
    Step(g, 2);
    ASSERT_GT(U(g, deer).spookTimer, 0.0f) << "nai đã thấy unit";
    OrderMoveTo(g, U(g, w), Center(10, 2).x, Center(10, 2).y);
    RunSeconds(g, 4.0f);
    EXPECT_FALSE(DeerStartedRunning(g, deer));
    EXPECT_LT(DistToId(g, deer, start), 2.0f);
}

TEST(WildlifeTemper, AnElephantStrikesBackAndChasesFurtherThanUsual) {
    GameState g = OpenGame(20, 40);
    const EntityId elephant = Animal(g, Center(10, 20), "Elephant");
    const EntityId archer = Spawn(g, Team::Player, Center(10, 17), "Archer");
    U(g, archer).OrderAttack(elephant, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !Untouched(g, elephant); }), 0.0f);
    ASSERT_GE(RunUntil(g, 1.0f, [&] { return U(g, elephant).attackTargetId == archer; }), 0.0f);
    U(g, archer).StartMoveOrder(Center(10, 12).x, Center(10, 12).y);
    RunSeconds(g, 2.0f);
    EXPECT_EQ(U(g, elephant).attackTargetId, archer);
    EXPECT_LT(U(g, elephant).x, Center(10, 19).x);
}

TEST(WildlifeTemper, AChasingElephantMarksWhereItStandsAsHomeAndStaysThereAfterwards) {
    GameState g = OpenGame(20, 40);
    const Waypoint born = Center(10, 30);
    const EntityId elephant = Animal(g, born, "Elephant");
    U(g, elephant).hasHome = false;
    const EntityId archer = Spawn(g, Team::Player, Center(10, 27), "Archer");
    U(g, archer).OrderAttack(elephant, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return U(g, elephant).attackTargetId == archer; }), 0.0f);
    U(g, archer).StartMoveOrder(Center(10, 1).x, Center(10, 1).y);
    const float marked = RunUntil(g, 4.0f, [&] { return U(g, elephant).hasHome; });
    ASSERT_GE(marked, 0.0f) << "đang đuổi thì phải nhớ chỗ đứng làm điểm trở về";
    EXPECT_GE(marked, kHomeMarkMin - 0.01f);
    EXPECT_LE(marked, kHomeMarkMax + 0.1f);
    const Waypoint first = U(g, elephant).home;
    EXPECT_LT(first.x, born.x - 64.0f) << "điểm trở về là chỗ đã đuổi tới, không phải chỗ sinh ra";

    const float again = RunUntil(g, kHomeMarkMax + 0.2f, [&] { return U(g, elephant).home.x != first.x; });
    EXPECT_GE(again, kHomeMarkMin - 0.1f) << "đánh dấu lại mỗi 2.1-2.7s";
    U(g, archer).TakeDamage(100000);
    const Waypoint last = U(g, elephant).home;
    RunSeconds(g, 6.0f);
    EXPECT_FALSE(U(g, elephant).HasTarget());
    EXPECT_LT(DistToId(g, elephant, last), kHomeArriveDist + 10.0f);
    EXPECT_GT(DistToId(g, elephant, born), 128.0f) << "không quay về chỗ sinh ra";
}

TEST(WildlifeHunt, AfterEachBiteTheLionLooksAroundLaterAndStopsWhenNobodyIsInSight) {
    GameState g = OpenGame(20, 40);
    const Waypoint born = Center(10, 30);
    const EntityId lion = Animal(g, born, "Lion");
    const EntityId worker = Spawn(g, Team::Player, Center(10, 28), "Worker");
    U(g, worker).HpValue = U(g, worker).HpMax = 100000;
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return !Untouched(g, worker); }), 0.0f);
    Step(g, 1);
    EXPECT_GE(U(g, lion).huntCheckTimer, kHuntCheckMin - 0.05f);
    EXPECT_LE(U(g, lion).huntCheckTimer, kHuntCheckMax);

    RunSeconds(g, kHuntCheckMax + 0.5f);
    EXPECT_EQ(U(g, lion).attackTargetId, worker) << "con mồi còn trong tầm nhìn: săn tiếp";

    U(g, worker).OrderStop();
    U(g, worker).x = Center(10, 2).x;
    U(g, worker).y = Center(10, 2).y;
    const float gaveUp = RunUntil(g, kHuntCheckMax + 0.2f, [&] { return !U(g, lion).HasTarget(); });
    ASSERT_GE(gaveUp, 0.0f) << "không còn ai trong tầm nhìn thì thôi đuổi";
    const Waypoint stop = { U(g, lion).x, U(g, lion).y };
    RunSeconds(g, 5.0f);
    EXPECT_LT(DistToId(g, lion, stop), 4.0f) << "đứng lại tại chỗ, không về chỗ sinh ra";
    EXPECT_FALSE(U(g, lion).HasTarget());
}

TEST(WildlifeHunt, ALionWhosePreyDiesStandsWhereItIs) {
    GameState g = OpenGame(20, 40);
    const Waypoint born = Center(10, 30);
    const EntityId lion = Animal(g, born, "Lion");
    const EntityId worker = Spawn(g, Team::Player, Center(10, 28), "Worker");
    ASSERT_GE(RunUntil(g, 4.0f, [&] { return !Untouched(g, worker); }), 0.0f);
    U(g, worker).TakeDamage(100000);
    RunSeconds(g, 0.5f);
    const Waypoint stop = { U(g, lion).x, U(g, lion).y };
    ASSERT_GT(DistToId(g, lion, born), kHomeArriveDist);
    RunSeconds(g, kHuntCheckMax + 3.0f);
    EXPECT_LT(DistToId(g, lion, stop), 4.0f) << "không đi về chỗ sinh ra";
    EXPECT_LT(U(g, lion).huntCheckTimer, 0.0f);
}

TEST(WildlifeTemper, AnElephantIsSlowerThanTheUnitsHuntingIt) {
    GameState g = OpenGame();
    const EntityId elephant = Animal(g, Center(5, 5), "Elephant");
    const EntityId soldier = Spawn(g, Team::Player, Center(15, 5), "Soldier");
    EXPECT_LT(U(g, elephant).MoveSpeed, U(g, soldier).MoveSpeed);
}

TEST(WildlifeCarcass, AKilledDeerLeavesABlockingFoodCarcassWhereItFell) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    U(g, deer).TakeDamage(1000, kNoEntity);
    Step(g, 1);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    EXPECT_EQ(c->kind, ResourceKind::Food);
    EXPECT_EQ(c->amount, 250);
    EXPECT_EQ(c->fp.row, 8);
    EXPECT_EQ(c->fp.col, 10);
    EXPECT_TRUE(g.map.IsOccupied(8, 10)) << "xác chiếm ô như cây";
    EXPECT_FALSE(g.map.IsWalkableTile(8, 10));
    EXPECT_FALSE(g.map.BlocksSight(8, 10)) << "xác nằm bẹp trên đất, không che tầm nhìn";
    Step(g, 30);
    int carcasses = 0;
    for (const auto& n : g.resources) carcasses += n.carcass;
    EXPECT_EQ(carcasses, 1);
}

TEST(WildlifeCarcass, FoodDecaysOverTimeAndTheCarcassDisappears) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    const float decay = U(g, deer).foodDecay;
    U(g, deer).HpValue = 0;
    Step(g, 1);
    ASSERT_TRUE(FirstCarcass(g) != nullptr);
    RunSeconds(g, 20.0f);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    EXPECT_NEAR(c->amount, 250 - static_cast<int>(decay * 20.0f), 1);
    const EntityId lion = Animal(g, Center(4, 4), "Lion");
    U(g, lion).HpValue = 0;
    Step(g, 1);
    const float lifetime = 100.0f / decay;
    RunSeconds(g, lifetime + 1.0f);
    for (const auto& n : g.resources) EXPECT_FALSE(n.carcass && n.maxAmount == 100) << "xác sư tử phải thối hết";
}

TEST(WildlifeCarcass, TwoAnimalsFallingOnTheSameTileGetSeparateTiles) {
    GameState g = OpenGame();
    const EntityId a = Animal(g, Center(8, 10), "Deer");
    const EntityId b = Animal(g, { Center(8, 10).x + 5.0f, Center(8, 10).y }, "Elephant");
    U(g, a).HpValue = 0;
    U(g, b).HpValue = 0;
    Step(g, 1);
    std::vector<const ResourceNode*> cs;
    for (const auto& n : g.resources) if (n.carcass) cs.push_back(&n);
    ASSERT_EQ(cs.size(), 2u);
    EXPECT_FALSE(cs[0]->fp.row == cs[1]->fp.row && cs[0]->fp.col == cs[1]->fp.col);
}

TEST(WildlifeCarcass, WorkersGatherMeatAndBringItHomeAsFood) {
    GameState g = OpenGame();
    ASSERT_TRUE(PlaceBuilding(g, g.buildingTypes.IndexOf("Townhall"), 2, 2, Team::Player, true));
    const EntityId deer = Animal(g, Center(5, 10), "Deer");
    U(g, deer).HpValue = 0;
    Step(g, 1);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    const EntityId carcass = c->id;
    const EntityId worker = Spawn(g, Team::Player, Center(6, 6), "Worker");
    ASSERT_TRUE(OrderGather(U(g, worker), carcass));
    ASSERT_GE(RunUntil(g, 40.0f, [&] { return g.Food(Team::Player) > 0; }), 0.0f);
    EXPECT_GE(g.Food(Team::Player), U(g, worker).carryCapacity);
    EXPECT_EQ(g.Gold(Team::Player), 0);
}

TEST(WildlifeCarcass, AWorkerThatKillsADeerStartsButcheringIt) {
    GameState g = OpenGame(20, 40);
    ASSERT_TRUE(PlaceBuilding(g, g.buildingTypes.IndexOf("Townhall"), 2, 2, Team::Player, true));
    const EntityId deer = Animal(g, Center(8, 12), "Deer");
    const EntityId worker = Spawn(g, Team::Player, Center(8, 10), "Worker");
    U(g, worker).OrderAttack(deer, false);
    ASSERT_GE(RunUntil(g, 60.0f, [&] { return !Alive(g, deer); }), 0.0f) << "thợ (nhanh hơn nai) đuổi kịp và giết được";
    Step(g, 2);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    EXPECT_EQ(U(g, worker).job.kind, JobKind::Gather);
    EXPECT_EQ(U(g, worker).job.target, c->id);
    ASSERT_GE(RunUntil(g, 60.0f, [&] { return g.Food(Team::Player) > 0; }), 0.0f);
}

TEST(WildlifeCarcass, AnimalsKilledBySoldiersRotAtOnce) {
    for (const char* killerType : { "Archer", "Soldier" }) {
        GameState g = OpenGame(20, 40);
        const EntityId deer = Animal(g, Center(8, 14), "Deer");
        const EntityId killer = Spawn(g, Team::Player, Center(8, 11), killerType);
        const EntityId worker = Spawn(g, Team::Player, Center(3, 3), "Worker");
        U(g, killer).OrderAttack(deer, false);
        ASSERT_GE(RunUntil(g, 30.0f, [&] { return !Alive(g, deer); }), 0.0f) << killerType;
        RunSeconds(g, 1.0f);
        EXPECT_TRUE(FirstCarcass(g) == nullptr) << killerType << ": quân giết thì xác thối luôn";
        EXPECT_EQ(U(g, worker).job.kind, JobKind::None) << killerType;
    }
}

TEST(WildlifeCarcass, AnEnemyGruntKillRotsTooButAnUnknownDeathDoesNot) {
    GameState g = OpenGame();
    const EntityId elephant = Animal(g, Center(8, 12), "Elephant");
    const EntityId grunt = Spawn(g, Team::Enemy, Center(8, 11), "Grunt");
    U(g, elephant).HpValue = 1;
    U(g, grunt).OrderAttack(elephant, false);
    ASSERT_GE(RunUntil(g, 5.0f, [&] { return !Alive(g, elephant); }), 0.0f);
    Step(g, 2);
    EXPECT_TRUE(FirstCarcass(g) == nullptr);
    const EntityId deer = Animal(g, Center(3, 3), "Deer");
    U(g, deer).HpValue = 0;    Step(g, 1);
    EXPECT_TRUE(FirstCarcass(g) != nullptr);
}

TEST(WildlifeCarcass, AnArrowStillInFlightWhenTheArcherVanishesStillRotsTheKill) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(8, 14), "Deer");
    const EntityId archer = Spawn(g, Team::Player, Center(8, 11), "Archer");
    U(g, deer).HpValue = 1;
    U(g, archer).OrderAttack(deer, false);
    ASSERT_GE(RunUntil(g, 3.0f, [&] { return !g.projectiles.empty(); }), 0.0f);
    g.units.erase(g.units.begin() + (g.FindUnit(archer) - g.units.data()));    ASSERT_GE(RunUntil(g, 2.0f, [&] { return !Alive(g, deer); }), 0.0f);
    Step(g, 1);
    EXPECT_TRUE(FirstCarcass(g) == nullptr);
}

TEST(WildlifeHunt, ALionHuntsDeerAndTheCarcassStaysFresh) {
    GameState g = OpenGame(20, 40);
    const EntityId lion = Animal(g, Center(10, 18), "Lion");
    const EntityId deer = Animal(g, Center(10, 20), "Deer");
    ASSERT_GE(RunUntil(g, 2.0f, [&] { return U(g, lion).attackTargetId == deer; }), 0.0f) << "sư tử tự săn nai dù cùng phe";
    ASSERT_GE(RunUntil(g, 20.0f, [&] { return !Alive(g, deer); }), 0.0f) << "nai chạy nhưng sư tử nhanh hơn";
    Step(g, 1);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr) << "thú săn thú: xác không thối";
    EXPECT_GE(c->amount, 245);
    Step(g, 2);
    EXPECT_FALSE(U(g, lion).HasTarget());
}

TEST(WildlifeHunt, LionsLeaveElephantsAndOtherLionsAlone) {
    GameState g = OpenGame();
    const EntityId lion = Animal(g, Center(8, 8), "Lion");
    const EntityId elephant = Animal(g, Center(8, 10), "Elephant");
    const EntityId lion2 = Animal(g, Center(10, 8), "Lion");
    RunSeconds(g, 3.0f);
    EXPECT_FALSE(U(g, lion).HasTarget());
    EXPECT_FALSE(U(g, lion2).HasTarget());
    EXPECT_TRUE(Untouched(g, elephant));
}

TEST(WildlifeHunt, SoldiersStillDoNotHuntDeerOnTheirOwn) {
    GameState g = OpenGame();
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 8), "Soldier");
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    RunSeconds(g, 2.0f);
    EXPECT_FALSE(U(g, soldier).HasTarget());
    EXPECT_TRUE(Untouched(g, deer));
}

TEST(WildlifeCarcass, NothingCanBeBuiltOnACarcassAndTheTileFreesWhenItRotsAway) {
    GameState g = OpenGame();
    g.Gold(Team::Player) = 1000;
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    U(g, deer).HpValue = 0;
    Step(g, 1);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    const int house = g.buildingTypes.IndexOf("House");    EXPECT_EQ(CheckPlacement(g, house, 8, 10, Team::Player, false), PlaceResult::Occupied);
    EXPECT_EQ(CheckPlacement(g, house, 5, 5, Team::Player, false), PlaceResult::Ok) << "chỗ khác vẫn xây được";
    const_cast<ResourceNode*>(c)->amount = 1;
    RunSeconds(g, 3.0f);
    EXPECT_TRUE(FirstCarcass(g) == nullptr);
    EXPECT_FALSE(g.map.IsOccupied(8, 10));
    EXPECT_EQ(CheckPlacement(g, house, 7, 9, Team::Player, false), PlaceResult::Ok);
}

TEST(WildlifeCarcass, UnitsWalkAroundACarcass) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    U(g, deer).HpValue = 0;
    Step(g, 1);
    ASSERT_TRUE(g.map.IsOccupied(8, 10));
    const EntityId soldier = Spawn(g, Team::Player, Center(8, 6), "Soldier");
    OrderMoveTo(g, U(g, soldier), Center(8, 14).x, Center(8, 14).y);
    for (int t = 0; t < 4 * kTickRate; ++t) {
        StepSimulation(g, kTickDt);
        const Unit& s = U(g, soldier);
        ASSERT_TRUE(g.map.CanBoxStandAt(s.x, s.y, kSquareSize)) << "tick " << t;
    }
    EXPECT_LT(DistToId(g, soldier, Center(8, 14)), 48.0f);
}

TEST(WildlifeCarcass, ACarcassIsNotDroppedOnUnitsStandingThere) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(8, 10), "Deer");
    const EntityId soldier = Spawn(g, Team::Player, { Center(8, 10).x + 12.0f, Center(8, 10).y }, "Soldier");    U(g, soldier).OrderHold();
    U(g, deer).HpValue = 0;
    Step(g, 1);
    const ResourceNode* c = FirstCarcass(g);
    ASSERT_TRUE(c != nullptr);
    EXPECT_FALSE(c->fp.row == 8 && c->fp.col == 10) << "ô có lính đứng: dời sang ô bên cạnh";
    EXPECT_LE(std::abs(c->fp.row - 8) + std::abs(c->fp.col - 10), 3);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(WildlifeCarcass, ACarcassNeverPlugsANarrowPassage) {
    GameState g = OpenGame(16, 30);
    for (int r = 0; r < 16; ++r) {
        for (int c = 8; c <= 20; ++c) {
            if (r != 8) g.map.data[static_cast<size_t>(r) * 30 + static_cast<size_t>(c)] = Tile::Rock;
        }
    }
    const EntityId deer = Animal(g, Center(8, 14), "Deer");
    U(g, deer).HpValue = 0;
    Step(g, 1);
    for (int c = 8; c <= 20; ++c) EXPECT_FALSE(g.map.IsOccupied(8, c)) << "col " << c;
    EXPECT_TRUE(FirstCarcass(g) == nullptr) << "không có ô nào hợp trong bán kính: mất xác còn hơn chặn đường";
    const std::vector<Waypoint> path = Pathfinder::FindPath(g.map, Center(8, 2).x, Center(8, 2).y, Center(8, 26).x, Center(8, 26).y);
    ASSERT_FALSE(path.empty());
    EXPECT_LT(std::hypot(path.back().x - Center(8, 26).x, path.back().y - Center(8, 26).y), 1.0f);
}

TEST(WildlifeCarcass, KillingAnimalsInAFightNeverTrapsAnyone) {
    GameState g = OpenGame();
    const EntityId elephant = Animal(g, Center(8, 12), "Elephant");
    U(g, elephant).HpValue = 12;
    std::vector<EntityId> workers;
    for (int i = 0; i < 6; ++i) workers.push_back(Spawn(g, Team::Player, Center(5 + i, 8), "Worker"));
    for (EntityId w : workers) U(g, w).OrderAttack(elephant, false);
    ASSERT_GE(RunUntil(g, 60.0f, [&] { return !Alive(g, elephant); }), 0.0f);
    for (int t = 0; t < kTickRate; ++t) {
        StepSimulation(g, kTickDt);
        ASSERT_EQ(UnitsInsideWalls(g), 0) << "tick " << t;
    }
    EXPECT_TRUE(FirstCarcass(g) != nullptr);
}

TEST(WildlifeRules, AnimalsDoNotCountForVictory) {
    GameState g = OpenGame();
    Spawn(g, Team::Player, Center(2, 2), "Soldier");
    const EntityId grunt = Spawn(g, Team::Enemy, Center(15, 25), "Grunt");
    Animal(g, Center(10, 10), "Elephant");
    g.startCount[static_cast<int>(Team::Player)] = 1;
    g.startCount[static_cast<int>(Team::Enemy)] = 1;
    U(g, grunt).HpValue = 0;
    RunSeconds(g, 1.0f);
    EXPECT_EQ(g.result, MatchResult::Victory) << "voi còn sống không cản chiến thắng";
}

TEST(WildlifeRules, AnimalsCannotBeSelected) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(5, 5), "Deer");
    EXPECT_FALSE(SelectOnlyUnit(g, deer));
    BeginSelection(g, 0.0f, 0.0f);    UpdateSelection(g, 800.0f, 800.0f);
    EndSelection(g);
    EXPECT_FALSE(U(g, deer).selected);
}

TEST(WildlifeRules, RightClickingAnAnimalIsAHuntOrder) {
    GameState g = OpenGame();
    const EntityId deer = Animal(g, Center(5, 9), "Deer");
    const EntityId soldier = Spawn(g, Team::Player, Center(5, 5), "Soldier");
    U(g, soldier).selected = true;
    Unit* hit = FindEnemyAt(g, Center(5, 9).x, Center(5, 9).y);
    ASSERT_TRUE(hit != nullptr);
    EXPECT_EQ(hit->id, deer);
    IssueAttackOrder(g, deer);
    EXPECT_EQ(U(g, soldier).attackTargetId, deer);
    ASSERT_GE(RunUntil(g, 20.0f, [&] { return !Alive(g, deer); }), 0.0f);
}

TEST(WildlifeHunt, AWorkerThrowsJavelinsAtAnimalsFromAfar) {
    GameState g = OpenGame(20, 40);
    const EntityId deer = Animal(g, Center(8, 14), "Deer");
    const EntityId worker = Spawn(g, Team::Player, Center(8, 10), "Worker");
    const Unit& w = U(g, worker);
    EXPECT_TRUE(w.ThrowsAt(U(g, deer)));
    EXPECT_GT(w.RangeAgainst(U(g, deer)), w.Range);
    U(g, worker).OrderAttack(deer, false);
    bool thrown = false;
    float closest = 1e9f;
    ASSERT_GE(RunUntil(g, 6.0f, [&] {
        for (const auto& p : g.projectiles) if (p.shooterId == worker) thrown = true;
        if (Alive(g, deer)) closest = std::min(closest, U(g, worker).HitGapTo(U(g, deer)));
        return !Untouched(g, deer);
    }), 0.0f);
    EXPECT_TRUE(thrown) << "trúng thú bằng phi lao, không phải chém";
    EXPECT_GT(closest, U(g, worker).Range + 30.0f) << "ném từ xa, không cần lại sát";
}

TEST(WildlifeHunt, AWorkerStillFightsAGruntUpClose) {
    GameState g = OpenGame(20, 40);
    const EntityId grunt = Spawn(g, Team::Enemy, Center(8, 13), "Grunt");
    const EntityId worker = Spawn(g, Team::Player, Center(8, 10), "Worker");
    EXPECT_FALSE(U(g, worker).ThrowsAt(U(g, grunt)));
    EXPECT_EQ(U(g, worker).RangeAgainst(U(g, grunt)), U(g, worker).Range);
    U(g, worker).OrderAttack(grunt, false);
    U(g, grunt).OrderHold();
    U(g, grunt).Damage = 0;
    bool thrown = false;
    ASSERT_GE(RunUntil(g, 8.0f, [&] {
        for (const auto& p : g.projectiles) if (p.shooterId == worker) thrown = true;
        return U(g, grunt).HpValue < U(g, grunt).HpMax;
    }), 0.0f);
    EXPECT_FALSE(thrown) << "đánh Grunt bằng đòn gần";
    EXPECT_LE(U(g, worker).HitGapTo(U(g, grunt)), U(g, worker).Range + 30.0f);
}

TEST(WildlifeHunt, TheShippedWorkerHasAJavelin) {
    UnitTypeTable file;
    const std::string path = FindDataFile("Data/units.txt");
    if (path.empty()) { std::printf("      (skip: Data/units.txt not found)\n"); return; }
    std::string err;
    ASSERT_TRUE(file.LoadFromFile(path, &err)) << err;
    const UnitType& w = file.Get(file.IndexOf("Worker"));
    EXPECT_GT(w.huntRange, w.range);
    EXPECT_GT(w.huntProjectile, 0.0f);
    EXPECT_EQ(w.projectileSpeed, 0.0f) << "vẫn là lính đánh gần";
}
