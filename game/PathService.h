#pragma once
#include "game/GameState.h"
constexpr float kAvoidScanRadius = 4.0f * 64.0f;
constexpr float kAvoidMargin = 4.0f;
constexpr int kAvoidMaxObstacles = 24;
constexpr float kAvoidSideOffset = 40.0f;
constexpr float kAvoidDetourRatio = 1.5f;
constexpr float kAvoidDetourSlack = 192.0f;
constexpr float kAvoidPartialGain = 16.0f;
constexpr float kAvoidSqueezeTime = 1.5f;
void RequestPath(GameState& g, Unit& u, float goalX, float goalY, PathPurpose purpose);
void OrderMoveTo(GameState& g, Unit& u, float goalX, float goalY);
void OrderAttackMoveTo(GameState& g, Unit& u, float goalX, float goalY);
void ProcessPathRequests(GameState& g);
