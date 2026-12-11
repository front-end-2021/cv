#include "game/Render.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "game/Alerts.h"
#include "game/Construction.h"
#include "game/Fog.h"
#include "game/Hud.h"
#include "game/Orders.h"
#include "game/Selection.h"
#include "entity/Team.h"
namespace {
    void RenderTiles(SDL_Renderer* r, const GameState& g, float camX, float camY, int windowW, int windowH) {
        const int firstCol = std::max(0, static_cast<int>(camX / g.map.tileSize));
        const int firstRow = std::max(0, static_cast<int>(camY / g.map.tileSize));
        const int lastCol = std::min(g.map.cols - 1, static_cast<int>((camX + windowW) / g.map.tileSize));
        const int lastRow = std::min(g.map.rows - 1, static_cast<int>((camY + windowH) / g.map.tileSize));
        for (int row = firstRow; row <= lastRow; ++row) {
            for (int col = firstCol; col <= lastCol; ++col) {
                SDL_FRect tile = {
                    col * g.map.tileSize - camX,
                    row * g.map.tileSize - camY,
                    g.map.tileSize,
                    g.map.tileSize };
                switch (g.map.data[static_cast<size_t>(row) * static_cast<size_t>(g.map.cols) + static_cast<size_t>(col)]) {
                case Tile::Dirt: SDL_SetRenderDrawColor(r, 145, 105, 65, 255);
                    break;
                case Tile::Water: SDL_SetRenderDrawColor(r, 55, 115, 190, 255);
                    break;
                case Tile::Rock: SDL_SetRenderDrawColor(r, 136, 140, 141, 255);
                    break;
                case Tile::Desert: SDL_SetRenderDrawColor(r, 222, 198, 128, 255);
                    break;
                case Tile::Grass:
                default: SDL_SetRenderDrawColor(r, 75, 145, 75, 255);
                    break;
                }
                SDL_RenderFillRect(r, &tile);
                if (g.debugMode) {
                    SDL_SetRenderDrawColor(r, 55, 105, 55, 255);
                    SDL_RenderRect(r, &tile);
                }
            }
        }
    }
    void RenderPaths(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        if (!g.debugMode) return;
        for (const auto& p : g.units) {
            if (p.path.empty() || !p.IsAlive()) continue;
            float prevX = p.RenderX(g.renderAlpha) - camX;
            float prevY = p.RenderY(g.renderAlpha) - camY;
            SDL_SetRenderDrawColor(r, 100, 255, 120, 140);
            for (const auto& wp : p.path) {
                const float nextX = wp.x - camX;
                const float nextY = wp.y - camY;
                SDL_RenderLine(r, prevX, prevY, nextX, nextY);
                prevX = nextX;
                prevY = nextY;
            }
        }
    }
    void RenderMoveMarker(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        if (g.moveMarkerTimer <= 0.0f) return;
        const float gx = g.moveMarkerX - camX;
        const float gy = g.moveMarkerY - camY;
        const float fade = std::clamp(g.moveMarkerTimer / kMoveMarkerTime, 0.0f, 1.0f);
        SDL_SetRenderDrawColor(r, 100, 255, 120, static_cast<Uint8>(230.0f * fade));
        SDL_RenderLine(r, gx - 5.0f, gy, gx + 5.0f, gy);
        SDL_RenderLine(r, gx, gy - 5.0f, gx, gy + 5.0f);
    }
    void RenderAttackMoveMarkers(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        SDL_SetRenderDrawColor(r, 255, 90, 70, 230);
        for (const auto& u : g.units) {
            if (!u.selected || u.team != Team::Player || !u.IsAlive() || !u.IsAttackMoving()) continue;
            const float gx = u.attackMoveGoal.x - camX;
            const float gy = u.attackMoveGoal.y - camY;
            SDL_RenderLine(r, gx - 5.0f, gy - 5.0f, gx + 5.0f, gy + 5.0f);
            SDL_RenderLine(r, gx - 5.0f, gy + 5.0f, gx + 5.0f, gy - 5.0f);
        }
    }
    void RenderAttackMoveCursor(SDL_Renderer* r) {
        float mx = 0.0f, my = 0.0f;
        SDL_GetMouseState(&mx, &my);
        SDL_SetRenderDrawColor(r, 255, 90, 70, 255);
        SDL_RenderLine(r, mx - 12.0f, my, mx + 12.0f, my);
        SDL_RenderLine(r, mx, my - 12.0f, mx, my + 12.0f);
        const SDL_FRect box = { mx - 7.0f, my - 7.0f, 14.0f, 14.0f };
        SDL_RenderRect(r, &box);
    }
    void RenderUnits(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        const float alpha = g.renderAlpha;
        std::vector<const Unit*> drawOrder;
        drawOrder.reserve(g.units.size());
        for (const auto& p : g.units) { if (!p.IsGone() && IsUnitVisibleToPlayer(g, p)) drawOrder.push_back(&p); }
        std::sort(drawOrder.begin(), drawOrder.end(), [alpha](const Unit* a, const Unit* b) {
            return a->RenderY(alpha) < b->RenderY(alpha); });
        for (const Unit* p : drawOrder) {
            p->Render(r, camX, camY, alpha, g.debugMode, g.FindUnit(p->attackTargetId));
        }
    }
    void RenderInspectHealthBar(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        const Unit* u = InspectedUnit(g);
        if (!u) return;
        const float half = u->squareSize * 0.5f;
        const SDL_FRect rc = { u->RenderX(g.renderAlpha) - half - camX, u->RenderY(g.renderAlpha) - half - camY, u->squareSize, u->squareSize };
        u->RenderHealthBar(r, rc, true);
    }
    void RenderProjectiles(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        const float alpha = g.renderAlpha;
        for (const auto& p : g.projectiles) {
            const float px = p.RenderX(alpha);
            const float py = p.RenderY(alpha);
            if (!IsPointVisible(g, px, py)) continue;
            float dx = p.aimX - p.x, dy = p.aimY - p.y;
            const float d = std::hypot(dx, dy);
            if (d > 0.001f) { dx /= d; dy /= d; }
            else { dx = 1.0f; dy = 0.0f; }
            const float hx = px - camX, hy = py - camY;
            const float tx = hx - dx * 16.0f, ty = hy - dy * 16.0f;
            SDL_SetRenderDrawColor(r, 70, 45, 20, 255);
            SDL_RenderLine(r, tx, ty, hx, hy);
            SDL_RenderLine(r, tx - dy, ty + dx, hx - dy, hy + dx);
            SDL_SetRenderDrawColor(r, 235, 235, 235, 255);
            SDL_RenderLine(r, hx - dx * 4.0f, hy - dy * 4.0f, hx, hy);
        }
    }
    void RenderResources(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        for (const auto& n : g.resources) n.Render(r, camX, camY, g.debugMode);
    }
    void RenderBuildings(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        for (const auto& b : g.buildings) {
            if (IsBuildingVisibleToPlayer(g, b)) b.Render(r, camX, camY, g.debugMode);
        }
    }
    void RenderFog(SDL_Renderer* r, const GameState& g, float camX, float camY, int windowW, int windowH) {
        if (!FogActive(g)) return;
        const int firstCol = std::max(0, static_cast<int>(camX / g.map.tileSize));
        const int firstRow = std::max(0, static_cast<int>(camY / g.map.tileSize));
        const int lastCol = std::min(g.map.cols - 1, static_cast<int>((camX + windowW) / g.map.tileSize));
        const int lastRow = std::min(g.map.rows - 1, static_cast<int>((camY + windowH) / g.map.tileSize));
        for (int row = firstRow; row <= lastRow; ++row) {
            int col = firstCol;
            while (col <= lastCol) {
                const FogState state = FogAtTile(g, row, col);
                int end = col + 1;
                while (end <= lastCol && FogAtTile(g, row, end) == state) ++end;
                if (state != FogState::Visible) {
                    const SDL_FRect run = {
                        static_cast<float>(col) * g.map.tileSize - camX,
                        static_cast<float>(row) * g.map.tileSize - camY,
                        static_cast<float>(end - col) * g.map.tileSize,
                        g.map.tileSize };
                    SDL_SetRenderDrawColor(r, 0, 0, 0, state == FogState::Unexplored ? 255 : 115);
                    SDL_RenderFillRect(r, &run);
                }
                col = end;
            }
        }
    }
    void RenderAlertMarkers(SDL_Renderer* r, const GameState& g, float camX, float camY, int windowW, int windowH) {
        const float viewW = static_cast<float>(windowW);
        const float top = g.camera.topInset;
        const float viewH = std::max(0.0f, static_cast<float>(windowH) - g.camera.bottomInset - top);
        for (const auto& a : g.alerts) {
            AlertMarker m = ComputeAlertMarker(a, camX, camY + top, viewW, viewH, kAlertEdgeMargin);
            m.y += top;
            const float fade = AlertFade(a);
            const float phase = AlertPhase(a);
            if (m.onScreen) {
                for (int ring = 0; ring < 2; ++ring) {
                    const float ph = std::fmod(phase + 0.5f * static_cast<float>(ring), 1.0f);
                    const float half = 24.0f + 56.0f * ph;
                    const SDL_FRect box = { m.x - half, m.y - half, half * 2.0f, half * 2.0f };
                    const SDL_FRect inner = { box.x + 1.0f, box.y + 1.0f, box.w - 2.0f, box.h - 2.0f };
                    SDL_SetRenderDrawColor(r, 255, 70, 55, static_cast<Uint8>(255.0f * fade * std::sqrt(1.0f - ph)));
                    SDL_RenderRect(r, &box);
                    SDL_RenderRect(r, &inner);
                }
            }
            else if (m.dirX != 0.0f || m.dirY != 0.0f) {
                const float nx = -m.dirY;
                const float ny = m.dirX;
                const float tipX = m.x + m.dirX * 12.0f, tipY = m.y + m.dirY * 12.0f;
                const float baseX = m.x - m.dirX * 8.0f, baseY = m.y - m.dirY * 8.0f;
                const float alpha = 255.0f * (0.5f + 0.5f * fade) * (1.0f - 0.35f * phase);
                SDL_SetRenderDrawColor(r, 255, 70, 55, static_cast<Uint8>(alpha));
                for (int i = -6; i <= 6; ++i) {
                    const float s = static_cast<float>(i) * 1.5f;
                    SDL_RenderLine(r, tipX, tipY, baseX + nx * s, baseY + ny * s);
                }
            }
        }
    }
    void RenderRallyPoints(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        for (const auto& b : g.buildings) {
            if (!b.selected || !b.hasRally) continue;
            const float fx = b.rally.x - camX;
            const float fy = b.rally.y - camY;
            SDL_SetRenderDrawColor(r, 90, 200, 255, 150);
            SDL_RenderLine(r, b.x - camX, b.y - camY, fx, fy);
            SDL_FRect flag = { fx - 1.0f, fy - 16.0f, 12.0f, 8.0f };
            SDL_RenderLine(r, fx, fy, fx, fy - 16.0f);
            SDL_SetRenderDrawColor(r, 90, 200, 255, 255);
            SDL_RenderFillRect(r, &flag);
        }
    }
    void RenderPlacementGhost(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        const PlacementMode& p = g.placement;
        if (!p.active || p.buildingType < 0 || p.buildingType >= g.buildingTypes.Count()) return;
        const BuildingType& type = g.buildingTypes.Get(p.buildingType);
        const float ts = g.map.tileSize;
        for (int row = p.row; row < p.row + type.height; ++row) {
            for (int col = p.col; col < p.col + type.width; ++col) {
                const SDL_FRect cell = { static_cast<float>(col) * ts - camX, static_cast<float>(row) * ts - camY, ts, ts };
                if (IsTileBuildable(g, row, col) && IsTileExplored(g, row, col)) SDL_SetRenderDrawColor(r, 60, 220, 90, 120);
                else                              SDL_SetRenderDrawColor(r, 235, 60, 60, 150);
                SDL_RenderFillRect(r, &cell);
            }
        }
        const SDL_FRect box = { static_cast<float>(p.col) * ts - camX, static_cast<float>(p.row) * ts - camY,
                                static_cast<float>(type.width) * ts, static_cast<float>(type.height) * ts };
        const bool ok = (p.status == PlaceResult::Ok);
        SDL_SetRenderDrawColor(r, ok ? 120 : 255, ok ? 255 : 90, ok ? 140 : 90, 255);
        SDL_RenderRect(r, &box);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderDebugText(r, box.x + (box.w - static_cast<float>(type.DisplayName().size()) * 8.0f) * 0.5f, box.y + box.h * 0.5f - 4.0f, type.DisplayName().c_str());
        if (!ok) {
            const std::string why = DescribePlacement(g, p.buildingType, Team::Player, p.status);
            SDL_SetRenderDrawColor(r, 255, 120, 120, 255);
            SDL_RenderDebugText(r, box.x, box.y + box.h + 6.0f, why.c_str());
        }
    }
    void RenderSelectionBox(SDL_Renderer* r, const GameState& g, float camX, float camY) {
        if (!g.selection.active) return;
        SDL_FRect selectScreenRect = GetNormalizedRect(
            g.selection.startX - camX, g.selection.startY - camY,
            g.selection.endX - camX, g.selection.endY - camY);
        SDL_SetRenderDrawColor(r, 50, 220, 80, 50);
        SDL_RenderFillRect(r, &selectScreenRect);
        SDL_SetRenderDrawColor(r, 50, 255, 80, 220);
        SDL_RenderRect(r, &selectScreenRect);
    }
    void RenderHud(SDL_Renderer* r, const GameState& g, int windowW, int windowH) {
        if (!g.statsOpen && !g.settingsOpen) {
            const std::string hud =
                "Player " + std::to_string(g.CountUnits(Team::Player, true)) + "/" + std::to_string(g.StartCount(Team::Player)) +
                "   Enemy " + std::to_string(g.CountUnits(Team::Enemy, true)) + "/" + std::to_string(g.StartCount(Team::Enemy));
            SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
            SDL_RenderDebugText(r, static_cast<float>(windowW) - static_cast<float>(hud.size()) * 8.0f - 12.0f, kHudHeaderHeight + 10.0f, hud.c_str());
        }
        if (g.result == MatchResult::Playing) return;
        const bool won = (g.result == MatchResult::Victory);
        const std::string title = won ? "VICTORY!" : "DEFEAT";
        const std::string hint = "R: play again    Esc: map menu";
        const float cx = static_cast<float>(windowW) * 0.5f;
        const float cy = static_cast<float>(windowH) * 0.5f;
        SDL_FRect banner = { cx - 190.0f, cy - 45.0f, 380.0f, 90.0f };
        SDL_SetRenderDrawColor(r, 0, 0, 0, 170);
        SDL_RenderFillRect(r, &banner);
        SDL_SetRenderDrawColor(r, won ? 90 : 235, won ? 235 : 90, 90, 255);
        SDL_RenderRect(r, &banner);
        SDL_RenderDebugText(r, cx - static_cast<float>(title.size()) * 4.0f, cy - 20.0f, title.c_str());
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderDebugText(r, cx - static_cast<float>(hint.size()) * 4.0f, cy + 12.0f, hint.c_str());
    }
    void RenderDebugOverlay(SDL_Renderer* r, const GameState& g) {
        float mouseX = 0.0f, mouseY = 0.0f;
        SDL_GetMouseState(&mouseX, &mouseY);
        const float worldMouseX = mouseX + g.camera.x;
        const float worldMouseY = mouseY + g.camera.y;
        const int tileCol = static_cast<int>(std::floor(worldMouseX / g.map.tileSize));
        const int tileRow = static_cast<int>(std::floor(worldMouseY / g.map.tileSize));
        std::string debugText = "FPS: " + std::to_string(static_cast<int>(std::lround(g.fps)));
        debugText += " | Tile: (" + std::to_string(tileCol) + ", " + std::to_string(tileRow) + ")";
        if (tileCol >= 0 && tileCol < g.map.cols && tileRow >= 0 && tileRow < g.map.rows) {
            debugText += " | World: (" +
                std::to_string(static_cast<int>(worldMouseX)) + ", " +
                std::to_string(static_cast<int>(worldMouseY)) + ")";
        }
        else {
            debugText += " | Outside map";
        }
        debugText += " | Tick: " + std::to_string(g.tickCount);
        debugText += " | PathQ: " + std::to_string(g.pathQueue.size());
        debugText += g.fog.enabled ? " | Fog: on (F)" : " | Fog: off (F)";
        SDL_SetRenderDrawColor(r, 255, 255, 0, 255);
        SDL_RenderDebugText(r, 10.0f, kHudHeaderHeight + 32.0f, debugText.c_str());
    }
}
void RenderGame(SDL_Renderer* r, const GameState& g, int windowW, int windowH) {
    SDL_SetRenderDrawColor(r, 20, 25, 20, 255);
    SDL_RenderClear(r);
    const float camX = std::floor(g.camera.x);
    const float camY = std::floor(g.camera.y);
    RenderTiles(r, g, camX, camY, windowW, windowH);
    RenderResources(r, g, camX, camY);
    RenderBuildings(r, g, camX, camY);
    RenderPaths(r, g, camX, camY);
    RenderUnits(r, g, camX, camY);
    RenderInspectHealthBar(r, g, camX, camY);
    RenderProjectiles(r, g, camX, camY);
    RenderFog(r, g, camX, camY, windowW, windowH);
    RenderMoveMarker(r, g, camX, camY);
    RenderRallyPoints(r, g, camX, camY);
    RenderAttackMoveMarkers(r, g, camX, camY);
    RenderAlertMarkers(r, g, camX, camY, windowW, windowH);
    RenderPlacementGhost(r, g, camX, camY);
    RenderSelectionBox(r, g, camX, camY);
    if (g.attackMoveArmed) RenderAttackMoveCursor(r);
    RenderHud(r, g, windowW, windowH);
    DrawHud(r, g, windowW, windowH);
    if (g.debugMode) RenderDebugOverlay(r, g);
    SDL_RenderPresent(r);
}
