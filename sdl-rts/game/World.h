#pragma once
#include "game/GameState.h"
void InitializeWorld(GameState& g);
void RemoveGoneUnits(GameState& g);
void RemoveDestroyedBuildings(GameState& g);
void RemoveDepletedResources(GameState& g);
void UpdateMatchResult(GameState& g);
bool AcceptDefeat(GameState& g);
// Khong con unit song va khong con cong trinh huan luyen duoc quan.
bool IsTeamDefeated(const GameState& g, Team team);
