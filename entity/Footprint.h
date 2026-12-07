#pragma once
#include <algorithm>
#include <cmath>
struct Footprint {
    int row = 0;
    int col = 0;
    int w = 1;
    int h = 1;
    float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
    static Footprint Make(int row, int col, int w, int h, float tileSize) {
        Footprint f;
        f.row = row;
        f.col = col;
        f.w = w;
        f.h = h;
        f.left = static_cast<float>(col) * tileSize;
        f.top = static_cast<float>(row) * tileSize;
        f.right = static_cast<float>(col + w) * tileSize;
        f.bottom = static_cast<float>(row + h) * tileSize;
        return f;
    }
    float CenterX() const { return (left + right) * 0.5f; }
    float CenterY() const { return (top + bottom) * 0.5f; }
    bool ContainsTile(int r, int c) const { return r >= row && r < row + h && c >= col && c < col + w; }
    bool ContainsPoint(float px, float py) const { return px >= left && px < right && py >= top && py < bottom; }
    float DistanceToPoint(float px, float py) const {
        const float dx = std::max({ left - px, 0.0f, px - right });
        const float dy = std::max({ top - py, 0.0f, py - bottom });
        return std::sqrt(dx * dx + dy * dy);
    }
};
