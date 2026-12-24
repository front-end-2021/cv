#pragma once
#include <vector>
#include "game/GameState.h"
bool PointHitsEntity(const Entity& e, float wx, float wy);
Unit* FindEnemyAt(GameState& g, float wx, float wy);
Building* FindEnemyBuildingAt(GameState& g, float wx, float wy);
ResourceNode* FindResourceAt(GameState& g, float wx, float wy);
Building* FindBuildingAt(GameState& g, float wx, float wy, Team team);
void IssueFormationMoveOrder(GameState& g, float targetWorldX, float targetWorldY);
void IssueFormationMoveOrder(GameState& g, const std::vector<EntityId>& ids, float targetWorldX, float targetWorldY);
void IssueAttackOrder(GameState& g, EntityId victim);
int IssueStopOrder(GameState& g);
int IssueHoldOrder(GameState& g);
int IssueAttackMoveOrder(GameState& g, float wx, float wy);
inline constexpr float kMoveMarkerTime = 0.8f;
void IssueSmartOrder(GameState& g, float wx, float wy);
std::vector<EntityId> SelectedWorkerIds(const GameState& g);
bool IssueBuildOrder(GameState& g, int typeIndex, int row, int col, PlaceResult* result = nullptr);
