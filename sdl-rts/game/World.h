#pragma once
#include "game/GameState.h"
void InitializeWorld(GameState& g);
void RemoveGoneUnits(GameState& g);
void RemoveDestroyedBuildings(GameState& g);
void RemoveDepletedResources(GameState& g);
void UpdateMatchResult(GameState& g);
bool AcceptDefeat(GameState& g);
