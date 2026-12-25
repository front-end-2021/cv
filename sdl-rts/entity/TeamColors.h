#pragma once
#include "Color.h"
#include "Team.h"
inline constexpr Color AllyColor(int index) { return colors::kAllies[index >= 0 && index < kMaxAllies ? index : 0]; }
inline constexpr Color ExtraEnemyColor(Team t) { return colors::kExtraEnemies[EnemyIndex(t) - 1]; }
inline constexpr Color TeamUnitColor(Team t) {
    if (IsEnemyTeam(t) && t != Team::Enemy) return ExtraEnemyColor(t);
    return IsAllyTeam(t) ? AllyColor(AllyIndex(t)) : (t == Team::Enemy ? colors::unit::kEnemyBody : colors::unit::kPlayerBody);
}
inline constexpr Color TeamBuildingColor(Team t) {
    if (IsEnemyTeam(t) && t != Team::Enemy) return ExtraEnemyColor(t);
    return IsAllyTeam(t) ? AllyColor(AllyIndex(t)) : (t == Team::Enemy ? colors::building::kEnemyBody : colors::building::kPlayerBody);
}
