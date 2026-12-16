#pragma once
#include <cstdint>
#include <vector>
#include "Common.h"
#include "entity/Footprint.h"
struct GameState;
class Unit;
class Building;
enum class FogState : std::uint8_t { Unexplored = 0, Explored = 1, Visible = 2 };
struct FogOfWar {
    bool enabled = false;
    int rows = 0;
    int cols = 0;
    std::vector<FogState> cells;
};
void ResetFog(GameState& g);
void SetFogEnabled(GameState& g, bool enabled);
void UpdateFog(GameState& g);
bool FogActive(const GameState& g);
FogState FogAtTile(const GameState& g, int row, int col);
bool IsTileVisible(const GameState& g, int row, int col);
bool IsTileExplored(const GameState& g, int row, int col);
bool IsPointVisible(const GameState& g, float wx, float wy);
bool IsUnitVisibleToPlayer(const GameState& g, const Unit& u);
bool IsBuildingVisibleToPlayer(const GameState& g, const Building& b);
bool IsFootprintExplored(const GameState& g, const Footprint& fp);
bool IsFootprintVisible(const GameState& g, const Footprint& fp);
