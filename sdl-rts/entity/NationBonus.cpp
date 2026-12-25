#include "entity/NationBonus.h"
#include <algorithm>
#include <cmath>
#include "entity/Building.h"
#include "entity/Unit.h"
namespace {
    struct Field { const char* key; const char* label; int& (*get)(NationBonus&); };
    template <ResourceKind K> int& Gather(NationBonus& b) { return b.gather[static_cast<int>(K)]; }
    template <int NationBonus::* M> int& Member(NationBonus& b) { return b.*M; }
    constexpr Field kFields[] = {
        { "gather.food", "food gathering", &Gather<ResourceKind::Food> },
        { "gather.wood", "wood gathering", &Gather<ResourceKind::Wood> },
        { "gather.gold", "gold gathering", &Gather<ResourceKind::Gold> },
        { "gather.stone", "stone gathering", &Gather<ResourceKind::Stone> },
        { "carry", "worker carry", &Member<&NationBonus::carry> },
        { "buildspeed", "build speed", &Member<&NationBonus::buildSpeed> },
        { "trainspeed", "training speed", &Member<&NationBonus::trainSpeed> },
        { "agespeed", "age-up speed", &Member<&NationBonus::ageSpeed> },
        { "buildinghp", "building HP", &Member<&NationBonus::buildingHp> },
        { "movespeed", "army speed", &Member<&NationBonus::moveSpeed> },
        { "meleehp", "melee HP", &Member<&NationBonus::meleeHp> },
        { "meleedamage", "melee damage", &Member<&NationBonus::meleeDamage> },
        { "rangedhp", "ranged HP", &Member<&NationBonus::rangedHp> },
        { "rangeddamage", "ranged damage", &Member<&NationBonus::rangedDamage> },
        { "rangedrange", "attack range", &Member<&NationBonus::rangedRange> },
    };
    int Scaled(int value, int percent) { return static_cast<int>(std::lround(static_cast<float>(value) * BonusFactor(percent))); }
}
int* FindBonusField(NationBonus& bonus, const std::string& key) {
    for (const auto& f : kFields) if (key == f.key) return &f.get(bonus);
    return nullptr;
}
std::string DescribeBonus(const NationBonus& bonus) {
    NationBonus copy = bonus;
    std::string text;
    for (const auto& f : kFields) {
        const int percent = f.get(copy);
        if (percent == 0) continue;
        if (!text.empty()) text += ", ";
        text += "+" + std::to_string(percent) + "% " + f.label;
    }
    return text;
}
void ApplyBonus(Unit& u, const NationBonus& bonus) {
    if (u.IsAnimal()) return;
    if (u.IsWorker()) {
        u.carryCapacity = Scaled(u.carryCapacity, bonus.carry);
        return;
    }
    const bool ranged = u.IsRanged();
    u.HpMax = Scaled(u.HpMax, ranged ? bonus.rangedHp : bonus.meleeHp);
    u.HpValue = u.HpMax;
    u.Damage = Scaled(u.Damage, ranged ? bonus.rangedDamage : bonus.meleeDamage);
    if (ranged) u.Range *= BonusFactor(bonus.rangedRange);
    u.MoveSpeed *= BonusFactor(bonus.moveSpeed);
}
void ApplyBonus(Building& b, const NationBonus& bonus) {
    b.HpMax = Scaled(b.HpMax, bonus.buildingHp);
    b.HpValue = b.complete ? b.HpMax : std::max(1, b.HpMax / 10);
}
