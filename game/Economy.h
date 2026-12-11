#pragma once
#include "game/GameState.h"
constexpr float kGatherPerSecond = 3.0f;
constexpr float kWoodPerSecond = 2.0f;
constexpr float kFoodPerSecond = 4.0f;
constexpr float kStonePerSecond = 3.0f;
constexpr float kWorkReachSlack = 4.0f;
constexpr float kAutoMineRadius = 8.0f * 64.0f;
constexpr float kCancelRefundRatio = 0.75f;
constexpr int kCancelRefundMaxPercent = 9;
constexpr int kMaxQueueLength = 5;
constexpr int kJobMaxFailures = 3;
constexpr float kJobRetryDelay = 0.5f;
constexpr int kJobMaxSoftFailures = 12;
constexpr float GatherRate(ResourceKind kind) {
    switch (kind) {
    case ResourceKind::Wood:  return kWoodPerSecond;
    case ResourceKind::Food:  return kFoodPerSecond;
    case ResourceKind::Stone: return kStonePerSecond;
    case ResourceKind::Gold:
    default:                  return kGatherPerSecond;
    }
}
bool CanAfford(const GameState& g, Team team, int cost);
bool Spend(GameState& g, Team team, int cost);
void Refund(GameState& g, Team team, int amount);
struct ResourceCost {
    int gold = 0;
    int wood = 0;
    int food = 0;
    ResourceCost& operator+=(const ResourceCost& o) { gold += o.gold; wood += o.wood; food += o.food; return *this; }
};
inline ResourceCost TrainCost(const UnitType& t) { return ResourceCost{ t.cost, t.woodCost, t.foodCost }; }
inline ResourceCost BuildCost(const BuildingType& t) { return ResourceCost{ t.cost, t.woodCost, 0 }; }
inline ResourceCost BuildCost(const Building& b) { return ResourceCost{ b.Cost, b.WoodCost, 0 }; }
bool FindShortfall(const GameState& g, Team team, const ResourceCost& cost, ResourceKind* missing = nullptr);
bool CanAfford(const GameState& g, Team team, const ResourceCost& cost);
bool Spend(GameState& g, Team team, const ResourceCost& cost);
void Refund(GameState& g, Team team, const ResourceCost& cost);
std::string FormatCost(const ResourceCost& cost);
int SupplyUsed(const GameState& g, Team team);
int SupplyCap(const GameState& g, Team team);
bool HasProductionBuilding(const GameState& g, Team team);
