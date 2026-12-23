#pragma once
#include "game/GameState.h"
enum class EnqueueResult {
    Ok,
    NoSuchBuilding,
    NotComplete,
    CannotProduce,
    QueueFull,
    NotEnoughGold,
    NotEnoughWood,
    NotEnoughFood,
    NotEnoughSupply,
    Busy,
    NoWater
};
bool CanProduce(const GameState& g, const Building& b, int unitTypeIndex);
EnqueueResult EnqueueUnit(GameState& g, EntityId buildingId, int unitTypeIndex);
bool CancelQueuedUnit(GameState& g, EntityId buildingId, int index = -1);
void UpdateProduction(GameState& g, float dt);
const char* DescribeEnqueueResult(EnqueueResult r);
