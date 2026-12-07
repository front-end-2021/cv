#pragma once
#include <utility>
#include <vector>
#include "Common.h"
#include "TileMap.h"
class FlowField {
public:
    bool Build(const TileMap& map, int goalRow, int goalCol, const std::vector<std::pair<int, int>>& starts);
    bool Reaches(int row, int col) const;
    bool ExtractPath(int row, int col, std::vector<Waypoint>& out) const;
    bool BuildPath(const TileMap& map, float startX, float startY, Waypoint slot, std::vector<Waypoint>& out) const;
    int ExpandedCount() const { return expanded_; }
private:
    int rows_ = 0;
    int cols_ = 0;
    float tileSize_ = 0.0f;
    int goalIdx_ = -1;
    int expanded_ = 0;
    std::vector<float> dist_;
    std::vector<int> next_;
    std::vector<char> closed_;
};
