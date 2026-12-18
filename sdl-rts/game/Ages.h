#pragma once
#include <string>
#include "game/GameState.h"
enum class AgeUpResult {
    Ok,
    NoSuchBuilding,
    CannotAgeUp,      // không phải nhà chính không lên đời được
    NotComplete,
    MaxAge,
    Locked,           // đời tiếp theo chưa mở trong Data/ages.txt
    AlreadyAgingUp,   // đang lên đời ở một nhà chính
    QueueBusy,        // còn lính đang huấn luyện
    MissingBuildings,
    NotEnoughFood,
    NotEnoughGold,
    NotEnoughWood
};
int TeamAge(const GameState& g, Team team);
bool IsTeamAgingUp(const GameState& g, Team team);
// Số công trình (khác nhau, xây xong) đang có trong danh sách được tính của đời `number`
int CountedAgeBuildings(const GameState& g, Team team, int number);
AgeUpResult CheckAgeUp(const GameState& g, EntityId buildingId);
AgeUpResult StartAgeUp(GameState& g, EntityId buildingId);
bool CancelAgeUp(GameState& g, EntityId buildingId);
void UpdateAges(GameState& g, float dt);
std::string DescribeAgeUp(const GameState& g, Team team, AgeUpResult r);
