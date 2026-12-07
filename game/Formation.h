#pragma once
#include <vector>
#include "Common.h"
std::vector<Waypoint> ComputeFormationSlots(int count, float centerX, float centerY, float spacing,
    float minX, float minY, float maxX, float maxY);
constexpr int kOptimalAssignMaxUnits = 80;
std::vector<int> AssignSlotsByDistance(const std::vector<Waypoint>& from, const std::vector<Waypoint>& slots);
