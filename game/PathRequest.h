#pragma once
#include <cstdint>
#include "Common.h"
enum class PathPurpose : std::uint8_t {
    Move,
    Chase,
    Unstick
};
struct PathRequest {
    EntityId unit = kNoEntity;
    float goalX = 0.0f;
    float goalY = 0.0f;
    std::uint32_t ticket = 0;
    PathPurpose purpose = PathPurpose::Move;
    bool avoidUnits = false;
};
