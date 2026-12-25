#include "game/Minimap.h"
#include "entity/TeamColors.h"
#include <algorithm>
#include <cmath>
#include "Color.h"
#include "game/Alerts.h"
#include "game/Commands.h"
#include "game/Fog.h"
#include "game/Orders.h"
namespace {
    using namespace colors::minimap;
    constexpr float kDotSize = 3.0f;
    void Fill(SDL_Renderer* r, const SDL_FRect& rc, Color c) {
        if (rc.w <= 0.0f || rc.h <= 0.0f) return;
        SetDrawColor(r, c);
        SDL_RenderFillRect(r, &rc);
    }
    void Frame(SDL_Renderer* r, const SDL_FRect& rc, Color c) {
        if (rc.w <= 0.0f || rc.h <= 0.0f) return;
        SetDrawColor(r, c);
        SDL_RenderRect(r, &rc);
    }
    Color TileColor(Tile t) {
        switch (t) {
        case Tile::Dirt:  return colors::kTileDirt;
        case Tile::Water: return colors::kTileWater;
        case Tile::Rock:  return colors::kTileRock;
        case Tile::Desert: return colors::kTileDesert;
        case Tile::Grass:
        default:          return colors::kTileGrass;
        }
    }
    SDL_FRect AtLeast(SDL_FRect rc, float minSide, const SDL_FRect& bounds) {
        const float cx = rc.x + rc.w * 0.5f;
        const float cy = rc.y + rc.h * 0.5f;
        rc.w = std::max(rc.w, minSide);
        rc.h = std::max(rc.h, minSide);
        rc.x = cx - rc.w * 0.5f;
        rc.y = cy - rc.h * 0.5f;
        rc.x = std::clamp(rc.x, bounds.x, std::max(bounds.x, bounds.x + bounds.w - rc.w));
        rc.y = std::clamp(rc.y, bounds.y, std::max(bounds.y, bounds.y + bounds.h - rc.h));
        return rc;
    }
    SDL_FRect DotAt(const MinimapView& v, float wx, float wy) {
        const SDL_FPoint p = WorldToMinimap(v, wx, wy);
        SDL_FRect d = { std::floor(p.x - kDotSize * 0.5f + 0.5f), std::floor(p.y - kDotSize * 0.5f + 0.5f), kDotSize, kDotSize };
        d.x = std::clamp(d.x, v.rect.x, std::max(v.rect.x, v.rect.x + v.rect.w - kDotSize));
        d.y = std::clamp(d.y, v.rect.y, std::max(v.rect.y, v.rect.y + v.rect.h - kDotSize));
        return d;
    }
    void DrawUnits(SDL_Renderer* r, const GameState& g, const MinimapView& v, Team team, bool selectedPass) {
        for (const auto& u : g.units) {
            if (u.team != team || !u.IsAlive()) continue;
            if (team == Team::Player && u.selected != selectedPass) continue;
            if (!IsUnitVisibleToPlayer(g, u)) continue;
            Fill(r, DotAt(v, u.x, u.y), IsAllyTeam(team) ? TeamUnitColor(team) : IsEnemyTeam(team) ? kEnemyUnit : team == Team::Neutral ? kAnimalUnit : (selectedPass ? kSelectedUnit : kPlayerUnit));
        }
    }
    template <typename Get, typename Emit>
    void ForEachMinimapRun(size_t rows, size_t cols, const MinimapView& v, Get get, Emit emit) {
        const float cellW = v.rect.w / static_cast<float>(cols);
        const float cellH = v.rect.h / static_cast<float>(rows);
        const size_t strideX = static_cast<size_t>(std::max(1.0f, std::ceil(1.0f / cellW)));
        const size_t strideY = static_cast<size_t>(std::max(1.0f, std::ceil(1.0f / cellH)));
        const float left = v.rect.x, top = v.rect.y;
        const float right = v.rect.x + v.rect.w, bottom = v.rect.y + v.rect.h;
        auto edgeX = [&](size_t col) { return col == 0 ? left : (col >= cols ? right : std::round(left + static_cast<float>(col) * cellW)); };
        auto edgeY = [&](size_t row) { return row == 0 ? top : (row >= rows ? bottom : std::round(top + static_cast<float>(row) * cellH)); };
        for (size_t row = 0; row < rows; row += strideY) {
            const float y0 = edgeY(row);
            const float y1 = edgeY(std::min(rows, row + strideY));
            size_t col = 0;
            while (col < cols) {
                const auto value = get(row, col);
                size_t end = col + strideX;
                while (end < cols && get(row, end) == value) end += strideX;
                end = std::min(end, cols);
                const float x0 = edgeX(col);
                const float x1 = edgeX(end);
                if (x1 > x0 && y1 > y0) emit(SDL_FRect{ x0, y0, x1 - x0, y1 - y0 }, value);
                col = end;
            }
        }
    }
    void DrawAlertPings(SDL_Renderer* r, const GameState& g, const MinimapView& v) {
        for (const auto& a : g.alerts) {
            const SDL_FPoint p = WorldToMinimap(v, a.x, a.y);
            const float fade = AlertFade(a);
            const float phase = AlertPhase(a);
            for (int ring = 0; ring < 2; ++ring) {
                const float ph = std::fmod(phase + 0.5f * static_cast<float>(ring), 1.0f);
                const float side = 6.0f + 18.0f * ph;
                const SDL_FRect box = { p.x - side * 0.5f, p.y - side * 0.5f, side, side };
                Frame(r, AtLeast(box, side, v.rect), kAlert.ScaleAlpha(fade * std::sqrt(1.0f - ph)));
            }
            const bool flash = phase < 0.5f;
            Fill(r, DotAt(v, a.x, a.y), flash ? kAlert : kAlertBlink);
        }
    }
}
MinimapView MakeMinimapView(const TileMap& map, float boxX, float boxY, float boxW, float boxH) {
    MinimapView v;
    if (map.Empty() || boxW < kMinimapMinSide || boxH < kMinimapMinSide) return v;
    const float worldW = map.WorldW();
    const float worldH = map.WorldH();
    if (worldW <= 0.0f || worldH <= 0.0f) return v;
    const float fit = std::min(boxW / worldW, boxH / worldH);
    const float w = std::floor(worldW * fit);
    const float h = std::floor(worldH * fit);
    if (w < 8.0f || h < 8.0f) return v;
    v.rect = { std::floor(boxX), std::floor(boxY + (boxH - h) * 0.5f), w, h };
    v.scaleX = w / worldW;
    v.scaleY = h / worldH;
    v.visible = true;
    return v;
}
bool MinimapContains(const MinimapView& v, float x, float y) {
    return v.visible && x >= v.rect.x && x < v.rect.x + v.rect.w && y >= v.rect.y && y < v.rect.y + v.rect.h;
}
Waypoint MinimapToWorld(const MinimapView& v, float x, float y) {
    if (!v.visible || v.scaleX <= 0.0f || v.scaleY <= 0.0f) return { 0.0f, 0.0f };
    const float lx = std::clamp(x - v.rect.x, 0.0f, v.rect.w);
    const float ly = std::clamp(y - v.rect.y, 0.0f, v.rect.h);
    return { lx / v.scaleX, ly / v.scaleY };
}
SDL_FPoint WorldToMinimap(const MinimapView& v, float wx, float wy) {
    return { v.rect.x + wx * v.scaleX, v.rect.y + wy * v.scaleY };
}
SDL_FRect WorldRectToMinimap(const MinimapView& v, float wx, float wy, float ww, float wh) {
    const float left = v.rect.x, top = v.rect.y;
    const float right = v.rect.x + v.rect.w, bottom = v.rect.y + v.rect.h;
    const float x0 = std::clamp(v.rect.x + wx * v.scaleX, left, right);
    const float y0 = std::clamp(v.rect.y + wy * v.scaleY, top, bottom);
    const float x1 = std::clamp(v.rect.x + (wx + ww) * v.scaleX, left, right);
    const float y1 = std::clamp(v.rect.y + (wy + wh) * v.scaleY, top, bottom);
    if (x1 <= x0 || y1 <= y0) return { x0, y0, 0.0f, 0.0f };
    return { x0, y0, x1 - x0, y1 - y0 };
}
SDL_FRect MinimapCameraRect(const GameState& g, const MinimapView& v, int windowW, int windowH) {
    return WorldRectToMinimap(v, g.camera.x, g.camera.ToWorldY(g.camera.topInset), g.camera.ViewW(windowW), g.camera.ViewH(windowH));
}
void CenterCameraOn(GameState& g, float wx, float wy, int windowW, int windowH) {
    g.camera.CenterOn(wx, wy, windowW, windowH, g.map.WorldW(), g.map.WorldH());
}
bool MinimapLeftPress(GameState& g, const MinimapView& v, int windowW, int windowH, float x, float y) {
    if (!MinimapContains(v, x, y)) return false;
    const Waypoint w = MinimapToWorld(v, x, y);
    if (g.attackMoveArmed) {
        ConfirmAttackMove(g, w.x, w.y);
        return true;
    }
    g.minimapDragging = true;
    CenterCameraOn(g, w.x, w.y, windowW, windowH);
    return true;
}
void UpdateMinimapDrag(GameState& g, const MinimapView& v, int windowW, int windowH, float mouseX, float mouseY) {
    if (!g.minimapDragging) return;
    if (!v.visible) {
        g.minimapDragging = false;
        return;
    }
    const Waypoint w = MinimapToWorld(v, mouseX, mouseY);
    CenterCameraOn(g, w.x, w.y, windowW, windowH);
}
void EndMinimapDrag(GameState& g) {
    g.minimapDragging = false;
}
bool MinimapRightClick(GameState& g, const MinimapView& v, float x, float y) {
    if (!MinimapContains(v, x, y)) return false;
    const Waypoint w = MinimapToWorld(v, x, y);
    IssueSmartOrder(g, w.x, w.y);
    return true;
}
std::vector<MinimapCell> BuildMinimapTerrain(const TileMap& map, const MinimapView& v) {
    std::vector<MinimapCell> cells;
    const size_t rows = static_cast<size_t>(std::max(map.rows, 0));
    const size_t cols = static_cast<size_t>(std::max(map.cols, 0));
    if (!v.visible || rows == 0 || cols == 0 || map.data.size() < rows * cols) return cells;
    ForEachMinimapRun(rows, cols, v,
        [&](size_t row, size_t col) { return map.data[row * cols + col]; },
        [&](const SDL_FRect& rect, Tile tile) { cells.push_back({ rect, tile }); });
    return cells;
}
std::vector<MinimapFogCell> BuildMinimapFog(const GameState& g, const MinimapView& v) {
    std::vector<MinimapFogCell> cells;
    const size_t rows = static_cast<size_t>(std::max(g.map.rows, 0));
    const size_t cols = static_cast<size_t>(std::max(g.map.cols, 0));
    if (!v.visible || !FogActive(g) || rows == 0 || cols == 0) return cells;
    ForEachMinimapRun(rows, cols, v,
        [&](size_t row, size_t col) { return g.fog.cells[row * cols + col]; },
        [&](const SDL_FRect& rect, FogState state) {
            if (state != FogState::Visible) cells.push_back({ rect, state });
        });
    return cells;
}
void DrawMinimap(SDL_Renderer* r, const GameState& g, const MinimapView& v, int windowW, int windowH) {
    if (!v.visible) return;
    const SDL_FRect border = { v.rect.x - 2.0f, v.rect.y - 2.0f, v.rect.w + 4.0f, v.rect.h + 4.0f };
    Fill(r, border, kBorderBg);
    for (const auto& cell : BuildMinimapTerrain(g.map, v)) Fill(r, cell.rect, TileColor(cell.tile));
    for (const auto& cell : BuildMinimapFog(g, v)) Fill(r, cell.rect, cell.state == FogState::Unexplored ? kFogUnexplored : kFogExplored);
    for (const auto& n : g.resources) {
        if (!IsFootprintExplored(g, n.fp)) continue;
        const SDL_FRect rc = WorldRectToMinimap(v, n.fp.left, n.fp.top, n.fp.right - n.fp.left, n.fp.bottom - n.fp.top);
        const Color dot = n.kind == ResourceKind::Wood ? kTree
            : (n.kind == ResourceKind::Food ? kFruit : (n.kind == ResourceKind::Stone ? kQuarry : kMine));
        Fill(r, AtLeast(rc, kDotSize, v.rect), dot);
    }
    for (const auto& b : g.buildings) {
        if (!IsBuildingVisibleToPlayer(g, b)) continue;
        const SDL_FRect rc = AtLeast(WorldRectToMinimap(v, b.fp.left, b.fp.top, b.fp.right - b.fp.left, b.fp.bottom - b.fp.top), kDotSize, v.rect);
        if (IsEnemyTeam(b.team)) Fill(r, rc, kEnemyBuilding);
        else if (IsAllyTeam(b.team)) Fill(r, rc, TeamBuildingColor(b.team));
        else Fill(r, rc, b.complete ? kPlayerBuilding : kPlayerFoundation);
        if (b.selected && b.team == Team::Player) Frame(r, rc, kSelectedUnit);
        else if (rc.w >= 5.0f && rc.h >= 5.0f) Frame(r, rc, kBuildingOutline);
    }
    DrawUnits(r, g, v, Team::Neutral, false);
    for (int i = 0; i < kMaxEnemies; ++i) DrawUnits(r, g, v, EnemyTeam(i), false);
    for (int i = 0; i < kMaxAllies; ++i) DrawUnits(r, g, v, AllyTeam(i), false);
    DrawUnits(r, g, v, Team::Player, false);
    DrawUnits(r, g, v, Team::Player, true);
    DrawAlertPings(r, g, v);
    Frame(r, MinimapCameraRect(g, v, windowW, windowH), kCameraFrame);
    Frame(r, border, kBorderLine);
}
