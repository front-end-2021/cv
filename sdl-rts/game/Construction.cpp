#include "game/Construction.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Economy.h"
#include "game/Fog.h"
#include "game/PathService.h"
namespace {
    constexpr float kEvictStep = 8.0f;
    constexpr int kEvictMaxRingTiles = 5;
    bool UnitTouchesFootprint(const Unit& u, const Footprint& fp) {
        const float half = kSquareSize * 0.45f;
        return fp.ContainsPoint(u.x - half, u.y - half) || fp.ContainsPoint(u.x + half, u.y - half) ||
               fp.ContainsPoint(u.x - half, u.y + half) || fp.ContainsPoint(u.x + half, u.y + half);
    }
    bool SegmentHitsRect(float x0, float y0, float x1, float y1, float left, float top, float right, float bottom) {
        float tMin = 0.0f, tMax = 1.0f;
        const float d[2] = { x1 - x0, y1 - y0 };
        const float o[2] = { x0, y0 };
        const float lo[2] = { left, top };
        const float hi[2] = { right, bottom };
        for (int i = 0; i < 2; ++i) {
            if (std::abs(d[i]) < 1e-6f) {
                if (o[i] < lo[i] || o[i] > hi[i]) return false;
            }
            else {
                float t1 = (lo[i] - o[i]) / d[i];
                float t2 = (hi[i] - o[i]) / d[i];
                if (t1 > t2) std::swap(t1, t2);
                tMin = std::max(tMin, t1);
                tMax = std::min(tMax, t2);
                if (tMin > tMax) return false;
            }
        }
        return true;
    }
    bool FindNearestStandable(const TileMap& map, bool naval, float x, float y, Waypoint& out) {
        const float maxR = static_cast<float>(kEvictMaxRingTiles) * map.tileSize;
        float best = 1e30f;
        bool found = false;
        for (float dy = -maxR; dy <= maxR; dy += kEvictStep) {
            for (float dx = -maxR; dx <= maxR; dx += kEvictStep) {
                const float d2 = dx * dx + dy * dy;
                if (d2 >= best || d2 > maxR * maxR) continue;
                if (!CanStandAt(map, naval, x + dx, y + dy)) continue;
                best = d2;
                out = { x + dx, y + dy };
                found = true;
            }
        }
        return found;
    }
    bool TouchesWaterAndLand(const TileMap& map, const BuildingType& type, int row, int col) {
        bool water = false, land = false;
        for (int r = row; r < row + type.height; ++r) {
            for (int c = col; c < col + type.width; ++c) (map.IsWater(r, c) ? water : land) = true;
        }
        return water && land;
    }
    bool HasWalkableNeighbor(const TileMap& map, const BuildingType& type, int row, int col) {
        for (int r = row - 1; r <= row + type.height; ++r) {
            for (int c = col - 1; c <= col + type.width; ++c) {
                const bool inside = r >= row && r < row + type.height && c >= col && c < col + type.width;
                if (!inside && map.IsWalkableTile(r, c)) return true;
            }
        }
        return false;
    }
}
bool IsTileBuildable(const GameState& g, int row, int col) {
    return g.map.IsTerrainWalkable(row, col) && !g.map.IsOccupied(row, col);
}
bool IsTileBuildableFor(const GameState& g, const BuildingType& type, int row, int col) {
    if (!type.shore) return IsTileBuildable(g, row, col);
    return row >= 0 && col >= 0 && row < g.map.rows && col < g.map.cols && !g.map.IsOccupied(row, col);
}
PlaceResult CheckPlacement(const GameState& g, int typeIndex, int row, int col, Team team, bool respectFog) {
    if (typeIndex < 0 || typeIndex >= g.buildingTypes.Count()) return PlaceResult::UnknownType;
    const BuildingType& type = g.buildingTypes.Get(typeIndex);
    if (row < 0 || col < 0 || row + type.height > g.map.rows || col + type.width > g.map.cols) return PlaceResult::OutOfMap;
    const bool fogRule = respectFog && team == Team::Player && FogActive(g);
    if (fogRule) {
        for (int r = row; r < row + type.height; ++r) {
            for (int c = col; c < col + type.width; ++c) {
                if (!IsTileExplored(g, r, c)) return PlaceResult::Unexplored;
            }
        }
    }
    bool occupied = false;
    for (int r = row; r < row + type.height; ++r) {
        for (int c = col; c < col + type.width; ++c) {
            if (!type.shore && !g.map.IsTerrainWalkable(r, c)) return PlaceResult::BadTerrain;
            if (g.map.IsOccupied(r, c)) occupied = true;
        }
    }
    if (type.shore && !TouchesWaterAndLand(g.map, type, row, col)) return PlaceResult::NotOnShore;
    if (occupied) return PlaceResult::Occupied;
    if (type.shore && !HasWalkableNeighbor(g.map, type, row, col)) return PlaceResult::NoLandAccess;
    const Footprint fp = Footprint::Make(row, col, type.width, type.height, g.map.tileSize);
    for (const auto& u : g.units) {
        if (!u.IsAlive() || AreAllied(u.team, team) || !UnitTouchesFootprint(u, fp)) continue;
        if (fogRule && !IsUnitVisibleToPlayer(g, u)) continue;
        return PlaceResult::EnemyInWay;
    }
    return PlaceResult::Ok;
}
int MissingPrerequisite(const GameState& g, int typeIndex, Team team) {
    if (typeIndex < 0 || typeIndex >= g.buildingTypes.Count()) return -1;
    const BuildingType& type = g.buildingTypes.Get(typeIndex);
    std::vector<std::string> needs = type.prerequisites;
    if (!type.extraPrerequisites.empty()) {
        bool ownsOne = false;
        for (const auto& b : g.buildings) {
            if (b.team == team && b.typeId == typeIndex) { ownsOne = true; break; }
        }
        if (ownsOne) needs.insert(needs.end(), type.extraPrerequisites.begin(), type.extraPrerequisites.end());
    }
    for (const auto& name : needs) {
        const int need = g.buildingTypes.IndexOf(name);
        if (need < 0) continue;
        bool have = false;
        for (const auto& b : g.buildings) {
            if (b.team == team && b.complete && b.typeId == need) { have = true; break; }
        }
        if (!have) return need;
    }
    return -1;
}
bool IsBuildingUnlocked(const GameState& g, int typeIndex, Team team) {
    return typeIndex >= 0 && typeIndex < g.buildingTypes.Count() && g.buildingTypes.Get(typeIndex).age <= g.Age(team);
}
PlaceResult CheckBuildRequirements(const GameState& g, int typeIndex, Team team) {
    if (typeIndex < 0 || typeIndex >= g.buildingTypes.Count()) return PlaceResult::UnknownType;
    if (!IsBuildingUnlocked(g, typeIndex, team)) return PlaceResult::NeedsAge;
    if (MissingPrerequisite(g, typeIndex, team) >= 0) return PlaceResult::MissingPrerequisite;
    ResourceKind missing = ResourceKind::Gold;
    if (FindShortfall(g, team, BuildCost(g.buildingTypes.Get(typeIndex)), &missing)) {
        return missing == ResourceKind::Wood ? PlaceResult::NotEnoughWood : PlaceResult::NotEnoughGold;
    }
    return PlaceResult::Ok;
}
Building* PlaceBuilding(GameState& g, int typeIndex, int row, int col, Team team, bool prebuilt, PlaceResult* result) {
    PlaceResult r = CheckPlacement(g, typeIndex, row, col, team, !prebuilt);
    ResourceCost cost;
    if (r == PlaceResult::Ok) {
        cost = BuildCost(g.buildingTypes.Get(typeIndex));
        if (!prebuilt) r = CheckBuildRequirements(g, typeIndex, team);
    }
    if (result) *result = r;
    if (r != PlaceResult::Ok) return nullptr;
    if (!prebuilt) Spend(g, team, cost);
    Building& b = g.AddBuilding(typeIndex, row, col, team, prebuilt);
    const Footprint fp = b.fp;
    EvictTrappedUnits(g);
    ReplanPathsCrossing(g, fp);
    return &b;
}
int ConstructionPercent(const Building& b) { return static_cast<int>(b.progress * 100.0f); }
bool CancelGivesRefund(const Building& b) {
    return !b.complete && ConstructionPercent(b) <= kCancelRefundMaxPercent;
}
int CancelRefundAmount(const Building& b) { return CancelRefundCost(b).gold; }
ResourceCost CancelRefundCost(const Building& b) {
    if (!CancelGivesRefund(b)) return {};
    auto part = [](int amount) { return static_cast<int>(static_cast<float>(amount) * kCancelRefundRatio); };
    return ResourceCost{ part(b.Cost), part(b.WoodCost), 0 };
}
bool CancelConstruction(GameState& g, EntityId buildingId, ResourceCost* refunded) {
    const Building* b = g.FindBuilding(buildingId);
    if (!b || b->complete) return false;
    const Team team = b->team;
    const ResourceCost refund = CancelRefundCost(*b);
    g.RemoveBuilding(buildingId);
    Refund(g, team, refund);
    if (refunded) *refunded += refund;
    return true;
}
bool DestroyBuilding(GameState& g, EntityId buildingId) {
    const Building* b = g.FindBuilding(buildingId);
    if (!b) return false;
    const Team team = b->team;
    ResourceCost refund;
    for (const auto& q : b->queue) refund += TrainCost(g.unitTypes.Get(q.unitType));
    g.RemoveBuilding(buildingId);
    Refund(g, team, refund);
    return true;
}
void EvictTrappedUnits(GameState& g) {
    for (auto& u : g.units) {
        if (!u.IsAlive() || CanStandAt(g.map, u.naval, u.x, u.y)) continue;
        Waypoint p;
        if (FindNearestStandable(g.map, u.naval, u.x, u.y, p)) {
            u.x = p.x;
            u.y = p.y;
            u.SnapPrevToCurrent();
        }
        else {
            SDL_Log("Khong tim duoc cho dung cho mot linh bi ket trong cong trinh.");
        }
    }
}
void ReplanPathsCrossing(GameState& g, const Footprint& fp) {
    const float margin = kPathClearance * 0.5f + 2.0f;
    for (auto& u : g.units) {
        if (!u.IsAlive() || u.path.empty()) continue;
        bool hit = false;
        float px = u.x, py = u.y;
        for (const Waypoint& wp : u.path) {
            if (SegmentHitsRect(px, py, wp.x, wp.y, fp.left - margin, fp.top - margin, fp.right + margin, fp.bottom + margin)) {
                hit = true;
                break;
            }
            px = wp.x; py = wp.y;
        }
        if (!hit) continue;
        if (u.hasMoveGoal) {
            RequestPath(g, u, u.moveGoal.x, u.moveGoal.y, PathPurpose::Unstick);
        }
        else {
            u.path.clear();
            u.repathTimer = 0.0f;
        }
    }
}
bool ApplyConstructionWork(Building& b, const Unit& worker, float dt) {
    if (b.complete || worker.BuildSpeed <= 0) return false;
    const float seconds = dt * static_cast<float>(worker.BuildSpeed) / 100.0f;
    return b.AdvanceConstruction(seconds / std::max(0.1f, b.buildTime));
}
const char* DescribePlaceResult(PlaceResult r) {
    switch (r) {
    case PlaceResult::Ok: return "";
    case PlaceResult::UnknownType: return "Unknown building type";
    case PlaceResult::OutOfMap: return "Cannot build outside the map";
    case PlaceResult::BadTerrain: return "Cannot build on water or rock";
    case PlaceResult::Occupied: return "Something is already built there";
    case PlaceResult::EnemyInWay: return "Enemy units are in the way";
    case PlaceResult::NotEnoughGold: return "Not enough gold";
    case PlaceResult::NoWorker: return "Select a worker first";
    case PlaceResult::Unexplored: return "Cannot build in unexplored area";
    case PlaceResult::NotEnoughWood: return "Not enough wood";
    case PlaceResult::MissingPrerequisite: return "Requires another building first";
    case PlaceResult::NeedsAge: return "Requires a later age";
    case PlaceResult::NotOnShore: return "Must be built where water meets land";
    case PlaceResult::NoLandAccess: return "Workers cannot reach this spot";
    }
    return "";
}
std::string DescribePlacement(const GameState& g, int typeIndex, Team team, PlaceResult r) {
    if (r == PlaceResult::MissingPrerequisite) {
        const int need = MissingPrerequisite(g, typeIndex, team);
        if (need >= 0) return "Requires a " + g.buildingTypes.Get(need).DisplayName();
    }
    if (r == PlaceResult::NeedsAge && typeIndex >= 0 && typeIndex < g.buildingTypes.Count()) {
        return "Requires " + g.ages.Title(g.buildingTypes.Get(typeIndex).age);
    }
    return DescribePlaceResult(r);
}
