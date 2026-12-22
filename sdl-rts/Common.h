#pragma once
#include <cstdint>
struct Waypoint { float x; float y; };
using EntityId = std::uint32_t;
constexpr EntityId kNoEntity = 0;
constexpr float kSquareSize = 40.0f;
constexpr float kHitBoxSize = 24.0f;
constexpr float kBoxHalfRatio = 0.45f;
constexpr int kMineTiles = 2;
constexpr int kDefaultMineAmount = 1500;
constexpr int kQuarryTiles = 2;
constexpr int kDefaultQuarryAmount = 1500;
enum class ResourceKind : std::uint8_t {
    Gold, Wood, Food, Stone, Count
};
constexpr int kResourceKindCount = static_cast<int>(ResourceKind::Count);
constexpr unsigned kCargoGold = 1u, kCargoWood = 2u, kCargoFruit = 4u, kCargoStone = 8u, kCargoMeat = 16u;
constexpr unsigned kCargoAll = kCargoGold | kCargoWood | kCargoFruit | kCargoStone | kCargoMeat;
constexpr unsigned CargoBit(ResourceKind kind, bool meat) {
    switch (kind) {
    case ResourceKind::Wood:  return kCargoWood;
    case ResourceKind::Food:  return meat ? kCargoMeat : kCargoFruit;
    case ResourceKind::Stone: return kCargoStone;
    case ResourceKind::Gold:
    default:                  return kCargoGold;
    }
}
constexpr bool ResourceBlocksSight(ResourceKind kind) { return kind == ResourceKind::Wood || kind == ResourceKind::Food; }
constexpr int kTreeTiles = 1;
constexpr int kDefaultTreeAmount = 100;
constexpr int kDefaultFruitAmount = 60;
constexpr int ResourceTiles(ResourceKind kind) {
    return kind == ResourceKind::Gold ? kMineTiles : (kind == ResourceKind::Stone ? kQuarryTiles : kTreeTiles);
}
constexpr int DefaultResourceAmount(ResourceKind kind) {
    switch (kind) {
    case ResourceKind::Wood:  return kDefaultTreeAmount;
    case ResourceKind::Food:  return kDefaultFruitAmount;
    case ResourceKind::Stone: return kDefaultQuarryAmount;
    case ResourceKind::Gold:
    default:                  return kDefaultMineAmount;
    }
}
constexpr const char* ResourceName(ResourceKind kind) {
    switch (kind) {
    case ResourceKind::Wood:  return "Wood";
    case ResourceKind::Food:  return "Food";
    case ResourceKind::Stone: return "Stone";
    case ResourceKind::Gold:
    default:                  return "Gold";
    }
}
constexpr int   kTickRate = 30;
constexpr float kTickDt = 1.0f / static_cast<float>(kTickRate);
constexpr int   kMaxTicksPerFrame = 5;
constexpr float kMaxFrameDt = 0.25f;
constexpr float kPathClearance = kSquareSize * 1.1f;
constexpr int kMaxPathRequestsPerTick = 16;
constexpr int kPathNodeBudgetPerTick = 3000;
constexpr int kGroupSearchMinUnits = 10;
// Mức chi tiết khi vẽ (LOD) theo độ zoom của camera.
// Full: vẽ đủ. Simple: bỏ bóng đổ, chữ, chi tiết vũ khí. Minimal: chỉ còn khối màu.
enum class RenderLod : std::uint8_t { Full, Simple, Minimal };
constexpr float kLodSimpleZoom = 0.8f;   // zoom nhỏ hơn mức này thì vẽ Simple
constexpr float kLodMinimalZoom = 0.5f;  // zoom nhỏ hơn mức này thì vẽ Minimal
constexpr RenderLod LodForZoom(float zoom) {
    return zoom < kLodMinimalZoom ? RenderLod::Minimal : (zoom < kLodSimpleZoom ? RenderLod::Simple : RenderLod::Full);
}
