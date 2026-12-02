#include "Sight.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace sight {
    bool HasSightLine(const TileMap& map, float x0, float y0, float x1, float y1, const IgnoreRect& ignore) {
        if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) return false;
        const float ts = map.tileSize;
        if (map.Empty() || !(ts > 0.0f)) return true; // không có bản đồ thì không có vật che nào

        // Đổi sang đơn vị ô để duyệt lưới (Amanatides & Woo). Điểm lệch ra ngoài bản đồ (sai số, lính sát mép) được kéo vào mép thay vì coi là không nhìn thấy.
        const float maxA = static_cast<float>(map.cols) - 1e-3f, maxB = static_cast<float>(map.rows) - 1e-3f;
        const float ax = std::clamp(x0 / ts, 0.0f, maxA), ay = std::clamp(y0 / ts, 0.0f, maxB);
        const float bx = std::clamp(x1 / ts, 0.0f, maxA), by = std::clamp(y1 / ts, 0.0f, maxB);
        int col = static_cast<int>(std::floor(ax));
        int row = static_cast<int>(std::floor(ay));
        const int endCol = static_cast<int>(std::floor(bx));
        const int endRow = static_cast<int>(std::floor(by));
        if (col == endCol && row == endRow) return true;

        const float dx = bx - ax, dy = by - ay;
        const int stepC = dx > 0.0f ? 1 : (dx < 0.0f ? -1 : 0);
        const int stepR = dy > 0.0f ? 1 : (dy < 0.0f ? -1 : 0);
        constexpr float kInf = std::numeric_limits<float>::infinity();
        const float tDeltaX = stepC != 0 ? 1.0f / std::fabs(dx) : kInf;   // t tăng bao nhiêu thì đi hết một ô theo mỗi trục
        const float tDeltaY = stepR != 0 ? 1.0f / std::fabs(dy) : kInf;
        float tMaxX = stepC > 0 ? (static_cast<float>(col + 1) - ax) * tDeltaX : (stepC < 0 ? (ax - static_cast<float>(col)) * tDeltaX : kInf); // t tới lúc chạm cạnh ô kế tiếp
        float tMaxY = stepR > 0 ? (static_cast<float>(row + 1) - ay) * tDeltaY : (stepR < 0 ? (ay - static_cast<float>(row)) * tDeltaY : kInf);

        const auto blocks = [&](int r, int c) { return map.BlocksSight(r, c) && !ignore.Contains(r, c); };

        constexpr float kTieEps = 1e-6f;
        int guard = std::abs(endCol - col) + std::abs(endRow - row) + 1; // mỗi bước đi qua ít nhất một ô; chặn vòng lặp vô hạn do sai số số thực
        while (guard-- > 0) {
            if (std::fabs(tMaxX - tMaxY) <= kTieEps && stepC != 0 && stepR != 0) {
                // Đi đúng qua góc chung của bốn ô: chỉ bị chặn nếu cả hai ô kề hai bên đường chéo đều che.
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
            // Tới (hoặc, do sai số, vượt qua) ô đích thì xong; ô đích không tính là vật che.
            if ((col == endCol && row == endRow) ||
                (stepC > 0 && col > endCol) || (stepC < 0 && col < endCol) || (stepR > 0 && row > endRow) || (stepR < 0 && row < endRow)) return true;
            if (blocks(row, col)) return false;
        }
        return true;
    }
}
