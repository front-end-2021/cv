#pragma once
#include <SDL3/SDL.h>
#include <vector>
#include "game/GameState.h"
constexpr float kMinimapMinSide = 48.0f;
struct MinimapView {
    bool visible = false;
    SDL_FRect rect{ 0.0f, 0.0f, 0.0f, 0.0f };
    float scaleX = 0.0f;
    float scaleY = 0.0f;
};
MinimapView MakeMinimapView(const TileMap& map, float boxX, float boxY, float boxW, float boxH);
bool MinimapContains(const MinimapView& v, float x, float y);
Waypoint MinimapToWorld(const MinimapView& v, float x, float y);
SDL_FPoint WorldToMinimap(const MinimapView& v, float wx, float wy);
SDL_FRect WorldRectToMinimap(const MinimapView& v, float wx, float wy, float ww, float wh);
SDL_FRect MinimapCameraRect(const GameState& g, const MinimapView& v, int windowW, int windowH);
void CenterCameraOn(GameState& g, float wx, float wy, int windowW, int windowH);
bool MinimapLeftPress(GameState& g, const MinimapView& v, int windowW, int windowH, float x, float y);
void UpdateMinimapDrag(GameState& g, const MinimapView& v, int windowW, int windowH, float mouseX, float mouseY);
void EndMinimapDrag(GameState& g);
bool MinimapRightClick(GameState& g, const MinimapView& v, float x, float y);
struct MinimapCell {
    SDL_FRect rect;
    Tile tile;
};
struct MinimapFogCell {
    SDL_FRect rect;
    FogState state;
};
std::vector<MinimapCell> BuildMinimapTerrain(const TileMap& map, const MinimapView& v);
std::vector<MinimapFogCell> BuildMinimapFog(const GameState& g, const MinimapView& v);
void DrawMinimap(SDL_Renderer* r, const GameState& g, const MinimapView& v, int windowW, int windowH);
