#include "ShipPathfinder.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>
namespace {
    constexpr int kDirRow[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    constexpr int kDirCol[8] = { 0, 0, -1, 1, -1, 1, -1, 1 };
    constexpr float kDiagonal = 1.41421356f;
    constexpr float kFar = 1e30f;
    int TileOf(float v, float tileSize, int count) {
        return std::clamp(static_cast<int>(std::floor(v / tileSize)), 0, count - 1);
    }
    Waypoint CenterOf(const TileMap& map, int row, int col) {
        return { (static_cast<float>(col) + 0.5f) * map.tileSize, (static_cast<float>(row) + 0.5f) * map.tileSize };
    }
    bool CanSail(const TileMap& map, int row, int col, int dir) {
        const int nr = row + kDirRow[dir], nc = col + kDirCol[dir];
        if (!map.IsNavigableTile(nr, nc)) return false;
        return dir < 4 || (map.IsNavigableTile(nr, col) && map.IsNavigableTile(row, nc));
    }
    float Heuristic(int dr, int dc) {
        const float a = static_cast<float>(std::abs(dr)), b = static_cast<float>(std::abs(dc));
        return a + b + (kDiagonal - 2.0f) * std::min(a, b);
    }
    std::vector<Waypoint> Straighten(const TileMap& map, float x, float y, const std::vector<Waypoint>& points, const std::vector<PathObstacle>& obstacles) {
        std::vector<Waypoint> result;
        std::size_t i = 0;
        while (i < points.size()) {
            std::size_t j = i;
            while (j + 1 < points.size() && ShipPathfinder::HasLineOfSight(map, x, y, points[j + 1].x, points[j + 1].y) &&
                   Pathfinder::SegmentClearOfObstacles(x, y, points[j + 1].x, points[j + 1].y, obstacles)) ++j;
            result.push_back(points[j]);
            x = points[j].x;
            y = points[j].y;
            i = j + 1;
        }
        return result;
    }
}
bool ShipPathfinder::CanStandAt(const TileMap& map, float x, float y, float boxSize) {
    const float half = boxSize * kBoxHalfRatio;
    auto water = [&](float px, float py) {
        return map.IsNavigableTile(static_cast<int>(std::floor(py / map.tileSize)), static_cast<int>(std::floor(px / map.tileSize)));
    };
    return water(x - half, y - half) && water(x + half, y - half) && water(x - half, y + half) && water(x + half, y + half);
}
bool ShipPathfinder::HasLineOfSight(const TileMap& map, float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0, dy = y1 - y0;
    const int samples = std::max(1, static_cast<int>(std::ceil(std::hypot(dx, dy) / std::max(2.0f, map.tileSize / 16.0f))));
    for (int i = 0; i <= samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(samples);
        if (!CanStandAt(map, x0 + dx * t, y0 + dy * t, kPathClearance)) return false;
    }
    return true;
}
bool ShipPathfinder::SnapToWater(const TileMap& map, float x, float y, int& outRow, int& outCol) {
    if (map.Empty()) return false;
    const int row = TileOf(y, map.tileSize, map.rows), col = TileOf(x, map.tileSize, map.cols);
    if (map.IsNavigableTile(row, col)) { outRow = row; outCol = col; return true; }
    float best = kFar;
    for (int r = 0; r < map.rows; ++r) {
        for (int c = 0; c < map.cols; ++c) {
            if (!map.IsNavigableTile(r, c)) continue;
            const Waypoint p = CenterOf(map, r, c);
            const float d = (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y);
            if (d < best) { best = d; outRow = r; outCol = c; }
        }
    }
    return best < kFar;
}
std::vector<Waypoint> ShipPathfinder::SpreadOnWater(const TileMap& map, const std::vector<Waypoint>& slots, float spacing) {
    std::vector<Waypoint> taken;
    auto isFree = [&](const Waypoint& p) {
        return std::none_of(taken.begin(), taken.end(), [&](const Waypoint& t) { return std::hypot(t.x - p.x, t.y - p.y) < spacing; });
    };
    for (const Waypoint& slot : slots) {
        Waypoint chosen = slot;
        if (!CanStandAt(map, slot.x, slot.y, kPathClearance) || !isFree(slot)) {
            float best = kFar;
            for (int r = 0; r < map.rows; ++r) {
                for (int c = 0; c < map.cols; ++c) {
                    if (!map.IsNavigableTile(r, c)) continue;
                    const Waypoint p = CenterOf(map, r, c);
                    const float d = (p.x - slot.x) * (p.x - slot.x) + (p.y - slot.y) * (p.y - slot.y);
                    if (d < best && isFree(p)) { best = d; chosen = p; }
                }
            }
        }
        taken.push_back(chosen);
    }
    return taken;
}
PathResult ShipPathfinder::Find(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles) {
    PathResult result;
    if (map.Empty()) return result;
    goalX = std::clamp(goalX, 0.0f, map.WorldW());
    goalY = std::clamp(goalY, 0.0f, map.WorldH());
    int goalRow = 0, goalCol = 0;
    if (!SnapToWater(map, goalX, goalY, goalRow, goalCol)) return result;
    const Waypoint goalPoint = CanStandAt(map, goalX, goalY, kPathClearance) ? Waypoint{ goalX, goalY } : CenterOf(map, goalRow, goalCol);
    const int startRow = TileOf(startY, map.tileSize, map.rows), startCol = TileOf(startX, map.tileSize, map.cols);
    const int start = startRow * map.cols + startCol, goal = goalRow * map.cols + goalCol;
    if (start == goal) {
        result.points.push_back(goalPoint);
        return result;
    }
    const std::size_t cells = static_cast<std::size_t>(map.rows) * static_cast<std::size_t>(map.cols);
    std::vector<float> cost(cells, kFar);
    std::vector<int> parent(cells, -1);
    std::vector<char> closed(cells, 0);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    cost[static_cast<std::size_t>(start)] = 0.0f;
    open.push({ Heuristic(goalRow - startRow, goalCol - startCol), start });
    int nearest = start;
    float nearestSq = kFar;
    bool found = false;
    while (!open.empty()) {
        const int cur = open.top().second;
        open.pop();
        if (closed[static_cast<std::size_t>(cur)]) continue;
        closed[static_cast<std::size_t>(cur)] = 1;
        ++result.expanded;
        const int row = cur / map.cols, col = cur % map.cols;
        const Waypoint here = CenterOf(map, row, col);
        const float sq = (here.x - goalX) * (here.x - goalX) + (here.y - goalY) * (here.y - goalY);
        if (sq < nearestSq) { nearestSq = sq; nearest = cur; }
        if (cur == goal) { found = true; break; }
        for (int dir = 0; dir < 8; ++dir) {
            if (!CanSail(map, row, col, dir)) continue;
            const int nr = row + kDirRow[dir], nc = col + kDirCol[dir];
            const int next = nr * map.cols + nc;
            const std::size_t n = static_cast<std::size_t>(next);
            if (closed[n]) continue;
            const Waypoint from = cur == start ? Waypoint{ startX, startY } : here;
            const Waypoint to = CenterOf(map, nr, nc);
            if (!obstacles.empty() && !Pathfinder::SegmentClearOfObstacles(from.x, from.y, to.x, to.y, obstacles)) continue;
            const float total = cost[static_cast<std::size_t>(cur)] + (dir < 4 ? 1.0f : kDiagonal);
            if (total >= cost[n]) continue;
            cost[n] = total;
            parent[n] = cur;
            open.push({ total + Heuristic(goalRow - nr, goalCol - nc), next });
        }
    }
    result.partial = !found;
    std::vector<Waypoint> points;
    for (int i = found ? goal : nearest; i != start && i >= 0; i = parent[static_cast<std::size_t>(i)]) {
        points.push_back(found && i == goal ? goalPoint : CenterOf(map, i / map.cols, i % map.cols));
    }
    std::reverse(points.begin(), points.end());
    result.points = Straighten(map, startX, startY, points, obstacles);
    return result;
}
