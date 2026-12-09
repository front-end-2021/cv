#pragma once
#include "entity/Footprint.h"
#include "game/GameState.h"
bool IsTileBuildable(const GameState& g, int row, int col);
PlaceResult CheckPlacement(const GameState& g, int typeIndex, int row, int col, Team team, bool respectFog = true);
const char* DescribePlaceResult(PlaceResult r);
Building* PlaceBuilding(GameState& g, int typeIndex, int row, int col, Team team, bool prebuilt, PlaceResult* result = nullptr);
int ConstructionPercent(const Building& b);
bool CancelGivesRefund(const Building& b);
int CancelRefundAmount(const Building& b);
bool CancelConstruction(GameState& g, EntityId buildingId, int* refunded = nullptr);
bool DestroyBuilding(GameState& g, EntityId buildingId);
void EvictTrappedUnits(GameState& g);
void ReplanPathsCrossing(GameState& g, const Footprint& fp);
bool ApplyConstructionWork(Building& b, const Unit& worker, float dt);
