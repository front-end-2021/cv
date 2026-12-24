#pragma once
#include "entity/Footprint.h"
#include <string>
#include "game/Economy.h"
#include "game/GameState.h"
bool IsTileBuildable(const GameState& g, int row, int col);
bool IsTileBuildableFor(const GameState& g, const BuildingType& type, int row, int col);
PlaceResult CheckPlacement(const GameState& g, int typeIndex, int row, int col, Team team, bool respectFog = true);
const char* DescribePlaceResult(PlaceResult r);
std::string DescribePlacement(const GameState& g, int typeIndex, Team team, PlaceResult r);
int MissingPrerequisite(const GameState& g, int typeIndex, Team team);
bool IsBuildingUnlocked(const GameState& g, int typeIndex, Team team);
PlaceResult CheckBuildRequirements(const GameState& g, int typeIndex, Team team);
Building* PlaceBuilding(GameState& g, int typeIndex, int row, int col, Team team, bool prebuilt, PlaceResult* result = nullptr);
int ConstructionPercent(const Building& b);
bool CancelGivesRefund(const Building& b);
int CancelRefundAmount(const Building& b);
ResourceCost CancelRefundCost(const Building& b);
bool CancelConstruction(GameState& g, EntityId buildingId, ResourceCost* refunded = nullptr);
bool DestroyBuilding(GameState& g, EntityId buildingId);
void EvictTrappedUnits(GameState& g);
void ReplanPathsCrossing(GameState& g, const Footprint& fp);
bool ApplyConstructionWork(Building& b, const Unit& worker, float dt);
