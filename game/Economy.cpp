#include "game/Economy.h"

bool CanAfford(const GameState& g, Team team, int cost) {
    return cost <= g.Gold(team);
}

bool Spend(GameState& g, Team team, int cost) {
    if (cost < 0 || !CanAfford(g, team, cost)) return false;
    g.Gold(team) -= cost;
    return true;
}

void Refund(GameState& g, Team team, int amount) {
    if (amount > 0) g.Gold(team) += amount;
}

bool FindShortfall(const GameState& g, Team team, const ResourceCost& cost, ResourceKind* missing) {
    ResourceKind kind;
    if (cost.gold > g.Gold(team)) kind = ResourceKind::Gold;
    else if (cost.wood > g.Wood(team)) kind = ResourceKind::Wood;
    else if (cost.food > g.Food(team)) kind = ResourceKind::Food;
    else return false;
    if (missing) *missing = kind;
    return true;
}

bool CanAfford(const GameState& g, Team team, const ResourceCost& cost) {
    return !FindShortfall(g, team, cost);
}

bool Spend(GameState& g, Team team, const ResourceCost& cost) {
    if (cost.gold < 0 || cost.wood < 0 || cost.food < 0 || !CanAfford(g, team, cost)) return false;
    g.Gold(team) -= cost.gold;
    g.Wood(team) -= cost.wood;
    g.Food(team) -= cost.food;
    return true;
}

void Refund(GameState& g, Team team, const ResourceCost& cost) {
    if (cost.gold > 0) g.Gold(team) += cost.gold;
    if (cost.wood > 0) g.Wood(team) += cost.wood;
    if (cost.food > 0) g.Food(team) += cost.food;
}

std::string FormatCost(const ResourceCost& cost) {
    std::string s;
    auto add = [&](int amount, char unit) {
        if (amount <= 0) return;
        if (!s.empty()) s += ' ';
        s += std::to_string(amount) + unit;
    };
    add(cost.gold, 'g');
    add(cost.food, 'f');
    add(cost.wood, 'w');
    return s.empty() ? "0g" : s;
}

int SupplyUsed(const GameState& g, Team team) {
    int used = 0;
    for (const auto& u : g.units) {
        if (u.team == team && u.IsAlive()) used += u.Supply;
    }
    for (const auto& b : g.buildings) {
        if (b.team != team) continue;
        for (const auto& q : b.queue) used += g.unitTypes.Get(q.unitType).supply;
    }
    return used;
}

int SupplyCap(const GameState& g, Team team) {
    int cap = 0;
    for (const auto& b : g.buildings) {
        if (b.team == team && b.complete) cap += b.supplyProvided;
    }
    return cap;
}

bool HasProductionBuilding(const GameState& g, Team team) {
    for (const auto& b : g.buildings) {
        if (b.team == team && b.complete && b.producesUnits) return true;
    }
    return false;
}
