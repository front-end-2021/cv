#pragma once
// Dong minh va dich phu them vao sau Neutral de chi so cua Player / Enemy / Neutral khong doi.
enum class Team { Player, Enemy, Neutral, Ally1, Ally2, Ally3, Ally4, Enemy2, Enemy3, Enemy4, Count };
constexpr int kTeamCount = static_cast<int>(Team::Count);
constexpr int kMaxAllies = 4;
constexpr int kMaxEnemies = 4;
constexpr Team AllyTeam(int index) { return static_cast<Team>(static_cast<int>(Team::Ally1) + index); }
constexpr int AllyIndex(Team t) { return static_cast<int>(t) - static_cast<int>(Team::Ally1); }
constexpr bool IsAllyTeam(Team t) { return t >= Team::Ally1 && t <= Team::Ally4; }
// Phe dich thu index (0 = Team::Enemy, phe dich co san trong map).
constexpr Team EnemyTeam(int index) { return index <= 0 ? Team::Enemy : static_cast<Team>(static_cast<int>(Team::Enemy2) + index - 1); }
constexpr int EnemyIndex(Team t) { return t == Team::Enemy ? 0 : static_cast<int>(t) - static_cast<int>(Team::Enemy2) + 1; }
constexpr bool IsEnemyTeam(Team t) { return t == Team::Enemy || (t >= Team::Enemy2 && t <= Team::Enemy4); }
constexpr bool IsPlayerSide(Team t) { return t == Team::Player || IsAllyTeam(t); }
constexpr bool IsAiTeam(Team t) { return IsEnemyTeam(t) || IsAllyTeam(t); }
constexpr bool AreAllied(Team a, Team b) { return a == b || (IsPlayerSide(a) && IsPlayerSide(b)) || (IsEnemyTeam(a) && IsEnemyTeam(b)); }
