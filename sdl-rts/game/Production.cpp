#include "game/Production.h"
#include <algorithm>
#include <cmath>
#include "game/Economy.h"
#include "game/PathService.h"
namespace {
    bool TouchesWater(const TileMap& map, const Footprint& fp) {
        for (int r = fp.row - 1; r <= fp.row + fp.h; ++r) {
            for (int c = fp.col - 1; c <= fp.col + fp.w; ++c) {
                const bool inside = r >= fp.row && r < fp.row + fp.h && c >= fp.col && c < fp.col + fp.w;
                if (!inside && map.IsWater(r, c)) return true;
            }
        }
        return false;
    }
    bool FindSpawnSpot(const GameState& g, const Building& b, const UnitType& type, Waypoint& out) {
        const float hull = (type.length - 1.0f) * kSquareSize * 0.5f;
        const float ts = g.map.tileSize;
        const Waypoint prefer = { b.fp.CenterX(), b.fp.bottom + 2.0f * ts };
        float best = 1e30f;
        bool found = false;
        for (int r = b.fp.row - 1; r <= b.fp.row + b.fp.h; ++r) {
            for (int c = b.fp.col - 1; c <= b.fp.col + b.fp.w; ++c) {
                const bool border = (r == b.fp.row - 1 || r == b.fp.row + b.fp.h || c == b.fp.col - 1 || c == b.fp.col + b.fp.w);
                if (!border) continue;
                const Waypoint p = { (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
                if (!CanStandAt(g.map, type.naval, p.x, p.y)) continue;
                bool crowded = false;
                for (const auto& u : g.units) {
                    if (u.IsAlive() && std::hypot(std::max(0.0f, std::abs(u.x - p.x) - u.hullX), std::max(0.0f, std::abs(u.y - p.y) - u.hullY - hull)) < kSquareSize * 0.9f) { crowded = true; break; }
                }
                if (crowded) continue;
                const float d = std::hypot(p.x - prefer.x, p.y - prefer.y);
                if (d < best) { best = d; out = p; found = true; }
            }
        }
        return found;
    }
    void SpawnTrainedUnit(GameState& g, const Building& b, int unitType, const Waypoint& spot) {
        Unit& u = g.AddUnit(spot.x, spot.y, b.team, unitType);
        if (IsAiTeam(b.team)) {
            u.hasHome = true;
            u.home = spot;
        }
    }
}
bool CanProduce(const GameState& g, const Building& b, int unitTypeIndex) {
    if (b.typeId < 0 || unitTypeIndex < 0 || unitTypeIndex >= g.unitTypes.Count()) return false;
    const std::string& name = g.unitTypes.Get(unitTypeIndex).name;
    for (const auto& n : g.buildingTypes.Get(b.typeId).produces) {
        if (n == name) return true;
    }
    return false;
}
EnqueueResult EnqueueUnit(GameState& g, EntityId buildingId, int unitTypeIndex) {
    Building* b = g.FindBuilding(buildingId);
    if (!b) return EnqueueResult::NoSuchBuilding;
    if (!b->complete) return EnqueueResult::NotComplete;
    if (b->agingUp) return EnqueueResult::Busy;
    if (!CanProduce(g, *b, unitTypeIndex)) return EnqueueResult::CannotProduce;
    if (g.unitTypes.Get(unitTypeIndex).naval && !TouchesWater(g.map, b->fp)) return EnqueueResult::NoWater;
    if (static_cast<int>(b->queue.size()) >= kMaxQueueLength) return EnqueueResult::QueueFull;
    const UnitType& type = g.unitTypes.Get(unitTypeIndex);
    if (SupplyUsed(g, b->team) + type.supply > SupplyCap(g, b->team)) return EnqueueResult::NotEnoughSupply;
    const ResourceCost cost = TrainCost(type);
    ResourceKind missing = ResourceKind::Gold;
    if (FindShortfall(g, b->team, cost, &missing)) {
        return missing == ResourceKind::Wood ? EnqueueResult::NotEnoughWood
            : (missing == ResourceKind::Food ? EnqueueResult::NotEnoughFood : EnqueueResult::NotEnoughGold);
    }
    Spend(g, b->team, cost);
    QueuedUnit q;
    q.unitType = unitTypeIndex;
    q.timeLeft = q.totalTime = type.trainTime / BonusFactor(g.Bonus(b->team).trainSpeed);
    b->queue.push_back(q);
    return EnqueueResult::Ok;
}
bool CancelQueuedUnit(GameState& g, EntityId buildingId, int index) {
    Building* b = g.FindBuilding(buildingId);
    if (!b || b->queue.empty()) return false;
    if (index < 0) index = static_cast<int>(b->queue.size()) - 1;
    if (index >= static_cast<int>(b->queue.size())) return false;
    Refund(g, b->team, TrainCost(g.unitTypes.Get(b->queue[static_cast<size_t>(index)].unitType)));
    b->queue.erase(b->queue.begin() + index);
    return true;
}
void UpdateProduction(GameState& g, float dt) {
    for (auto& b : g.buildings) {
        if (!b.complete || b.agingUp || b.queue.empty()) continue;
        QueuedUnit& q = b.queue.front();
        if (q.timeLeft > 0.0f) q.timeLeft -= dt;
        if (q.timeLeft > 0.0f) continue;
        Waypoint spot;
        if (!FindSpawnSpot(g, b, g.unitTypes.Get(q.unitType), spot)) continue;
        const int unitType = q.unitType;
        b.queue.erase(b.queue.begin());
        SpawnTrainedUnit(g, b, unitType, spot);
    }
}
const char* DescribeEnqueueResult(EnqueueResult r) {
    switch (r) {
    case EnqueueResult::Ok: return "";
    case EnqueueResult::NoSuchBuilding: return "No such building";
    case EnqueueResult::NotComplete: return "Building is not finished";
    case EnqueueResult::CannotProduce: return "This building cannot train that unit";
    case EnqueueResult::QueueFull: return "Queue is full";
    case EnqueueResult::NotEnoughGold: return "Not enough gold";
    case EnqueueResult::NotEnoughWood: return "Not enough wood";
    case EnqueueResult::NotEnoughFood: return "Not enough food";
    case EnqueueResult::NotEnoughSupply: return "Not enough supply: build a House";
    case EnqueueResult::Busy: return "Busy advancing to the next age";
    case EnqueueResult::NoWater: return "No water next to this building";
    }
    return "";
}
