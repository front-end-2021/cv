#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "FlowField.h"
#include "Pathfinder.h"
#include "TileMap.h"
#include "entity/BuildingType.h"
#include "entity/UnitType.h"
#include "game/Ai.h"
#include "game/Ages.h"
#include "game/Commands.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/GameState.h"
#include "game/Hud.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Production.h"
#include "game/Selection.h"
#include "game/Simulation.h"
#include "game/Work.h"
#include "game/World.h"

namespace {
    struct Rng {
        std::uint32_t s;
        explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
        std::uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int Int(int lo, int hi) { return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1)); }
        bool Chance(int percent) { return Int(1, 100) <= percent; }
    };

    TileMap MakeMap(const std::vector<std::string>& rows) {
        TileMap m;
        m.rows = static_cast<int>(rows.size());
        m.cols = static_cast<int>(rows[0].size());
        m.tileSize = 64.0f;
        for (const auto& line : rows) {
            for (char c : line) m.data.push_back(c == '#' ? Tile::Rock : c == '~' ? Tile::Water : c == ',' ? Tile::Dirt : c == 's' ? Tile::Desert : Tile::Grass);
        }
        return m;
    }

    std::vector<std::string> Blank(int rows, int cols, char fill = '.') {
        return std::vector<std::string>(static_cast<size_t>(rows), std::string(static_cast<size_t>(cols), fill));
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

    GameState MakeGame(const TileMap& map, int gold = 1000) {
        GameState g;
        g.map = map;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.economyActive = true;
        g.Gold(Team::Player) = gold;
        return g;
    }

    GameState OpenGame(int rows = 16, int cols = 24, int gold = 1000) { return MakeGame(MakeMap(Blank(rows, cols)), gold); }

    int UnitIdx(const GameState& g, const char* name) { return g.unitTypes.IndexOf(name); }
    int BuildIdx(const GameState& g, const char* name) { return g.buildingTypes.IndexOf(name); }

    Unit& AddUnit(GameState& g, Team team, Waypoint p, const char* type) {
        return g.AddUnit(p.x, p.y, team, UnitIdx(g, type));
    }

    Building& Prebuilt(GameState& g, const char* type, int row, int col, Team team = Team::Player) {
        PlaceResult r = PlaceResult::Ok;
        Building* b = PlaceBuilding(g, BuildIdx(g, type), row, col, team, true, &r);
        EXPECT_TRUE(b != nullptr) << "prebuilt " << type << " failed, result " << static_cast<int>(r);
        return *g.FindBuilding(b ? b->id : g.buildings.back().id);
    }

    ResourceNode& Mine(GameState& g, int row, int col, int amount) { return g.AddResource(row, col, amount); }

    void Run(GameState& g, int ticks) { for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt); }
    void RunSeconds(GameState& g, float seconds) { Run(g, static_cast<int>(seconds * static_cast<float>(kTickRate))); }

    float RunUntil(GameState& g, float maxSeconds, const std::function<bool()>& pred) {
        const int maxTicks = static_cast<int>(maxSeconds * static_cast<float>(kTickRate));
        for (int t = 0; t < maxTicks; ++t) {
            if (pred()) return static_cast<float>(t) * kTickDt;
            StepSimulation(g, kTickDt);
        }
        return pred() ? maxSeconds : -1.0f;
    }

    int UnitsInsideWalls(const GameState& g) {
        int n = 0;
        for (const auto& u : g.units) if (u.IsAlive() && !g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++n;
        return n;
    }

    bool DenseSafe(const TileMap& m, Waypoint a, Waypoint b) {
        const float len = std::hypot(b.x - a.x, b.y - a.y);
        const int n = std::max(1, static_cast<int>(std::ceil(len)));
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            if (!m.CanBoxStandAt(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, kSquareSize)) return false;
        }
        return true;
    }

    bool OccupancyConsistent(const GameState& g) {
        std::vector<char> expected(g.map.data.size(), 0);
        auto mark = [&](const Footprint& fp) {
            for (int r = fp.row; r < fp.row + fp.h; ++r)
                for (int c = fp.col; c < fp.col + fp.w; ++c)
                    if (r >= 0 && c >= 0 && r < g.map.rows && c < g.map.cols) {
                        char& cell = expected[static_cast<size_t>(r) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(c)];
                        if (cell) return false;                        cell = 1;
                    }
            return true;
            };
        for (const auto& b : g.buildings) if (!mark(b.fp)) return false;
        for (const auto& n : g.resources) if (!mark(n.fp)) return false;
        for (int r = 0; r < g.map.rows; ++r)
            for (int c = 0; c < g.map.cols; ++c)
                if (g.map.IsOccupied(r, c) != (expected[static_cast<size_t>(r) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(c)] != 0)) return false;
        return true;
    }

    bool IdsUniqueAndSorted(const GameState& g) {
        std::set<EntityId> seen;
        auto check = [&](const auto& list) {
            EntityId prev = 0;
            for (const auto& e : list) {
                if (e.id == kNoEntity || e.id <= prev || !seen.insert(e.id).second) return false;
                prev = e.id;
            }
            return true;
            };
        return check(g.units) && check(g.buildings) && check(g.resources);
    }

    std::string WriteTempMap(const std::string& name, const std::string& content) {
        const std::filesystem::path p = std::filesystem::temp_directory_path() / ("minirts_econ_" + name + ".txt");
        std::ofstream(p) << content;
        return p.string();
    }

    std::string FindDataFile(const std::string& relative) {
        const char* prefixes[] = { "", "../", "../../", "../../../" };
        for (const char* pre : prefixes) {
            const std::string path = std::string(pre) + relative;
            if (std::ifstream(path).good()) return path;
        }
        return "";
    }

    constexpr const char* kBlankRows10 = "0 0 0 0 0 0 0 0 0 0\n";
    std::string MapText(const std::string& directives, int rows = 10, int cols = 10) {
        std::string text = directives + "\n";
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) text += (c ? " 0" : "0");
            text += "\n";
        }
        return text;
    }
}

TEST(TileMapOccupancy, BlocksWalkabilityButNotTerrain) {
    TileMap m = MakeMap(Blank(6, 6));
    m.SetFootprintOccupied(1, 1, 2, 3, true);
    for (int r = 0; r < 6; ++r) {
        for (int c = 0; c < 6; ++c) {
            const bool inside = (r >= 1 && r < 4 && c >= 1 && c < 3);
            EXPECT_EQ(m.IsOccupied(r, c), inside);
            EXPECT_EQ(m.IsWalkableTile(r, c), !inside);
            EXPECT_TRUE(m.IsTerrainWalkable(r, c));        }
    }
    const Waypoint inside = Center(2, 1), outside = Center(2, 4);
    EXPECT_FALSE(m.CanBoxStandAt(inside.x, inside.y, kSquareSize));
    EXPECT_TRUE(m.CanBoxStandAt(outside.x, outside.y, kSquareSize));
    EXPECT_FALSE(m.IsWalkableWorld(inside.x, inside.y));

    m.SetFootprintOccupied(1, 1, 2, 3, false);
    EXPECT_TRUE(m.IsWalkableTile(2, 1));
    EXPECT_TRUE(m.CanBoxStandAt(inside.x, inside.y, kSquareSize));
}

TEST(TileMapOccupancy, RockAndWaterStayBlockedWhenUnoccupied) {
    TileMap m = MakeMap({ ".~#", "...", "..." });
    m.SetOccupied(1, 1, true);
    m.SetOccupied(1, 1, false);
    EXPECT_FALSE(m.IsTerrainWalkable(0, 1));
    EXPECT_FALSE(m.IsTerrainWalkable(0, 2));
    EXPECT_FALSE(m.IsWalkableTile(0, 1));    EXPECT_TRUE(m.IsWalkableTile(1, 1));
}

TEST(TileMapOccupancy, EmptyOverlayAndOutOfRangeAreSafe) {
    TileMap m = MakeMap(Blank(4, 4));
    EXPECT_TRUE(m.occupied.empty());
    EXPECT_FALSE(m.IsOccupied(0, 0));
    EXPECT_FALSE(m.IsOccupied(-1, 0));
    EXPECT_FALSE(m.IsOccupied(0, 99));
    m.SetOccupied(-1, 0, true);    m.SetOccupied(0, 99, true);
    EXPECT_TRUE(m.occupied.empty());
    m.SetFootprintOccupied(2, 2, 5, 5, true);    EXPECT_EQ(m.occupied.size(), m.data.size());
    EXPECT_TRUE(m.IsOccupied(3, 3));
    EXPECT_FALSE(m.IsOccupied(1, 1));
    m.ClearOccupancy();
    EXPECT_FALSE(m.IsOccupied(3, 3));
    EXPECT_TRUE(m.IsWalkableTile(3, 3));
}

TEST(TileMapOccupancy, OverlayIsCopiedWithTheMap) {
    TileMap a = MakeMap(Blank(4, 4));
    a.SetOccupied(1, 1, true);
    TileMap b = a;
    EXPECT_TRUE(b.IsOccupied(1, 1));
    b.SetOccupied(1, 1, false);
    EXPECT_TRUE(a.IsOccupied(1, 1));}

TEST(OccupancyPathing, PathGoesAroundBuilding) {
    TileMap m = MakeMap(Blank(9, 12));
    const Waypoint start = Center(3, 1), goal = Center(3, 10);

    const PathResult open = Pathfinder::Find(m, start.x, start.y, goal.x, goal.y);
    ASSERT_FALSE(open.points.empty());
    EXPECT_EQ(open.points.size(), 1u);
    m.SetFootprintOccupied(0, 5, 2, 7, true);    const PathResult around = Pathfinder::Find(m, start.x, start.y, goal.x, goal.y);
    ASSERT_FALSE(around.points.empty());
    EXPECT_FALSE(around.partial);
    Waypoint prev = start;
    for (const auto& p : around.points) {
        EXPECT_TRUE(DenseSafe(m, prev, p)) << "segment crosses the building";
        prev = p;
    }
    EXPECT_NEAR(around.points.back().x, goal.x, 0.01f);
    float lowest = 0.0f;
    for (const auto& p : around.points) lowest = std::max(lowest, p.y);
    EXPECT_GE(lowest, 7.0f * 64.0f);
}

TEST(OccupancyPathing, GoalInsideBuildingSnapsToAdjacentTile) {
    TileMap m = MakeMap(Blank(10, 10));
    m.SetFootprintOccupied(4, 4, 3, 3, true);
    const Waypoint start = Center(1, 1);
    const Waypoint inside = Center(5, 5);
    const PathResult res = Pathfinder::Find(m, start.x, start.y, inside.x, inside.y);
    ASSERT_FALSE(res.points.empty());
    const Waypoint end = res.points.back();
    EXPECT_TRUE(m.IsWalkableWorld(end.x, end.y));
    const Footprint fp = Footprint::Make(4, 4, 3, 3, 64.0f);
    EXPECT_LE(fp.DistanceToPoint(end.x, end.y), 64.0f);
    EXPECT_FALSE(fp.ContainsPoint(end.x, end.y));
}

TEST(OccupancyPathing, EnclosedRegionIsPartial) {
    TileMap m = MakeMap(Blank(9, 9));
    m.SetFootprintOccupied(3, 3, 3, 3, true);
    m.SetOccupied(4, 4, false);    const Waypoint start = Center(0, 0), inner = Center(4, 4);
    const PathResult res = Pathfinder::Find(m, start.x, start.y, inner.x, inner.y);
    EXPECT_TRUE(res.partial);
    for (const auto& p : res.points) EXPECT_FALSE(Footprint::Make(3, 3, 3, 3, 64.0f).ContainsPoint(p.x, p.y));
}

TEST(OccupancyPathing, FlowFieldAvoidsOccupiedTiles) {
    TileMap m = MakeMap(Blank(8, 8));
    m.SetFootprintOccupied(2, 3, 4, 2, true);
    FlowField field;
    ASSERT_TRUE(field.Build(m, 6, 6, {}));
    EXPECT_FALSE(field.Reaches(2, 3));    EXPECT_TRUE(field.Reaches(0, 0));
    std::vector<Waypoint> path;
    ASSERT_TRUE(field.ExtractPath(0, 4, path));
    for (const auto& p : path) EXPECT_TRUE(m.IsWalkableWorld(p.x, p.y));
    FlowField bad;
    EXPECT_FALSE(bad.Build(m, 2, 3, {}));
}

TEST(OccupancyPathing, UnitsCannotWalkIntoBuilding) {
    GameState g = OpenGame(8, 14);
    Prebuilt(g, "House", 3, 6);    Unit& u = AddUnit(g, Team::Player, Center(3, 1), "Soldier");
    const EntityId id = u.id;
    OrderMoveTo(g, u, Center(3, 11).x, Center(3, 11).y);
    int bad = 0;
    const float t = RunUntil(g, 30.0f, [&] {
        bad += UnitsInsideWalls(g);
        const Unit* v = g.FindUnit(id);
        return !v->hasMoveGoal && v->path.empty() && !v->pathPending;
        });
    EXPECT_GE(t, 0.0f);
    EXPECT_EQ(bad, 0);
    EXPECT_NEAR(g.FindUnit(id)->x, Center(3, 11).x, 6.0f);
}

TEST(UnitTypeEconomy, ParsesNewKeys) {
    std::istringstream in("[Peon]\nhp = 40\ncost = 55\nsupply = 2\ntraintime = 7.5\nbuildspeed = 150\ncarry = 12\n");
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    const UnitType& u = t.Get(0);
    EXPECT_EQ(u.cost, 55);
    EXPECT_EQ(u.supply, 2);
    EXPECT_FLOAT_EQ(u.trainTime, 7.5f);
    EXPECT_EQ(u.buildSpeed, 150);
    EXPECT_EQ(u.carry, 12);
}

TEST(UnitTypeEconomy, DefaultsForUnlistedKeys) {
    std::istringstream in("[Plain]\nhp = 10\n");
    UnitTypeTable t;
    ASSERT_TRUE(t.LoadFromStream(in));
    EXPECT_EQ(t.Get(0).cost, 0);
    EXPECT_EQ(t.Get(0).supply, 1);
    EXPECT_EQ(t.Get(0).buildSpeed, 0);    EXPECT_GT(t.Get(0).trainTime, 0.0f);
}

TEST(UnitTypeEconomy, RejectsBadValuesAndKeepsOldTable) {
    UnitTypeTable t;
    t.LoadBuiltInDefaults();
    const int before = t.Count();
    const char* bad[] = {
        "[A]\ncost = -1\n", "[A]\nsupply = -2\n", "[A]\ntraintime = 0\n", "[A]\ntraintime = -3\n",
        "[A]\nbuildspeed = -1\n", "[A]\ncarry = 0\n", "[A]\ncost = abc\n", "[A]\ncost = 5\ncost = 6\n",
    };
    for (const char* text : bad) {
        std::istringstream in(text);
        std::string err;
        EXPECT_FALSE(t.LoadFromStream(in, &err)) << text;
        EXPECT_FALSE(err.empty());
        EXPECT_EQ(t.Count(), before) << "bảng cũ phải giữ nguyên";
    }
}

TEST(UnitTypeEconomy, ApplyTypeCopiesEconomyStats) {
    GameState g = OpenGame();
    Unit& w = AddUnit(g, Team::Player, Center(2, 2), "Worker");
    EXPECT_TRUE(w.IsWorker());
    EXPECT_EQ(w.Cost, g.unitTypes.Get(UnitIdx(g, "Worker")).cost);
    EXPECT_EQ(w.Supply, 1);
    EXPECT_GT(w.BuildSpeed, 0);
    EXPECT_GT(w.carryCapacity, 0);
    EXPECT_EQ(w.job.kind, JobKind::None);
    Unit& s = AddUnit(g, Team::Player, Center(4, 4), "Soldier");
    EXPECT_FALSE(s.IsWorker());
    EXPECT_EQ(s.Cost, 3);
}

TEST(UnitTypeEconomy, WorkerNeverAutoFights) {
    GameState g = OpenGame();
    const EntityId id = AddUnit(g, Team::Player, Center(5, 5), "Worker").id;
    AddUnit(g, Team::Enemy, Center(5, 6), "Grunt");    RunSeconds(g, 1.0f);
    EXPECT_FALSE(g.FindUnit(id)->HasTarget());
}

TEST(BuildingData, ParsesAFullFile) {
    std::istringstream in(
        "# ghi chú\n"
        "[Keep]\nwidth = 4\nheight = 3\nhp = 900\narmor = 3\ncost = 250\nbuildtime = 45.5\nsupply = 12\ndropoff = yes\n"
        "produces = Worker, Soldier  Grunt\n"
        "[Hut]\n");
    BuildingTypeTable t;
    std::string err;
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    ASSERT_EQ(t.Count(), 2);
    const BuildingType& k = t.Get(t.IndexOf("Keep"));
    EXPECT_EQ(k.width, 4);
    EXPECT_EQ(k.height, 3);
    EXPECT_EQ(k.hpMax, 900);
    EXPECT_EQ(k.armor, 3);
    EXPECT_EQ(k.cost, 250);
    EXPECT_FLOAT_EQ(k.buildTime, 45.5f);
    EXPECT_EQ(k.supply, 12);
    EXPECT_TRUE(k.IsDropoff());
    ASSERT_EQ(k.produces.size(), 3u);
    EXPECT_EQ(k.produces[0], "Worker");
    EXPECT_EQ(k.produces[1], "Soldier");
    EXPECT_EQ(k.produces[2], "Grunt");
    const BuildingType& h = t.Get(t.IndexOf("Hut"));    EXPECT_FALSE(h.IsDropoff());
    EXPECT_TRUE(h.produces.empty());
    EXPECT_EQ(h.supply, 0);
    EXPECT_EQ(t.IndexOf("Nope"), -1);
}

TEST(BuildingData, RejectsBadInputWithLineNumber) {
    struct Case { const char* text; const char* expectInError; };
    const Case cases[] = {
        { "width = 3\n", "dong 1" },        { "[A]\nwidth = 0\n", "dong 2" },
        { "[A]\nwidth = 9\n", "dong 2" },
        { "[A]\nheight = x\n", "dong 2" },
        { "[A]\nhp = 0\n", "dong 2" },
        { "[A]\ncost = -5\n", "dong 2" },
        { "[A]\nbuildtime = 0\n", "dong 2" },
        { "[A]\ndropoff = maybe\n", "dong 2" },
        { "[A]\nproduces = A, A\n", "dong 2" },        { "[A]\nflavour = 1\n", "dong 2" },        { "[A]\nwidth = 2\nwidth = 3\n", "dong 3" },        { "[A]\n[A]\n", "dong 2" },        { "[A B]\n", "dong 1" },        { "[A\n", "dong 1" },        { "[A]\nwidth\n", "dong 2" },        { "# chỉ có ghi chú\n", "khong co loai" },    };
    BuildingTypeTable t;
    t.LoadBuiltInDefaults();
    const int before = t.Count();
    for (const auto& c : cases) {
        std::istringstream in(c.text);
        std::string err;
        EXPECT_FALSE(t.LoadFromStream(in, &err)) << c.text;
        EXPECT_NE(err.find(c.expectInError), std::string::npos) << c.text << " -> " << err;
        EXPECT_EQ(t.Count(), before) << "bảng cũ phải giữ nguyên";
    }
    EXPECT_FALSE(t.LoadFromFile("khong_ton_tai_xyz.txt"));
}

TEST(BuildingData, ValidateChecksProducedUnits) {
    UnitTypeTable units;
    units.LoadBuiltInDefaults();
    BuildingTypeTable ok;
    ok.LoadBuiltInDefaults();
    EXPECT_TRUE(ok.Validate(units));

    std::istringstream in("[Fort]\nproduces = Worker, Dragon\n");
    BuildingTypeTable bad;
    ASSERT_TRUE(bad.LoadFromStream(in));    std::string err;
    EXPECT_FALSE(bad.Validate(units, &err));
    EXPECT_NE(err.find("Dragon"), std::string::npos);
}

TEST(BuildingData, ShippedDataFilesAreConsistent) {
    const std::string unitsPath = FindDataFile("Data/units.txt");
    const std::string buildingsPath = FindDataFile("Data/buildings.txt");
    if (unitsPath.empty() || buildingsPath.empty()) { std::printf("      (skip: Data/*.txt not found)\n"); return; }
    UnitTypeTable units;
    BuildingTypeTable buildings;
    std::string err;
    ASSERT_TRUE(units.LoadFromFile(unitsPath, &err)) << err;
    ASSERT_TRUE(buildings.LoadFromFile(buildingsPath, &err)) << err;
    EXPECT_TRUE(buildings.Validate(units, &err)) << err;

    ASSERT_GE(units.IndexOf("Worker"), 0);
    EXPECT_GT(units.Get(units.IndexOf("Worker")).buildSpeed, 0);
    EXPECT_EQ(units.Get(units.IndexOf("Soldier")).buildSpeed, 0);
    bool dropoff = false, supply = false, trains = false;
    for (const auto& b : buildings.All()) { dropoff |= b.IsDropoff(); supply |= b.supply > 0; trains |= !b.produces.empty(); }
    EXPECT_TRUE(dropoff && supply && trains);
    BuildingTypeTable builtin;
    builtin.LoadBuiltInDefaults();
    for (const auto& b : builtin.All()) {
        const int idx = buildings.IndexOf(b.name);
        ASSERT_GE(idx, 0) << b.name;
        EXPECT_EQ(buildings.Get(idx).cost, b.cost) << b.name;
        EXPECT_EQ(buildings.Get(idx).width, b.width) << b.name;
        EXPECT_EQ(buildings.Get(idx).supply, b.supply) << b.name;
        EXPECT_EQ(buildings.Get(idx).woodCost, b.woodCost) << b.name;
        EXPECT_EQ(buildings.Get(idx).accepts, b.accepts) << b.name;
        EXPECT_EQ(buildings.Get(idx).shore, b.shore) << b.name;
        EXPECT_EQ(buildings.Get(idx).prerequisites, b.prerequisites) << b.name;
        EXPECT_EQ(buildings.Get(idx).DisplayName(), b.DisplayName()) << b.name;
        EXPECT_EQ(idx, builtin.IndexOf(b.name)) << "cùng thứ tự để phím tắt khớp: " << b.name;
    }
}

TEST(MapDirectives, ParsesGoldMineAndBuilding) {
    const std::string path = WriteTempMap("ok", MapText("@gold 250\n@mine 2 3 700\n@mine 5 5\n@building Townhall 1 1\n@building Barracks 6 2 enemy\n@spawn 8.5 8.5 Worker\n@enemy 9.5 9.5"));
    TileMap m;
    ASSERT_TRUE(LoadTileMap(path, m));
    EXPECT_EQ(m.startGold, 250);
    ASSERT_EQ(m.mines.size(), 2u);
    EXPECT_EQ(m.mines[0].col, 2);
    EXPECT_EQ(m.mines[0].row, 3);
    EXPECT_EQ(m.mines[0].amount, 700);
    EXPECT_EQ(m.mines[1].amount, kDefaultMineAmount);
    ASSERT_EQ(m.buildings.size(), 2u);
    EXPECT_EQ(m.buildings[0].type, "Townhall");
    EXPECT_EQ(m.buildings[0].team, Team::Player);
    EXPECT_EQ(m.buildings[1].team, Team::Enemy);
    EXPECT_EQ(m.buildings[1].col, 6);
    EXPECT_EQ(m.buildings[1].row, 2);
    EXPECT_EQ(m.spawns.size(), 1u);
    EXPECT_EQ(m.enemySpawns.size(), 1u);
    EXPECT_TRUE(m.occupied.empty());}

TEST(MapDirectives, OldDirectivesStillWork) {
    const std::string path = WriteTempMap("old", MapText("@spawn 2.5 2.5 Soldier\n@spawn 3.5 2.5\n@enemy 7.5 7.5 Grunt\n@target 8.5 8.5"));
    TileMap m;
    ASSERT_TRUE(LoadTileMap(path, m));
    EXPECT_EQ(m.spawns.size(), 2u);
    EXPECT_EQ(m.spawns[0].unitType, "Soldier");
    EXPECT_EQ(m.spawns[1].unitType, "");
    EXPECT_EQ(m.enemySpawns.size(), 2u);
    EXPECT_EQ(m.startGold, 0);
    EXPECT_TRUE(m.mines.empty());
    EXPECT_TRUE(m.buildings.empty());
}

TEST(MapDirectives, InvalidDirectivesFailAndLeaveMapUntouched) {
    const char* bad[] = {
        "@gold", "@gold -5", "@gold abc", "@gold 1 2", "@gold 1.5",
        "@food", "@food -1", "@wood x", "@wood 1 2",
        "@mine", "@mine 3", "@mine x y", "@mine 1 1 0", "@mine 1 1 -4", "@mine 1.5 2", "@mine 1 2 3 4",
        "@building", "@building Townhall", "@building Townhall 1", "@building Townhall a b",
        "@building Townhall 1 1 neutral", "@building Townhall 1 1 player extra", "@building Townhall 1.5 2",
        "@spawn 1", "@spawn a b", "@spawn 1 2 Soldier extra", "@unknown 1 2", "@",
    };
    TileMap m = MakeMap(Blank(3, 3));
    m.startGold = 77;    for (const char* line : bad) {
        const std::string path = WriteTempMap("bad", MapText(line));
        TileMap before = m;
        EXPECT_FALSE(LoadTileMap(path, m)) << line;
        EXPECT_EQ(m.rows, before.rows) << line;
        EXPECT_EQ(m.startGold, 77) << line;
        EXPECT_TRUE(m.mines.empty()) << line;
    }
}

TEST(MapDirectives, OutsideMapIsSkippedNotFatal) {
    const std::string path = WriteTempMap("outside", MapText("@mine 50 50\n@mine 2 2\n@building House 20 1\n@building House -1 1\n@building House 3 3"));
    TileMap m;
    ASSERT_TRUE(LoadTileMap(path, m));
    EXPECT_EQ(m.mines.size(), 1u);
    EXPECT_EQ(m.buildings.size(), 1u);
}

TEST(MapDirectives, ReloadResetsEconomyFields) {
    TileMap m;
    ASSERT_TRUE(LoadTileMap(WriteTempMap("r1", MapText("@gold 99\n@food 40\n@wood 50\n@mine 1 1\n@building House 4 4")), m));
    EXPECT_EQ(m.startFood, 40);
    EXPECT_EQ(m.startWood, 50);
    m.SetOccupied(0, 0, true);
    ASSERT_TRUE(LoadTileMap(WriteTempMap("r2", MapText("@spawn 1.5 1.5")), m));
    EXPECT_EQ(m.startGold, 0);
    EXPECT_EQ(m.startFood, 0);
    EXPECT_EQ(m.startWood, 0);
    EXPECT_TRUE(m.mines.empty());
    EXPECT_TRUE(m.buildings.empty());
    EXPECT_TRUE(m.occupied.empty());
}

TEST(WorldInit, BuildsEconomyFromMap) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(WriteTempMap("w1",
        MapText("@gold 300\n@food 200\n@wood 150\n@building Townhall 1 1\n@building House 7 7 enemy\n@mine 5 1 900\n@spawn 4.5 4.5 Worker\n@spawn 5.5 4.5 Soldier\n@enemy 8.5 3.5 Grunt")), g.map));
    InitializeWorld(g);
    EXPECT_TRUE(g.economyActive);
    EXPECT_EQ(g.Gold(Team::Player), 300);
    EXPECT_EQ(g.Food(Team::Player), 200);
    EXPECT_EQ(g.Wood(Team::Player), 150);
    EXPECT_EQ(g.Food(Team::Enemy), 0);
    EXPECT_EQ(g.Gold(Team::Enemy), 0);
    ASSERT_EQ(g.buildings.size(), 2u);
    ASSERT_EQ(g.resources.size(), 1u);
    EXPECT_EQ(g.resources[0].amount, 900);
    const Building* hall = g.FindBuilding(g.buildings[0].id);
    EXPECT_TRUE(hall->complete);
    EXPECT_TRUE(hall->dropoff);
    EXPECT_EQ(hall->HpValue, hall->HpMax);
    EXPECT_EQ(g.buildings[1].team, Team::Enemy);
    EXPECT_EQ(g.CountUnits(Team::Player, true), 2);
    EXPECT_EQ(g.CountUnits(Team::Enemy, true), 1);
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_TRUE(IdsUniqueAndSorted(g));
    EXPECT_EQ(UnitsInsideWalls(g), 0);
    EXPECT_EQ(SupplyCap(g, Team::Player), 10);
    EXPECT_EQ(SupplyUsed(g, Team::Player), 2);
}

TEST(WorldInit, SkipsUnplaceableThings) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.map = MakeMap({ "..........", "..........", "..~~......", "..~~......", "..........", "..........", "..........", ".........." });
    g.map.buildings = { { "Castle", 0, 0, Team::Player },{ "House", 0, 5, Team::Player },{ "House", 0, 5, Team::Player },{ "Barracks", 2, 2, Team::Player } };
    g.map.mines = { { 2, 2, 100 },{ 0, 5, 100 },{ 5, 0, 100 } };
    InitializeWorld(g);
    EXPECT_EQ(g.buildings.size(), 1u);    EXPECT_EQ(g.resources.size(), 1u);    EXPECT_TRUE(OccupancyConsistent(g));
}

TEST(WorldInit, RestartResetsEverythingAndKeepsIdsUnique) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(WriteTempMap("w2", MapText("@gold 200\n@building Townhall 1 1\n@mine 6 1 500\n@spawn 4.5 4.5 Worker")), g.map));
    InitializeWorld(g);
    const EntityId firstHall = g.buildings[0].id;
    Unit& w = *g.FindUnit(g.units[0].id);
    OrderGather(w, g.resources[0].id);
    ASSERT_TRUE(IssueBuildOrder(g, BuildIdx(g, "House"), 6, 6) == false);    RunSeconds(g, 10.0f);
    g.Gold(Team::Player) = 12345;
    InitializeWorld(g);    EXPECT_EQ(g.Gold(Team::Player), 200);
    EXPECT_EQ(g.buildings.size(), 1u);
    EXPECT_NE(g.buildings[0].id, firstHall);    EXPECT_EQ(g.resources[0].amount, 500);
    EXPECT_EQ(g.units[0].job.kind, JobKind::None);
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_TRUE(IdsUniqueAndSorted(g));
    EXPECT_FALSE(g.placement.active);
}

TEST(WorldInit, ClassicMapsHaveNoEconomy) {
    const char* names[] = { "Default.txt", "Map01.txt", "Map02.txt" };
    for (const char* name : names) {
        const std::string path = FindDataFile(std::string("Maps/") + name);
        if (path.empty()) { std::printf("      (skip: Maps/%s not found)\n", name); continue; }
        GameState g;
        g.unitTypes.LoadBuiltInDefaults();
        ASSERT_TRUE(LoadTileMap(path, g.map)) << name;
        InitializeWorld(g);
        EXPECT_FALSE(g.economyActive) << name;
        EXPECT_TRUE(g.buildings.empty()) << name;
        EXPECT_TRUE(g.resources.empty()) << name;
        EXPECT_EQ(g.Gold(Team::Player), 0) << name;
    }
}

TEST(WorldInit, EveryShippedMapHasTwoEnemyArchersAtTheirOwnSpots) {
    const char* names[] = { "Default.txt", "Map01.txt", "Map02.txt", "Map03.txt", "Map04.txt" };
    for (const char* name : names) {
        const std::string path = FindDataFile(std::string("Maps/") + name);
        if (path.empty()) { std::printf("      (skip: Maps/%s not found)\n", name); continue; }
        GameState g;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        ASSERT_TRUE(LoadTileMap(path, g.map)) << name;
        InitializeWorld(g);
        int archers = 0;
        for (const auto& sp : g.map.enemySpawns) {
            if (sp.unitType != "Archer") continue;
            ++archers;
            bool placed = false;            for (const auto& u : g.units) {
                placed = placed || (u.team == Team::Enemy && u.IsRanged() && std::hypot(u.x - sp.pos.x, u.y - sp.pos.y) < 1.0f);
            }
            EXPECT_TRUE(placed) << name << " archer at " << sp.pos.x << "," << sp.pos.y;
        }
        EXPECT_EQ(archers, 2) << name;
        EXPECT_EQ(UnitsInsideWalls(g), 0) << name;
    }
}

TEST(WorldInit, Map03IsPlayable) {
    const std::string path = FindDataFile("Maps/Map03.txt");
    if (path.empty()) { std::printf("      (skip: Maps/Map03.txt not found)\n"); return; }
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.buildingTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(path, g.map));
    InitializeWorld(g);
    EXPECT_TRUE(g.economyActive);
    EXPECT_EQ(g.Gold(Team::Player), 300);
    EXPECT_EQ(g.buildings.size(), 1u);
    EXPECT_EQ(g.resources.size(), 5u);
    int quarries = 0;
    for (const auto& n : g.resources) quarries += n.kind == ResourceKind::Stone;
    EXPECT_EQ(quarries, 2);
    int workers = 0, soldiers = 0;
    for (const auto& u : g.units) if (u.team == Team::Player) (u.IsWorker() ? workers : soldiers)++;
    EXPECT_EQ(workers, 4);
    EXPECT_EQ(soldiers, 4);
    EXPECT_EQ(g.CountUnits(Team::Enemy, true), 5);    int archers = 0;
    for (const auto& u : g.units) if (u.team == Team::Enemy && u.IsRanged()) ++archers;
    EXPECT_EQ(archers, 2);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_LE(SupplyUsed(g, Team::Player), SupplyCap(g, Team::Player));
    for (auto& u : g.units) if (u.team == Team::Player && u.IsWorker()) OrderGather(u, g.resources[0].id);
    const int before = g.Gold(Team::Player);
    RunSeconds(g, 60.0f);
    EXPECT_GT(g.Gold(Team::Player), before + 100);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(Dock, NeedsBothWaterAndLandUnderIt) {
    GameState g = MakeGame(MakeMap({
        "....~~~~",
        "....~~~~",
        "....~~~~",
        "....~~~~",
        "....####" }));
    const int dock = BuildIdx(g, "Dock");
    ASSERT_GE(dock, 0);
    EXPECT_EQ(CheckPlacement(g, dock, 1, 3, Team::Player), PlaceResult::Ok);
    EXPECT_EQ(CheckPlacement(g, dock, 1, 1, Team::Player), PlaceResult::NotOnShore);
    EXPECT_EQ(CheckPlacement(g, dock, 1, 2, Team::Player), PlaceResult::NotOnShore);
    EXPECT_EQ(CheckPlacement(g, dock, 1, 5, Team::Player), PlaceResult::NotOnShore);
    EXPECT_EQ(CheckPlacement(g, dock, 0, 7, Team::Player), PlaceResult::OutOfMap);
    EXPECT_EQ(CheckPlacement(g, BuildIdx(g, "StoragePit"), 1, 3, Team::Player), PlaceResult::BadTerrain);
    Prebuilt(g, "Dock", 1, 3);
    EXPECT_EQ(CheckPlacement(g, dock, 2, 3, Team::Player), PlaceResult::Occupied);
    EXPECT_TRUE(OccupancyConsistent(g));
}

TEST(Dock, MountainCountsAsLandButWorkersMustBeAbleToReachIt) {
    GameState g = MakeGame(MakeMap({
        "..##~~~~",
        "..##~~~~",
        "...#~~~~",
        "..######",
        "..######" }));
    const int dock = BuildIdx(g, "Dock");
    EXPECT_EQ(CheckPlacement(g, dock, 1, 3, Team::Player), PlaceResult::Ok);
    EXPECT_EQ(CheckPlacement(g, dock, 2, 6, Team::Player), PlaceResult::NoLandAccess);
    EXPECT_EQ(CheckPlacement(g, dock, 3, 4, Team::Player), PlaceResult::NotOnShore);
}

TEST(Dock, AWorkerBuildsItFromTheLandSideAndDestroyingItRestoresTheTiles) {
    const std::vector<std::vector<std::string>> maps = {
        { "......~~~~", "......~~~~", "......~~~~", "......~~~~", "......~~~~" },
        { ".....#~~~~", ".....#~~~~", ".....#~~~~", ".....#~~~~", ".....#~~~~" } };
    for (const auto& rows : maps) {
        GameState g = MakeGame(MakeMap(rows));
        g.Wood(Team::Player) = 100;
        Unit& w = AddUnit(g, Team::Player, Center(2, 1), "Worker");
        w.selected = true;
        PlaceResult r = PlaceResult::Ok;
        ASSERT_TRUE(IssueBuildOrder(g, BuildIdx(g, "Dock"), 1, 5, &r)) << DescribePlaceResult(r);
        EXPECT_EQ(g.Wood(Team::Player), 0);
        const EntityId id = g.buildings.back().id;
        EXPECT_GE(RunUntil(g, 60.0f, [&] { return g.FindBuilding(id)->complete; }), 0.0f);
        EXPECT_EQ(UnitsInsideWalls(g), 0);
        ASSERT_TRUE(DestroyBuilding(g, id));
        EXPECT_TRUE(OccupancyConsistent(g));
        EXPECT_FALSE(g.map.IsWalkableTile(1, 6));
        EXPECT_EQ(g.map.IsWalkableTile(1, 5), rows[1][5] == '.');
    }
}

namespace {
    bool OnWater(const GameState& g, const Unit& u) {
        return g.map.IsNavigableTile(static_cast<int>(std::floor(u.y / 64.0f)), static_cast<int>(std::floor(u.x / 64.0f)));
    }
}

TEST(Warship, IsOneByTwoAndShootsHalfATileShorterThanTheArcher) {
    UnitTypeTable builtin, file;
    builtin.LoadBuiltInDefaults();
    const std::string path = FindDataFile("Data/units.txt");
    ASSERT_FALSE(path.empty());
    std::string err;
    ASSERT_TRUE(file.LoadFromFile(path, &err)) << err;
    for (const UnitTypeTable* t : { &builtin, &file }) {
        ASSERT_GE(t->IndexOf("Warship"), 0);
        const UnitType& ship = t->Get(t->IndexOf("Warship"));
        EXPECT_EQ(ship.range, t->Get(t->IndexOf("Archer")).range - 32.0f);
        EXPECT_TRUE(ship.naval);
        EXPECT_EQ(ship.length, 2.0f);
        EXPECT_GT(ship.projectileSpeed, 0.0f);
        EXPECT_EQ(ship.woodCost, 100);
    }
}

TEST(Warship, TheDockTrainsItOntoWater) {
    GameState g = MakeGame(MakeMap({ "...~~~~~", "...~~~~~", "...~~~~~", "...~~~~~", "...~~~~~" }));
    Prebuilt(g, "House", 0, 0);
    Building& dock = Prebuilt(g, "Dock", 1, 2);
    g.Wood(Team::Player) = 300;
    dock.selected = true;
    for (int i = 0; i < 3; ++i) EXPECT_TRUE(HandleTrainHotkey(g, 'a'));
    EXPECT_EQ(g.Wood(Team::Player), 0);
    RunSeconds(g, 65.0f);
    ASSERT_EQ(g.units.size(), 3u);
    for (const auto& u : g.units) { EXPECT_TRUE(u.naval); EXPECT_TRUE(OnWater(g, u)); }
}

TEST(Warship, CannotBeOrderedWhenNoWaterIsLeftNextToTheDock) {
    GameState g = MakeGame(MakeMap({ "......", "..~...", "......", "......" }));
    Prebuilt(g, "House", 3, 5);
    const EntityId dock = Prebuilt(g, "Dock", 1, 2).id;
    g.Wood(Team::Player) = 300;
    EXPECT_EQ(EnqueueUnit(g, dock, UnitIdx(g, "Warship")), EnqueueResult::NoWater);
    EXPECT_EQ(g.Wood(Team::Player), 300);
}

TEST(Warship, SailsAroundLandAndStopsAtTheShore) {
    GameState g = MakeGame(MakeMap({
        "~~~~~~~~~~..",
        "~~~~~~~~~~..",
        "....####~~..",
        "....####~~..",
        "~~~~~~~~~~..",
        "~~~~~~~~~~.." }));
    const EntityId id = AddUnit(g, Team::Player, Center(0, 1), "Warship").id;
    auto sail = [&](Waypoint goal) {
        OrderMoveTo(g, *g.FindUnit(id), goal.x, goal.y);
        for (int i = 0; i < 30 * 40; ++i) {
            StepSimulation(g, kTickDt);
            ASSERT_TRUE(OnWater(g, *g.FindUnit(id)));
            if (!g.FindUnit(id)->hasMoveGoal && !g.FindUnit(id)->pathPending) break;
        }
    };
    sail(Center(5, 1));
    EXPECT_NEAR(g.FindUnit(id)->x, Center(5, 1).x, 6.0f);
    EXPECT_NEAR(g.FindUnit(id)->y, Center(5, 1).y, 6.0f);
    sail(Center(4, 11));
    EXPECT_NEAR(g.FindUnit(id)->x, Center(4, 9).x, 6.0f);
    EXPECT_NEAR(g.FindUnit(id)->y, Center(4, 9).y, 6.0f);
}

TEST(Warship, MixedGroupsSplitBetweenLandAndWater) {
    GameState g = MakeGame(MakeMap(std::vector<std::string>(12, "..........~~~~~~~~~~")));
    for (int i = 0; i < 5; ++i) {
        AddUnit(g, Team::Player, Center(1 + i, 2), "Soldier").selected = true;
        AddUnit(g, Team::Player, Center(1 + 2 * i, 17), "Warship").selected = true;
    }
    IssueSmartOrder(g, Center(6, 10).x, Center(6, 10).y);
    RunSeconds(g, 25.0f);
    for (const auto& u : g.units) {
        EXPECT_EQ(OnWater(g, u), u.naval);
        EXPECT_FALSE(u.hasMoveGoal);
        EXPECT_LT(std::abs(u.x - Center(6, 10).x), 6.0f * 64.0f);
        for (const auto& o : g.units) if (o.id < u.id && o.naval && u.naval) EXPECT_GT(u.HitGapTo(o), -8.0f) << u.id << " " << o.id;
    }
}

TEST(Warship, HullLengthCountsForRangeSelectionAndHits) {
    GameState g = MakeGame(MakeMap(std::vector<std::string>(12, ".....~~~~~~~")));
    Unit& made = AddUnit(g, Team::Player, Center(5, 6), "Warship");
    const EntityId ship = made.id;
    EXPECT_EQ(made.BodyRect(0, 0).w, 40.0f);
    EXPECT_EQ(made.BodyRect(0, 0).h, 80.0f);
    Unit& foe = AddUnit(g, Team::Enemy, { Center(5, 6).x, Center(5, 6).y + 200.0f }, "Grunt");
    foe.AggroRange = 0.0f;
    EXPECT_NEAR(g.FindUnit(ship)->HitGapTo(foe), 200.0f + 8.0f - 20.0f - 20.0f - 12.0f, 0.1f);
    EXPECT_TRUE(PointHitsEntity(*g.FindUnit(ship), Center(5, 6).x, Center(5, 6).y + 38.0f));
    EXPECT_FALSE(PointHitsEntity(*g.FindUnit(ship), Center(5, 6).x + 38.0f, Center(5, 6).y));
    g.units.back().x = Center(5, 3).x;
    g.units.back().y = Center(5, 3).y;
    const EntityId foeId = g.units.back().id;
    g.FindUnit(ship)->OrderAttack(foeId);
    const int hp = g.units.back().HpValue;
    RunSeconds(g, 8.0f);
    const Unit* hit = g.FindUnit(foeId);
    EXPECT_TRUE(!hit || hit->HpValue < hp);
    EXPECT_TRUE(OnWater(g, *g.FindUnit(ship)));
}

TEST(Desert, IsWalkableAndBuildableLikeGrass) {
    const TileMap m = MakeMap({ "....ss", "....ss", "....ss", "....ss" });
    ASSERT_EQ(m.data[4], Tile::Desert);
    EXPECT_TRUE(m.IsTerrainWalkable(0, 4));
    EXPECT_TRUE(m.IsWalkableTile(3, 5));
    EXPECT_TRUE(m.CanBoxStandAt(Center(1, 4).x, Center(1, 4).y, kSquareSize));
    GameState g = MakeGame(m, 1000);
    EXPECT_EQ(CheckPlacement(g, BuildIdx(g, "House"), 0, 4, Team::Player), PlaceResult::Ok);}

TEST(Desert, UnitsCrossItNormally) {
    GameState g = MakeGame(MakeMap({ "...ssss...", "...ssss...", "...ssss...", "...ssss..." }));
    const EntityId id = AddUnit(g, Team::Player, Center(2, 0), "Soldier").id;
    const Waypoint goal = Center(2, 9);
    OrderMoveTo(g, *g.FindUnit(id), goal.x, goal.y);
    const float t = RunUntil(g, 30.0f, [&] {
        const Unit* v = g.FindUnit(id);
        return !v->hasMoveGoal && v->path.empty() && !v->pathPending;
        });
    EXPECT_GE(t, 0.0f);
    EXPECT_NEAR(g.FindUnit(id)->x, goal.x, 6.0f);
}

TEST(MapDirectives, DesertCodeIsAcceptedAndCodeFiveIsNot) {
    TileMap m;
    ASSERT_TRUE(LoadTileMap(WriteTempMap("desert_ok", "0 4 4\n0 4 3\n"), m));
    ASSERT_EQ(m.rows, 2);
    ASSERT_EQ(m.cols, 3);
    EXPECT_EQ(m.data[0], Tile::Grass);
    EXPECT_EQ(m.data[1], Tile::Desert);
    EXPECT_EQ(m.data[2], Tile::Desert);
    EXPECT_EQ(m.data[5], Tile::Rock);
    TileMap other;
    EXPECT_FALSE(LoadTileMap(WriteTempMap("desert_bad", "0 5\n"), other));    EXPECT_TRUE(other.Empty());
}

TEST(MapDirectives, ParsesTreesAndFruit) {
    const std::string path = WriteTempMap("plants", MapText("@tree 2 3 80\n@tree 4 4\n@fruit 5 5 30\n@fruit 6 6\n@mine 7 7 400"));
    TileMap m;
    ASSERT_TRUE(LoadTileMap(path, m));
    ASSERT_EQ(m.plants.size(), 4u);
    EXPECT_EQ(m.plants[0].kind, ResourceKind::Wood);
    EXPECT_EQ(m.plants[0].col, 2);
    EXPECT_EQ(m.plants[0].row, 3);
    EXPECT_EQ(m.plants[0].amount, 80);
    EXPECT_EQ(m.plants[1].amount, kDefaultTreeAmount);
    EXPECT_EQ(m.plants[2].kind, ResourceKind::Food);
    EXPECT_EQ(m.plants[2].amount, 30);
    EXPECT_EQ(m.plants[3].amount, kDefaultFruitAmount);
    EXPECT_EQ(m.mines.size(), 1u);}

TEST(MapDirectives, InvalidTreeAndFruitFailAndLeaveMapUntouched) {
    const char* bad[] = { "@tree", "@tree 3", "@tree x y", "@tree 1 1 0", "@fruit 1 1 -4", "@fruit 1.5 2", "@tree 1 2 3 4", "@fruit 1 2 abc" };
    for (const char* line : bad) {
        TileMap m;
        m.rows = 7;        EXPECT_FALSE(LoadTileMap(WriteTempMap("badplant", MapText(line)), m)) << line;
        EXPECT_EQ(m.rows, 7) << line;
        EXPECT_TRUE(m.plants.empty()) << line;
    }
}

TEST(MapDirectives, TreesOutsideMapAreSkippedAndReloadResets) {
    TileMap m;
    ASSERT_TRUE(LoadTileMap(WriteTempMap("plants_out", MapText("@tree 50 50\n@fruit -1 2\n@tree 2 2")), m));
    ASSERT_EQ(m.plants.size(), 1u);
    EXPECT_EQ(m.plants[0].col, 2);
    ASSERT_TRUE(LoadTileMap(WriteTempMap("plants_none", MapText("@spawn 1.5 1.5")), m));
    EXPECT_TRUE(m.plants.empty());}

TEST(ResourceKinds, SizesNamesAndRates) {
    EXPECT_EQ(ResourceTiles(ResourceKind::Gold), kMineTiles);
    EXPECT_EQ(ResourceTiles(ResourceKind::Wood), 1);
    EXPECT_EQ(ResourceTiles(ResourceKind::Food), 1);
    EXPECT_EQ(DefaultResourceAmount(ResourceKind::Gold), kDefaultMineAmount);
    EXPECT_EQ(DefaultResourceAmount(ResourceKind::Wood), kDefaultTreeAmount);
    EXPECT_EQ(DefaultResourceAmount(ResourceKind::Food), kDefaultFruitAmount);
    EXPECT_STREQ(ResourceName(ResourceKind::Gold), "Gold");
    EXPECT_STREQ(ResourceName(ResourceKind::Wood), "Wood");
    EXPECT_STREQ(ResourceName(ResourceKind::Food), "Food");
    EXPECT_FLOAT_EQ(GatherRate(ResourceKind::Gold), kGatherPerSecond);
    EXPECT_GT(GatherRate(ResourceKind::Food), GatherRate(ResourceKind::Gold));    EXPECT_LT(GatherRate(ResourceKind::Wood), GatherRate(ResourceKind::Gold));}

TEST(TreeNodes, OccupyOneTileAndFreeItWhenRemoved) {
    GameState g = OpenGame();
    const EntityId wood = g.AddResource(3, 4, 100, ResourceKind::Wood).id;
    const EntityId fruit = g.AddResource(6, 7, 60, ResourceKind::Food).id;
    const EntityId mine = g.AddResource(9, 9, 500).id;    EXPECT_EQ(g.FindResource(wood)->fp.w, 1);
    EXPECT_EQ(g.FindResource(wood)->fp.h, 1);
    EXPECT_EQ(g.FindResource(fruit)->kind, ResourceKind::Food);
    EXPECT_EQ(g.FindResource(mine)->kind, ResourceKind::Gold);
    EXPECT_EQ(g.FindResource(mine)->fp.w, kMineTiles);
    EXPECT_TRUE(g.map.IsOccupied(3, 4));
    EXPECT_FALSE(g.map.IsOccupied(3, 5));    EXPECT_FALSE(g.map.IsWalkableTile(3, 4));
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_TRUE(g.RemoveResource(wood));
    EXPECT_TRUE(g.map.IsWalkableTile(3, 4));
    EXPECT_TRUE(OccupancyConsistent(g));
}

TEST(TreeNodes, UnitsPathAroundATree) {
    GameState g = OpenGame(5, 12);
    g.AddResource(2, 5, 100, ResourceKind::Wood);
    const EntityId id = AddUnit(g, Team::Player, Center(2, 1), "Soldier").id;
    const Waypoint goal = Center(2, 10);
    OrderMoveTo(g, *g.FindUnit(id), goal.x, goal.y);
    int inside = 0;
    const float t = RunUntil(g, 30.0f, [&] {
        inside += UnitsInsideWalls(g);
        const Unit* v = g.FindUnit(id);
        return !v->hasMoveGoal && v->path.empty() && !v->pathPending;
        });
    EXPECT_GE(t, 0.0f);
    EXPECT_EQ(inside, 0);    EXPECT_NEAR(g.FindUnit(id)->x, goal.x, 6.0f);
}

TEST(WorldInit, BuildsTreesAndFruitFromMap) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.buildingTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(WriteTempMap("w_plants", MapText("@tree 2 3 80\n@fruit 5 5\n@tree 7 7")), g.map));
    InitializeWorld(g);
    EXPECT_TRUE(g.economyActive);    ASSERT_EQ(g.resources.size(), 3u);
    int wood = 0, food = 0;
    for (const auto& n : g.resources) {
        (n.kind == ResourceKind::Wood ? wood : food)++;
        EXPECT_EQ(n.fp.w, 1);
        EXPECT_TRUE(g.map.IsOccupied(n.fp.row, n.fp.col));
    }
    EXPECT_EQ(wood, 2);
    EXPECT_EQ(food, 1);
    EXPECT_EQ(g.resources[0].amount, 80);
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_TRUE(IdsUniqueAndSorted(g));
    EXPECT_EQ(g.Wood(Team::Player), 0);
    EXPECT_EQ(g.Food(Team::Player), 0);
}

TEST(WorldInit, SkipsTreesOnWaterRockOrOverlappingThings) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.buildingTypes.LoadBuiltInDefaults();
    g.map = MakeMap({ "..........", "..~.......", "...#......", "..........", "..........", "..........", "..........", "..........", "..........", ".........." });
    g.map.mines = { { 4, 4, 100 } };    g.map.plants = {
        { ResourceKind::Wood, 1, 2, 50 },        { ResourceKind::Wood, 2, 3, 50 },        { ResourceKind::Food, 4, 5, 50 },        { ResourceKind::Food, 0, 9, 50 },        { ResourceKind::Wood, 0, 9, 50 },        { ResourceKind::Wood, 8, 3, 50 },    };
    InitializeWorld(g);
    EXPECT_EQ(g.resources.size(), 3u);    EXPECT_TRUE(OccupancyConsistent(g));
}

TEST(WorldInit, RestartClearsWoodAndFood) {
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.buildingTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(WriteTempMap("w_restart", MapText("@tree 2 3 80")), g.map));
    InitializeWorld(g);
    g.Wood(Team::Player) = 55;
    g.Food(Team::Player) = 33;
    InitializeWorld(g);
    EXPECT_EQ(g.Wood(Team::Player), 0);
    EXPECT_EQ(g.Food(Team::Player), 0);
    EXPECT_EQ(g.resources[0].amount, 80);
}

TEST(WoodAndFood, StockAccessorsAreIndependent) {
    GameState g;
    g.Stock(Team::Player, ResourceKind::Wood) = 7;
    g.Stock(Team::Player, ResourceKind::Food) = 9;
    g.Stock(Team::Enemy, ResourceKind::Gold) = 3;
    EXPECT_EQ(g.Wood(Team::Player), 7);
    EXPECT_EQ(g.Food(Team::Player), 9);
    EXPECT_EQ(g.Gold(Team::Player), 0);
    EXPECT_EQ(g.Gold(Team::Enemy), 3);
    EXPECT_EQ(g.Stock(Team::Enemy, ResourceKind::Wood), 0);
}

TEST(WoodAndFood, WorkerChopsAndDeliversWoodNotGold) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId tree = g.AddResource(3, 9, 60, ResourceKind::Wood).id;
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    OrderGather(*g.FindUnit(w), tree);
    RunSeconds(g, 60.0f);
    EXPECT_GT(g.Wood(Team::Player), 0);
    EXPECT_EQ(g.Gold(Team::Player), 0);
    EXPECT_EQ(g.Food(Team::Player), 0);
    const ResourceNode* node = g.FindResource(tree);
    const int taken = 60 - (node ? node->amount : 0);
    EXPECT_EQ(g.Wood(Team::Player) + g.FindUnit(w)->carrying, taken);
}

TEST(WoodAndFood, WorkerPicksFruitIntoFoodStock) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId fruit = g.AddResource(3, 9, 40, ResourceKind::Food).id;
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    OrderGather(*g.FindUnit(w), fruit);
    RunSeconds(g, 60.0f);
    EXPECT_EQ(g.Food(Team::Player), 40);    EXPECT_EQ(g.Wood(Team::Player), 0);
    EXPECT_EQ(g.Gold(Team::Player), 0);
    EXPECT_TRUE(g.resources.empty());
}

TEST(WoodAndFood, DepletedTreeDisappearsAndFreesItsTile) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId tree = g.AddResource(3, 9, 20, ResourceKind::Wood).id;
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    OrderGather(*g.FindUnit(w), tree);
    ASSERT_FALSE(g.map.IsWalkableTile(3, 9));
    const float t = RunUntil(g, 60.0f, [&] { return g.resources.empty(); });
    EXPECT_GE(t, 0.0f);
    EXPECT_EQ(g.FindResource(tree), nullptr);
    EXPECT_TRUE(g.map.IsWalkableTile(3, 9));    EXPECT_TRUE(OccupancyConsistent(g));
    RunSeconds(g, 30.0f);    EXPECT_EQ(g.Wood(Team::Player), 20);
    EXPECT_EQ(g.FindUnit(w)->job.kind, JobKind::None);
}

TEST(WoodAndFood, WoodcutterMovesToNextTreeNeverToAGoldMine) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId first = g.AddResource(3, 9, 10, ResourceKind::Wood).id;
    g.AddResource(5, 9, 100, ResourceKind::Wood);    g.AddResource(3, 7, 1000);    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    OrderGather(*g.FindUnit(w), first);
    RunSeconds(g, 90.0f);
    EXPECT_EQ(g.Gold(Team::Player), 0);    EXPECT_EQ(g.FindResource(first), nullptr);
    EXPECT_GT(g.Wood(Team::Player), 10);}

TEST(WoodAndFood, GoldMinerNeverWandersOffToTrees) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    g.AddResource(3, 8, 10);    g.AddResource(5, 6, 100, ResourceKind::Wood);    g.AddResource(5, 8, 100, ResourceKind::Food);
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    OrderGather(*g.FindUnit(w), g.resources[0].id);
    RunSeconds(g, 60.0f);
    EXPECT_EQ(g.Gold(Team::Player), 10);
    EXPECT_EQ(g.Wood(Team::Player), 0);
    EXPECT_EQ(g.Food(Team::Player), 0);
    EXPECT_EQ(g.FindUnit(w)->job.kind, JobKind::None);}

TEST(WoodAndFood, CargoOfAnotherKindIsDroppedWhenSwitching) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId tree = g.AddResource(3, 9, 100, ResourceKind::Wood).id;
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    g.FindUnit(w)->carrying = 6;    g.FindUnit(w)->carryKind = ResourceKind::Gold;
    OrderGather(*g.FindUnit(w), tree);
    RunSeconds(g, 40.0f);
    EXPECT_EQ(g.Gold(Team::Player), 0) << "đổi việc thì bỏ hàng cũ đang mang";
    EXPECT_GT(g.Wood(Team::Player), 0);
}

TEST(WoodAndFood, RightClickOnTreeOrdersChopping) {
    GameState g = OpenGame(16, 24, 0);
    Prebuilt(g, "Townhall", 2, 2);
    const EntityId tree = g.AddResource(3, 9, 100, ResourceKind::Wood).id;
    const EntityId w = AddUnit(g, Team::Player, Center(6, 5), "Worker").id;
    g.FindUnit(w)->selected = true;
    const Waypoint p = Center(3, 9);
    IssueSmartOrder(g, p.x, p.y);
    EXPECT_EQ(g.FindUnit(w)->job.kind, JobKind::Gather);
    EXPECT_EQ(g.FindUnit(w)->job.target, tree);
}

TEST(WoodAndFood, HudStatusNamesTheResource) {
    GameState g = OpenGame();
    const EntityId id = AddUnit(g, Team::Player, Center(5, 5), "Worker").id;
    Unit& u = *g.FindUnit(id);
    u.job.kind = JobKind::Gather;
    u.job.resource = ResourceKind::Wood;
    EXPECT_EQ(HudUnitStatus(u), std::string("Chopping"));
    u.job.resource = ResourceKind::Food;
    EXPECT_EQ(HudUnitStatus(u), std::string("Picking fruit"));
    u.job.resource = ResourceKind::Gold;
    EXPECT_EQ(HudUnitStatus(u), std::string("Mining"));
    u.job.returning = true;
    u.carryKind = ResourceKind::Wood;
    EXPECT_EQ(HudUnitStatus(u), std::string("Delivering wood"));
    u.carryKind = ResourceKind::Food;
    EXPECT_EQ(HudUnitStatus(u), std::string("Delivering food"));
    u.carryKind = ResourceKind::Gold;
    EXPECT_EQ(HudUnitStatus(u), std::string("Delivering gold"));
}

TEST(WorldInit, Map04HasForestFruitAndDesert) {
    const std::string path = FindDataFile("Maps/Map04.txt");
    if (path.empty()) { std::printf("      (skip: Maps/Map04.txt not found)\n"); return; }
    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    g.buildingTypes.LoadBuiltInDefaults();
    ASSERT_TRUE(LoadTileMap(path, g.map));
    int desert = 0;
    for (Tile t : g.map.data) desert += (t == Tile::Desert);
    EXPECT_GT(desert, 50);
    InitializeWorld(g);
    EXPECT_TRUE(g.economyActive);
    EXPECT_EQ(g.resources.size(), g.map.mines.size() + g.map.plants.size());    int wood = 0, food = 0, gold = 0;
    for (const auto& n : g.resources) {
        if (n.kind == ResourceKind::Wood) ++wood;
        else if (n.kind == ResourceKind::Food) ++food;
        else ++gold;
    }
    EXPECT_GT(wood, 10);
    EXPECT_GT(food, 3);
    EXPECT_GE(gold, 1);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
    EXPECT_TRUE(OccupancyConsistent(g));
    EXPECT_TRUE(IdsUniqueAndSorted(g));

    EntityId tree = kNoEntity;
    for (const auto& n : g.resources) if (n.kind == ResourceKind::Wood) { tree = n.id; break; }
    ASSERT_NE(tree, kNoEntity);
    const int goldBefore = g.Gold(Team::Player);
    for (auto& u : g.units) if (u.team == Team::Player && u.IsWorker()) OrderGather(u, tree);
    RunSeconds(g, 90.0f);
    EXPECT_GT(g.Wood(Team::Player), 50);
    EXPECT_EQ(g.Gold(Team::Player), goldBefore);
    EXPECT_EQ(UnitsInsideWalls(g), 0);
}

TEST(HitBoxWork, ReachIsMeasuredFromTheTerrainBoxNotTheHitBox) {
    GameState g = OpenGame(12, 12, 0);
    const ResourceNode tree = g.AddResource(5, 5, 100, ResourceKind::Wood);
    Unit& w = AddUnit(g, Team::Player, Center(1, 1), "Worker");
    EXPECT_NEAR(WorkReach(w), kWorkReachSlack, 0.001f);
    w.hitSize = 16.0f;    EXPECT_NEAR(WorkReach(w), kWorkReachSlack, 0.001f);
    const float h = kSquareSize * kBoxHalfRatio;
    const float ts = g.map.tileSize;
    const Waypoint touching[] = {
        { tree.fp.CenterX(), tree.fp.top - h }, { tree.fp.CenterX(), tree.fp.bottom + h },
        { tree.fp.left - h, tree.fp.CenterY() }, { tree.fp.right + h, tree.fp.CenterY() },
    };
    for (const Waypoint& p : touching) {
        w.x = p.x; w.y = p.y;
        EXPECT_NEAR(WorkGap(w, tree.fp), 0.0f, 0.001f);
    }
    w.x = tree.fp.CenterX(); w.y = tree.fp.bottom + h + ts * 0.25f;
    EXPECT_GT(WorkGap(w, tree.fp), WorkReach(w));
}

TEST(HitBoxWork, ApproachPointHugsTheResourceAndIsWithinReachOnEverySide) {
    GameState g = OpenGame(12, 12, 0);
    const ResourceNode tree = g.AddResource(5, 5, 100, ResourceKind::Wood);
    struct Case { Waypoint from; Waypoint tile; float sx, sy; };    const Case cases[] = {
        { Center(1, 5), Center(4, 5), 0.0f, 1.0f },        { Center(9, 5), Center(6, 5), 0.0f, -1.0f },        { Center(5, 1), Center(5, 4), 1.0f, 0.0f },        { Center(5, 9), Center(5, 6), -1.0f, 0.0f },    };
    for (const Case& c : cases) {
        Unit w = Unit(c.from.x, c.from.y, kSquareSize);
        w.ApplyType(g.unitTypes.Get(UnitIdx(g, "Worker")), UnitIdx(g, "Worker"));
        Waypoint p;
        ASSERT_TRUE(FindApproachPoint(g, w, tree.fp, p));
        EXPECT_NEAR(p.x, c.tile.x + c.sx * ApproachNudge(g.map.tileSize), 0.01f);
        EXPECT_NEAR(p.y, c.tile.y + c.sy * ApproachNudge(g.map.tileSize), 0.01f);
        EXPECT_TRUE(g.map.CanBoxStandAt(p.x, p.y, kPathClearance));
        w.x = p.x; w.y = p.y;        EXPECT_LE(WorkGap(w, tree.fp), WorkReach(w));
    }
}

TEST(HitBoxWork, DiagonalApproachPointTouchesTheResourceCorner) {
    GameState g = OpenGame(12, 12, 0);
    const ResourceNode tree = g.AddResource(5, 5, 100, ResourceKind::Wood);
    const Waypoint from = Center(3, 3);
    Unit w = Unit(from.x, from.y, kSquareSize);
    w.ApplyType(g.unitTypes.Get(UnitIdx(g, "Worker")), UnitIdx(g, "Worker"));
    Waypoint p;
    ASSERT_TRUE(FindApproachPoint(g, w, tree.fp, p));
    const Waypoint diag = Center(4, 4);
    EXPECT_NEAR(p.x, diag.x + ApproachNudge(g.map.tileSize), 0.01f);
    EXPECT_NEAR(p.y, diag.y + ApproachNudge(g.map.tileSize), 0.01f);
    EXPECT_TRUE(g.map.CanBoxStandAt(p.x, p.y, kPathClearance));
    w.x = p.x; w.y = p.y;
    EXPECT_LE(WorkGap(w, tree.fp), WorkReach(w));
}

TEST(HitBoxWork, WorkerChopsAndMinesFromEverySideWithoutGivingUp) {
    struct Case { int row, col; };
    const Case sides[] = { { 1, 5 }, { 9, 5 }, { 5, 1 }, { 5, 9 } };    for (const Case& s : sides) {
        for (ResourceKind kind : { ResourceKind::Wood, ResourceKind::Gold }) {
            GameState g = OpenGame(12, 12, 0);
            const EntityId res = g.AddResource(5, 5, 100, kind).id;
            const EntityId w = AddUnit(g, Team::Player, Center(s.row, s.col), "Worker").id;
            OrderGather(*g.FindUnit(w), res);
            const float t = RunUntil(g, 20.0f, [&] { return g.FindUnit(w)->carrying > 0; });
            ASSERT_GE(t, 0.0f) << "worker from (" << s.row << "," << s.col << ") never started gathering";
            const Unit& u = *g.FindUnit(w);
            const ResourceNode* r = g.FindResource(res);
            ASSERT_TRUE(r != nullptr);
            EXPECT_EQ(u.job.kind, JobKind::Gather);
            EXPECT_LE(WorkGap(u, r->fp), WorkReach(u) + 0.01f);
            EXPECT_EQ(UnitsInsideWalls(g), 0);
        }
    }
}

TEST(TrainCostResources, ParsesWoodAndFoodCostKeys) {
    std::istringstream in("[Peon]\ncost = 3\nwoodcost = 30\nfoodcost = 25\nfood = 7\n");
    UnitTypeTable t;
    std::string err;
    ASSERT_TRUE(t.LoadFromStream(in, &err)) << err;
    EXPECT_EQ(t.Get(0).cost, 3);
    EXPECT_EQ(t.Get(0).woodCost, 30);
    EXPECT_EQ(t.Get(0).foodCost, 25);
    EXPECT_EQ(t.Get(0).food, 7);}

TEST(TrainCostResources, DefaultsAndDataFileMatchTheRequestedPrices) {
    UnitTypeTable builtIn;
    builtIn.LoadBuiltInDefaults();
    const std::string path = FindDataFile("Data/units.txt");
    if (path.empty()) { std::printf("      (skip: Data/units.txt not found)\n"); return; }
    UnitTypeTable file;
    std::string err;
    ASSERT_TRUE(file.LoadFromFile(path, &err)) << err;
    for (const UnitTypeTable* table : { &builtIn, &file }) {
        const UnitType& worker = table->Get(table->IndexOf("Worker"));
        EXPECT_EQ(worker.cost, 3);
        EXPECT_EQ(worker.foodCost, 30);
        EXPECT_EQ(worker.woodCost, 0);
        for (const char* name : { "Soldier", "Archer" }) {
            const UnitType& t = table->Get(table->IndexOf(name));
            EXPECT_EQ(t.cost, 3) << name;
            EXPECT_EQ(t.foodCost, 30) << name;
            EXPECT_EQ(t.woodCost, 30) << name;
        }
    }
}

TEST(TrainCostResources, EnqueueChargesGoldFoodAndWood) {
    GameState g = OpenGame(16, 24, 100);
    g.Food(Team::Player) = 100;
    g.Wood(Team::Player) = 100;
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    Prebuilt(g, "Townhall", 2, 2);    ASSERT_EQ(EnqueueUnit(g, bar, UnitIdx(g, "Soldier")), EnqueueResult::Ok);
    EXPECT_EQ(g.Gold(Team::Player), 97);
    EXPECT_EQ(g.Food(Team::Player), 70);
    EXPECT_EQ(g.Wood(Team::Player), 70);
}

TEST(TrainCostResources, WorkerNeedsFoodButNoWood) {
    GameState g = OpenGame(16, 24, 100);
    const EntityId hall = Prebuilt(g, "Townhall", 2, 2).id;
    g.Food(Team::Player) = 29;
    EXPECT_EQ(EnqueueUnit(g, hall, UnitIdx(g, "Worker")), EnqueueResult::NotEnoughFood);
    EXPECT_EQ(g.Gold(Team::Player), 100);    EXPECT_EQ(g.Food(Team::Player), 29);
    g.Food(Team::Player) = 30;
    EXPECT_EQ(EnqueueUnit(g, hall, UnitIdx(g, "Worker")), EnqueueResult::Ok);
    EXPECT_EQ(g.Gold(Team::Player), 97);
    EXPECT_EQ(g.Food(Team::Player), 0);
    EXPECT_EQ(g.Wood(Team::Player), 0);
}

TEST(TrainCostResources, MissingWoodOrGoldIsReportedAndChargesNothing) {
    GameState g = OpenGame(16, 24, 100);
    g.Food(Team::Player) = 100;
    g.Wood(Team::Player) = 10;
    const EntityId bar = Prebuilt(g, "Archery", 8, 8).id;
    Prebuilt(g, "Townhall", 2, 2);
    EXPECT_EQ(EnqueueUnit(g, bar, UnitIdx(g, "Archer")), EnqueueResult::NotEnoughWood);
    EXPECT_EQ(g.Food(Team::Player), 100);
    EXPECT_EQ(g.Wood(Team::Player), 10);
    g.Wood(Team::Player) = 100;
    g.Gold(Team::Player) = 2;
    EXPECT_EQ(EnqueueUnit(g, bar, UnitIdx(g, "Archer")), EnqueueResult::NotEnoughGold);
    EXPECT_STREQ(DescribeEnqueueResult(EnqueueResult::NotEnoughWood), "Not enough wood");
    EXPECT_STREQ(DescribeEnqueueResult(EnqueueResult::NotEnoughFood), "Not enough food");
}

TEST(TrainCostResources, CancelAndDestroyRefundEveryResource) {
    GameState g = OpenGame(16, 24, 100);
    g.Food(Team::Player) = 100;
    g.Wood(Team::Player) = 100;
    const EntityId bar = Prebuilt(g, "Barracks", 8, 8).id;
    Prebuilt(g, "Townhall", 2, 2);
    ASSERT_EQ(EnqueueUnit(g, bar, UnitIdx(g, "Soldier")), EnqueueResult::Ok);
    ASSERT_EQ(EnqueueUnit(g, bar, UnitIdx(g, "Soldier")), EnqueueResult::Ok);
    ASSERT_TRUE(CancelQueuedUnit(g, bar));
    EXPECT_EQ(g.Gold(Team::Player), 97);
    EXPECT_EQ(g.Food(Team::Player), 70);
    EXPECT_EQ(g.Wood(Team::Player), 70);
    ASSERT_TRUE(DestroyBuilding(g, bar));
    EXPECT_EQ(g.Gold(Team::Player), 100);
    EXPECT_EQ(g.Food(Team::Player), 100);
    EXPECT_EQ(g.Wood(Team::Player), 100);
}

TEST(TrainCostResources, FormatCostSkipsZeroParts) {
    EXPECT_EQ(FormatCost(ResourceCost{ 3, 30, 30 }), std::string("3g 30f 30w"));
    EXPECT_EQ(FormatCost(ResourceCost{ 3, 0, 30 }), std::string("3g 30f"));
    EXPECT_EQ(FormatCost(ResourceCost{}), std::string("0g"));
}

namespace {
    GameState WoodGame(int wood = 1000, int gold = 1000) {
        GameState g = OpenGame(16, 24, gold);
        g.Wood(Team::Player) = wood;
        return g;
    }
    EntityId DepotChosenFor(GameState& g, EntityId worker) {
        const float t = RunUntil(g, 30.0f, [&] { const Unit* u = g.FindUnit(worker); return u && u->job.returning && u->job.depot != kNoEntity; });
        EXPECT_GE(t, 0.0f) << "thợ không mang hàng về kho nào";
        const Unit* u = g.FindUnit(worker);
        return u ? u->job.depot : kNoEntity;
    }
}

TEST(WoodCosts, HouseAndTownhallCostWoodNotGold) {
    GameState g = WoodGame();
    const BuildingType& house = g.buildingTypes.Get(BuildIdx(g, "House"));
    const BuildingType& hall = g.buildingTypes.Get(BuildIdx(g, "Townhall"));
    EXPECT_EQ(house.woodCost, 35);    EXPECT_EQ(house.cost, 0);
    EXPECT_EQ(hall.woodCost, 200);    EXPECT_EQ(hall.cost, 0);
    PlaceResult r = PlaceResult::Ok;
    ASSERT_NE(PlaceBuilding(g, BuildIdx(g, "House"), 2, 2, Team::Player, false, &r), nullptr);
    EXPECT_EQ(g.Wood(Team::Player), 1000 - 35);
    EXPECT_EQ(g.Gold(Team::Player), 1000);
    ASSERT_NE(PlaceBuilding(g, BuildIdx(g, "Townhall"), 6, 6, Team::Player, false, &r), nullptr);
    EXPECT_EQ(g.Wood(Team::Player), 1000 - 35 - 200);
    EXPECT_EQ(g.Gold(Team::Player), 1000);
}

TEST(WoodCosts, WithoutEnoughWoodNothingIsBuiltOrSpent) {
    GameState g = WoodGame(34);
    PlaceResult r = PlaceResult::Ok;
    EXPECT_EQ(PlaceBuilding(g, BuildIdx(g, "House"), 2, 2, Team::Player, false, &r), nullptr);
    EXPECT_EQ(r, PlaceResult::NotEnoughWood);
    EXPECT_STREQ(DescribePlaceResult(r), "Not enough wood");
    EXPECT_EQ(g.Wood(Team::Player), 34);
    EXPECT_TRUE(g.buildings.empty());
    g.Wood(Team::Player) = 35;
    EXPECT_NE(PlaceBuilding(g, BuildIdx(g, "House"), 2, 2, Team::Player, false, &r), nullptr);
    EXPECT_EQ(g.Wood(Team::Player), 0);
}

TEST(WoodCosts, CancellingEarlyRefundsTheWood) {
    GameState g = WoodGame(200);
    Building* pit = PlaceBuilding(g, BuildIdx(g, "StoragePit"), 2, 2, Team::Player, false);
    ASSERT_NE(pit, nullptr);
    EXPECT_EQ(g.Wood(Team::Player), 80);
    ResourceCost refunded;
    ASSERT_TRUE(CancelConstruction(g, pit->id, &refunded));
    EXPECT_EQ(refunded.wood, 90);
    EXPECT_EQ(refunded.gold, 0);
    EXPECT_EQ(g.Wood(Team::Player), 170);
}

TEST(StoragePit, CostsWoodAcceptsGoldWoodAndMeatAndHasHotkeyS) {
    GameState g = WoodGame();
    const int idx = BuildIdx(g, "StoragePit");
    ASSERT_GE(idx, 0);
    const BuildingType& t = g.buildingTypes.Get(idx);
    EXPECT_EQ(t.DisplayName(), "Storage Pit");
    EXPECT_EQ(t.woodCost, 120);    EXPECT_EQ(t.cost, 0);
    EXPECT_EQ(t.accepts, kCargoGold | kCargoWood | kCargoMeat);
    EXPECT_EQ(BuildingHotkeyLabel(idx), 'S');
    const int granary = BuildIdx(g, "Granary");
    ASSERT_GE(granary, 0);
    EXPECT_EQ(g.buildingTypes.Get(granary).woodCost, 120);
    EXPECT_EQ(g.buildingTypes.Get(granary).accepts, kCargoFruit);
    EXPECT_EQ(BuildingHotkeyLabel(granary), 'G');
    EXPECT_EQ(g.buildingTypes.Get(BuildIdx(g, "Townhall")).accepts, kCargoAll);
}

TEST(StoragePit, BarracksAndArcheryNeedAFinishedStoragePit) {
    GameState g = WoodGame();
    g.Age(Team::Player) = 2;
    g.Age(Team::Enemy) = 2;
    for (const char* type : { "Barracks", "Archery" }) {
        PlaceResult r = PlaceResult::Ok;
        EXPECT_EQ(PlaceBuilding(g, BuildIdx(g, type), 8, 8, Team::Player, false, &r), nullptr) << type;
        EXPECT_EQ(r, PlaceResult::MissingPrerequisite) << type;
        EXPECT_EQ(DescribePlacement(g, BuildIdx(g, type), Team::Player, r), "Requires a Storage Pit");
        EXPECT_EQ(g.Gold(Team::Player), 1000) << "không trừ tiền";
    }
    Building* pit = PlaceBuilding(g, BuildIdx(g, "StoragePit"), 2, 2, Team::Player, false);
    ASSERT_NE(pit, nullptr);
    EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, "Barracks"), Team::Player), PlaceResult::MissingPrerequisite) << "móng chưa xây xong chưa tính";
    pit->AdvanceConstruction(1.0f);
    ASSERT_TRUE(pit->complete);
    EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, "Barracks"), Team::Player), PlaceResult::Ok);
    EXPECT_NE(PlaceBuilding(g, BuildIdx(g, "Barracks"), 8, 8, Team::Player, false), nullptr);
    EXPECT_NE(PlaceBuilding(g, BuildIdx(g, "Archery"), 8, 14, Team::Player, false), nullptr);
    EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, "Barracks"), Team::Enemy), PlaceResult::MissingPrerequisite) << "kho của phe khác không tính";
}

TEST(StoragePit, MapBuildingsIgnoreThePrerequisite) {
    GameState g = WoodGame(0, 0);
    EXPECT_NE(PlaceBuilding(g, BuildIdx(g, "Barracks"), 8, 8, Team::Player, true), nullptr);
}

TEST(StoragePit, TheBuildMenuShowsWoodCostsAndGreysOutBarracksUntilThereIsAPit) {
    GameState g = WoodGame();
    g.Age(Team::Player) = 2;
    const EntityId w = AddUnit(g, Team::Player, Center(5, 5), "Worker").id;
    g.FindUnit(w)->selected = true;
    ASSERT_TRUE(BeginPlacement(g, 0));
    auto card = [&](const char* name) -> HudButton {
        const int idx = BuildIdx(g, name);
        for (const auto& b : BuildHudLayout(g, 1280, 720).buttons) if (b.action == HudAction::ChooseBuilding && b.arg == idx) return b;
        ADD_FAILURE() << "no build button " << name;
        return {};
    };
    EXPECT_EQ(card("StoragePit").label, "Storage Pit");
    EXPECT_EQ(card("StoragePit").sub, "120w [S]");
    EXPECT_EQ(card("Granary").sub, "120w [G]");
    EXPECT_EQ(card("House").sub, "35w [E]");
    EXPECT_EQ(card("Townhall").sub, "200w [N]");
    EXPECT_TRUE(card("StoragePit").enabled);
    EXPECT_FALSE(card("Barracks").enabled);
    EXPECT_FALSE(card("Archery").enabled);
    Prebuilt(g, "StoragePit", 12, 2);
    EXPECT_TRUE(card("Barracks").enabled);
    EXPECT_TRUE(card("Archery").enabled);
    g.Wood(Team::Player) = 100;
    EXPECT_FALSE(card("StoragePit").enabled) << "không đủ gỗ";
}

TEST(Dropoff, WoodGoesToTheNearStoragePitAndFruitSkipsIt) {
    GameState g = WoodGame();
    const EntityId hall = Prebuilt(g, "Townhall", 1, 1).id;
    const EntityId pit = Prebuilt(g, "StoragePit", 10, 18).id;
    g.AddResource(13, 20, 100, ResourceKind::Wood);
    Unit& w = AddUnit(g, Team::Player, Center(13, 19), "Worker");
    const EntityId worker = w.id;
    OrderGather(w, g.resources.back().id);
    EXPECT_EQ(DepotChosenFor(g, worker), pit);
    ASSERT_GE(RunUntil(g, 20.0f, [&] { return g.Wood(Team::Player) > 1000; }), 0.0f);

    GameState f = WoodGame();
    const EntityId hall2 = Prebuilt(f, "Townhall", 1, 1).id;
    Prebuilt(f, "StoragePit", 10, 18);
    f.AddResource(13, 20, 100, ResourceKind::Food);
    Unit& picker = AddUnit(f, Team::Player, Center(13, 19), "Worker");
    const EntityId pickerId = picker.id;
    OrderGather(picker, f.resources.back().id);
    EXPECT_EQ(DepotChosenFor(f, pickerId), hall2) << "kho gỗ không nhận quả: mang về Townhall";
    (void)hall;
}

TEST(Dropoff, FruitGoesToTheGranaryAndMeatToTheStoragePit) {
    GameState g = WoodGame();
    Prebuilt(g, "Townhall", 1, 1);
    const EntityId granary = Prebuilt(g, "Granary", 10, 18).id;
    const EntityId pit = Prebuilt(g, "StoragePit", 10, 12).id;
    g.AddResource(13, 19, 100, ResourceKind::Food);
    Unit& a = AddUnit(g, Team::Player, Center(13, 18), "Worker");
    const EntityId picker = a.id;
    OrderGather(a, g.resources.back().id);
    EXPECT_EQ(DepotChosenFor(g, picker), granary);
    ASSERT_GE(RunUntil(g, 20.0f, [&] { return g.Food(Team::Player) > 0; }), 0.0f);

    GameState m = WoodGame();
    Prebuilt(m, "Townhall", 1, 1);
    Prebuilt(m, "Granary", 10, 18);
    const EntityId pit2 = Prebuilt(m, "StoragePit", 10, 12).id;
    const EntityId carcass = m.AddCarcass(13, 19, 100, 0.0f).id;
    Unit& b = AddUnit(m, Team::Player, Center(13, 18), "Worker");
    const EntityId butcher = b.id;
    OrderGather(b, carcass);
    EXPECT_EQ(DepotChosenFor(m, butcher), pit2) << "thịt không nộp ở Granary";
    ASSERT_GE(RunUntil(m, 20.0f, [&] { return m.Food(Team::Player) > 0; }), 0.0f);
    EXPECT_TRUE(m.FindUnit(butcher)->carryMeat || m.FindUnit(butcher)->carrying == 0);
    (void)pit;
}

TEST(Dropoff, GoldGoesToTheNearStoragePitButSkipsTheGranary) {
    GameState g = WoodGame();
    Prebuilt(g, "Townhall", 1, 1);
    const EntityId pit = Prebuilt(g, "StoragePit", 10, 14).id;
    Prebuilt(g, "Granary", 10, 18);
    Mine(g, 12, 21, 500);
    Unit& w = AddUnit(g, Team::Player, Center(11, 20), "Worker");
    const EntityId worker = w.id;
    OrderGather(w, g.resources.back().id);
    EXPECT_EQ(DepotChosenFor(g, worker), pit) << "Granary gần hơn nhưng không nhận vàng";
    ASSERT_GE(RunUntil(g, 20.0f, [&] { return g.Gold(Team::Player) > 1000; }), 0.0f);
}

TEST(Dropoff, WithNoDepotForTheCargoTheWorkerKeepsIt) {
    GameState g = WoodGame();
    Prebuilt(g, "StoragePit", 10, 18);
    g.AddResource(13, 20, 100, ResourceKind::Food);
    Unit& w = AddUnit(g, Team::Player, Center(13, 19), "Worker");
    const EntityId worker = w.id;
    OrderGather(w, g.resources.back().id);
    RunSeconds(g, 15.0f);
    EXPECT_EQ(g.Food(Team::Player), 0);
    EXPECT_GT(g.FindUnit(worker)->carrying, 0) << "không vứt quả đi";
    EXPECT_EQ(g.FindUnit(worker)->job.depot, kNoEntity);
}

TEST(Dropoff, RightClickingADepotOnlyDeliversWhatItAccepts) {
    GameState g = WoodGame();
    const EntityId pit = Prebuilt(g, "StoragePit", 10, 18).id;
    const EntityId granary = Prebuilt(g, "Granary", 4, 18).id;
    Unit& w = AddUnit(g, Team::Player, Center(8, 8), "Worker");
    w.carrying = 10;
    w.carryKind = ResourceKind::Gold;
    w.selected = true;
    const Building& gr = *g.FindBuilding(granary);
    IssueSmartOrder(g, gr.x, gr.y);
    EXPECT_NE(w.job.depot, granary) << "Granary không nhận vàng";
    const Building& b = *g.FindBuilding(pit);
    for (ResourceKind kind : { ResourceKind::Gold, ResourceKind::Wood }) {
        w.carryKind = kind;
        IssueSmartOrder(g, b.x, b.y);
        EXPECT_EQ(w.job.depot, pit) << ResourceName(kind);
        EXPECT_TRUE(w.job.returning);
    }
}

TEST(Dropoff, AButcherWhoseCarcassRunsOutLooksForMeatNotFruit) {
    GameState g = WoodGame();
    Prebuilt(g, "Townhall", 1, 1);
    const EntityId small = g.AddCarcass(13, 19, 3, 0.0f).id;
    const EntityId fruit = g.AddResource(13, 21, 100, ResourceKind::Food).id;
    const EntityId bigCarcass = g.AddCarcass(10, 22, 100, 0.0f).id;
    Unit& b = AddUnit(g, Team::Player, Center(13, 18), "Worker");
    const EntityId butcher = b.id;
    OrderGather(b, small);
    ASSERT_GE(RunUntil(g, 30.0f, [&] { const Unit* u = g.FindUnit(butcher); return u->job.target != small && u->job.target != kNoEntity; }), 0.0f);
    EXPECT_EQ(g.FindUnit(butcher)->job.target, bigCarcass);
    EXPECT_NE(g.FindUnit(butcher)->job.target, fruit);
}

namespace {
    GameState AgeGame(int food = 500) {
        GameState g = WoodGame();
        g.ages.LoadBuiltInDefaults();
        g.Food(Team::Player) = food;
        return g;
    }
    EntityId Hall(GameState& g) { return Prebuilt(g, "Townhall", 2, 2).id; }
}

TEST(Ages, ShippedAgeFileMatchesTheRules) {
    const std::string unitsPath = FindDataFile("Data/units.txt");
    const std::string buildingsPath = FindDataFile("Data/buildings.txt");
    const std::string agesPath = FindDataFile("Data/ages.txt");
    if (unitsPath.empty() || buildingsPath.empty() || agesPath.empty()) { std::printf("      (skip: Data/*.txt not found)\n"); return; }
    BuildingTypeTable buildings;
    AgeTable ages;
    std::string err;
    ASSERT_TRUE(buildings.LoadFromFile(buildingsPath, &err)) << err;
    ASSERT_TRUE(ages.LoadFromFile(agesPath, &err)) << err;
    EXPECT_TRUE(ages.Validate(buildings, &err)) << err;
    const AgeLevel* two = ages.Find(2);
    ASSERT_NE(two, nullptr);
    EXPECT_EQ(two->food, 500);
    EXPECT_EQ(two->NeededTypes(), 2);
    EXPECT_FALSE(two->locked);
    for (int n = 3; n <= kMaxAge; ++n) { ASSERT_NE(ages.Find(n), nullptr); EXPECT_TRUE(ages.Find(n)->locked) << n; }
    EXPECT_EQ(buildings.Get(buildings.IndexOf("Stable")).woodCost, 150);
    EXPECT_EQ(buildings.Get(buildings.IndexOf("Stable")).age, 2);
    EXPECT_EQ(buildings.Get(buildings.IndexOf("GovernmentCenter")).woodCost, 200);
    EXPECT_EQ(buildings.Get(buildings.IndexOf("GovernmentCenter")).age, 2);
    EXPECT_EQ(buildings.Get(buildings.IndexOf("Archery")).age, 2);
    EXPECT_TRUE(buildings.Get(buildings.IndexOf("Townhall")).ageUp);
}

TEST(Ages, AgeFileRejectsBadInput) {
    AgeTable t;
    std::string err;
    std::istringstream badName("[Age1]\nfood = 1\n");
    EXPECT_FALSE(t.LoadFromStream(badName, &err));
    std::istringstream badCount("[Age2]\nrequires = House\ncount = 2\n");
    EXPECT_FALSE(t.LoadFromStream(badCount, &err));
    std::istringstream ok("[Age2]\nfood = 10\nrequires = House, Barracks\ncount = 1\n");
    ASSERT_TRUE(t.LoadFromStream(ok, &err)) << err;
    EXPECT_EQ(t.Find(2)->NeededTypes(), 1);
    EXPECT_EQ(t.Find(3), nullptr);
}

TEST(Ages, AgeOneBuildsOnlyTheFirstAgeBuildings) {
    GameState g = AgeGame();
    EXPECT_EQ(TeamAge(g, Team::Player), 1);
    Prebuilt(g, "StoragePit", 12, 2);
    for (const char* ok : { "StoragePit", "Barracks", "Granary", "House", "Townhall" }) {
        EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, ok), Team::Player), PlaceResult::Ok) << ok;
    }
    for (const char* later : { "Archery", "Stable", "GovernmentCenter" }) {
        const PlaceResult r = CheckBuildRequirements(g, BuildIdx(g, later), Team::Player);
        EXPECT_EQ(r, PlaceResult::NeedsAge) << later;
        EXPECT_EQ(DescribePlacement(g, BuildIdx(g, later), Team::Player, r), "Requires Age 2") << later;
    }
    EXPECT_EQ(BuildingHotkeyLabel(BuildIdx(g, "Stable")), 'L');
    EXPECT_EQ(BuildingHotkeyLabel(BuildIdx(g, "GovernmentCenter")), 'C');
}

TEST(Ages, AgeTwoNeedsFoodAndTwoDifferentFinishedFirstAgeBuildings) {
    GameState g = AgeGame();
    const EntityId hall = Hall(g);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::MissingBuildings);
    Prebuilt(g, "StoragePit", 12, 2);
    Prebuilt(g, "StoragePit", 12, 6);
    Prebuilt(g, "House", 12, 10);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::MissingBuildings) << "2 Storage Pit và House không đủ";
    EXPECT_NE(DescribeAgeUp(g, Team::Player, AgeUpResult::MissingBuildings).find("have 1"), std::string::npos);
    Building* granary = PlaceBuilding(g, BuildIdx(g, "Granary"), 8, 14, Team::Player, false);
    ASSERT_NE(granary, nullptr);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::MissingBuildings) << "móng chưa tính";
    granary->AdvanceConstruction(1.0f);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::Ok);
    g.Food(Team::Player) = 499;
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::NotEnoughFood);
    EXPECT_EQ(StartAgeUp(g, hall), AgeUpResult::NotEnoughFood);
    EXPECT_EQ(g.Food(Team::Player), 499);
    const EntityId pit = g.buildings[1].id;
    EXPECT_EQ(CheckAgeUp(g, pit), AgeUpResult::CannotAgeUp) << "chỉ nhà chính lên đời";
}

TEST(Ages, AdvancingTakesSixtySecondsBlocksTrainingThenUnlocksAgeTwo) {
    GameState g = AgeGame(600);
    const EntityId hall = Hall(g);
    Prebuilt(g, "StoragePit", 12, 2);
    Prebuilt(g, "Granary", 12, 6);
    ASSERT_EQ(StartAgeUp(g, hall), AgeUpResult::Ok);
    EXPECT_EQ(g.Food(Team::Player), 100);
    EXPECT_TRUE(IsTeamAgingUp(g, Team::Player));
    EXPECT_EQ(StartAgeUp(g, hall), AgeUpResult::AlreadyAgingUp);
    EXPECT_EQ(EnqueueUnit(g, hall, UnitIdx(g, "Worker")), EnqueueResult::Busy);
    RunSeconds(g, 59.0f);
    EXPECT_EQ(TeamAge(g, Team::Player), 1);
    RunSeconds(g, 1.5f);
    EXPECT_EQ(TeamAge(g, Team::Player), 2);
    EXPECT_FALSE(g.FindBuilding(hall)->agingUp);
    EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, "Stable"), Team::Player), PlaceResult::Ok);
    EXPECT_EQ(CheckBuildRequirements(g, BuildIdx(g, "GovernmentCenter"), Team::Player), PlaceResult::Ok);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::Locked) << "đời 3 chưa mở";
    EXPECT_EQ(EnqueueUnit(g, hall, UnitIdx(g, "Worker")), EnqueueResult::Ok);
}

TEST(Ages, CancelRefundsAndAQueueBlocksStarting) {
    GameState g = AgeGame();
    const EntityId hall = Hall(g);
    Prebuilt(g, "StoragePit", 12, 2);
    Prebuilt(g, "Barracks", 12, 6);
    g.Food(Team::Player) = 1000;
    ASSERT_EQ(EnqueueUnit(g, hall, UnitIdx(g, "Worker")), EnqueueResult::Ok);
    EXPECT_EQ(CheckAgeUp(g, hall), AgeUpResult::QueueBusy);
    ASSERT_TRUE(CancelQueuedUnit(g, hall, -1));
    const int food = g.Food(Team::Player);
    ASSERT_EQ(StartAgeUp(g, hall), AgeUpResult::Ok);
    EXPECT_EQ(g.Food(Team::Player), food - 500);
    g.FindBuilding(hall)->selected = true;
    HandleCancelKey(g);
    EXPECT_FALSE(g.FindBuilding(hall)->agingUp);
    EXPECT_EQ(g.Food(Team::Player), food);
    EXPECT_EQ(TeamAge(g, Team::Player), 1);
}

TEST(Ages, AgeUpKeyAndHudButtonWorkOnASelectedTownhall) {
    GameState g = AgeGame();
    const EntityId hall = Hall(g);
    Prebuilt(g, "StoragePit", 12, 2);
    g.FindBuilding(hall)->selected = true;
    auto ageButton = [&]() -> const HudButton* {
        static HudLayout L;
        L = BuildHudLayout(g, 1280, 720);
        for (const auto& b : L.buttons) if (b.action == HudAction::AgeUp) return &b;
        return nullptr;
    };
    ASSERT_NE(ageButton(), nullptr);
    EXPECT_EQ(ageButton()->label, "Age 2");
    EXPECT_FALSE(ageButton()->enabled) << "mới có 1 loại nhà";
    EXPECT_TRUE(HandleAgeUpKey(g));
    EXPECT_FALSE(g.FindBuilding(hall)->agingUp);
    EXPECT_NE(g.notice.find("Requires 2 of"), std::string::npos) << g.notice;
    Prebuilt(g, "Granary", 12, 6);
    EXPECT_TRUE(ageButton()->enabled);
    EXPECT_EQ(ageButton()->sub, "500f [U]");
    EXPECT_TRUE(HandleAgeUpKey(g));
    EXPECT_TRUE(g.FindBuilding(hall)->agingUp);
    EXPECT_TRUE(ageButton()->active);
    for (auto& b : g.buildings) b.selected = false;
    EXPECT_FALSE(HandleAgeUpKey(g)) << "không chọn nhà chính thì phím U không làm gì";
}

TEST(Ages, ASecondTownhallNeedsAGovernmentCenterButALostOneCanBeRebuilt) {
    GameState g = AgeGame();
    const EntityId hall = Hall(g);
    const int th = BuildIdx(g, "Townhall");
    PlaceResult r = CheckBuildRequirements(g, th, Team::Player);
    EXPECT_EQ(r, PlaceResult::MissingPrerequisite);
    EXPECT_EQ(DescribePlacement(g, th, Team::Player, r), "Requires a Government Center");
    ASSERT_TRUE(DestroyBuilding(g, hall));
    EXPECT_EQ(CheckBuildRequirements(g, th, Team::Player), PlaceResult::Ok) << "mất nhà chính ở đời 1 thì xây lại được";
    Building* rebuilt = PlaceBuilding(g, th, 2, 2, Team::Player, false);
    ASSERT_NE(rebuilt, nullptr);
    EXPECT_EQ(CheckBuildRequirements(g, th, Team::Player), PlaceResult::MissingPrerequisite) << "móng cũng tính là đã có một cái";
    g.Age(Team::Player) = 2;
    Prebuilt(g, "GovernmentCenter", 10, 10);
    EXPECT_EQ(CheckBuildRequirements(g, th, Team::Player), PlaceResult::Ok);
}

TEST(Ages, AgeIsResetWhenTheWorldIsInitialized) {
    GameState g = AgeGame();
    g.Age(Team::Player) = 3;
    g.Age(Team::Enemy) = 2;
    InitializeWorld(g);
    EXPECT_EQ(TeamAge(g, Team::Player), 1);
    EXPECT_EQ(TeamAge(g, Team::Enemy), 1);
}
