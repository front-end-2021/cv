#pragma once
#include "game/GameState.h"
constexpr float kFleeDistance = 256.0f;
constexpr float kDefendLeash = 384.0f;
constexpr int   kCarcassSearchRadius = 3;
bool IsPrey(const Unit& hunter, const Unit& o);
bool FleeFrom(GameState& g, Unit& u, const Unit& threat);
bool CanHoldCarcass(const GameState& g, int row, int col);
int SpawnCarcasses(GameState& g);
void UpdateCarcassDecay(GameState& g, float dt);