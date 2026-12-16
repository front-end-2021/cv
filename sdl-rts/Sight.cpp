#include "Sight.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace sight {
    bool HasSightLine(const TileMap& map, float x0, float y0, float x1, float y1, const IgnoreRect& ignore) {
        if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) return false;
        const float ts = map.tileSize;
        if (map.Empty() || !(ts > 0.0f)) return true;
        const float maxA = static_cast<float>(map.cols) - 1e-3f, maxB = static_cast<float>(map.rows) - 1e-3f;
        const float ax = std::clamp(x0 / ts, 0.0f, maxA), ay = std::clamp(y0 / ts, 0.0f, maxB);
        const float bx = std::clamp(x1 / ts, 0.0f, maxA), by = std::clamp(y1 / ts, 0.0f, maxB);
        int col = static_cast<int>(std::floor(ax));
        int row = static_cast<int>(std::floor(ay));
        const int endCol = static_cast<int>(std::floor(bx));
        const int endRow = static_cast<int>(std::floor(by));
        // Luôn thấy 1 ô quanh mình, kể cả ô chéo nằm sau khe giữa hai cây / đá đứng chéo sát nhau.
        if (std::abs(endCol - col) <= 1 && std::abs(endRow - row) <= 1) return true;
        const float dx = bx - ax, dy = by - ay;
        const int stepC = dx > 0.0f ? 1 : (dx < 0.0f ? -1 : 0);
        const int stepR = dy > 0.0f ? 1 : (dy < 0.0f ? -1 : 0);
        constexpr float kInf = std::numeric_limits<float>::infinity();
        const float tDeltaX = stepC != 0 ? 1.0f / std::fabs(dx) : kInf;
        const float tDeltaY = stepR != 0 ? 1.0f / std::fabs(dy) : kInf;
        float tMaxX = stepC > 0 ? (static_cast<float>(col + 1) - ax) * tDeltaX : (stepC < 0 ? (ax - static_cast<float>(col)) * tDeltaX : kInf);
        float tMaxY = stepR > 0 ? (static_cast<float>(row + 1) - ay) * tDeltaY : (stepR < 0 ? (ay - static_cast<float>(row)) * tDeltaY : kInf);
        const auto blocks = [&](int r, int c) { return map.BlocksSight(r, c) && !ignore.Contains(r, c); };
        constexpr float kTieEps = 1e-6f;
        int guard = std::abs(endCol - col) + std::abs(endRow - row) + 1;
        while (guard-- > 0) {
            if (std::fabs(tMaxX - tMaxY) <= kTieEps && stepC != 0 && stepR != 0) {
                if (blocks(row, col + stepC) && blocks(row + stepR, col)) return false;
                col += stepC;
                row += stepR;
                tMaxX += tDeltaX;
                tMaxY += tDeltaY;
            }
            else if (tMaxX < tMaxY) {
                col += stepC;
                tMaxX += tDeltaX;
            }
            else {
                row += stepR;
                tMaxY += tDeltaY;
            }
            if ((col == endCol && row == endRow) ||
                (stepC > 0 && col > endCol) || (stepC < 0 && col < endCol) || (stepR > 0 && row > endRow) || (stepR < 0 && row < endRow)) return true;
            if (blocks(row, col)) return false;
        }
        return true;
    }
}
