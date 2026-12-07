#include <gtest/gtest.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <numeric>
#include <queue>
#include <string>
#include <map>
#include <set>
#include <vector>

#include "FlowField.h"
#include "Path.h"
#include "Pathfinder.h"
#include "PathGrid.h"
#include "TileMap.h"
#include "game/Formation.h"
#include "game/Ai.h"
#include "game/GameState.h"
#include "game/Movement.h"
#include "game/Orders.h"
#include "game/PathService.h"
#include "game/Simulation.h"
#include "game/World.h"

static bool g_bench = false;

#define CHECK(cond) EXPECT_TRUE(cond)
#define CHECK_MSG(cond, ...) EXPECT_TRUE(cond) << [&]() { \
    char buf[512]; std::snprintf(buf, sizeof(buf), __VA_ARGS__); return std::string(buf); }()
static void Section(const char* name) { std::printf("[%s]\n", name); }

struct Rng {
    std::uint32_t s;
    explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
    std::uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int Int(int lo, int hi) { return lo + static_cast<int>(Next() % static_cast<std::uint32_t>(hi - lo + 1)); }    float Float() { return static_cast<float>(Next() % 100000u) / 100000.0f; }
};

static TileMap MakeMap(const std::vector<std::string>& rows) {
    TileMap m;
    m.rows = static_cast<int>(rows.size());
    m.cols = static_cast<int>(rows[0].size());
    m.tileSize = 64.0f;
    for (const auto& line : rows) {
        for (char c : line) m.data.push_back(c == '#' ? Tile::Rock : c == '~' ? Tile::Water : c == ',' ? Tile::Dirt : Tile::Grass);
    }
    return m;
}

static std::vector<std::string> BlankRows(int rows, int cols, char fill = '.') {
    return std::vector<std::string>(static_cast<size_t>(rows), std::string(static_cast<size_t>(cols), fill));
}

static Waypoint Center(int row, int col) { return { (static_cast<float>(col) + 0.5f) * 64.0f, (static_cast<float>(row) + 0.5f) * 64.0f }; }

static GameState MakeGame(const TileMap& map) {
    GameState g;
    g.map = map;
    g.unitTypes.LoadBuiltInDefaults();
    return g;
}

static Unit& Add(GameState& g, Team team, Waypoint p, const char* type = nullptr) {
    const int idx = type ? g.unitTypes.IndexOf(type) : g.unitTypes.DefaultIndexFor(team);
    return g.AddUnit(p.x, p.y, team, idx);
}

static void Run(GameState& g, int ticks) { for (int i = 0; i < ticks; ++i) StepSimulation(g, kTickDt); }

static bool Moving(const Unit& u) { return u.hasMoveGoal || !u.path.empty() || u.pathPending; }

static float RunUntilIdle(GameState& g, float maxSeconds, const std::function<void()>& perTick = nullptr) {
    const int maxTicks = static_cast<int>(maxSeconds * kTickRate);
    for (int t = 0; t < maxTicks; ++t) {
        bool any = !g.pathQueue.empty();
        for (const auto& u : g.units) if (u.IsAlive() && Moving(u)) { any = true; break; }
        if (!any) return static_cast<float>(t) * kTickDt;
        StepSimulation(g, kTickDt);
        if (perTick) perTick();
    }
    return maxSeconds;
}

static float MinPairDistance(const GameState& g) {
    float best = 1e9f;
    for (size_t i = 0; i < g.units.size(); ++i)
        for (size_t j = i + 1; j < g.units.size(); ++j)
            if (g.units[i].IsAlive() && g.units[j].IsAlive()) best = std::min(best, std::hypot(g.units[i].x - g.units[j].x, g.units[i].y - g.units[j].y));
    return best;
}

static int UnitsInsideWalls(const GameState& g) {
    int n = 0;
    for (const auto& u : g.units) if (u.IsAlive() && !g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++n;
    return n;
}

static bool DenseSafe(const TileMap& m, Waypoint a, Waypoint b) {
    const float len = std::hypot(b.x - a.x, b.y - a.y);
    const int n = std::max(1, static_cast<int>(std::ceil(len)));
    for (int i = 0; i <= n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        if (!m.CanBoxStandAt(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, kSquareSize)) return false;
    }
    return true;
}

static float PolylineLength(Waypoint start, const std::vector<Waypoint>& pts) {
    float len = 0.0f;
    Waypoint prev = start;
    for (const auto& p : pts) { len += std::hypot(p.x - prev.x, p.y - prev.y); prev = p; }
    return len;
}

static float OracleCost(const TileMap& m, int sr, int sc, int gr, int gc) {
    const int n = m.rows * m.cols;
    std::vector<float> d(static_cast<size_t>(n), 1e30f);
    std::vector<char> done(static_cast<size_t>(n), 0);
    d[static_cast<size_t>(sr * m.cols + sc)] = 0.0f;
    for (;;) {
        int best = -1;
        for (int i = 0; i < n; ++i) if (!done[static_cast<size_t>(i)] && d[static_cast<size_t>(i)] < 1e29f && (best < 0 || d[static_cast<size_t>(i)] < d[static_cast<size_t>(best)])) best = i;
        if (best < 0) break;
        done[static_cast<size_t>(best)] = 1;
        const int r = best / m.cols, c = best % m.cols;
        for (int dr = -1; dr <= 1; ++dr) for (int dc = -1; dc <= 1; ++dc) {
            if (!dr && !dc) continue;
            const int nr = r + dr, nc = c + dc;
            if (!m.IsWalkableTile(nr, nc)) continue;
            if (dr && dc && (!m.IsWalkableTile(r + dr, c) || !m.IsWalkableTile(r, c + dc))) continue;            const float cost = (dr && dc) ? 1.41421356f : 1.0f;
            const size_t ni = static_cast<size_t>(nr * m.cols + nc);
            if (d[static_cast<size_t>(best)] + cost < d[ni]) d[ni] = d[static_cast<size_t>(best)] + cost;
        }
    }
    const float r = d[static_cast<size_t>(gr * m.cols + gc)];
    return r > 1e29f ? -1.0f : r;
}

static void TileOf(const TileMap& m, Waypoint p, int& r, int& c) {
    r = std::clamp(static_cast<int>(std::floor(p.y / m.tileSize)), 0, m.rows - 1);
    c = std::clamp(static_cast<int>(std::floor(p.x / m.tileSize)), 0, m.cols - 1);
}

static float RawPathCost(const TileMap& m, Waypoint start, const std::vector<Waypoint>& pts) {
    int pr, pc;
    TileOf(m, start, pr, pc);
    float cost = 0.0f;
    for (const auto& p : pts) {
        int r, c;
        TileOf(m, p, r, c);
        const int dr = std::abs(r - pr), dc = std::abs(c - pc);
        if (dr > 1 || dc > 1) return -2.0f;        cost += (dr && dc) ? 1.41421356f : 1.0f;
        pr = r; pc = c;
    }
    return cost;
}

static TileMap RandomMap(Rng& rng, int rows, int cols, int obstaclePercent) {
    auto rowsV = BlankRows(rows, cols);
    for (auto& line : rowsV) for (auto& ch : line) {
        const int roll = rng.Int(0, 99);
        if (roll < obstaclePercent) ch = (rng.Int(0, 1) ? '#' : '~');
    }
    return MakeMap(rowsV);
}

static bool Walkable(const TileMap& m, int r, int c) { return m.IsWalkableTile(r, c); }

TEST(PathingTest, PathContainer) {
    Section("Path: O(1) access to the first waypoint by index");    Path p;
    CHECK(p.empty() && p.size() == 0);
    p.assign({ {1, 1}, {2, 2}, {3, 3} });
    CHECK(p.size() == 3 && p.front().x == 1 && p.back().x == 3);
    p.pop_front();
    CHECK(p.size() == 2 && p.front().x == 2);
    float sum = 0; for (const auto& w : p) sum += w.x;
    CHECK(sum == 5.0f);    p.pop_front(); p.pop_front();
    CHECK(p.empty() && p.begin() == p.end());
    p.pop_front();    CHECK(p.empty());
    p.assign({ {9, 9} });
    CHECK(p.size() == 1 && p.front().x == 9);
    p.clear();
    CHECK(p.empty());

    std::vector<Waypoint> many;
    for (int i = 0; i < 1000; ++i) many.push_back({ static_cast<float>(i), 0.0f });
    p.assign(many);
    bool order = true;
    for (int i = 0; i < 1000; ++i) { if (p.front().x != static_cast<float>(i) || p.size() != static_cast<size_t>(1000 - i)) order = false; p.pop_front(); }
    CHECK(order && p.empty());
}

TEST(PathingTest, AStarMatchesOracle) {
    Section("A*: shortest path matches the oracle (random maps)");    Rng rng(12345);
    int compared = 0, unreachable = 0, mismatches = 0, invalid = 0;
    for (int mapNo = 0; mapNo < 40; ++mapNo) {
        const TileMap m = RandomMap(rng, 22, 26, 20 + (mapNo % 3) * 8);
        for (int q = 0; q < 12; ++q) {
            int sr, sc, gr, gc;
            int tries = 0;
            do { sr = rng.Int(0, m.rows - 1); sc = rng.Int(0, m.cols - 1); } while (!Walkable(m, sr, sc) && ++tries < 100);
            tries = 0;
            do { gr = rng.Int(0, m.rows - 1); gc = rng.Int(0, m.cols - 1); } while (!Walkable(m, gr, gc) && ++tries < 100);
            if (!Walkable(m, sr, sc) || !Walkable(m, gr, gc) || (sr == gr && sc == gc)) continue;
            const Waypoint s = Center(sr, sc), g = Center(gr, gc);
            const PathResult res = Pathfinder::FindRaw(m, s.x, s.y, g.x, g.y);
            const float oracle = OracleCost(m, sr, sc, gr, gc);
            if (oracle < 0) {
                ++unreachable;
                if (!res.partial) ++mismatches;                continue;
            }
            ++compared;
            if (res.partial || res.points.empty()) { ++mismatches; continue; }
            const float cost = RawPathCost(m, s, res.points);
            if (cost < 0) ++invalid;
            else if (std::abs(cost - oracle) > 1e-3f) ++mismatches;
        }
    }
    CHECK_MSG(compared > 150, "only %d queries could be compared", compared);    CHECK_MSG(unreachable > 5, "expected some unreachable cases (%d)", unreachable);    CHECK_MSG(mismatches == 0, "%d queries differ from the oracle", mismatches);    CHECK_MSG(invalid == 0, "%d raw paths contain non-adjacent waypoints", invalid);}

TEST(PathingTest, Smoothing) {
    Section("Smoothing: move straight through open space without cutting through walls");    {        const TileMap m = MakeMap(BlankRows(16, 20));
        const Waypoint a = Center(1, 1), b = Center(13, 17);
        const PathResult raw = Pathfinder::FindRaw(m, a.x, a.y, b.x, b.y);
        const PathResult sm = Pathfinder::Find(m, a.x, a.y, b.x, b.y);
        CHECK(raw.points.size() > 5);
        CHECK(sm.points.size() == 1 && sm.points[0].x == b.x && sm.points[0].y == b.y);
        CHECK(!sm.partial);
    }
    {        auto rows = BlankRows(14, 20);
        for (int r = 2; r < 11; ++r) rows[static_cast<size_t>(r)][10] = '#';
        for (int c = 4; c < 11; ++c) rows[10][static_cast<size_t>(c)] = '#';
        const TileMap m = MakeMap(rows);
        const Waypoint a = Center(5, 2), b = Center(5, 17);
        const PathResult raw = Pathfinder::FindRaw(m, a.x, a.y, b.x, b.y);
        const PathResult sm = Pathfinder::Find(m, a.x, a.y, b.x, b.y);
        CHECK(!sm.points.empty() && sm.points.size() < raw.points.size());
        CHECK(PolylineLength(a, sm.points) <= PolylineLength(a, raw.points) + 0.01f);
        Waypoint prev = a; bool safe = true;
        for (const auto& p : sm.points) { if (!DenseSafe(m, prev, p)) safe = false; prev = p; }
        CHECK(safe);
    }
    {        Rng rng(777);
        int checked = 0, unsafe = 0, longer = 0, endDiff = 0;
        for (int mapNo = 0; mapNo < 30; ++mapNo) {
            const TileMap m = RandomMap(rng, 20, 24, 15 + (mapNo % 4) * 5);
            for (int q = 0; q < 10; ++q) {
                const int sr = rng.Int(0, m.rows - 1), sc = rng.Int(0, m.cols - 1), gr = rng.Int(0, m.rows - 1), gc = rng.Int(0, m.cols - 1);
                if (!Walkable(m, sr, sc) || !Walkable(m, gr, gc) || (sr == gr && sc == gc)) continue;
                const Waypoint a = Center(sr, sc), b = Center(gr, gc);
                const PathResult raw = Pathfinder::FindRaw(m, a.x, a.y, b.x, b.y);
                const PathResult sm = Pathfinder::Find(m, a.x, a.y, b.x, b.y);
                if (raw.points.empty() || sm.points.empty()) continue;
                ++checked;
                Waypoint prev = a;
                for (const auto& p : sm.points) { if (!DenseSafe(m, prev, p)) { ++unsafe; break; } prev = p; }
                if (PolylineLength(a, sm.points) > PolylineLength(a, raw.points) + 0.05f) ++longer;
                if (sm.points.back().x != raw.points.back().x || sm.points.back().y != raw.points.back().y) ++endDiff;
            }
        }
        CHECK_MSG(checked > 100, "only %d paths were checked", checked);        CHECK_MSG(unsafe == 0, "%d smoothed paths cut through walls", unsafe);        CHECK_MSG(longer == 0, "%d smoothed paths are longer than raw paths", longer);        CHECK_MSG(endDiff == 0, "%d smoothed paths changed the endpoint", endDiff);    }
    {        auto rows = BlankRows(11, 20);
        for (int r = 0; r < 11; ++r) rows[static_cast<size_t>(r)][10] = '#';
        rows[5][10] = '.';
        const TileMap m = MakeMap(rows);
        const Waypoint a = Center(2, 3), b = Center(8, 16);
        const PathResult sm = Pathfinder::Find(m, a.x, a.y, b.x, b.y);
        CHECK(!sm.points.empty() && !sm.partial);
        bool throughGap = false;
        Waypoint prev = a;
        for (const auto& p : sm.points) {
            if (DenseSafe(m, prev, p) && ((prev.x < 640 && p.x > 640) || (prev.x == 640 && prev.y > 320 && prev.y < 384))) throughGap = true;
            prev = p;
        }
        CHECK(throughGap);
    }
    {        auto rows = BlankRows(6, 8);
        rows[2][4] = '#';
        const TileMap m = MakeMap(rows);
        float x = 4 * 64.0f - 3.0f, y = 2.5f * 64.0f;        CHECK(Pathfinder::NormalizeGoal(m, x, y));
        CHECK(m.CanBoxStandAt(x, y, kPathClearance));
        float ex = 20.0f, ey = 20.0f;        CHECK(Pathfinder::NormalizeGoal(m, ex, ey) && ex == 20.0f && ey == 20.0f);
        float wx = 4.5f * 64.0f, wy = 2.5f * 64.0f;        CHECK(!Pathfinder::NormalizeGoal(m, wx, wy));
    }
}

TEST(PathingTest, ClosestReachable) {
    Section("Goal in an isolated region: move to the closest reachable point");    std::vector<std::string> rows = {
        "....~~~~~~....",
        "....~....~....",
        "....~.##.~....",
        "....~....~....",
        "....~~~~~~....",
        "..............",
    };
    const TileMap m = MakeMap(rows);
    const Waypoint start = Center(2, 1);
    const Waypoint click = Center(2, 7);    const PathResult res = Pathfinder::Find(m, start.x, start.y, 7.0f * 64.0f + 10.0f, 1.5f * 64.0f);
    CHECK(res.partial);
    CHECK(!res.points.empty());
    const float cx = 7.0f * 64.0f + 10.0f, cy = 1.5f * 64.0f;
    float bestD = 1e30f;
    for (int r = 0; r < m.rows; ++r) for (int c = 0; c < m.cols; ++c) {
        if (!Walkable(m, r, c) || OracleCost(m, 2, 1, r, c) < 0) continue;        const Waypoint ctr = Center(r, c);
        bestD = std::min(bestD, std::hypot(ctr.x - cx, ctr.y - cy));
    }
    if (!res.points.empty()) {
        const Waypoint e = res.points.back();
        CHECK_MSG(std::abs(std::hypot(e.x - cx, e.y - cy) - bestD) < 0.01f, "path endpoint is %.1f from the clicked point; the best possible distance is %.1f", std::hypot(e.x - cx, e.y - cy), bestD);        int er, ec; TileOf(m, e, er, ec);
        CHECK(OracleCost(m, 2, 1, er, ec) >= 0);
    }
    (void)click;

    const float clickX = 10.5f * 64.0f, clickY = 1.5f * 64.0f;    const Waypoint inIsland = Center(3, 5);
    const PathResult toEdge = Pathfinder::Find(m, inIsland.x, inIsland.y, clickX, clickY);
    CHECK(toEdge.partial && !toEdge.points.empty());
    if (!toEdge.points.empty()) {
        CHECK(std::abs(toEdge.points.back().x - Center(1, 8).x) < 0.01f && std::abs(toEdge.points.back().y - Center(1, 8).y) < 0.01f);
    }
    const Waypoint atEdge = Center(1, 8);
    const PathResult stay = Pathfinder::Find(m, atEdge.x, atEdge.y, clickX, clickY);
    CHECK(stay.partial && stay.points.empty());

    auto lake = BlankRows(30, 30);
    for (int r = 4; r < 26; ++r) for (int c = 4; c < 26; ++c) lake[static_cast<size_t>(r)][static_cast<size_t>(c)] = '~';
    const TileMap lm = MakeMap(lake);
    const Waypoint a = Center(1, 1);
    const PathResult across = Pathfinder::Find(lm, a.x, a.y, 15.0f * 64.0f, 15.0f * 64.0f);
    CHECK(!across.points.empty());
    if (!across.points.empty()) {
        const Waypoint e = across.points.back();
        int er, ec; TileOf(lm, e, er, ec);
        CHECK(Walkable(lm, er, ec));
    }
    const TileMap dead = MakeMap(BlankRows(4, 4, '#'));
    CHECK(Pathfinder::Find(dead, 10, 10, 100, 100).points.empty());
}

TEST(PathingTest, SlotAssignment) {
    Section("Assign formation slots by distance");    Rng rng(2024);
    auto totalDist = [](const std::vector<Waypoint>& from, const std::vector<Waypoint>& slots, const std::vector<int>& of) {
        double t = 0; for (size_t i = 0; i < from.size(); ++i) t += std::hypot(from[i].x - slots[static_cast<size_t>(of[i])].x, from[i].y - slots[static_cast<size_t>(of[i])].y); return t; };
    auto isPerm = [](const std::vector<int>& of) { std::vector<int> s = of; std::sort(s.begin(), s.end()); for (size_t i = 0; i < s.size(); ++i) if (s[i] != static_cast<int>(i)) return false; return true; };

    int wrong = 0, notPerm = 0;
    for (int trial = 0; trial < 150; ++trial) {
        const int n = rng.Int(1, 7);
        std::vector<Waypoint> from, slots;
        for (int i = 0; i < n; ++i) { from.push_back({ rng.Float() * 800, rng.Float() * 600 }); slots.push_back({ rng.Float() * 800, rng.Float() * 600 }); }
        const std::vector<int> of = AssignSlotsByDistance(from, slots);
        if (!isPerm(of)) { ++notPerm; continue; }
        std::vector<int> perm(static_cast<size_t>(n)); std::iota(perm.begin(), perm.end(), 0);
        double best = 1e30;
        do { best = std::min(best, totalDist(from, slots, perm)); } while (std::next_permutation(perm.begin(), perm.end()));
        if (std::abs(totalDist(from, slots, of) - best) > 1e-6) ++wrong;
    }
    CHECK_MSG(notPerm == 0, "%d assignments are not permutations", notPerm);    CHECK_MSG(wrong == 0, "%d assignments are not optimal", wrong);
    auto cross = [](Waypoint a, Waypoint b, Waypoint c, Waypoint d) {
        auto o = [](Waypoint p, Waypoint q, Waypoint r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
        const float d1 = o(a, b, c), d2 = o(a, b, d), d3 = o(c, d, a), d4 = o(c, d, b);
        return ((d1 > 1e-3f && d2 < -1e-3f) || (d1 < -1e-3f && d2 > 1e-3f)) && ((d3 > 1e-3f && d4 < -1e-3f) || (d3 < -1e-3f && d4 > 1e-3f));
    };
    int optimalCrossings = 0, identityCrossings = 0;
    for (int trial = 0; trial < 20; ++trial) {
        const int n = 30;
        std::vector<Waypoint> from, slots;
        for (int i = 0; i < n; ++i) from.push_back({ rng.Float() * 800, rng.Float() * 600 });
        slots = ComputeFormationSlots(n, 400.0f + rng.Float() * 200, 300.0f, 46.0f, 20, 20, 2000, 2000);
        const std::vector<int> of = AssignSlotsByDistance(from, slots);
        std::vector<int> identity(static_cast<size_t>(n)); std::iota(identity.begin(), identity.end(), 0);
        for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) {
            if (cross(from[static_cast<size_t>(i)], slots[static_cast<size_t>(of[static_cast<size_t>(i)])], from[static_cast<size_t>(j)], slots[static_cast<size_t>(of[static_cast<size_t>(j)])])) ++optimalCrossings;
            if (cross(from[static_cast<size_t>(i)], slots[static_cast<size_t>(i)], from[static_cast<size_t>(j)], slots[static_cast<size_t>(j)])) ++identityCrossings;
        }
    }
    CHECK_MSG(optimalCrossings == 0, "optimal assignment still has %d intersecting path pairs", optimalCrossings);    CHECK_MSG(identityCrossings > 50, "legacy ordering has only %d intersecting pairs (expected many)", identityCrossings);    std::printf("      (intersections across 20 matches with 30 units: legacy ordering = %d, distance-based assignment = %d)\n", identityCrossings, optimalCrossings);
    {
        const int n = kOptimalAssignMaxUnits + 40;
        std::vector<Waypoint> from, slots;
        for (int i = 0; i < n; ++i) from.push_back({ rng.Float() * 1500, rng.Float() * 1500 });
        slots = ComputeFormationSlots(n, 700.0f, 700.0f, 46.0f, 20, 20, 3000, 3000);
        const std::vector<int> of = AssignSlotsByDistance(from, slots);
        std::vector<int> identity(static_cast<size_t>(n)); std::iota(identity.begin(), identity.end(), 0);
        CHECK(isPerm(of));
        CHECK(totalDist(from, slots, of) < totalDist(from, slots, identity) * 0.7);
    }
    CHECK(AssignSlotsByDistance({}, {}).empty());
}

TEST(PathingTest, FlowField) {
    Section("FlowField: one path search for the entire group");    Rng rng(99);
    int pathsChecked = 0, costMismatch = 0, unsafe = 0, badEnd = 0, notReach = 0;
    for (int mapNo = 0; mapNo < 25; ++mapNo) {
        const TileMap m = RandomMap(rng, 24, 28, 18);
        int gr, gc;
        int tries = 0;
        do { gr = rng.Int(0, m.rows - 1); gc = rng.Int(0, m.cols - 1); } while (!Walkable(m, gr, gc) && ++tries < 200);
        if (!Walkable(m, gr, gc)) continue;
        std::vector<std::pair<int, int>> starts;
        for (int i = 0; i < 14; ++i) {
            int r, c; int t = 0;
            do { r = rng.Int(0, m.rows - 1); c = rng.Int(0, m.cols - 1); } while (!Walkable(m, r, c) && ++t < 200);
            if (Walkable(m, r, c)) starts.push_back({ r, c });
        }
        FlowField field;
        CHECK(field.Build(m, gr, gc, starts));
        for (const auto& s : starts) {
            const float oracle = OracleCost(m, s.first, s.second, gr, gc);
            const bool reach = field.Reaches(s.first, s.second);
            if ((oracle >= 0) != reach) { ++notReach; continue; }
            if (!reach) continue;
            std::vector<Waypoint> trail;
            if (!field.ExtractPath(s.first, s.second, trail)) { ++notReach; continue; }
            const Waypoint a = Center(s.first, s.second);
            const float cost = trail.empty() ? 0.0f : RawPathCost(m, a, trail);
            if (std::abs(cost - oracle) > 1e-3f) ++costMismatch;
            ++pathsChecked;

            Waypoint slot = Center(gr, gc);
            slot.x += (rng.Float() - 0.5f) * 140.0f;
            slot.y += (rng.Float() - 0.5f) * 140.0f;
            std::vector<Waypoint> pts;
            if (field.BuildPath(m, a.x, a.y, slot, pts)) {
                Waypoint norm = slot;
                if (!Pathfinder::NormalizeGoal(m, norm.x, norm.y)) { ++badEnd; continue; }
                if (pts.empty() || pts.back().x != norm.x || pts.back().y != norm.y) ++badEnd;
                Waypoint prev = a;
                for (const auto& p : pts) { if (!DenseSafe(m, prev, p)) { ++unsafe; break; } prev = p; }
            }
        }
    }
    CHECK_MSG(pathsChecked > 150, "only %d paths were checked", pathsChecked);    CHECK_MSG(notReach == 0, "%d units have reachability that differs from the oracle", notReach);    CHECK_MSG(costMismatch == 0, "%d paths differ from the oracle", costMismatch);    CHECK_MSG(unsafe == 0, "%d group paths cut through walls", unsafe);    CHECK_MSG(badEnd == 0, "%d group paths have an incorrect endpoint", badEnd);
    const TileMap big = MakeMap(BlankRows(100, 100));
    FlowField nearField;
    std::vector<std::pair<int, int>> starts;
    for (int i = 0; i < 12; ++i) starts.push_back({ 50 + i % 3, 52 + i / 3 });
    nearField.Build(big, 50, 50, starts);
    CHECK_MSG(nearField.ExpandedCount() < 600, "expanded %d tiles on a 10,000-tile map", nearField.ExpandedCount());    FlowField full;
    full.Build(big, 50, 50, {});
    CHECK(full.ExpandedCount() == 10000);
    auto r = BlankRows(5, 5); r[2][2] = '#';
    FlowField bad;
    CHECK(!bad.Build(MakeMap(r), 2, 2, {}));
}

TEST(PathingTest, WallCrossing) {
    Section("Simulation: the whole group crosses a wall through a gap; no unit overlaps the wall");    auto rows = BlankRows(14, 26);
    for (int r = 0; r < 14; ++r) rows[static_cast<size_t>(r)][12] = '#';
    rows[6][12] = '.';
    GameState g = MakeGame(MakeMap(rows));
    for (int i = 0; i < 8; ++i) { Unit& u = Add(g, Team::Player, Center(2 + i, 3 + (i % 2) * 1)); u.selected = true; }
    IssueFormationMoveOrder(g, 21.5f * 64.0f, 7.0f * 64.0f);
    int wallTicks = 0;
    const float t = RunUntilIdle(g, 40.0f, [&] { wallTicks += UnitsInsideWalls(g); });
    CHECK_MSG(t < 25.0f, "took %.1f seconds", t);    CHECK_MSG(wallTicks == 0, "%d instances of a unit overlapping a wall", wallTicks);    int arrived = 0;
    for (const auto& u : g.units) if (u.x > 19.0f * 64.0f && std::hypot(u.x - 21.5f * 64.0f, u.y - 7.0f * 64.0f) < 4.0f * 64.0f) ++arrived;
    CHECK_MSG(arrived == 8, "%d/8 units arrived", arrived);    CHECK(MinPairDistance(g) > kHitBoxSize * 0.8f);    CHECK(g.pathQueue.empty());
}

static void SimulateOpposingGroups(float* outMinDist = nullptr, std::vector<Waypoint>* outFinal = nullptr) {
    if (!outFinal) Section("Simulation: two trains moving in opposite directions squeeze past each other");    GameState g = MakeGame(MakeMap(BlankRows(14, 34)));
    for (int i = 0; i < 10; ++i) { Unit& u = Add(g, Team::Player, Center(2 + i, 2)); u.selected = true; }
    std::vector<EntityId> left;
    for (const auto& u : g.units) left.push_back(u.id);
    std::vector<EntityId> right;
    for (int i = 0; i < 10; ++i) { Unit& u = Add(g, Team::Player, Center(2 + i, 31)); right.push_back(u.id); }
    for (auto& u : g.units) u.selected = false;
    for (EntityId id : left) g.FindUnit(id)->selected = true;
    IssueFormationMoveOrder(g, 29.0f * 64.0f, 7.0f * 64.0f);
    for (auto& u : g.units) u.selected = false;
    for (EntityId id : right) g.FindUnit(id)->selected = true;
    IssueFormationMoveOrder(g, 4.0f * 64.0f, 7.0f * 64.0f);

    float minDist = 1e9f;
    std::set<EntityId> ghosted;
    std::map<EntityId, int> lastGhostTick;
    int tick = 0;
    const float t = RunUntilIdle(g, 40.0f, [&] {
        ++tick;
        for (const auto& u : g.units) if (u.ghostTimer > 0.0f) { ghosted.insert(u.id); lastGhostTick[u.id] = tick; }
        const auto recentlyGhosted = [&](EntityId id) { const auto it = lastGhostTick.find(id); return it != lastGhostTick.end() && tick - it->second < kTickRate; };
        for (size_t i = 0; i < g.units.size(); ++i) {
            for (size_t j = i + 1; j < g.units.size(); ++j) {
                if (recentlyGhosted(g.units[i].id) || recentlyGhosted(g.units[j].id)) continue;
                minDist = std::min(minDist, std::hypot(g.units[i].x - g.units[j].x, g.units[i].y - g.units[j].y));
            }
        }
    });
    if (outMinDist) *outMinDist = minDist;
    if (outFinal) { for (const auto& u : g.units) outFinal->push_back({ u.x, u.y }); return; }
    CHECK_MSG(t < 20.0f, "took %.1f seconds", t);    int stillMoving = 0, leftArrived = 0, rightArrived = 0;
    for (const auto& u : g.units) if (Moving(u)) ++stillMoving;
    for (EntityId id : left) if (g.FindUnit(id)->x > 20.0f * 64.0f) ++leftArrived;
    for (EntityId id : right) if (g.FindUnit(id)->x < 14.0f * 64.0f) ++rightArrived;
    CHECK_MSG(stillMoving == 0, "%d units haven't stopped yet", stillMoving);    CHECK_MSG(leftArrived == 10 && rightArrived == 10, "tới nơi: %d + %d / 20", leftArrived, rightArrived);
    CHECK_MSG(minDist > kHitBoxSize * 0.75f, "hit boxes overlapped without anyone passing through: %.1f px apart", minDist);    CHECK_MSG(ghosted.size() <= 8, "%d of 20 units had to pass through others (last resort, should be rare)", static_cast<int>(ghosted.size()));
    CHECK_MSG(UnitsInsideWalls(g) == 0, "any unit over the wall");    std::printf("      (the closest distance between two units as they pass each other: %.1f px, hitbox %.0f px; %d units passed through others)\n", minDist, kHitBoxSize, static_cast<int>(ghosted.size()));}
TEST(PathingTest, OpposingGroups) { SimulateOpposingGroups(); }
TEST(PathingTest, Determinism) {
    std::vector<Waypoint> a, b;
    SimulateOpposingGroups(nullptr, &a);
    SimulateOpposingGroups(nullptr, &b);

    ASSERT_EQ(a.size(), b.size());
    ASSERT_FALSE(a.empty());
    for (size_t i = 0; i < a.size(); ++i) {
        EXPECT_FLOAT_EQ(a[i].x, b[i].x);
        EXPECT_FLOAT_EQ(a[i].y, b[i].y);
    }
}

TEST(PathingTest, DeterminismGemini) {
    Section("Determinism: running the same scenario twice produces identical results");    std::vector<Waypoint> a, b;
    SimulateOpposingGroups(nullptr, &a);
    SimulateOpposingGroups(nullptr, &b);
    bool same = a.size() == b.size() && !a.empty();
    for (size_t i = 0; same && i < a.size(); ++i) same = (a[i].x == b[i].x && a[i].y == b[i].y);
    CHECK(same);
}

TEST(PathingTest, Chokepoint) {
    Section("Simulation: two opposing groups pass through ONE one-tile gap (no deadlock)");    auto rows = BlankRows(13, 30);
    for (int r = 0; r < 13; ++r) { rows[static_cast<size_t>(r)][14] = '#'; rows[static_cast<size_t>(r)][15] = '#'; }
    rows[6][14] = '.'; rows[6][15] = '.';
    GameState g = MakeGame(MakeMap(rows));
    std::vector<EntityId> left, right;
    for (int i = 0; i < 6; ++i) { left.push_back(Add(g, Team::Player, Center(4 + i, 9 + (i % 2))).id); }
    for (int i = 0; i < 6; ++i) { right.push_back(Add(g, Team::Player, Center(4 + i, 19 + (i % 2))).id); }
    for (auto& u : g.units) u.selected = false;
    for (EntityId id : left) g.FindUnit(id)->selected = true;
    IssueFormationMoveOrder(g, 24.0f * 64.0f, 6.5f * 64.0f);
    for (auto& u : g.units) u.selected = false;
    for (EntityId id : right) g.FindUnit(id)->selected = true;
    IssueFormationMoveOrder(g, 5.0f * 64.0f, 6.5f * 64.0f);

    int wallTicks = 0;
    const float t = RunUntilIdle(g, 60.0f, [&] { wallTicks += UnitsInsideWalls(g); });
    int crossed = 0;
    for (EntityId id : left) if (g.FindUnit(id)->x > 15.5f * 64.0f) ++crossed;
    for (EntityId id : right) if (g.FindUnit(id)->x < 14.0f * 64.0f) ++crossed;
    CHECK_MSG(wallTicks == 0, "%d instances of a unit overlapping a wall", wallTicks);    CHECK_MSG(crossed == 12, "%d/12 units passed through the gap (after %.1f seconds)", crossed, t);    CHECK_MSG(t < 50.0f, "took %.1f seconds", t);    std::printf("      (%d/12 units passed through the gap in %.1f seconds)\n", crossed, t);}

TEST(PathingTest, BlockedRepath) {
    Section("Simulation: recalculate the path when blocked; slide along a wall when colliding diagonally");    auto rows = BlankRows(14, 20);
    for (int r = 3; r < 14; ++r) rows[static_cast<size_t>(r)][9] = '#';
    {
        GameState g = MakeGame(MakeMap(rows));
        const EntityId id = Add(g, Team::Player, Center(8, 7)).id;
        g.FindUnit(id)->OrderMove({ Center(8, 10), Center(8, 15) });
        const std::uint32_t ticketBefore = g.FindUnit(id)->pathTicket;
        ::Run(g, 24);        CHECK_MSG(g.FindUnit(id)->pathTicket != ticketBefore, "unit was blocked by a wall but did not request a new path");        int wallTicks = 0;
        const float t = RunUntilIdle(g, 30.0f, [&] { wallTicks += UnitsInsideWalls(g); });
        const Unit* p = g.FindUnit(id);
        CHECK_MSG(wallTicks == 0, "%d wall-overlap instances", wallTicks);        CHECK_MSG(std::hypot(p->x - Center(8, 15).x, p->y - Center(8, 15).y) < 80.0f, "unit stopped at (%.0f, %.0f) after %.1f seconds", p->x, p->y, t);        CHECK_MSG(t < 15.0f, "took %.1f seconds", t);    }
    {
        GameState g = MakeGame(MakeMap(rows));
        const EntityId id = Add(g, Team::Player, Center(2, 7)).id;
        OrderMoveTo(g, *g.FindUnit(id), Center(6, 13).x, Center(6, 13).y);
        ::Run(g, 6);
        Unit* p = g.FindUnit(id);
        p->x = Center(9, 8).x; p->y = Center(9, 8).y; p->SnapPrevToCurrent();
        CHECK_MSG(!p->path.empty() && !DenseSafe(g.map, { p->x, p->y }, p->path.front()), "invalid test setup: the next waypoint is not behind the wall");        int wallTicks = 0;
        const float t = RunUntilIdle(g, 30.0f, [&] { wallTicks += UnitsInsideWalls(g); });
        p = g.FindUnit(id);
        CHECK_MSG(wallTicks == 0, "%d wall-overlap instances", wallTicks);        CHECK_MSG(std::hypot(p->x - Center(6, 13).x, p->y - Center(6, 13).y) < 80.0f, "unit stopped at (%.0f, %.0f) after %.1f seconds", p->x, p->y, t);    }
}

TEST(PathingTest, UnreachableGoalSimulation) {
    Section("Simulation: move order to an unreachable location -> approach as closely as possible, then stop");    const std::vector<std::string> rows = {
        "..............",
        "..............",
        "..~~~~~~~.....",
        "..~.....~.....",
        "..~.....~.....",
        "..~~~~~~~.....",
        "..............",
    };
    GameState g = MakeGame(MakeMap(rows));
    Unit& u = Add(g, Team::Player, Center(0, 0));
    u.selected = true;
    IssueFormationMoveOrder(g, Center(3, 5).x, Center(3, 5).y);    const float t = RunUntilIdle(g, 20.0f);
    CHECK_MSG(t < 15.0f, "unit is still moving after %.1f seconds", t);    CHECK(!g.units[0].hasMoveGoal && g.units[0].path.empty());
    const float d = std::hypot(g.units[0].x - Center(3, 5).x, g.units[0].y - Center(3, 5).y);
    CHECK_MSG(d < 3.5f * 64.0f, "stopped %.0f px from the destination", d);    CHECK(g.units[0].y > 1.0f * 64.0f);}

TEST(PathingTest, QueueBudget) {
    Section("Pathfinding queue: budgeted processing, no lost requests, obsolete requests are replaced");    Rng rng(5);
    auto rows = BlankRows(110, 110);
    for (auto& line : rows) for (auto& ch : line) if (rng.Int(0, 99) < 22) ch = '#';
    GameState g = MakeGame(MakeMap(rows));
    std::vector<EntityId> ids;
    for (int i = 0; i < 150; ++i) {
        int r, c; do { r = rng.Int(0, 109); c = rng.Int(0, 109); } while (!Walkable(g.map, r, c));
        ids.push_back(Add(g, Team::Player, Center(r, c)).id);
    }
    for (EntityId id : ids) {
        int r, c; do { r = rng.Int(0, 109); c = rng.Int(0, 109); } while (!Walkable(g.map, r, c));
        OrderMoveTo(g, *g.FindUnit(id), Center(r, c).x, Center(r, c).y);
    }
    OrderMoveTo(g, *g.FindUnit(ids[0]), Center(1, 1).x, Center(1, 1).y);
    CHECK(g.pathQueue.size() == 151);

    int ticks = 0, maxServed = 0, prevWith = 0;
    while (!g.pathQueue.empty() && ticks < 200) {
        StepSimulation(g, kTickDt);
        int withPath = 0;
        for (const auto& u : g.units) if (!u.path.empty()) ++withPath;
        maxServed = std::max(maxServed, withPath - prevWith);
        prevWith = withPath;
        ++ticks;
    }
    CHECK_MSG(g.pathQueue.empty(), "queue still contains %zu requests after %d ticks", g.pathQueue.size(), ticks);    CHECK_MSG(ticks > 1, "150 requests should be spread across multiple ticks, but took only %d", ticks);    CHECK_MSG(ticks <= 40, "processing is too slow: %d ticks", ticks);    CHECK_MSG(maxServed <= kMaxPathRequestsPerTick, "one tick processed %d requests (maximum %d)", maxServed, kMaxPathRequestsPerTick);    int noPath = 0;
    for (const auto& u : g.units) if (u.pathPending) ++noPath;    CHECK_MSG(noPath == 0, "%d units are still waiting for paths", noPath);    const Unit* first = g.FindUnit(ids[0]);
    CHECK(first && first->hasMoveGoal && std::abs(first->moveGoal.x - Center(1, 1).x) < 1.0f);
    std::printf("      (150 requests processed in %d ticks, maximum %d requests per tick)\n", ticks, maxServed);}

TEST(PathingTest, OrderReplacement) {
    Section("Order replacement: an old path request must not override a new order");    GameState g = MakeGame(MakeMap(BlankRows(12, 24)));
    Unit& u = Add(g, Team::Player, Center(2, 2));
    const EntityId id = u.id;
    OrderMoveTo(g, u, Center(2, 20).x, Center(2, 20).y);
    OrderMoveTo(g, *g.FindUnit(id), Center(9, 4).x, Center(9, 4).y);    CHECK(g.pathQueue.size() == 2);
    ::Run(g, 1);
    const Unit* p = g.FindUnit(id);
    CHECK(p->path.size() >= 1);
    CHECK(std::abs(p->path.back().x - Center(9, 4).x) < 1.0f && std::abs(p->path.back().y - Center(9, 4).y) < 1.0f);
    CHECK(g.pathQueue.empty());

    Unit& foe = Add(g, Team::Enemy, Center(10, 22));
    foe.hasHome = false;
    const EntityId foeId = foe.id;
    Unit& v = Add(g, Team::Player, Center(2, 6));
    const EntityId vid = v.id;
    OrderMoveTo(g, v, Center(2, 20).x, Center(2, 20).y);
    g.FindUnit(vid)->OrderAttack(foeId);
    CHECK(!g.FindUnit(vid)->hasMoveGoal);
    ::Run(g, 2);
    const Unit* q = g.FindUnit(vid);
    CHECK(q->HasTarget());
    CHECK(q->path.empty() || std::abs(q->path.back().y - Center(10, 22).y) < 70.0f);
}

TEST(PathingTest, MoveOrderNotHijacked) {
    Section("Move orders are not interrupted by self-defense (even while waiting for a path)");    GameState g = MakeGame(MakeMap(BlankRows(12, 24)));
    const EntityId id = Add(g, Team::Player, Center(5, 5)).id;    Add(g, Team::Enemy, Center(5, 7));    OrderMoveTo(g, *g.FindUnit(id), Center(5, 1).x, Center(5, 1).y);
    for (int i = 0; i < 3; ++i) {
        ::Run(g, 1);
        CHECK(!g.FindUnit(id)->HasTarget());
    }
    CHECK(g.FindUnit(id)->hasMoveGoal || g.FindUnit(id)->path.empty());
}

static bool LoadMapFile(const char* name, TileMap& out) {
    const char* prefixes[] = { "Maps/", "../Maps/", "../../Maps/", "../../../Maps/" };
    for (const char* pre : prefixes) if (LoadTileMap((std::string(pre) + name).c_str(), out)) return true;
    return false;
}

TEST(PathingTest, Map02) {
    Section("Maps/Map02.txt: Can be loaded; can traverse shallows/narrow bridges; can be placed onto an island without getting stuck.");    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    if (!LoadMapFile("Map02.txt", g.map)) { std::printf("      (skip: not found Maps/Map02.txt)\n"); return; }    InitializeWorld(g);
    CHECK(g.CountUnits(Team::Player, true) == 6 && g.CountUnits(Team::Enemy, true) == 5);    for (auto& u : g.units) u.selected = (u.team == Team::Player);
    const float doorX = 19.5f * 64.0f, doorY = 13.5f * 64.0f;
    IssueFormationMoveOrder(g, doorX, doorY);
    int wallTicks = 0;
    const float t = RunUntilIdle(g, 40.0f, [&] { wallTicks += UnitsInsideWalls(g); });
    CHECK_MSG(wallTicks == 0, "%d times over the wall", wallTicks);    CHECK_MSG(t < 30.0f, "took %.1f seconds", t);    int closeCount = 0;
    for (const auto& u : g.units) if (u.team == Team::Player && std::hypot(u.x - doorX, u.y - doorY) < 4.0f * 64.0f) ++closeCount;
    CHECK_MSG(closeCount >= 5, "%d/6 soldiers reached the door", closeCount);    for (auto& u : g.units) u.selected = (u.team == Team::Player);
    IssueFormationMoveOrder(g, 4.5f * 64.0f, 13.5f * 64.0f);
    const float t2 = RunUntilIdle(g, 40.0f);
    CHECK_MSG(t2 < 40.0f, "lệnh lên đảo không kết thúc sau %.1f giây", t2);
    CHECK_MSG(UnitsInsideWalls(g) == 0, "a unit is overlapping a wall");}

TEST(PathingTest, FightRegression) {
    Section("Regression: 6 soldiers vs. 3 enemies on Default.txt — still a win.");    GameState g;
    g.unitTypes.LoadBuiltInDefaults();
    if (!LoadMapFile("Default.txt", g.map)) { std::printf("      (skip: not found Maps/Default.txt)\n"); return; }    InitializeWorld(g);
    for (auto& u : g.units) if (u.team == Team::Player) u.selected = true;
    const Unit* foe = nullptr;
    for (const auto& u : g.units) if (u.team == Team::Enemy) { foe = &u; break; }
    CHECK(foe != nullptr);
    IssueAttackOrder(g, foe->id);
    const EntityId firstFoe = foe->id;
    int ticks = 0;
    while (g.result == MatchResult::Playing && ticks < 60 * kTickRate) {
        StepSimulation(g, kTickDt);
        ++ticks;
        const bool firstDown = !g.FindUnit(firstFoe) || !g.FindUnit(firstFoe)->IsAlive();
        if (firstDown && ticks % (4 * kTickRate) == 0) {
            float cx = 0.0f, cy = 0.0f; int n = 0;
            for (auto& u : g.units) { u.selected = (u.team == Team::Player && u.IsAlive()); if (u.selected) { cx += u.x; cy += u.y; ++n; } }
            if (n == 0) break;
            cx /= static_cast<float>(n); cy /= static_cast<float>(n);
            const Unit* nearest = nullptr;
            for (const auto& u : g.units) {
                if (u.team != Team::Enemy || !u.IsAlive()) continue;
                if (!nearest || std::hypot(u.x - cx, u.y - cy) < std::hypot(nearest->x - cx, nearest->y - cy)) nearest = &u;
            }
            if (nearest) IssueAttackMoveOrder(g, nearest->x, nearest->y);
        }
    }
    const int alive = g.CountUnits(Team::Player, true);
    CHECK_MSG(g.result == MatchResult::Victory, "result %d after %.1f seconds", static_cast<int>(g.result), static_cast<float>(ticks) * kTickDt);    CHECK_MSG(alive >= 3, "have %d/6 soldiers remaining", alive);    std::printf("      (won after %.1f seconds, with %d/6 minions remaining)\n", static_cast<float>(ticks) * kTickDt, alive);}

TEST(PathingTest, EnemyReturnsHome) {
    Section("AI: when lured far away, give up and return home (through the pathfinding queue)");    GameState g = MakeGame(MakeMap(BlankRows(12, 40)));
    const Waypoint home = Center(6, 20);
    const EntityId foeId = Add(g, Team::Enemy, home).id;
    g.FindUnit(foeId)->hasHome = true;
    g.FindUnit(foeId)->home = home;
    const EntityId bait = Add(g, Team::Player, Center(6, 22)).id;    ::Run(g, 20);
    CHECK(g.FindUnit(foeId)->HasTarget());
    g.FindUnit(bait)->selected = true;
    IssueFormationMoveOrder(g, Center(6, 38).x, Center(6, 38).y);
    ::Run(g, 40 * kTickRate);
    const Unit* foe = g.FindUnit(foeId);
    CHECK(foe != nullptr);
    if (foe) {
        CHECK_MSG(std::hypot(foe->x - home.x, foe->y - home.y) < kHomeArriveDist + 10.0f, "enemy is %.0f px from its home position", std::hypot(foe->x - home.x, foe->y - home.y));        CHECK(!foe->HasTarget());
    }
}

TEST(PathingTest, ChaseUnreachable) {
    Section("Chase an enemy in an unreachable location: approach as closely as possible, then give up instead of requesting paths forever");    const std::vector<std::string> rows = {
        "..............",
        "..............",
        "..~~~~~~~.....",
        "..~.....~.....",
        "..~.....~.....",
        "..~~~~~~~.....",
        "..............",
    };
    GameState g = MakeGame(MakeMap(rows));
    const EntityId foe = Add(g, Team::Enemy, Center(3, 5)).id;    g.FindUnit(foe)->hasHome = false;
    const EntityId me = Add(g, Team::Player, Center(0, 0)).id;
    g.FindUnit(me)->selected = true;
    IssueAttackOrder(g, foe);
    size_t maxQueue = 0;
    const std::uint32_t ticket0 = g.FindUnit(me)->pathTicket;
    for (int t = 0; t < 30 * kTickRate; ++t) { StepSimulation(g, kTickDt); maxQueue = std::max(maxQueue, g.pathQueue.size()); }
    const Unit* u = g.FindUnit(me);
    CHECK_MSG(u->pathTicket - ticket0 <= 60, "requested a path %u times in 30 seconds", u->pathTicket - ticket0);    CHECK(u != nullptr && u->IsAlive());
    if (u) {
        CHECK_MSG(!u->HasTarget(), "still chasing an unreachable target");        CHECK_MSG(u->y > 64.0f, "unit did not move closer (at (%.0f, %.0f))", u->x, u->y);    }
    CHECK_MSG(maxQueue <= 4, "queue grew to %zu", maxQueue);}

TEST(PathingTest, RandomStress) {
    Section("Stress: 150 random scenarios; all invariants hold");    Rng rng(987654321u);
    int wallViolations = 0, nanCount = 0, timeouts = 0, queueLeft = 0, units = 0;
    float worst = 0.0f;
    const int kScenarios = 150;
    for (int sc = 0; sc < kScenarios; ++sc) {
        const int rows = rng.Int(14, 40), cols = rng.Int(18, 50);
        auto R = BlankRows(rows, cols);
        const int density = rng.Int(5, 30);
        for (auto& line : R) for (auto& ch : line) if (rng.Int(0, 99) < density) ch = rng.Int(0, 1) ? '#' : '~';
        const int walls = rng.Int(0, 3);
        for (int w = 0; w < walls; ++w) {
            const int c = rng.Int(4, cols - 5), gap = rng.Int(1, rows - 2);
            for (int r = 0; r < rows; ++r) if (r != gap) R[static_cast<size_t>(r)][static_cast<size_t>(c)] = '#';
        }
        GameState g = MakeGame(MakeMap(R));
        auto pickFree = [&](int rLo, int rHi, int cLo, int cHi, Waypoint& out) {
            for (int t = 0; t < 400; ++t) {
                out = Center(rng.Int(rLo, rHi), rng.Int(cLo, cHi));
                if (!g.map.CanBoxStandAt(out.x, out.y, kSquareSize)) continue;
                bool ok = true;
                for (const auto& u : g.units) if (std::hypot(u.x - out.x, u.y - out.y) < kSquareSize) ok = false;
                if (ok) return true;
            }
            return false;
        };
        const int nGroups = rng.Int(1, 3);
        std::vector<std::vector<EntityId>> groups(static_cast<size_t>(nGroups));
        for (int gi = 0; gi < nGroups; ++gi) {
            const int n = rng.Int(1, 24), c0 = rng.Int(0, cols - 6), r0 = rng.Int(0, rows - 6);
            for (int i = 0; i < n; ++i) {
                Waypoint p;
                if (pickFree(r0, std::min(rows - 1, r0 + 5), c0, std::min(cols - 1, c0 + 5), p)) groups[static_cast<size_t>(gi)].push_back(Add(g, Team::Player, p).id);
            }
        }
        for (int gi = 0; gi < nGroups; ++gi) {
            for (auto& u : g.units) u.selected = false;
            for (EntityId id : groups[static_cast<size_t>(gi)]) g.FindUnit(id)->selected = true;
            const Waypoint goal = Center(rng.Int(0, rows - 1), rng.Int(0, cols - 1));
            IssueFormationMoveOrder(g, goal.x, goal.y);
        }
        units += static_cast<int>(g.units.size());
        const float t = RunUntilIdle(g, 90.0f, [&] {
            for (const auto& u : g.units) {
                if (!std::isfinite(u.x) || !std::isfinite(u.y)) ++nanCount;
                if (!g.map.CanBoxStandAt(u.x, u.y, kSquareSize)) ++wallViolations;
            }
        });
        worst = std::max(worst, t);
        if (t >= 90.0f) { ++timeouts; std::printf("      scenario %d timed out (map %dx%d)\n", sc, cols, rows); }        if (!g.pathQueue.empty()) ++queueLeft;
    }
    CHECK_MSG(wallViolations == 0, "%d instances of a unit overlapping a wall", wallViolations);    CHECK_MSG(nanCount == 0, "%d instances of invalid coordinates", nanCount);    CHECK_MSG(timeouts == 0, "%d scenarios had units moving indefinitely", timeouts);    CHECK_MSG(queueLeft == 0, "%d scenarios still had path requests in the queue", queueLeft);    CHECK_MSG(worst < 40.0f, "slowest scenario took %.1f seconds", worst);    std::printf("      (%d scenarios, %d units; slowest scenario took %.1f seconds)\n", kScenarios, units, worst);}

TEST(PathingTest, StationaryUnitsAreNeverPushed) {
    Section("Collision: units never push each other; stationary units stay exactly where they are");    GameState g = MakeGame(MakeMap(BlankRows(10, 10)));
    Rng rng(31);
    std::vector<Waypoint> before;
    for (int i = 0; i < 12; ++i) {
        Unit& u = Add(g, Team::Player, { 320.0f + (rng.Float() - 0.5f) * 30.0f, 320.0f + (rng.Float() - 0.5f) * 30.0f });
        before.push_back({ u.x, u.y });
    }
    ::Run(g, 120);
    int moved = 0;
    for (size_t i = 0; i < g.units.size(); ++i) if (g.units[i].x != before[i].x || g.units[i].y != before[i].y) ++moved;
    CHECK_MSG(moved == 0, "%d stationary units were displaced", moved);}

TEST(PathingTest, MovingUnitWalksAroundAStationaryOne) {
    Section("Collision: touching a stationary unit en route -> find a new path around it, never shove it");    GameState g = MakeGame(MakeMap(BlankRows(10, 20)));
    Unit& still = Add(g, Team::Player, Center(5, 9));
    const Waypoint stillAt = { still.x, still.y };
    Unit& mover = Add(g, Team::Player, Center(5, 2));
    const EntityId moverId = mover.id;
    const Waypoint goal = Center(5, 17);
    OrderMoveTo(g, mover, goal.x, goal.y);
    float minDist = 1e9f, maxDetour = 0.0f;
    bool replanned = false, ghosted = false;
    const float t = RunUntilIdle(g, 30.0f, [&] {
        const Unit& m = *g.FindUnit(moverId);
        minDist = std::min(minDist, std::hypot(m.x - stillAt.x, m.y - stillAt.y));
        maxDetour = std::max(maxDetour, std::abs(m.y - stillAt.y));
        replanned = replanned || m.avoidTimer > 0.0f;
        ghosted = ghosted || m.ghostTimer > 0.0f;
    });
    const Unit& m = *g.FindUnit(moverId);
    CHECK_MSG(t < 30.0f, "never finished moving (%.1f s)", t);    CHECK(g.units[0].x == stillAt.x && g.units[0].y == stillAt.y);    CHECK_MSG(minDist >= kHitBoxSize - 0.5f, "hit boxes overlapped: centers %.1f px apart", minDist);    CHECK(replanned);
    CHECK_MSG(maxDetour > 10.0f, "no detour: went at most %.1f px off the line", maxDetour);    CHECK(!ghosted);
    CHECK_MSG(std::hypot(m.x - goal.x, m.y - goal.y) < 40.0f, "arrived %.1f px from the goal", std::hypot(m.x - goal.x, m.y - goal.y));}

TEST(PathingTest, PathfinderAvoidsTemporaryObstacles) {
    Section("Pathfinder: A* with temporary obstacles (other units) goes around them and keeps its distance");    const TileMap m = MakeMap(BlankRows(10, 20));
    const Waypoint s = Center(5, 1), e = Center(5, 18), mid = Center(5, 9);
    const std::vector<PathObstacle> obs = { { mid.x, mid.y, 28.0f } };

    const PathResult plain = Pathfinder::Find(m, s.x, s.y, e.x, e.y);
    float px = s.x, py = s.y;
    bool plainClear = true;
    for (const Waypoint& w : plain.points) { plainClear = plainClear && Pathfinder::SegmentClearOfObstacles(px, py, w.x, w.y, obs); px = w.x; py = w.y; }
    CHECK(!plainClear);
    const PathResult around = Pathfinder::Find(m, s.x, s.y, e.x, e.y, obs);
    CHECK(!around.partial && !around.points.empty());
    px = s.x; py = s.y;
    bool clear = true;
    float len = 0.0f;
    for (const Waypoint& w : around.points) { clear = clear && Pathfinder::SegmentClearOfObstacles(px, py, w.x, w.y, obs); len += std::hypot(w.x - px, w.y - py); px = w.x; py = w.y; }
    CHECK(clear);
    CHECK_MSG(len > e.x - s.x + 1.0f, "path %.1f is not longer than straight %.1f", len, e.x - s.x);    CHECK(std::hypot(around.points.back().x - e.x, around.points.back().y - e.y) < 1.0f);

    const std::vector<PathObstacle> touching = { { s.x + 24.0f, s.y, 28.0f } };
    const PathResult out = Pathfinder::Find(m, s.x, s.y, e.x, e.y, touching);
    CHECK(!out.partial && !out.points.empty());

    std::vector<std::string> rows = BlankRows(5, 20, '#');
    for (char& ch : rows[2]) ch = '.';
    const TileMap corridor = MakeMap(rows);
    const Waypoint cs = Center(2, 1), ce = Center(2, 18), cm = Center(2, 9);
    const PathResult blocked = Pathfinder::Find(corridor, cs.x, cs.y, ce.x, ce.y, { { cm.x, cm.y, 28.0f } });
    CHECK(blocked.partial || blocked.points.empty());
}

static void Bench() {
    std::printf("[bench]\n");
    Rng rng(4242);
    auto rows = BlankRows(160, 160);
    for (auto& line : rows) for (auto& ch : line) if (rng.Int(0, 99) < 24) ch = '#';
    const TileMap m = MakeMap(rows);
    std::vector<Waypoint> starts;
    while (starts.size() < 40) { const int r = rng.Int(0, 40), c = rng.Int(0, 40); if (Walkable(m, r, c)) starts.push_back(Center(r, c)); }
    int gr = 120, gc = 120;
    while (!Walkable(m, gr, gc)) ++gc;
    using Clock = std::chrono::steady_clock;
    int astarNodes = 0;
    auto t0 = Clock::now();
    for (const auto& s : starts) astarNodes += Pathfinder::Find(m, s.x, s.y, Center(gr, gc).x, Center(gr, gc).y).expanded;
    auto t1 = Clock::now();
    std::vector<std::pair<int, int>> st;
    for (const auto& s : starts) { int r, c; TileOf(m, s, r, c); st.push_back({ r, c }); }
    FlowField field;
    field.Build(m, gr, gc, st);
    std::vector<Waypoint> out;
    for (const auto& s : starts) field.BuildPath(m, s.x, s.y, Center(gr, gc), out);
    auto t2 = Clock::now();
    auto us = [](Clock::time_point a, Clock::time_point b) { return std::chrono::duration_cast<std::chrono::microseconds>(b - a).count(); };
    std::printf("  40 units, 160x160 map (24%% obstacles), same objective:\n");    std::printf("    40 times A*      : %7d open cells, %6lld us\n", astarNodes, static_cast<long long>(us(t0, t1)));    std::printf("    1 times FlowField: %7d open cells, %6lld us (includes extracting 40 paths + smoothing)\n", field.ExpandedCount(), static_cast<long long>(us(t1, t2)));}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);    ::testing::InitGoogleTest(&argc, argv);
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--bench")) g_bench = true;
    }

    const int result = RUN_ALL_TESTS();
    if (g_bench) Bench();
    return result;
}
