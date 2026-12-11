#pragma once
#include "game/GameState.h"
constexpr float kFleeDistance = 256.0f;
constexpr float kDefendLeash = 384.0f;
constexpr float kSpookRadius = 160.0f;
constexpr float kSpookKeepRadius = 224.0f;
constexpr float kSpookDelayMin = 1.8f;
constexpr float kSpookDelayMax = 2.7f;
constexpr int   kCarcassSearchRadius = 3;
constexpr float kHomeMarkMin = 2.1f;
constexpr float kHomeMarkMax = 2.7f;
constexpr float kHuntCheckMin = 1.8f;
constexpr float kHuntCheckMax = 3.6f;
inline bool IsDefenderAnimal(const Unit& u) { return u.IsAnimal() && u.temper == Temper::Defend; }
inline bool IsHunterAnimal(const Unit& u) { return u.IsAnimal() && u.temper == Temper::Normal; }
bool IsPrey(const Unit& hunter, const Unit& o);
void UpdateDefenderHome(GameState& g, Unit& u, float dt);
void ArmHuntCheck(GameState& g, Unit& u);
bool UpdateHuntCheck(GameState& g, Unit& u, float dt);
bool FleeFrom(GameState& g, Unit& u, const Unit& threat);
const Unit* FindSpooker(const GameState& g, const Unit& u, float radius);
void UpdateSpook(GameState& g, Unit& u, float dt);
bool CanHoldCarcass(const GameState& g, int row, int col);
int SpawnCarcasses(GameState& g);
void UpdateCarcassDecay(GameState& g, float dt);
