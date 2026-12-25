#include "game/TeamBases.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Construction.h"
namespace {
    // Khoang cach (o) toi nha phe minh va toi dich; map chat thi thu lan luot tung muc gan hon.
    struct Spacing { int toFriend; int toFoe; };
    constexpr Spacing kSpacings[] = { { 16, 20 }, { 13, 17 }, { 10, 14 }, { 8, 10 }, { 6, 7 } };
    constexpr int kStartWorkers = 3;
    struct Cell { int row = 0, col = 0; };
    int Gap(const Cell& a, const Cell& b) { return std::max(std::abs(a.row - b.row), std::abs(a.col - b.col)); }
    Cell CellAt(const GameState& g, const Waypoint& p) {
        return { std::clamp(static_cast<int>(p.y / g.map.tileSize), 0, g.map.rows - 1), std::clamp(static_cast<int>(p.x / g.map.tileSize), 0, g.map.cols - 1) };
    }
    Cell CenterOf(const Footprint& fp) { return { fp.row + fp.h / 2, fp.col + fp.w / 2 }; }
    // Khoi va ca vien 1 o quanh no deu trong: dat vao day khong the cat dut duong di.
    bool RingFree(const TileMap& m, int row, int col, int w, int h) {
        for (int r = row - 1; r <= row + h; ++r) {
            for (int c = col - 1; c <= col + w; ++c) if (!m.IsWalkableTile(r, c)) return false;
        }
        return true;
    }
    std::vector<char> ReachableFrom(const TileMap& m, const Cell& start) {
        std::vector<char> seen(static_cast<size_t>(m.rows) * static_cast<size_t>(m.cols), 0);
        std::vector<Cell> stack;
        auto visit = [&](int r, int c) {
            if (!m.IsWalkableTile(r, c)) return;
            char& s = seen[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
            if (s) return;
            s = 1;
            stack.push_back({ r, c });
        };
        // Diem dau co the nam trong nha chinh: loang tu o di duoc gan nhat.
        for (int d = 0; stack.empty() && d < std::max(m.rows, m.cols); ++d) {
            for (int r = start.row - d; stack.empty() && r <= start.row + d; ++r) {
                for (int c = start.col - d; stack.empty() && c <= start.col + d; ++c) {
                    if (Gap({ r, c }, start) == d) visit(r, c);
                }
            }
        }
        while (!stack.empty()) {
            const Cell p = stack.back();
            stack.pop_back();
            visit(p.row - 1, p.col); visit(p.row + 1, p.col); visit(p.row, p.col - 1); visit(p.row, p.col + 1);
        }
        return seen;
    }
    int HallType(const GameState& g) {
        for (int i = 0; i < g.buildingTypes.Count(); ++i) if (g.buildingTypes.Get(i).ageUp) return i;
        return -1;
    }
    bool TouchesMine(const TileMap& m, int row, int col, const BuildingType& type) {
        const std::vector<TeamBase> spot{ { Team::Ally1, row, col, type.width, type.height } };
        return std::any_of(m.mines.begin(), m.mines.end(), [&](const MineSpawn& s) { return InBaseClearing(spot, s.row, s.col, ResourceTiles(s.kind)); });
    }
}
namespace {
    // Cho dat nha chinh gan `anchor` nhat, cach nha phe minh va doi thu it nhat mot muc trong kSpacings.
    bool FindHallSpot(const GameState& g, const BuildingType& type, const std::vector<char>& reach, const Cell& anchor,
        const std::vector<Cell>& friends, const std::vector<Cell>& foes, TeamBase& base) {
        for (const Spacing& gap : kSpacings) {
            float best = 1e30f;
            for (int r = 1; r + type.height < g.map.rows; ++r) {
                for (int c = 1; c + type.width < g.map.cols; ++c) {
                    const Cell center{ r + type.height / 2, c + type.width / 2 };
                    const float d = std::hypot(static_cast<float>(center.row - anchor.row), static_cast<float>(center.col - anchor.col));
                    if (d >= best || !reach[static_cast<size_t>(r) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(c)]) continue;
                    if (std::any_of(friends.begin(), friends.end(), [&](const Cell& f) { return Gap(f, center) < gap.toFriend; })) continue;
                    if (std::any_of(foes.begin(), foes.end(), [&](const Cell& f) { return Gap(f, center) < gap.toFoe; })) continue;
                    if (!RingFree(g.map, r, c, type.width, type.height) || TouchesMine(g.map, r, c, type)) continue;
                    best = d;
                    base.row = r;
                    base.col = c;
                }
            }
            if (best < 1e30f) return true;
        }
        return false;
    }
}
std::vector<TeamBase> PlaceTeamHalls(GameState& g) {
    std::vector<TeamBase> bases;
    const int allies = std::min(static_cast<int>(g.allyNations.size()), kMaxAllies);
    const int enemies = std::min(static_cast<int>(g.extraEnemyNations.size()), kMaxEnemies - 1);
    const int typeIndex = HallType(g);
    if (allies + enemies <= 0 || typeIndex < 0 || g.map.Empty()) return bases;
    const BuildingType& type = g.buildingTypes.Get(typeIndex);
    std::vector<Cell> ours, theirs;
    for (const auto& b : g.buildings) (IsEnemyTeam(b.team) ? theirs : ours).push_back(CenterOf(b.fp));
    for (const auto& s : g.map.enemySpawns) theirs.push_back(CellAt(g, s.pos));
    if (ours.empty()) ours.push_back(g.map.spawns.empty() ? Cell{ 1, 1 } : CellAt(g, g.map.spawns.front().pos));
    const Cell home = ours.front();
    // Map khong co dich thi dich phu don ve goc doi dien nguoi choi.
    const Cell foeHome = theirs.empty() ? Cell{ g.map.rows - 1 - home.row, g.map.cols - 1 - home.col } : theirs.front();
    const std::vector<char> reach = ReachableFrom(g.map, home);
    auto place = [&](Team team, const std::string& nation) {
        const bool enemy = IsEnemyTeam(team);
        std::vector<Cell>& friends = enemy ? theirs : ours;
        TeamBase base{ team, -1, -1, type.width, type.height };
        if (!FindHallSpot(g, type, reach, enemy ? foeHome : home, friends, enemy ? ours : theirs, base) ||
            !PlaceBuilding(g, typeIndex, base.row, base.col, team, true)) {
            SDL_Log("Map khong con cho dat can cu cho nuoc %s.", nation.c_str());
            return;
        }
        friends.push_back({ base.row + base.h / 2, base.col + base.w / 2 });
        bases.push_back(base);
    };
    // Xen ke hai phia de map chat thi khong phia nao gianh het cho.
    for (int i = 0; i < std::max(allies, enemies); ++i) {
        if (i < allies) place(AllyTeam(i), g.allyNations[static_cast<size_t>(i)]);
        if (i < enemies) place(EnemyTeam(i + 1), g.extraEnemyNations[static_cast<size_t>(i)]);
    }
    return bases;
}
bool InBaseClearing(const std::vector<TeamBase>& bases, int row, int col, int size) {
    return std::any_of(bases.begin(), bases.end(), [&](const TeamBase& b) {
        return row < b.row + b.h + kBaseClearing && row + size > b.row - kBaseClearing &&
            col < b.col + b.w + kBaseClearing && col + size > b.col - kBaseClearing;
    });
}
void AddBaseResources(GameState& g, const std::vector<TeamBase>& bases) {
    struct Want { ResourceKind kind; int minDist; int maxDist; };
    static constexpr Want kWants[] = {
        { ResourceKind::Gold, 5, 10 }, { ResourceKind::Food, 4, 9 }, { ResourceKind::Wood, 6, 11 }, { ResourceKind::Food, 4, 9 },
        { ResourceKind::Wood, 6, 11 }, { ResourceKind::Wood, 6, 11 }, { ResourceKind::Gold, 5, 10 }, { ResourceKind::Food, 4, 9 },
        { ResourceKind::Wood, 6, 11 }, { ResourceKind::Food, 4, 9 }, { ResourceKind::Wood, 6, 11 }, { ResourceKind::Wood, 6, 11 },
    };
    constexpr int kWantCount = static_cast<int>(sizeof(kWants) / sizeof(kWants[0]));
    for (const auto& base : bases) {
        const int cr = base.row + base.h / 2, cc = base.col + base.w / 2;
        for (int i = 0; i < kWantCount; ++i) {
            const Want& want = kWants[i];
            const int size = ResourceTiles(want.kind);
            bool placed = false;
            for (int d = want.minDist; !placed && d <= want.maxDist; ++d) {
                // Moi mon bat dau o mot goc khac nhau tren vong vuong de rai deu quanh nha.
                const int side = d * 2, length = side * 4;
                for (int k = 0; !placed && k < length; ++k) {
                    const int p = (k + length * i / kWantCount) % length, s = p % side;
                    int r = cr, c = cc;
                    switch (p / side) {
                    case 0:  r = cr - d; c = cc - d + s; break;
                    case 1:  r = cr - d + s; c = cc + d; break;
                    case 2:  r = cr + d; c = cc + d - s; break;
                    default: r = cr + d - s; c = cc - d; break;
                    }
                    if (InBaseClearing(bases, r, c, size) || !RingFree(g.map, r, c, size, size)) continue;
                    g.AddResource(r, c, DefaultResourceAmount(want.kind), want.kind);
                    placed = true;
                }
            }
        }
    }
}
std::vector<SpawnPoint> BaseSpawns(const GameState& g, const TeamBase& base) {
    std::vector<SpawnPoint> spawns;
    const int typeIndex = HallType(g);
    if (typeIndex < 0 || g.buildingTypes.Get(typeIndex).produces.empty()) return spawns;
    const std::string& worker = g.buildingTypes.Get(typeIndex).produces.front();
    for (int k = 0; k < kStartWorkers; ++k) {
        spawns.push_back({ { (static_cast<float>(base.col + k % std::max(1, base.w)) + 0.5f) * g.map.tileSize,
            (static_cast<float>(base.row + base.h) + 0.5f) * g.map.tileSize }, worker });
    }
    return spawns;
}
