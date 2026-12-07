#pragma once
#include "TileMap.h"
namespace pathgrid {
    constexpr int kDirCount = 8;
    constexpr int kDirRow[kDirCount] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    constexpr int kDirCol[kDirCount] = { 0, 0, -1, 1, -1, 1, -1, 1 };
    constexpr float kDiagonalCost = 1.41421356f;
    inline float StepCost(int dir) { return dir < 4 ? 1.0f : kDiagonalCost; }
    inline bool CanStep(const TileMap& map, int row, int col, int dir) {
        const int nr = row + kDirRow[dir];
        const int nc = col + kDirCol[dir];
        if (!map.IsWalkableTile(nr, nc)) return false;
        if (dir >= 4 && (!map.IsWalkableTile(nr, col) || !map.IsWalkableTile(row, nc))) return false;
        return true;
    }
}
