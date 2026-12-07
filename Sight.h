#pragma once
#include "TileMap.h"
namespace sight {
    struct IgnoreRect {
        int row = 0;
        int col = 0;
        int w = 0;
        int h = 0;
        bool Contains(int r, int c) const { return r >= row && r < row + h && c >= col && c < col + w; }
    };
    bool HasSightLine(const TileMap& map, float x0, float y0, float x1, float y1, const IgnoreRect& ignore = IgnoreRect());
}
