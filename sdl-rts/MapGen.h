#pragma once
#include <cstdint>
#include "TileMap.h"
constexpr int kMinMapGenSide = 16;
constexpr int kMaxMapGenSide = 256;
struct MapGenParams {
    std::uint32_t seed = 1;
    int rows = 32;
    int cols = 48;
    float water = 0.14f;
    float rock = 0.05f;
    float desert = 0.18f;
    float dirt = 0.08f;
    float forest = 0.07f;
    int mines = 5;
    int fruitTrees = 8;
    int quarries = 3;
    int startGold = 300;
    int startFood = 200;
    int startWood = 200;
    int startStone = 0;
    bool river = false;
    bool enemyBase = false;
};
enum class MapSize { Small, Medium, Large, Huge, Gigantic, Count };
enum class MapTheme { Forest, Desert, Lakes, Count };
constexpr int kMapSizeCount = static_cast<int>(MapSize::Count);
constexpr int kMapThemeCount = static_cast<int>(MapTheme::Count);
const char* MapSizeName(MapSize size);
const char* MapThemeName(MapTheme theme);
MapGenParams MakeMapGenParams(MapSize size, MapTheme theme, std::uint32_t seed);
struct MapGenStats {
    int regionsBeforeFix = 0;
    int islandsFilled = 0;
    int bridgesCarved = 0;
    int bridgeTiles = 0;
    int mines = 0;
    int quarries = 0;
    int woodTrees = 0;
    int fruitTrees = 0;
};
bool GenerateRandomMap(const MapGenParams& params, TileMap& out, MapGenStats* stats = nullptr);
int CountWalkableRegions(const TileMap& map);
inline bool IsFullyConnected(const TileMap& map) { return CountWalkableRegions(map) <= 1; }
