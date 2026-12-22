#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "MapGen.h"
#include "Pathfinder.h"
#include "TileMap.h"
#include "game/GameState.h"
#include "game/PathService.h"
#include "game/Simulation.h"
#include "game/World.h"

namespace {
    TileMap FromRows(const std::vector<std::string>& rows) {
        TileMap m;
        m.rows = static_cast<int>(rows.size());
        m.cols = static_cast<int>(rows[0].size());
        m.tileSize = 64.0f;
        for (const auto& line : rows) {
            for (char c : line) m.data.push_back(c == '#' ? Tile::Rock : c == '~' ? Tile::Water : c == ',' ? Tile::Dirt : c == 's' ? Tile::Desert : Tile::Grass);
        }
        return m;
    }

    Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

    std::vector<int> LabelIndependent(const TileMap& m, int& regions) {
        std::vector<int> label(static_cast<std::size_t>(m.rows * m.cols), -1);
        regions = 0;
        for (int start = 0; start < m.rows * m.cols; ++start) {
            if (label[static_cast<std::size_t>(start)] != -1 || !m.IsWalkableTile(start / m.cols, start % m.cols)) continue;
            std::vector<int> stack{ start };
            label[static_cast<std::size_t>(start)] = regions;
            while (!stack.empty()) {
                const int cur = stack.back();
                stack.pop_back();
                const int r = cur / m.cols, c = cur % m.cols;
                const int nr[4] = { r - 1, r + 1, r, r }, nc[4] = { c, c, c - 1, c + 1 };
                for (int d = 0; d < 4; ++d) {
                    if (!m.IsWalkableTile(nr[d], nc[d])) continue;
                    const std::size_t ni = static_cast<std::size_t>(nr[d] * m.cols + nc[d]);
                    if (label[ni] != -1) continue;
                    label[ni] = regions;
                    stack.push_back(static_cast<int>(ni));
                }
            }
            ++regions;
        }
        return label;
    }

    int RegionsIndependent(const TileMap& m) {
        int n = 0;
        LabelIndependent(m, n);
        return n;
    }

    GameState NewGame(const TileMap& map) {
        GameState g;
        g.unitTypes.LoadBuiltInDefaults();
        g.buildingTypes.LoadBuiltInDefaults();
        g.map = map;
        InitializeWorld(g);
        return g;
    }

    MapGenParams Params(std::uint32_t seed, int rows, int cols, float water = 0.14f) {
        MapGenParams p;
        p.seed = seed;
        p.rows = rows;
        p.cols = cols;
        p.water = water;
        return p;
    }

    int SeedsPerConfig() {
        const char* env = std::getenv("MAPGEN_SEEDS");
        const int n = env ? std::atoi(env) : 25;
        return std::max(1, n);
    }

    int UnitsInsideWalls(const GameState& g) {
        int n = 0;
        for (const auto& u : g.units) if (u.IsAlive() && !g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++n;
        return n;
    }

    std::string FindDataFile(const std::string& relative) {
        const char* prefixes[] = { "", "../", "../../", "../../../" };
        for (const char* pre : prefixes) {
            const std::string path = std::string(pre) + relative;
            if (std::ifstream(path).good()) return path;
        }
        return "";
    }

    struct Config { int rows, cols; float water; };
    const std::vector<Config>& Configs() {
        static const std::vector<Config> configs = {
            { 16, 16, 0.14f }, { 16, 16, 0.50f }, { 20, 30, 0.14f }, { 20, 30, 0.35f }, { 32, 48, 0.14f }, { 32, 48, 0.35f },
            { 32, 48, 0.50f }, { 48, 48, 0.25f }, { 64, 96, 0.14f }, { 64, 96, 0.45f }, { 16, 80, 0.30f }, { 80, 16, 0.30f },
        };
        return configs;
    }
}

TEST(Regions, EmptyAndOpenMaps) {
    TileMap none;
    EXPECT_EQ(CountWalkableRegions(none), 0);
    EXPECT_TRUE(IsFullyConnected(none));
    const TileMap open = FromRows({ "....", "....", "...." });
    EXPECT_EQ(CountWalkableRegions(open), 1);
    EXPECT_TRUE(IsFullyConnected(open));
    const TileMap sea = FromRows({ "~~~", "~#~" });
    EXPECT_EQ(CountWalkableRegions(sea), 0);    EXPECT_TRUE(IsFullyConnected(sea));
}

TEST(Regions, WaterAndRockSplitTheMap) {
    EXPECT_EQ(CountWalkableRegions(FromRows({ "..~..", "..~..", "..~.." })), 2);
    EXPECT_EQ(CountWalkableRegions(FromRows({ "..#..", "..#..", "..#.." })), 2);
    EXPECT_EQ(CountWalkableRegions(FromRows({ ".~.~.", ".~.~.", ".~.~." })), 3);
    EXPECT_EQ(CountWalkableRegions(FromRows({ "..~..", "..,..", "..~.." })), 1);
    EXPECT_EQ(CountWalkableRegions(FromRows({ "ss,..", "ss,.." })), 1);
}

TEST(Regions, DiagonalContactIsNotConnectedAndAStarAgrees) {
    const TileMap m = FromRows({ ".#", "#." });
    EXPECT_EQ(CountWalkableRegions(m), 2);    const PathResult r = Pathfinder::Find(m, Center(0, 0).x, Center(0, 0).y, Center(1, 1).x, Center(1, 1).y);
    EXPECT_TRUE(r.partial);}

TEST(Regions, OccupiedTilesAreObstacles) {
    TileMap m = FromRows({ "###########", "...........", "###########" });    ASSERT_EQ(CountWalkableRegions(m), 1);
    m.SetOccupied(1, 5, true);    EXPECT_EQ(CountWalkableRegions(m), 2);
    EXPECT_FALSE(IsFullyConnected(m));
    m.SetOccupied(1, 5, false);
    EXPECT_EQ(CountWalkableRegions(m), 1);
}

TEST(Regions, DefinitionMatchesPathfinderOnRandomObstacleMaps) {
    std::uint32_t state = 12345;
    auto next = [&] { state = state * 1664525U + 1013904223U; return state >> 8; };
    int disconnectedPairs = 0, connectedPairs = 0;
    for (int trial = 0; trial < 40; ++trial) {
        const int density = 25 + (trial % 4) * 8;        std::vector<std::string> rows(14, std::string(18, '.'));
        for (auto& row : rows) {
            for (char& c : row) {
                const std::uint32_t roll = next() % 100;
                if (static_cast<int>(roll) < density) c = (next() & 1U) ? '#' : '~';
            }
        }
        const TileMap m = FromRows(rows);
        int regions = 0;
        const std::vector<int> label = LabelIndependent(m, regions);
        EXPECT_EQ(regions, CountWalkableRegions(m));
        std::vector<int> walkable;
        for (int i = 0; i < m.rows * m.cols; ++i) if (label[static_cast<std::size_t>(i)] >= 0) walkable.push_back(i);
        if (walkable.size() < 2) continue;
        for (int k = 0; k < 120; ++k) {
            const int a = walkable[next() % walkable.size()], b = walkable[next() % walkable.size()];
            const Waypoint pa = Center(a / m.cols, a % m.cols), pb = Center(b / m.cols, b % m.cols);
            const bool same = label[static_cast<std::size_t>(a)] == label[static_cast<std::size_t>(b)];
            const PathResult r = Pathfinder::Find(m, pa.x, pa.y, pb.x, pb.y);
            EXPECT_EQ(!r.partial, same) << "trial " << trial << " from tile " << a << " to " << b;
            (same ? connectedPairs : disconnectedPairs)++;
        }
    }
    EXPECT_GT(connectedPairs, 500);    EXPECT_GT(disconnectedPairs, 100);
}

TEST(MapGen, RejectsSizesOutsideTheAllowedRange) {
    TileMap out;
    out.rows = 7;    EXPECT_FALSE(GenerateRandomMap(Params(1, kMinMapGenSide - 1, 40), out));
    EXPECT_FALSE(GenerateRandomMap(Params(1, 40, kMinMapGenSide - 1), out));
    EXPECT_FALSE(GenerateRandomMap(Params(1, kMaxMapGenSide + 1, 40), out));
    EXPECT_FALSE(GenerateRandomMap(Params(1, 40, kMaxMapGenSide + 1), out));
    EXPECT_FALSE(GenerateRandomMap(Params(1, 0, 0), out));
    EXPECT_FALSE(GenerateRandomMap(Params(1, -5, 40), out));
    EXPECT_EQ(out.rows, 7);
    EXPECT_TRUE(out.data.empty());
    EXPECT_TRUE(GenerateRandomMap(Params(1, kMinMapGenSide, kMinMapGenSide), out));    EXPECT_EQ(out.rows, kMinMapGenSide);
    EXPECT_EQ(out.data.size(), static_cast<std::size_t>(kMinMapGenSide * kMinMapGenSide));
}

TEST(MapGen, LargestMapIsGeneratedAndConnected) {
    TileMap out;
    ASSERT_TRUE(GenerateRandomMap(Params(99, kMaxMapGenSide, kMaxMapGenSide, 0.3f), out));
    EXPECT_EQ(out.data.size(), static_cast<std::size_t>(kMaxMapGenSide * kMaxMapGenSide));
    EXPECT_EQ(CountWalkableRegions(out), 1);
}

TEST(MapGen, SameSeedGivesSameMapAndSeedsDiffer) {
    TileMap a, b, c;
    ASSERT_TRUE(GenerateRandomMap(Params(4242, 32, 48), a));
    ASSERT_TRUE(GenerateRandomMap(Params(4242, 32, 48), b));
    ASSERT_TRUE(GenerateRandomMap(Params(4243, 32, 48), c));
    EXPECT_TRUE(a.data == b.data);
    ASSERT_EQ(a.mines.size(), b.mines.size());
    ASSERT_EQ(a.plants.size(), b.plants.size());
    for (std::size_t i = 0; i < a.mines.size(); ++i) {
        EXPECT_EQ(a.mines[i].row, b.mines[i].row);
        EXPECT_EQ(a.mines[i].col, b.mines[i].col);
        EXPECT_EQ(a.mines[i].amount, b.mines[i].amount);
    }
    for (std::size_t i = 0; i < a.plants.size(); ++i) {
        EXPECT_EQ(a.plants[i].row, b.plants[i].row);
        EXPECT_EQ(a.plants[i].col, b.plants[i].col);
        EXPECT_EQ(a.plants[i].kind, b.plants[i].kind);
    }
    ASSERT_EQ(a.spawns.size(), b.spawns.size());
    for (std::size_t i = 0; i < a.spawns.size(); ++i) EXPECT_EQ(a.spawns[i].pos.x, b.spawns[i].pos.x);
    EXPECT_FALSE(a.data == c.data);}

TEST(MapGen, TerrainFractionsFollowTheParameters) {
    MapGenParams p = Params(5, 48, 64);
    p.water = 0.20f;
    p.rock = 0.10f;
    p.desert = 0.25f;
    TileMap m;
    ASSERT_TRUE(GenerateRandomMap(p, m));
    const double total = static_cast<double>(m.data.size());
    auto frac = [&](Tile t) { return static_cast<double>(std::count(m.data.begin(), m.data.end(), t)) / total; };
    EXPECT_NEAR(frac(Tile::Water), 0.20, 0.06);
    EXPECT_NEAR(frac(Tile::Rock), 0.10, 0.06);
    EXPECT_NEAR(frac(Tile::Desert), 0.25, 0.09);
    EXPECT_GT(frac(Tile::Grass), 0.10);
}

namespace {
    int CountMines(const TileMap& m, ResourceKind kind) {
        return static_cast<int>(std::count_if(m.mines.begin(), m.mines.end(), [&](const MineSpawn& s) { return s.kind == kind; }));
    }
}

TEST(MapGen, ExtremeParametersAreClampedAndStillConnected) {
    MapGenParams p = Params(8, 32, 48);
    p.water = 5.0f;    p.rock = 5.0f;
    p.desert = -3.0f;    p.dirt = 9.0f;
    p.forest = 9.0f;
    p.mines = 999;
    p.quarries = 999;
    p.fruitTrees = -4;
    p.startGold = -50;
    p.startFood = -1;
    p.startWood = -1;
    TileMap m;
    ASSERT_TRUE(GenerateRandomMap(p, m));
    EXPECT_EQ(CountWalkableRegions(m), 1);
    EXPECT_LE(CountMines(m, ResourceKind::Gold), 16);
    EXPECT_LE(CountMines(m, ResourceKind::Stone), 16);
    EXPECT_EQ(m.startGold, 0);
    EXPECT_EQ(m.startFood, 0);
    EXPECT_EQ(m.startWood, 0);
    const std::size_t walkable = static_cast<std::size_t>(std::count_if(m.data.begin(), m.data.end(), [](Tile t) { return t != Tile::Water && t != Tile::Rock; }));
    EXPECT_GT(walkable * 100, m.data.size() * 30);}

TEST(MapGen, HasAllTerrainTypesAndTheRequestedObjects) {
    int withAll = 0;
    int minMines = 99, minFruit = 99;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        MapGenParams p = Params(seed, 40, 60);
        TileMap m;
        MapGenStats st;
        ASSERT_TRUE(GenerateRandomMap(p, m, &st));
        auto has = [&](Tile t) { return std::find(m.data.begin(), m.data.end(), t) != m.data.end(); };
        if (has(Tile::Grass) && has(Tile::Dirt) && has(Tile::Water) && has(Tile::Rock) && has(Tile::Desert)) ++withAll;
        minMines = std::min(minMines, CountMines(m, ResourceKind::Gold));
        minFruit = std::min(minFruit, st.fruitTrees);
        EXPECT_EQ(static_cast<int>(m.plants.size()), st.woodTrees + st.fruitTrees);
        EXPECT_EQ(st.mines, CountMines(m, ResourceKind::Gold));
        EXPECT_EQ(st.quarries, CountMines(m, ResourceKind::Stone));
        EXPECT_GE(st.quarries, 1) << "seed " << seed;
        EXPECT_GT(st.woodTrees, 80) << "seed " << seed;        EXPECT_EQ(m.startGold, 300);
        EXPECT_EQ(m.startFood, 200);
        EXPECT_EQ(m.startWood, 200);
        ASSERT_EQ(m.buildings.size(), 1u);
        EXPECT_EQ(m.buildings[0].type, "Townhall");
        EXPECT_EQ(m.spawns.size(), 8u);
        EXPECT_GE(m.enemySpawns.size(), 3u);
    }
    EXPECT_EQ(withAll, 20);
    EXPECT_GE(minMines, 4);    EXPECT_GE(minFruit, 6);}

TEST(Connectivity, EveryGeneratedMapIsFullyConnectedBeforeAndAfterWorldInit) {
    const int seeds = SeedsPerConfig();
    int total = 0;
    for (const Config& cfg : Configs()) {
        for (int s = 1; s <= seeds; ++s) {
            const std::uint32_t seed = static_cast<std::uint32_t>(s * 7919 + cfg.rows * 31 + cfg.cols);
            TileMap m;
            ASSERT_TRUE(GenerateRandomMap(Params(seed, cfg.rows, cfg.cols, cfg.water), m)) << "seed " << seed;
            ASSERT_EQ(RegionsIndependent(m), 1) << "terrain, seed " << seed << " " << cfg.rows << "x" << cfg.cols << " water " << cfg.water;
            ASSERT_EQ(CountWalkableRegions(m), 1);
            GameState g = NewGame(m);
            ASSERT_EQ(RegionsIndependent(g.map), 1) << "after InitializeWorld, seed " << seed << " " << cfg.rows << "x" << cfg.cols << " water " << cfg.water;
            ASSERT_TRUE(IsFullyConnected(g.map));
            ++total;
        }
    }
    EXPECT_EQ(total, static_cast<int>(Configs().size()) * seeds);
}

TEST(Connectivity, FragmentedTerrainIsRepairedByFillingAndBridging) {
    int fragmented = 0, bridged = 0, filled = 0, bridgeTilesTotal = 0, total = 0;
    for (const Config& cfg : Configs()) {
        for (int s = 1; s <= 10; ++s) {
            TileMap m;
            MapGenStats st;
            ASSERT_TRUE(GenerateRandomMap(Params(static_cast<std::uint32_t>(s * 104729 + cfg.cols), cfg.rows, cfg.cols, cfg.water), m, &st));
            ++total;
            if (st.regionsBeforeFix > 1) ++fragmented;
            if (st.bridgesCarved > 0) ++bridged;
            if (st.islandsFilled > 0) ++filled;
            bridgeTilesTotal += st.bridgeTiles;
            if (st.regionsBeforeFix > 1) { EXPECT_GT(st.islandsFilled + st.bridgesCarved, 0); }            EXPECT_GE(st.bridgeTiles, st.bridgesCarved);            EXPECT_EQ(CountWalkableRegions(m), 1);
        }
    }
    EXPECT_GT(fragmented, total / 2);    EXPECT_GT(bridged, 20);
    EXPECT_GT(filled, 20);
    EXPECT_GT(bridgeTilesTotal, 40);
}

TEST(Connectivity, EverythingTheGeneratorPlacedSurvivesWorldInit) {
    const int seeds = std::max(5, SeedsPerConfig() / 2);
    for (const Config& cfg : Configs()) {
        for (int s = 1; s <= seeds; ++s) {
            TileMap m;
            ASSERT_TRUE(GenerateRandomMap(Params(static_cast<std::uint32_t>(s * 31 + cfg.rows), cfg.rows, cfg.cols, cfg.water), m));
            GameState g = NewGame(m);
            EXPECT_EQ(g.resources.size(), m.mines.size() + m.plants.size());
            EXPECT_EQ(g.buildings.size(), m.buildings.size());
            EXPECT_EQ(g.units.size(), m.spawns.size() + m.enemySpawns.size() + m.animalSpawns.size());
            EXPECT_GE(m.animalSpawns.size(), 3u) << "nai + su tu + voi";
            EXPECT_EQ(UnitsInsideWalls(g), 0);
            for (const auto& u : g.units) {
                EXPECT_TRUE(g.map.IsWalkableTile(static_cast<int>(u.y / 64.0f), static_cast<int>(u.x / 64.0f)));
            }
        }
    }
}

TEST(Connectivity, TwoBasesAreSeparatedAndInSeparateCorners) {
    for (const Config& cfg : Configs()) {
        for (int s = 1; s <= 8; ++s) {
            TileMap m;
            ASSERT_TRUE(GenerateRandomMap(Params(static_cast<std::uint32_t>(s * 977 + cfg.cols), cfg.rows, cfg.cols, cfg.water), m));
            GameState g = NewGame(m);
            ASSERT_EQ(g.buildings.size(), 1u);
            const Waypoint town = { (static_cast<float>(g.buildings[0].fp.col) + 1.5f) * 64.0f, (static_cast<float>(g.buildings[0].fp.row) + 1.5f) * 64.0f };
            for (const auto& u : g.units) {
                if (u.team != Team::Enemy) continue;
                EXPECT_GE(std::hypot(u.x - town.x, u.y - town.y), 4.0f * 64.0f) << "enemy too close to the player's base, seed " << s;
            }
        }
    }
}

TEST(Movement, PathfinderReachesEveryWalkableTileInGeneratedMaps) {
    int checked = 0;
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
        for (float water : { 0.14f, 0.45f }) {
            TileMap m;
            ASSERT_TRUE(GenerateRandomMap(Params(seed, 24, 32, water), m));
            GameState g = NewGame(m);
            std::vector<Waypoint> sources;
            sources.push_back({ g.units.front().x, g.units.front().y });            sources.push_back({ g.units.back().x, g.units.back().y });            for (int r = 0; r < g.map.rows && sources.size() < 3; ++r) {
                for (int c = 0; c < g.map.cols && sources.size() < 3; ++c) {
                    if (g.map.IsWalkableTile(r, c) && ((r * 7 + c * 13 + static_cast<int>(seed)) % 97) == 0) sources.push_back(Center(r, c));
                }
            }
            for (const Waypoint& from : sources) {
                for (int r = 0; r < g.map.rows; ++r) {
                    for (int c = 0; c < g.map.cols; ++c) {
                        if (!g.map.IsWalkableTile(r, c)) continue;
                        const Waypoint to = Center(r, c);
                        const PathResult res = Pathfinder::Find(g.map, from.x, from.y, to.x, to.y);
                        ASSERT_FALSE(res.partial) << "seed " << seed << " water " << water << ": no path to tile (" << r << "," << c << ")";
                        ++checked;
                    }
                }
            }
        }
    }
    EXPECT_GT(checked, 10000);
}

TEST(Movement, SoldierWalksToTheFarthestTileOfWateryMaps) {
    int bridgedMaps = 0;
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
        TileMap m;
        MapGenStats st;
        ASSERT_TRUE(GenerateRandomMap(Params(seed * 53, 24, 36, 0.40f), m, &st));
        if (st.bridgesCarved > 0) ++bridgedMaps;
        GameState g = NewGame(m);
        g.units.erase(std::remove_if(g.units.begin(), g.units.end(), [](const Unit& u) { return u.team == Team::Enemy; }), g.units.end());
        g.startCount[static_cast<int>(Team::Enemy)] = 0;        Unit* soldier = nullptr;
        for (auto& u : g.units) if (u.team == Team::Player) { soldier = &u; break; }
        ASSERT_NE(soldier, nullptr);
        const EntityId id = soldier->id;

        Waypoint far{ soldier->x, soldier->y };
        float best = -1.0f;
        for (int r = 0; r < g.map.rows; ++r) {
            for (int c = 0; c < g.map.cols; ++c) {
                if (!g.map.IsWalkableTile(r, c)) continue;
                const Waypoint p = Center(r, c);
                const float d = std::hypot(p.x - soldier->x, p.y - soldier->y);
                if (d > best) { best = d; far = p; }
            }
        }
        OrderMoveTo(g, *g.FindUnit(id), far.x, far.y);
        bool arrived = false;
        for (int t = 0; t < 180 * kTickRate && !arrived; ++t) {
            StepSimulation(g, kTickDt);
            const Unit* u = g.FindUnit(id);
            arrived = std::hypot(u->x - far.x, u->y - far.y) < 40.0f;
        }
        EXPECT_TRUE(arrived) << "seed " << seed * 53 << ": soldier never reached the farthest tile";
        EXPECT_EQ(UnitsInsideWalls(g), 0);
    }
    EXPECT_GT(bridgedMaps, 0);}

TEST(ShippedMaps, Map04HasNoIsolatedRegion) {
    const std::string path = FindDataFile("Maps/Map04.txt");
    if (path.empty()) { std::printf("      (skip: Maps/Map04.txt not found)\n"); return; }
    TileMap m;
    ASSERT_TRUE(LoadTileMap(path, m));
    GameState g = NewGame(m);
    EXPECT_EQ(RegionsIndependent(g.map), 1);
    EXPECT_TRUE(IsFullyConnected(g.map));
}

namespace {
    int CountTiles(const TileMap& m, Tile t) { return static_cast<int>(std::count(m.data.begin(), m.data.end(), t)); }
    int CountPlants(const TileMap& m, ResourceKind kind) {
        int n = 0;
        for (const auto& p : m.plants) if (p.kind == kind) ++n;
        return n;
    }
    bool GenerateWithRetry(MapSize size, MapTheme theme, std::uint32_t seed, TileMap& out) {
        for (std::uint32_t k = 0; k < 8; ++k) {
            if (GenerateRandomMap(MakeMapGenParams(size, theme, seed + k * 7919U), out)) return true;
        }
        return false;
    }
}

TEST(MapSettings, SizesGrowAndKeepTheMapConnected) {
    int prevArea = 0;
    for (int s = 0; s < kMapSizeCount; ++s) {
        const MapGenParams p = MakeMapGenParams(static_cast<MapSize>(s), MapTheme::Forest, 11U);
        EXPECT_GT(p.rows * p.cols, prevArea) << MapSizeName(static_cast<MapSize>(s));
        EXPECT_GE(p.rows, kMinMapGenSide);
        EXPECT_LE(p.cols, kMaxMapGenSide);
        prevArea = p.rows * p.cols;
        TileMap m;
        ASSERT_TRUE(GenerateWithRetry(static_cast<MapSize>(s), MapTheme::Forest, 11U, m)) << MapSizeName(static_cast<MapSize>(s));
        EXPECT_EQ(m.rows, p.rows);
        EXPECT_EQ(m.cols, p.cols);
        EXPECT_TRUE(IsFullyConnected(m));
    }
    EXPECT_EQ(MakeMapGenParams(MapSize::Medium, MapTheme::Forest, 1U).rows, 48);
    EXPECT_EQ(MakeMapGenParams(MapSize::Medium, MapTheme::Forest, 1U).cols, 72);
    EXPECT_EQ(MakeMapGenParams(MapSize::Gigantic, MapTheme::Forest, 1U).rows, 128);
    EXPECT_EQ(MakeMapGenParams(MapSize::Gigantic, MapTheme::Forest, 1U).cols, 192);
}

TEST(MapSettings, ResourcesScaleWithTheMapSize) {
    const MapGenParams small = MakeMapGenParams(MapSize::Small, MapTheme::Forest, 1U);
    const MapGenParams huge = MakeMapGenParams(MapSize::Huge, MapTheme::Forest, 1U);
    EXPECT_GT(huge.mines, small.mines);
    EXPECT_GT(huge.quarries, small.quarries);
    EXPECT_GT(huge.fruitTrees, small.fruitTrees);
}

TEST(MapSettings, ThemesLookDifferent) {
    for (std::uint32_t seed : { 3U, 17U, 101U }) {
        TileMap forest, desert, lakes;
        ASSERT_TRUE(GenerateWithRetry(MapSize::Medium, MapTheme::Forest, seed, forest));
        ASSERT_TRUE(GenerateWithRetry(MapSize::Medium, MapTheme::Desert, seed, desert));
        ASSERT_TRUE(GenerateWithRetry(MapSize::Medium, MapTheme::Lakes, seed, lakes));
        EXPECT_GT(CountPlants(forest, ResourceKind::Wood), 2 * CountPlants(desert, ResourceKind::Wood)) << seed;
        EXPECT_GT(CountTiles(desert, Tile::Desert), 3 * CountTiles(forest, Tile::Desert)) << seed;
        EXPECT_GT(CountTiles(lakes, Tile::Water), 2 * CountTiles(forest, Tile::Water)) << seed;
        EXPECT_GT(CountTiles(lakes, Tile::Water), 2 * CountTiles(desert, Tile::Water)) << seed;
        for (const TileMap* m : { &forest, &desert, &lakes }) EXPECT_TRUE(IsFullyConnected(*m)) << seed;
    }
}

TEST(MapSettings, LakesThemeHasARiverAcrossTheMap) {
    TileMap m;
    ASSERT_TRUE(GenerateWithRetry(MapSize::Large, MapTheme::Lakes, 5U, m));
    int columnsWithWater = 0;
    for (int c = 0; c < m.cols; ++c) {
        for (int r = 0; r < m.rows; ++r) {
            if (m.data[static_cast<std::size_t>(r * m.cols + c)] == Tile::Water) { ++columnsWithWater; break; }
        }
    }
    EXPECT_GE(columnsWithWater, m.cols * 3 / 4);
    EXPECT_TRUE(IsFullyConnected(m));
}

TEST(MapSettings, EverySizeAndThemeStartsAPlayableWorld) {
    for (int s = 0; s < kMapSizeCount; ++s) {
        for (int t = 0; t < kMapThemeCount; ++t) {
            GameState g;
            ASSERT_TRUE(GenerateWithRetry(static_cast<MapSize>(s), static_cast<MapTheme>(t), 29U, g.map))
                << MapSizeName(static_cast<MapSize>(s)) << " " << MapThemeName(static_cast<MapTheme>(t));
            InitializeWorld(g);
            EXPECT_GT(g.CountUnits(Team::Player, true), 0);
            EXPECT_GT(g.CountUnits(Team::Enemy, true), 0);
            EXPECT_FALSE(g.buildings.empty());
            EXPECT_FALSE(g.resources.empty());
        }
    }
}

TEST(MapSettings, MostSeedsSucceedOnTheFirstTry) {
    for (int s = 0; s < kMapSizeCount; ++s) {
        for (int t = 0; t < kMapThemeCount; ++t) {
            int ok = 0;
            const int tries = s >= static_cast<int>(MapSize::Large) ? 10 : 30;
            for (int k = 0; k < tries; ++k) {
                TileMap m;
                if (GenerateRandomMap(MakeMapGenParams(static_cast<MapSize>(s), static_cast<MapTheme>(t), 1000U + static_cast<std::uint32_t>(k)), m)) ++ok;
            }
            EXPECT_GE(ok * 10, tries * 8) << MapSizeName(static_cast<MapSize>(s)) << " " << MapThemeName(static_cast<MapTheme>(t));
        }
    }
}
