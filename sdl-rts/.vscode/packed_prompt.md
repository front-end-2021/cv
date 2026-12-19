// [Context Packed: 2 types, 7 functions | ~1160 tokens]
### 1. RELATED TYPES (STRUCTS / CLASSES / ENUMS)
```cpp
// File: TileMap.h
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
    bool IsOccupied(int row, int col) const;
    void SetOccupied(int row, int col, bool value);
    void SetFootprintOccupied(int row, int col, int w, int h, bool value);
    void ClearOccupancy() { occupied.clear(); sightBlockers.clear(); }
    bool BlocksSight(int row, int col) const;
    void SetFootprintBlocksSight(int row, int col, int w, int h, bool value);
    bool IsWalkableTile(int row, int col) const;
    bool IsWalkableWorld(float worldX, float worldY) const;
    bool CanBoxStandAt(float worldX, float worldY, float boxSize) const;
};
// File: Common.h
struct Waypoint { float x; float y; };
```
### 2. CALLED FUNCTIONS (SIGNATURES & HELPERS)
```cpp
// File: TileMap.h
bool Empty() const { return rows <= 0 || cols <= 0; }
// File: FlowField.cpp
bool FlowField::ExtractPath(int row, int col, std::vector<Waypoint>& out) const {
    out.clear();
    if (!Reaches(row, col)) return false;
    int idx = row * cols_ + col;
    while (idx != goalIdx_) {
        idx = next_[static_cast<std::size_t>(idx)];
        if (idx < 0) { out.clear(); return false; }
        out.push_back({ (static_cast<float>(idx % cols_) + 0.5f) * tileSize_,
                        (static_cast<float>(idx / cols_) + 0.5f) * tileSize_ });
    }
    return true;
}
// File: Pathfinder.cpp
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
// File: Pathfinder.cpp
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
// File: MapGen.cpp
std::int64_t Smooth(std::int64_t t) { return ((t * t / kOne) * (3 * kOne - 2 * t)) / kOne; }
// File: Path.h
void clear() { pts_.clear(); head_ = 0; }
// File: Path.h
std::size_t size() const { return empty() ? 0 : pts_.size() - head_; }
```
### 3. TARGET FUNCTION TO MODIFY / COMPLETE (File: FlowField.cpp)
```cpp
bool FlowField::BuildPath(const TileMap& map, float startX, float startY, Waypoint slot, std::vector<Waypoint>& out) const {
    out.clear();
    if (map.Empty() || !Pathfinder::NormalizeGoal(map, slot.x, slot.y)) return false;
    const int startRow = std::clamp(static_cast<int>(std::floor(startY / tileSize_)), 0, rows_ - 1);
    const int startCol = std::clamp(static_cast<int>(std::floor(startX / tileSize_)), 0, cols_ - 1);
    std::vector<Waypoint> trail;
    if (!ExtractPath(startRow, startCol, trail)) return false;
    if (Pathfinder::HasLineOfSight(map, startX, startY, slot.x, slot.y)) {
        out.push_back(slot);
        return true;
    }
    for (std::size_t k = 0; k < trail.size(); ++k) {
        if (!Pathfinder::HasLineOfSight(map, trail[k].x, trail[k].y, slot.x, slot.y)) continue;
        trail.resize(k + 1);
        trail.push_back(slot);
        Pathfinder::Smooth(map, startX, startY, trail);
        out = std::move(trail);
        return true;
    }
    return false;
}
```