#include "game/World.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include "game/AiPlayer.h"
#include "game/Alerts.h"
#include "game/TeamBases.h"
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/Fog.h"
#include "game/PathService.h"
#include "game/Wildlife.h"
namespace {
    bool IsSpotFree(const GameState& g, bool naval, const Waypoint& p, const std::vector<Waypoint>& taken) {
        if (!CanStandAt(g.map, naval, p.x, p.y)) return false;
        for (const auto& t : taken) {
            if (std::hypot(t.x - p.x, t.y - p.y) < kSquareSize) return false;
        }
        return true;
    }
    bool FindNearestFreeSpot(const GameState& g, bool naval, float wx, float wy,
        const std::vector<Waypoint>& taken, Waypoint& out) {
        float best = 1e18f;
        bool found = false;
        for (int row = 0; row < g.map.rows; ++row) {
            for (int col = 0; col < g.map.cols; ++col) {
                const Waypoint c{ (static_cast<float>(col) + 0.5f) * g.map.tileSize,
                                  (static_cast<float>(row) + 0.5f) * g.map.tileSize };
                if (!IsSpotFree(g, naval, c, taken)) continue;
                const float d = (c.x - wx) * (c.x - wx) + (c.y - wy) * (c.y - wy);
                if (d < best) { best = d; out = c; found = true; }
            }
        }
        return found;
    }
    int ResolveTypeIndex(const GameState& g, const std::string& name, Team team) {
        if (!name.empty()) {
            const int idx = g.unitTypes.IndexOf(name);
            if (idx >= 0) return idx;
            SDL_Log("Khong co loai don vi '%s' trong Data/units.txt, dung loai mac dinh.", name.c_str());
        }
        return g.unitTypes.DefaultIndexFor(team);
    }
}
void InitializeWorld(GameState& g) {
    if (g.unitTypes.Empty()) g.unitTypes.LoadBuiltInDefaults();
    g.camera.zoom = 1.0f;
    g.camera.x = 0.0f;
    g.camera.y = 0.0f - g.camera.topInset;
    g.selection = SelectionBox{};
    g.inspectedId = kNoEntity;
    g.minimapDragging = false;
    g.scrollSpeedDragging = false;
    for (auto& group : g.controlGroups) group.clear();
    g.result = MatchResult::Playing;
    g.tickAccumulator = 0.0f;
    g.renderAlpha = 1.0f;
    g.tickCount = 0;
    g.matchEndTick = 0;
    g.settingsOpen = false;
    g.units.clear();
    g.projectiles.clear();
    g.pathQueue.clear();
    g.buildings.clear();
    g.resources.clear();
    g.map.ClearOccupancy();
    g.placement = PlacementMode{};
    g.attackMoveArmed = false;
    g.notice.clear();
    g.noticeTimer = 0.0f;
    g.moveMarkerTimer = 0.0f;
    ClearAlerts(g);
    for (int t = 0; t < kTeamCount; ++t) g.gold[t] = g.wood[t] = g.food[t] = g.stone[t] = 0;
    for (int& a : g.age) a = kFirstAge;
    if (g.ages.Empty()) g.ages.LoadBuiltInDefaults();
    if (g.buildingTypes.Empty()) g.buildingTypes.LoadBuiltInDefaults();
    AssignNationBonuses(g);
    for (const auto& bs : g.map.buildings) {
        const int typeIndex = g.buildingTypes.IndexOf(bs.type);
        if (typeIndex < 0) {
            SDL_Log("Khong co loai cong trinh '%s' trong Data/buildings.txt, bo qua.", bs.type.c_str());
            continue;
        }
        PlaceResult result = PlaceResult::Ok;
        if (!PlaceBuilding(g, typeIndex, bs.row, bs.col, bs.team, true, &result)) {
            SDL_Log("@building %s (%d, %d) khong dat duoc (ma loi %d), bo qua.", bs.type.c_str(), bs.col, bs.row, static_cast<int>(result));
        }
    }
    const std::vector<TeamBase> bases = PlaceTeamHalls(g);
    auto placeResource = [&](ResourceKind kind, int row, int col, int amount, const char* label) {
        const int tiles = ResourceTiles(kind);
        if (InBaseClearing(bases, row, col, tiles)) return;
        bool ok = row >= 0 && col >= 0 && row + tiles <= g.map.rows && col + tiles <= g.map.cols;
        for (int r = row; ok && r < row + tiles; ++r) {
            for (int c = col; ok && c < col + tiles; ++c) ok = IsTileBuildable(g, r, c);
        }
        if (!ok) {
            SDL_Log("@%s (%d, %d) khong dat duoc (ngoai map, de len nuoc/da hoac len vat khac), bo qua.", label, col, row);
            return;
        }
        g.AddResource(row, col, amount, kind);
        };
    for (const auto& m : g.map.mines) placeResource(m.kind, m.row, m.col, m.amount, m.kind == ResourceKind::Stone ? "quarry" : "mine");
    for (const auto& pl : g.map.plants) placeResource(pl.kind, pl.row, pl.col, pl.amount, pl.kind == ResourceKind::Wood ? "tree" : "fruit");
    AddBaseResources(g, bases);
    g.Gold(Team::Player) = g.map.startGold;
    g.Food(Team::Player) = g.map.startFood;
    g.Wood(Team::Player) = g.map.startWood;
    g.Stone(Team::Player) = g.map.startStone;
    g.economyActive = !g.map.buildings.empty() || !g.map.mines.empty() || !g.map.plants.empty() ||
        g.map.startGold > 0 || g.map.startFood > 0 || g.map.startWood > 0 || g.map.startStone > 0;
    std::vector<SpawnPoint> playerSpawns = g.map.spawns;
    if (playerSpawns.empty()) {
        for (int i = 0; i < kDefaultPlayerUnitCount; ++i) {
            playerSpawns.push_back({ { g.map.tileSize * 1.5f, g.map.tileSize * 1.5f }, "" });
        }
    }
    g.units.reserve(playerSpawns.size() + g.map.enemySpawns.size() + g.map.animalSpawns.size());
    std::vector<Waypoint> placed;
    auto spawnUnit = [&](const SpawnPoint& sp, Team team) {
        Waypoint pos = sp.pos;
        const int typeIndex = ResolveTypeIndex(g, sp.unitType, team);
        const bool naval = g.unitTypes.Get(typeIndex).naval;
        if (!IsSpotFree(g, naval, pos, placed) && !FindNearestFreeSpot(g, naval, sp.pos.x, sp.pos.y, placed, pos)) {
            SDL_Log("Khong tim duoc cho dat mot don vi.");
        }
        placed.push_back(pos);
        Unit& u = g.AddUnit(pos.x, pos.y, team, typeIndex);
        if (team != Team::Player && !IsDefenderAnimal(u)) {
            u.hasHome = true;
            u.home = pos;
        }
        };
    for (const auto& sp : playerSpawns) spawnUnit(sp, Team::Player);
    for (const auto& sp : g.map.enemySpawns) spawnUnit(sp, Team::Enemy);
    for (const auto& base : bases) for (const auto& sp : BaseSpawns(g, base)) spawnUnit(sp, base.team);
    for (const auto& sp : g.map.animalSpawns) {
        if (g.unitTypes.IndexOf(sp.unitType) < 0) {
            SDL_Log("@animal: khong co loai '%s' trong Data/units.txt, bo qua.", sp.unitType.c_str());
            continue;
        }
        spawnUnit(sp, Team::Neutral);
    }
    g.startCount[static_cast<int>(Team::Player)] = g.CountUnits(Team::Player, false);
    for (int i = 0; i < kMaxEnemies; ++i) g.startCount[static_cast<int>(EnemyTeam(i))] = g.CountUnits(EnemyTeam(i), false);
    for (int i = 0; i < kMaxAllies; ++i) g.startCount[static_cast<int>(AllyTeam(i))] = g.CountUnits(AllyTeam(i), false);
    ResetAiPlayer(g);
    ResetFog(g);
}
void RemoveGoneUnits(GameState& g) {
    g.units.erase(std::remove_if(g.units.begin(), g.units.end(),
        [](const Unit& u) { return u.IsGone(); }), g.units.end());
}
void RemoveDestroyedBuildings(GameState& g) {
    for (size_t i = g.buildings.size(); i-- > 0;) {
        const Building& b = g.buildings[i];
        if (b.IsAlive()) continue;
        SDL_Log("Cong trinh %s cua %s bi pha huy.", b.label.c_str(), IsEnemyTeam(b.team) ? "dich" : (IsAllyTeam(b.team) ? "dong minh" : "phe ta"));
        if (b.team == Team::Player) g.Notify(b.label + " destroyed");
        DestroyBuilding(g, b.id);
    }
}
void RemoveDepletedResources(GameState& g) {
    for (size_t i = g.resources.size(); i-- > 0;) {
        if (g.resources[i].Depleted()) g.RemoveResource(g.resources[i].id);
    }
}
bool IsTeamDefeated(const GameState& g, Team team) { return g.CountUnits(team, true) == 0 && !HasProductionBuilding(g, team); }
namespace {
    bool AllEnemiesDefeated(const GameState& g) {
        for (int i = 0; i < kMaxEnemies; ++i) if (!IsTeamDefeated(g, EnemyTeam(i))) return false;
        return g.EnemyStartCount() > 0;
    }
}
bool AcceptDefeat(GameState& g) {
    if (g.result != MatchResult::Playing) return false;
    g.result = MatchResult::Defeat;
    g.matchEndTick = g.tickCount;
    SDL_Log("DEFEATED (dau hang).");
    return true;
}
void UpdateMatchResult(GameState& g) {
    if (g.result != MatchResult::Playing) return;
    if (IsTeamDefeated(g, Team::Player)) {
        g.result = MatchResult::Defeat;
        SDL_Log("DEFEATED.");
    }
    else if (AllEnemiesDefeated(g)) {
        g.result = MatchResult::Victory;
        SDL_Log("VICTORY!");
    }
}
