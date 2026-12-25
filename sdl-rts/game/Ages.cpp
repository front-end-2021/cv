#include "game/Ages.h"
#include <algorithm>
#include "game/Economy.h"
namespace {
    ResourceCost AgeCost(const AgeLevel& a) { return ResourceCost{ a.gold, a.wood, a.food }; }
    bool CanAgeUpAt(const GameState& g, const Building& b) {
        return b.typeId >= 0 && b.typeId < g.buildingTypes.Count() && g.buildingTypes.Get(b.typeId).ageUp;
    }
}
int TeamAge(const GameState& g, Team team) { return g.Age(team); }
bool IsTeamAgingUp(const GameState& g, Team team) {
    for (const auto& b : g.buildings) {
        if (b.team == team && b.agingUp) return true;
    }
    return false;
}
int CountedAgeBuildings(const GameState& g, Team team, int number) {
    const AgeLevel* a = g.ages.Find(number);
    if (!a) return 0;
    int have = 0;
    for (const auto& name : a->counted) {
        const int type = g.buildingTypes.IndexOf(name);
        if (type < 0) continue;
        for (const auto& b : g.buildings) {
            if (b.team == team && b.complete && b.typeId == type) { ++have; break; }
        }
    }
    return have;
}
AgeUpResult CheckAgeUp(const GameState& g, EntityId buildingId) {
    const Building* b = g.FindBuilding(buildingId);
    if (!b) return AgeUpResult::NoSuchBuilding;
    if (!CanAgeUpAt(g, *b)) return AgeUpResult::CannotAgeUp;
    if (!b->complete) return AgeUpResult::NotComplete;
    if (IsTeamAgingUp(g, b->team)) return AgeUpResult::AlreadyAgingUp;
    const int next = g.Age(b->team) + 1;
    if (next > kMaxAge) return AgeUpResult::MaxAge;
    const AgeLevel* a = g.ages.Find(next);
    if (!a || a->locked) return AgeUpResult::Locked;
    if (!b->queue.empty()) return AgeUpResult::QueueBusy;
    if (CountedAgeBuildings(g, b->team, next) < a->NeededTypes()) return AgeUpResult::MissingBuildings;
    ResourceKind missing = ResourceKind::Gold;
    if (FindShortfall(g, b->team, AgeCost(*a), &missing)) {
        return missing == ResourceKind::Food ? AgeUpResult::NotEnoughFood
            : (missing == ResourceKind::Wood ? AgeUpResult::NotEnoughWood : AgeUpResult::NotEnoughGold);
    }
    return AgeUpResult::Ok;
}
AgeUpResult StartAgeUp(GameState& g, EntityId buildingId) {
    const AgeUpResult r = CheckAgeUp(g, buildingId);
    if (r != AgeUpResult::Ok) return r;
    Building& b = *g.FindBuilding(buildingId);
    const int next = g.Age(b.team) + 1;
    const AgeLevel& a = *g.ages.Find(next);
    Spend(g, b.team, AgeCost(a));
    b.agingUp = true;
    b.ageTarget = next;
    b.ageTimeLeft = b.ageTotalTime = a.time / BonusFactor(g.Bonus(b.team).ageSpeed);
    b.agePaidFood = a.food;
    b.agePaidGold = a.gold;
    b.agePaidWood = a.wood;
    return AgeUpResult::Ok;
}
bool CancelAgeUp(GameState& g, EntityId buildingId) {
    Building* b = g.FindBuilding(buildingId);
    if (!b || !b->agingUp) return false;
    Refund(g, b->team, ResourceCost{ b->agePaidGold, b->agePaidWood, b->agePaidFood });
    b->agingUp = false;
    b->ageTarget = 0;
    b->ageTimeLeft = b->ageTotalTime = 0.0f;
    b->agePaidFood = b->agePaidGold = b->agePaidWood = 0;
    return true;
}
void UpdateAges(GameState& g, float dt) {
    for (auto& b : g.buildings) {
        if (!b.agingUp) continue;
        b.ageTimeLeft -= dt;
        if (b.ageTimeLeft > 0.0f) continue;
        const int reached = b.ageTarget;
        b.agingUp = false;
        b.ageTarget = 0;
        b.ageTimeLeft = b.ageTotalTime = 0.0f;
        b.agePaidFood = b.agePaidGold = b.agePaidWood = 0;
        int& age = g.Age(b.team);
        age = std::max(age, std::min(reached, kMaxAge));
        if (b.team == Team::Player) g.Notify(g.ages.Title(age) + " reached!");
    }
}
std::string DescribeAgeUp(const GameState& g, Team team, AgeUpResult r) {
    const int next = g.Age(team) + 1;
    switch (r) {
    case AgeUpResult::Ok: return "";
    case AgeUpResult::NoSuchBuilding: return "No such building";
    case AgeUpResult::CannotAgeUp: return "Select a Townhall to advance the age";
    case AgeUpResult::NotComplete: return "Building is not finished";
    case AgeUpResult::MaxAge: return "Already at the highest age";
    case AgeUpResult::Locked: return g.ages.Title(next) + " is not available yet";
    case AgeUpResult::AlreadyAgingUp: return "Already advancing to " + g.ages.Title(next);
    case AgeUpResult::QueueBusy: return "Finish or cancel the training queue first";
    case AgeUpResult::MissingBuildings: {
        const AgeLevel* a = g.ages.Find(next);
        if (!a) return "Missing buildings";
        std::string names;
        for (const auto& n : a->counted) {
            const int t = g.buildingTypes.IndexOf(n);
            if (!names.empty()) names += ", ";
            names += t >= 0 ? g.buildingTypes.Get(t).DisplayName() : n;
        }
        return "Requires " + std::to_string(a->NeededTypes()) + " of: " + names +
            " (have " + std::to_string(CountedAgeBuildings(g, team, next)) + ")";
    }
    case AgeUpResult::NotEnoughFood: return "Not enough food";
    case AgeUpResult::NotEnoughGold: return "Not enough gold";
    case AgeUpResult::NotEnoughWood: return "Not enough wood";
    }
    return "";
}
