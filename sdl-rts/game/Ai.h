#pragma once
#include "game/GameState.h"
constexpr float kLeashFactor = 1.5f;
constexpr float kScanInterval = 0.2f;
constexpr float kHomeArriveDist = 40.0f;
constexpr float kUnreachableMemory = 4.0f;
constexpr float kCallForHelpRadius = 384.0f;
constexpr float kCalledLeash = kCallForHelpRadius * kLeashFactor;
Unit* FindNearestFoe(GameState& g, const Unit& self, float radius, EntityId ignore = kNoEntity);
Unit* FindFoeInReach(GameState& g, const Unit& self, EntityId ignore = kNoEntity);
// Cong trinh doi phuong gan nhat (do toi canh nha) trong ban kinh.
Building* FindNearestFoeBuilding(GameState& g, const Unit& self, float radius, EntityId ignore = kNoEntity);
int CallForHelp(GameState& g, const Unit& victim, EntityId attackerId);
void AutoAcquireTarget(GameState& g, Unit& u, float dt);
constexpr float kKiteTriggerGap = 100.0f;
constexpr float kKiteStep = 96.0f;
constexpr float kKiteMinCooldown = 0.3f;
void UpdateKiting(GameState& g, Unit& u, const Unit* target);
