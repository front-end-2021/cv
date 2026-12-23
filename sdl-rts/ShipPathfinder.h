#pragma once
#include <vector>
#include "Common.h"
#include "Pathfinder.h"
#include "TileMap.h"
class ShipPathfinder {
public:
    static PathResult Find(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles = {});
    static bool HasLineOfSight(const TileMap& map, float x0, float y0, float x1, float y1);
    static bool CanStandAt(const TileMap& map, float x, float y, float boxSize);
    static bool SnapToWater(const TileMap& map, float x, float y, int& outRow, int& outCol);
    static std::vector<Waypoint> SpreadOnWater(const TileMap& map, const std::vector<Waypoint>& slots, float spacing);
};
