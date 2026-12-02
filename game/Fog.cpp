#include "game/Fog.h"
#include <algorithm>
#include <cmath>
#include "Sight.h"
#include "game/GameState.h"

namespace {
    // Lưới có khớp bản đồ hiện tại không (cùng kích thước, đủ phần tử).
    bool GridMatchesMap(const GameState& g) {
        const FogOfWar& f = g.fog;
        return !g.map.Empty() && f.rows == g.map.rows && f.cols == g.map.cols &&
            f.cells.size() == static_cast<size_t>(f.rows) * static_cast<size_t>(f.cols);
    }

    // Dựng lại lưới theo bản đồ: mọi ô Unexplored; công trình địch về "chưa từng thấy". Không tính tầm nhìn.
    void RebuildGrid(GameState& g) {
        FogOfWar& f = g.fog;
        if (g.map.Empty()) {
            f.rows = 0;
            f.cols = 0;
            f.cells.clear();
        }
        else {
            f.rows = g.map.rows;
            f.cols = g.map.cols;
            f.cells.assign(static_cast<size_t>(f.rows) * static_cast<size_t>(f.cols), FogState::Unexplored);
        }
        for (auto& b : g.buildings) b.seenByPlayer = false;
    }

    // Mọi ô có tâm cách (cx, cy) không quá `radius` VÀ có đường nhìn từ (cx, cy) tới tâm ô (xem Sight.h) thành Visible.
    // `ignore`: các ô không che người nhìn này (chính công trình đang nhìn ra từ trong lòng nó).
    void Reveal(GameState& g, float cx, float cy, float radius, const sight::IgnoreRect& ignore = sight::IgnoreRect()) {
        const float ts = g.map.tileSize;
        if (!(ts > 0.0f) || !std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(radius)) return;
        radius = std::min(radius, g.map.WorldW() + g.map.WorldH());   // chặn bán kính khổng lồ làm tràn số nguyên khi đổi ra ô
        const int rows = g.fog.rows;
        const int cols = g.fog.cols;
        const int col0 = std::max(0, static_cast<int>(std::floor((cx - radius) / ts)));
        const int col1 = std::min(cols - 1, static_cast<int>(std::floor((cx + radius) / ts)));
        const int row0 = std::max(0, static_cast<int>(std::floor((cy - radius) / ts)));
        const int row1 = std::min(rows - 1, static_cast<int>(std::floor((cy + radius) / ts)));
        const float r2 = radius * radius;
        for (int row = row0; row <= row1; ++row) {
            const float dy = (static_cast<float>(row) + 0.5f) * ts - cy;
            FogState* line = &g.fog.cells[static_cast<size_t>(row) * static_cast<size_t>(cols)];
            for (int col = col0; col <= col1; ++col) {
                if (line[col] == FogState::Visible) continue; // đã có nguồn khác làm sáng: khỏi tính đường nhìn
                const float dx = (static_cast<float>(col) + 0.5f) * ts - cx;
                if (dx * dx + dy * dy > r2) continue;
                if (sight::HasSightLine(g.map, cx, cy, (static_cast<float>(col) + 0.5f) * ts, (static_cast<float>(row) + 0.5f) * ts, ignore)) line[col] = FogState::Visible;
            }
        }
    }

    // Có ô nào của hình chữ nhật thỏa `pred(state)` không.
    template <typename Pred>
    bool AnyTile(const GameState& g, const Footprint& fp, Pred pred) {
        for (int row = fp.row; row < fp.row + fp.h; ++row) {
            for (int col = fp.col; col < fp.col + fp.w; ++col) {
                if (row < 0 || col < 0 || row >= g.fog.rows || col >= g.fog.cols) continue;
                if (pred(g.fog.cells[static_cast<size_t>(row) * static_cast<size_t>(g.fog.cols) + static_cast<size_t>(col)])) return true;
            }
        }
        return false;
    }
}

void ResetFog(GameState& g) {
    RebuildGrid(g);
    UpdateFog(g);
}

void SetFogEnabled(GameState& g, bool enabled) {
    g.fog.enabled = enabled;
    if (enabled) UpdateFog(g);
}

void UpdateFog(GameState& g) {
    if (!g.fog.enabled) return;
    if (!GridMatchesMap(g)) RebuildGrid(g);
    if (g.fog.cells.empty()) return;

    for (auto& c : g.fog.cells) {
        if (c == FogState::Visible) c = FogState::Explored;
    }

    // Lính phe ta còn sống và mọi công trình phe ta (kể cả móng đang xây) cho tầm nhìn, nhưng chỉ tới những ô không bị công trình / cây / đá che.
    // Bán kính tối thiểu một ô: ô đang đứng luôn thấy. Công trình nhìn ra từ trong lòng nó nên chính các ô của nó không che nó.
    const float minRadius = g.map.tileSize;
    for (const auto& u : g.units) {
        if (u.team == Team::Player && u.IsAlive()) Reveal(g, u.x, u.y, std::max(u.Vision, minRadius));
    }
    for (const auto& b : g.buildings) {
        if (b.team == Team::Player) Reveal(g, b.x, b.y, std::max(b.Vision, minRadius), sight::IgnoreRect{ b.fp.row, b.fp.col, b.fp.w, b.fp.h });
    }

    // Công trình địch có ô đang nhìn thấy thì ghi nhớ là đã thấy.
    for (auto& b : g.buildings) {
        if (b.team != Team::Player && !b.seenByPlayer && IsFootprintVisible(g, b.fp)) b.seenByPlayer = true;
    }
}

bool FogActive(const GameState& g) {
    return g.fog.enabled && GridMatchesMap(g);
}

FogState FogAtTile(const GameState& g, int row, int col) {
    if (!FogActive(g)) return FogState::Visible;
    if (row < 0 || col < 0 || row >= g.fog.rows || col >= g.fog.cols) return FogState::Unexplored;
    return g.fog.cells[static_cast<size_t>(row) * static_cast<size_t>(g.fog.cols) + static_cast<size_t>(col)];
}

bool IsTileVisible(const GameState& g, int row, int col) {
    return FogAtTile(g, row, col) == FogState::Visible;
}

bool IsTileExplored(const GameState& g, int row, int col) {
    return FogAtTile(g, row, col) != FogState::Unexplored;
}

bool IsPointVisible(const GameState& g, float wx, float wy) {
    if (!FogActive(g)) return true;
    if (!std::isfinite(wx) || !std::isfinite(wy) || !(g.map.tileSize > 0.0f)) return false;
    return IsTileVisible(g, static_cast<int>(std::floor(wy / g.map.tileSize)), static_cast<int>(std::floor(wx / g.map.tileSize)));
}

bool IsUnitVisibleToPlayer(const GameState& g, const Unit& u) {
    if (u.team == Team::Player || !FogActive(g)) return true;
    return IsPointVisible(g, u.x, u.y);
}

bool IsBuildingVisibleToPlayer(const GameState& g, const Building& b) {
    if (b.team == Team::Player || !FogActive(g)) return true;
    return b.seenByPlayer;
}

bool IsFootprintExplored(const GameState& g, const Footprint& fp) {
    if (!FogActive(g)) return true;
    return AnyTile(g, fp, [](FogState s) { return s != FogState::Unexplored; });
}

bool IsFootprintVisible(const GameState& g, const Footprint& fp) {
    if (!FogActive(g)) return true;
    return AnyTile(g, fp, [](FogState s) { return s == FogState::Visible; });
}
