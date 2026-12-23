#pragma once
#include <string>
#include "game/GameState.h"
enum class AgeUpResult {
    Ok,
    NoSuchBuilding,
    CannotAgeUp,
    NotComplete,
    MaxAge,
    Locked,
    AlreadyAgingUp,
    QueueBusy,
    MissingBuildings,
    NotEnoughFood,
    NotEnoughGold,
    NotEnoughWood
};
int TeamAge(const GameState& g, Team team);
bool IsTeamAgingUp(const GameState& g, Team team);
int CountedAgeBuildings(const GameState& g, Team team, int number);
AgeUpResult CheckAgeUp(const GameState& g, EntityId buildingId);
AgeUpResult StartAgeUp(GameState& g, EntityId buildingId);
bool CancelAgeUp(GameState& g, EntityId buildingId);
void UpdateAges(GameState& g, float dt);
std::string DescribeAgeUp(const GameState& g, Team team, AgeUpResult r);
