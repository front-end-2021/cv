#include "Pathfinder.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "PathGrid.h"
namespace {
    using pathgrid::kDirCount;
    struct HeapNode {
        int idx;
        float f;
        float h;
    };
    struct WorseThan {
        bool operator()(const HeapNode& a, const HeapNode& b) const {
            if (a.f != b.f) return a.f > b.f;
            if (a.h != b.h) return a.h > b.h;
            return a.idx > b.idx;
        }
    };
    struct Workspace {
        std::vector<float> g;
        std::vector<int> parent;
        std::vector<std::uint32_t> openStamp;
        std::vector<std::uint32_t> closedStamp;
        std::vector<HeapNode> heap;
        std::uint32_t stamp = 0;
        void Begin(std::size_t cells) {
            if (g.size() != cells) {
                g.assign(cells, 0.0f);
                parent.assign(cells, -1);
                openStamp.assign(cells, 0);
                closedStamp.assign(cells, 0);
                stamp = 0;
            }
            if (++stamp == 0) {
                std::fill(openStamp.begin(), openStamp.end(), 0u);
                std::fill(closedStamp.begin(), closedStamp.end(), 0u);
                stamp = 1;
            }
            heap.clear();
        }
    };
    float OctileDistance(int dr, int dc) {
        const float a = static_cast<float>(std::abs(dr));
        const float b = static_cast<float>(std::abs(dc));
        return (a + b) + (pathgrid::kDiagonalCost - 2.0f) * std::min(a, b);
    }
    Waypoint TileCenter(const TileMap& map, int row, int col) {
        return { (static_cast<float>(col) + 0.5f) * map.tileSize, (static_cast<float>(row) + 0.5f) * map.tileSize };
    }
    int TileCol(const TileMap& map, float x) {
        return std::clamp(static_cast<int>(std::floor(x / map.tileSize)), 0, map.cols - 1);
    }
    int TileRow(const TileMap& map, float y) {
        return std::clamp(static_cast<int>(std::floor(y / map.tileSize)), 0, map.rows - 1);
    }
}
bool Pathfinder::HasLineOfSight(const TileMap& map, float x0, float y0, float x1, float y1) {
    const float step = std::max(2.0f, map.tileSize / 16.0f);
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    const int samples = std::max(1, static_cast<int>(std::ceil(len / step)));
    for (int i = 0; i <= samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(samples);
        if (!map.CanBoxStandAt(x0 + dx * t, y0 + dy * t, kPathClearance)) return false;
    }
    return true;
}
bool Pathfinder::SegmentClearOfObstacles(float x0, float y0, float x1, float y1, const std::vector<PathObstacle>& obstacles) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len2 = dx * dx + dy * dy;
    for (const PathObstacle& o : obstacles) {
        float t = len2 > 1e-6f ? ((o.x - x0) * dx + (o.y - y0) * dy) / len2 : 0.0f;
        t = std::clamp(t, 0.0f, 1.0f);
        const float d = std::hypot(o.x - (x0 + dx * t), o.y - (y0 + dy * t));
        const float need = std::min(o.r, std::hypot(o.x - x0, o.y - y0));
        if (d < need - 0.01f) return false;
    }
    return true;
}
void Pathfinder::Smooth(const TileMap& map, float startX, float startY, std::vector<Waypoint>& points) {
    static const std::vector<PathObstacle> kNone;
    Smooth(map, startX, startY, points, kNone);
}
void Pathfinder::Smooth(const TileMap& map, float startX, float startY, std::vector<Waypoint>& points, const std::vector<PathObstacle>& obstacles) {
    if (points.size() < 2) return;
    std::vector<Waypoint> out;
    out.reserve(points.size());
    float ax = startX, ay = startY;
    std::size_t i = 0;
    while (i < points.size()) {
        std::size_t j = i;
        while (j + 1 < points.size() && HasLineOfSight(map, ax, ay, points[j + 1].x, points[j + 1].y) &&
               SegmentClearOfObstacles(ax, ay, points[j + 1].x, points[j + 1].y, obstacles)) ++j;
        out.push_back(points[j]);
        ax = points[j].x;
        ay = points[j].y;
        i = j + 1;
    }
    points = std::move(out);
}
bool Pathfinder::SnapToWalkable(const TileMap& map, float x, float y, int& outRow, int& outCol) {
    if (map.Empty()) return false;
    x = std::clamp(x, 0.0f, map.WorldW());
    y = std::clamp(y, 0.0f, map.WorldH());
    const int r0 = TileRow(map, y);
    const int c0 = TileCol(map, x);
    if (map.IsWalkableTile(r0, c0)) { outRow = r0; outCol = c0; return true; }
    const float ts = map.tileSize;
    float bestSq = 1e30f;
    bool found = false;
    const int maxRing = std::max(map.rows, map.cols);
    for (int ring = 1; ring <= maxRing; ++ring) {
        if (found) {
            const float reach = (static_cast<float>(ring) - 0.5f) * ts;
            if (bestSq <= reach * reach) break;
        }
        for (int dr = -ring; dr <= ring; ++dr) {
            const bool edgeRow = (dr == -ring || dr == ring);
            const int step = edgeRow ? 1 : 2 * ring;
            for (int dc = -ring; dc <= ring; dc += step) {
                const int r = r0 + dr, c = c0 + dc;
                if (!map.IsWalkableTile(r, c)) continue;
                const Waypoint ctr = TileCenter(map, r, c);
                const float d2 = (ctr.x - x) * (ctr.x - x) + (ctr.y - y) * (ctr.y - y);
                if (d2 < bestSq) { bestSq = d2; outRow = r; outCol = c; found = true; }
            }
        }
    }
    return found;
}
bool Pathfinder::NormalizeGoal(const TileMap& map, float& x, float& y) {
    if (map.Empty()) return false;
    x = std::clamp(x, 0.0f, map.WorldW());
    y = std::clamp(y, 0.0f, map.WorldH());
    const int r = TileRow(map, y);
    const int c = TileCol(map, x);
    if (!map.IsWalkableTile(r, c)) return false;
    if (!map.CanBoxStandAt(x, y, kPathClearance)) {
        const Waypoint ctr = TileCenter(map, r, c);
        x = ctr.x;
        y = ctr.y;
    }
    return true;
}
PathResult Pathfinder::FindRaw(const TileMap& map, float startX, float startY, float goalX, float goalY) {
    static const std::vector<PathObstacle> kNone;
    return FindRaw(map, startX, startY, goalX, goalY, kNone);
}
PathResult Pathfinder::FindRaw(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles) {
    PathResult result;
    if (map.Empty()) return result;
    const int rows = map.rows;
    const int cols = map.cols;
    const float clickX = std::clamp(goalX, 0.0f, map.WorldW());
    const float clickY = std::clamp(goalY, 0.0f, map.WorldH());
    const int startR = TileRow(map, startY);
    const int startC = TileCol(map, startX);
    int goalR = TileRow(map, clickY);
    int goalC = TileCol(map, clickX);
    Waypoint goalPoint{ clickX, clickY };
    if (map.IsWalkableTile(goalR, goalC)) {
        NormalizeGoal(map, goalPoint.x, goalPoint.y);
    }
    else {
        if (!SnapToWalkable(map, clickX, clickY, goalR, goalC)) return result;
        goalPoint = TileCenter(map, goalR, goalC);
    }
    if (startR == goalR && startC == goalC) {
        result.points.push_back(goalPoint);
        return result;
    }
    thread_local Workspace ws;
    ws.Begin(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols));
    const int startIdx = startR * cols + startC;
    const int goalIdx = goalR * cols + goalC;
    auto heuristic = [&](int r, int c) { return OctileDistance(goalR - r, goalC - c); };
    auto pushNode = [&](int idx, float g, float h) {
        ws.heap.push_back({ idx, g + h, h });
        std::push_heap(ws.heap.begin(), ws.heap.end(), WorseThan());
    };
    ws.g[static_cast<std::size_t>(startIdx)] = 0.0f;
    ws.parent[static_cast<std::size_t>(startIdx)] = -1;
    ws.openStamp[static_cast<std::size_t>(startIdx)] = ws.stamp;
    pushNode(startIdx, 0.0f, heuristic(startR, startC));
    int bestIdx = startIdx;
    float bestSq = 1e30f;
    float bestG = 0.0f;
    bool found = false;
    while (!ws.heap.empty()) {
        std::pop_heap(ws.heap.begin(), ws.heap.end(), WorseThan());
        const HeapNode node = ws.heap.back();
        ws.heap.pop_back();
        const std::size_t cur = static_cast<std::size_t>(node.idx);
        if (ws.closedStamp[cur] == ws.stamp) continue;
        ws.closedStamp[cur] = ws.stamp;
        ++result.expanded;
        const int r = node.idx / cols;
        const int c = node.idx % cols;
        const Waypoint ctr = TileCenter(map, r, c);
        const float dSq = (ctr.x - clickX) * (ctr.x - clickX) + (ctr.y - clickY) * (ctr.y - clickY);
        if (dSq < bestSq - 0.01f || (dSq <= bestSq + 0.01f && ws.g[cur] < bestG)) {
            bestSq = dSq;
            bestIdx = node.idx;
            bestG = ws.g[cur];
        }
        if (node.idx == goalIdx) { found = true; break; }
        for (int i = 0; i < kDirCount; ++i) {
            if (!pathgrid::CanStep(map, r, c, i)) continue;
            const int nIdx = (r + pathgrid::kDirRow[i]) * cols + (c + pathgrid::kDirCol[i]);
            const std::size_t n = static_cast<std::size_t>(nIdx);
            if (ws.closedStamp[n] == ws.stamp) continue;
            if (!obstacles.empty()) {
                const Waypoint from = (node.idx == startIdx) ? Waypoint{ startX, startY } : ctr;
                const Waypoint to = TileCenter(map, r + pathgrid::kDirRow[i], c + pathgrid::kDirCol[i]);
                if (!SegmentClearOfObstacles(from.x, from.y, to.x, to.y, obstacles)) continue;
            }
            const float tentative = ws.g[cur] + pathgrid::StepCost(i);
            if (ws.openStamp[n] != ws.stamp || tentative < ws.g[n]) {
                ws.openStamp[n] = ws.stamp;
                ws.g[n] = tentative;
                ws.parent[n] = node.idx;
                pushNode(nIdx, tentative, heuristic(r + pathgrid::kDirRow[i], c + pathgrid::kDirCol[i]));
            }
        }
    }
    int endIdx = goalIdx;
    if (!found) {
        result.partial = true;
        if (bestIdx == startIdx) return result;
        endIdx = bestIdx;
    }
    std::vector<Waypoint> pts;
    for (int idx = endIdx; idx != startIdx && idx != -1; idx = ws.parent[static_cast<std::size_t>(idx)]) {
        if (idx == endIdx && found) pts.push_back(goalPoint);
        else pts.push_back(TileCenter(map, idx / cols, idx % cols));
    }
    std::reverse(pts.begin(), pts.end());
    result.points = std::move(pts);
    return result;
}
PathResult Pathfinder::Find(const TileMap& map, float startX, float startY, float goalX, float goalY) {
    PathResult result = FindRaw(map, startX, startY, goalX, goalY);
    Smooth(map, startX, startY, result.points);
    return result;
}
PathResult Pathfinder::Find(const TileMap& map, float startX, float startY, float goalX, float goalY, const std::vector<PathObstacle>& obstacles) {
    PathResult result = FindRaw(map, startX, startY, goalX, goalY, obstacles);
    Smooth(map, startX, startY, result.points, obstacles);
    return result;
}
