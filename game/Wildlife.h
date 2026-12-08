#pragma once
#include "game/GameState.h"
constexpr float kFleeDistance = 256.0f;
constexpr float kDefendLeash = 384.0f;
constexpr float kSpookRadius = 160.0f;
constexpr float kSpookKeepRadius = 224.0f;
constexpr float kSpookDelayMin = 1.8f;
constexpr float kSpookDelayMax = 2.7f;
constexpr int   kCarcassSearchRadius = 3;
bool IsPrey(const Unit& hunter, const Unit& o);
bool FleeFrom(GameState& g, Unit& u, const Unit& threat);
const Unit* FindSpooker(const GameState& g, const Unit& u, float radius);
void UpdateSpook(GameState& g, Unit& u, float dt);
bool CanHoldCarcass(const GameState& g, int row, int col);
int SpawnCarcasses(GameState& g);
void UpdateCarcassDecay(GameState& g, float dt);
