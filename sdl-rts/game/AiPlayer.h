#pragma once
#include <string>
#include <vector>
#include "Common.h"
#include "entity/Team.h"
struct GameState;
constexpr int kExtraMinGold = 300;
constexpr int kExtraMinFood = 200;
constexpr int kExtraMinWood = 200;
constexpr float kAiThinkInterval = 1.0f;
constexpr int kAiGatherRange = 22;
constexpr int kAiBuildRadius = 14;
constexpr int kAiDockRadius = 40;
constexpr float kAiDefendRadius = 9.0f * 64.0f;
constexpr float kAiSiteStall = 45.0f;
constexpr float kAiAttackPatience = 120.0f;
struct AiSite {
    EntityId id = kNoEntity;
    float progress = 0.0f;
    float stalled = 0.0f;
};
struct AiPlayer {
    bool active = false;
    int script = -1;
    Team team = Team::Enemy;
    float thinkTimer = 0.0f;
    std::vector<EntityId> known;
    int ralliedCount = 0;
    std::vector<AiSite> sites;
    std::vector<std::uint32_t> badSpots;
    std::vector<EntityId> wave;
    int waveStart = 0;
    int wavesSent = 0;
    int nextAttack = 0;
    int lastAttackSize = 0;
    float nextRepeat = 0.0f;
};
// Goi cuoi InitializeWorld: phe dich (va tung dong minh, dich phu) co nha chinh thi bat dau choi theo kich ban, khong thi chi dung gac nhu cu.
void ResetAiPlayer(GameState& g);
// Gan diem manh cua nuoc cho tung phe. Goi truoc khi dat cong trinh va unit dau tien.
void AssignNationBonuses(GameState& g);
void UpdateAiPlayer(GameState& g, float dt);
std::string EnemyNationTitle(const GameState& g);
// Ten hien thi cua mot nuoc, tra theo ten file kich ban.
std::string NationTitle(const GameState& g, const std::string& name);
