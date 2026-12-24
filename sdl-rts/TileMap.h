#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "Common.h"
#include "Tile.h"
#include "entity/Team.h"
struct SpawnPoint {
    Waypoint pos;
    std::string unitType;
};
struct MineSpawn {
    int row = 0;
    int col = 0;
    int amount = kDefaultMineAmount;
    ResourceKind kind = ResourceKind::Gold;
};
struct PlantSpawn {
    ResourceKind kind = ResourceKind::Wood;
    int row = 0;
    int col = 0;
    int amount = kDefaultTreeAmount;
};
struct BuildingSpawn {
    std::string type;
    int row = 0;
    int col = 0;
    Team team = Team::Player;
};
struct TileMap {
    int rows = 0;
    int cols = 0;
    float tileSize = 64.0f;
    std::vector<Tile> data;
    std::vector<SpawnPoint> spawns;
    std::vector<SpawnPoint> enemySpawns;
    std::vector<SpawnPoint> animalSpawns;
    std::vector<MineSpawn> mines;
    std::vector<PlantSpawn> plants;
    std::vector<BuildingSpawn> buildings;
    std::string enemyNation;
    int startGold = 0;
    int startFood = 0;
    int startWood = 0;
    int startStone = 0;
    std::vector<std::uint8_t> occupied;
    std::vector<std::uint8_t> sightBlockers;
    bool Empty() const { return rows <= 0 || cols <= 0; }
    float WorldW() const { return static_cast<float>(cols) * tileSize; }
    float WorldH() const { return static_cast<float>(rows) * tileSize; }
    bool IsTerrainWalkable(int row, int col) const;
    bool IsWater(int row, int col) const;
    bool IsOccupied(int row, int col) const;
    void SetOccupied(int row, int col, bool value);
    void SetFootprintOccupied(int row, int col, int w, int h, bool value);
    void ClearOccupancy() { occupied.clear(); sightBlockers.clear(); }
    bool BlocksSight(int row, int col) const;
    void SetFootprintBlocksSight(int row, int col, int w, int h, bool value);
    bool IsWalkableTile(int row, int col) const;
    bool IsNavigableTile(int row, int col) const { return IsWater(row, col) && !IsOccupied(row, col); }
    bool IsWalkableWorld(float worldX, float worldY) const;
    bool CanBoxStandAt(float worldX, float worldY, float boxSize) const;
};
bool LoadTileMap(const std::string& filePath, TileMap& out);
