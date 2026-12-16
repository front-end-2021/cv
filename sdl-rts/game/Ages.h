#pragma once
#include <string>
#include "game/GameState.h"
enum class AgeUpResult {
    Ok,
    NoSuchBuilding,
    CannotAgeUp,      // công trình này không lên đời được (không phải nhà chính)
    NotComplete,
    MaxAge,
    Locked,           // đời tiếp theo chưa mở trong Data/ages.txt
    AlreadyAgingUp,   // phe này đang lên đời ở một nhà chính khác (hoặc chính nhà này)
    QueueBusy,        // còn lính trong hàng huấn luyện
    MissingBuildings,
    NotEnoughFood,
    NotEnoughGold,
    NotEnoughWood
};
int TeamAge(const GameState& g, Team team);
bool IsTeamAgingUp(const GameState& g, Team team);
// Số loại công trình (khác nhau, đã xây xong) phe đang có trong danh sách được tính của đời `number`.
int CountedAgeBuildings(const GameState& g, Team team, int number);
AgeUpResult CheckAgeUp(const GameState& g, EntityId buildingId);
AgeUpResult StartAgeUp(GameState& g, EntityId buildingId);
bool CancelAgeUp(GameState& g, EntityId buildingId);
void UpdateAges(GameState& g, float dt);
std::string DescribeAgeUp(const GameState& g, Team team, AgeUpResult r);
