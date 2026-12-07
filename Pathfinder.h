#pragma once
#include <vector>
#include "Common.h"
#include "TileMap.h"
struct PathObstacle {
    float x = 0.0f, y = 0.0f;
    float r = 0.0f;
};
struct PathResult {
    std::vector<Waypoint> points;
    bool partial = false;
    int expanded = 0;
};
class Pathfinder {
public:
    static PathResult Find(const TileMap& map, float startX, float startY, float goalX, float goalY);
    static PathResult Find(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles);
    static PathResult FindRaw(const TileMap& map, float startX, float startY, float goalX, float goalY);
    static PathResult FindRaw(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles);
    static std::vector<Waypoint> FindPath(const TileMap& map, float startX, float startY, float goalX, float goalY) {
        return Find(map, startX, startY, goalX, goalY).points;
    }
    static void Smooth(const TileMap& map, float startX, float startY, std::vector<Waypoint>& points);
    static void Smooth(const TileMap& map, float startX, float startY, std::vector<Waypoint>& points, const std::vector<PathObstacle>& obstacles);
    static bool HasLineOfSight(const TileMap& map, float x0, float y0, float x1, float y1);
    static bool SegmentClearOfObstacles(float x0, float y0, float x1, float y1, const std::vector<PathObstacle>& obstacles);
    static bool SnapToWalkable(const TileMap& map, float x, float y, int& outRow, int& outCol);
    static bool NormalizeGoal(const TileMap& map, float& x, float& y);
};
