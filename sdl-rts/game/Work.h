#pragma once
#include "game/GameState.h"
float WorkReach(const Unit& u);
float WorkGap(const Unit& u, const Footprint& fp);
float ApproachNudge(float tileSize);
bool OrderGather(Unit& u, EntityId mineId);
bool OrderBuild(Unit& u, EntityId buildingId);
bool OrderReturnCargo(Unit& u, EntityId depotId);
void UpdateWorkerJob(GameState& g, Unit& u, float dt);
bool FindApproachPoint(const GameState& g, const Unit& u, const Footprint& fp, Waypoint& out);
unsigned CargoOf(const Unit& u);
Building* FindNearestDepot(GameState& g, Team team, float x, float y, unsigned cargo = kCargoAll);
ResourceNode* FindNearestResource(GameState& g, float x, float y, float radius, ResourceKind kind);
ResourceNode* FindNearestMine(GameState& g, float x, float y, float radius);
