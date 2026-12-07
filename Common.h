#pragma once
#include <cstdint>
struct Waypoint {
    float x;
    float y;
};
using EntityId = std::uint32_t;
constexpr EntityId kNoEntity = 0;
constexpr float kSquareSize = 40.0f;
constexpr float kHitBoxSize = 24.0f;
constexpr int kMineTiles = 2;
constexpr int kDefaultMineAmount = 1500;
enum class ResourceKind : std::uint8_t {
    Gold,
    Wood,
    Food,
    Count
};
constexpr int kResourceKindCount = static_cast<int>(ResourceKind::Count);
constexpr bool ResourceBlocksSight(ResourceKind kind) { return kind == ResourceKind::Wood || kind == ResourceKind::Food; }
constexpr int kTreeTiles = 1;
constexpr int kDefaultTreeAmount = 100;
constexpr int kDefaultFruitAmount = 60;
constexpr int ResourceTiles(ResourceKind kind) { return kind == ResourceKind::Gold ? kMineTiles : kTreeTiles; }
constexpr int DefaultResourceAmount(ResourceKind kind) {
    return kind == ResourceKind::Wood ? kDefaultTreeAmount : (kind == ResourceKind::Food ? kDefaultFruitAmount : kDefaultMineAmount);
}
constexpr const char* ResourceName(ResourceKind kind) {
    return kind == ResourceKind::Wood ? "Wood" : (kind == ResourceKind::Food ? "Food" : "Gold");
}
constexpr int   kTickRate = 30;
constexpr float kTickDt = 1.0f / static_cast<float>(kTickRate);
constexpr int   kMaxTicksPerFrame = 5;
constexpr float kMaxFrameDt = 0.25f;
constexpr float kPathClearance = kSquareSize * 1.1f;
constexpr int kMaxPathRequestsPerTick = 16;
constexpr int kPathNodeBudgetPerTick = 3000;
constexpr int kGroupSearchMinUnits = 10;
