#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <random>
#include <vector>
#include <string>
#include "camera/camera.h"
#include "entity/Building.h"
#include "entity/AgeType.h"
#include "entity/BuildingType.h"
#include "entity/ResourceNode.h"
#include "entity/Unit.h"
#include "entity/UnitType.h"
#include "game/AiPlayer.h"
#include "game/AiScript.h"
#include "game/Alerts.h"
#include "game/Fog.h"
#include "game/PathRequest.h"
#include "game/Projectile.h"
#include "TileMap.h"
enum class MatchResult { Playing, Victory, Defeat };
constexpr int kDefaultPlayerUnitCount = 6;
enum class PlaceResult {
    Ok,
    UnknownType,
    OutOfMap,
    BadTerrain,
    Occupied,
    EnemyInWay,
    NotEnoughGold,
    NoWorker,
    Unexplored,
    NotEnoughWood,
    MissingPrerequisite,
    NeedsAge,
    NotOnShore,
    NoLandAccess
};
struct PlacementMode {
    bool active = false;
    int buildingType = -1;
    int row = 0; int col = 0;
    PlaceResult status = PlaceResult::Ok;
};
constexpr int kControlGroupCount = 9;
struct SelectionBox {
    bool active = false;
    float startX = 0.0f; float startY = 0.0f;
    float endX = 0.0f; float endY = 0.0f;
    bool additive = false;
    std::vector<EntityId> baseUnits;
    std::vector<EntityId> baseBuildings;
};
inline constexpr float kDefaultScrollSpeed = 700.0f;
inline constexpr float kMinScrollSpeed = 100.0f;
inline constexpr float kMaxScrollSpeed = 2500.0f;
inline constexpr float kScrollSpeedStep = 100.0f;
struct GameState {
    TileMap map;
    UnitTypeTable unitTypes;
    BuildingTypeTable buildingTypes;
    AgeTable ages;
    Camera camera{ 0.0f, 0.0f };
    bool debugMode = false;
    SelectionBox selection;
    EntityId inspectedId = kNoEntity;
    bool minimapDragging = false;
    std::array<std::vector<EntityId>, kControlGroupCount> controlGroups;
    std::vector<Unit> units;
    EntityId nextEntityId = 1;
    std::vector<Building> buildings;
    std::vector<ResourceNode> resources;
    std::vector<Projectile> projectiles;
    int gold[static_cast<int>(Team::Count)] = { 0, 0 };
    int wood[static_cast<int>(Team::Count)] = { 0, 0 };
    int food[static_cast<int>(Team::Count)] = { 0, 0 };
    int stone[static_cast<int>(Team::Count)] = { 0, 0 };
    int age[static_cast<int>(Team::Count)] = { kFirstAge, kFirstAge, kFirstAge };
    bool economyActive = false;
    std::vector<AiScript> aiScripts;
    std::string aiNation;
    AiPlayer enemyAi;
    PlacementMode placement;
    bool attackMoveArmed = false;
    std::string notice;
    float noticeTimer = 0.0f;
    float moveMarkerX = 0.0f, moveMarkerY = 0.0f;
    float moveMarkerTimer = 0.0f;
    std::vector<AttackAlert> alerts;
    bool hasLastAlert = false;
    Waypoint lastAlertPos{ 0.0f, 0.0f };
    std::vector<EntityId> lastAlertVictims;
    bool lastAlertUntracked = false;
    std::string alertText;
    float alertTextTimer = 0.0f;
    FogOfWar fog;
    std::mt19937 rng{ 20261208u };
    float RandomFloat(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }
    std::deque<PathRequest> pathQueue;
    MatchResult result = MatchResult::Playing;
    int startCount[static_cast<int>(Team::Count)] = { 0, 0 };
    float tickAccumulator = 0.0f;
    float renderAlpha = 1.0f;
    std::uint64_t tickCount = 0;
    std::uint64_t matchEndTick = 0;
    bool statsOpen = false;
    bool settingsOpen = false;
    float scrollSpeed = kDefaultScrollSpeed;
    bool scrollSpeedDragging = false;
    float fps = 0.0f;
    float fpsTimer = 0.0f;
    int fpsFrames = 0;
    Unit* FindUnit(EntityId id);
    const Unit* FindUnit(EntityId id) const;
    // Muc tieu tan cong: unit hoac cong trinh.
    Entity* FindTarget(EntityId id);
    const Entity* FindTarget(EntityId id) const { return const_cast<GameState*>(this)->FindTarget(id); }
    Building* FindBuilding(EntityId id);
    const Building* FindBuilding(EntityId id) const;
    ResourceNode* FindResource(EntityId id);
    const ResourceNode* FindResource(EntityId id) const;
    Unit& AddUnit(float x, float y, Team team, int typeIndex);
    Building& AddBuilding(int typeIndex, int row, int col, Team team, bool complete);
    ResourceNode& AddResource(int row, int col, int amount, ResourceKind kind = ResourceKind::Gold);
    ResourceNode& AddCarcass(int row, int col, int amount, float decayPerSec);
    bool RemoveBuilding(EntityId id);
    bool RemoveResource(EntityId id);
    int CountUnits(Team team, bool aliveOnly) const;
    int StartCount(Team team) const { return startCount[static_cast<int>(team)]; }
    int& Age(Team team) { return age[static_cast<int>(team)]; }
    int Age(Team team) const { return age[static_cast<int>(team)]; }
    int& Gold(Team team) { return gold[static_cast<int>(team)]; }
    int Gold(Team team) const { return gold[static_cast<int>(team)]; }
    int& Wood(Team team) { return wood[static_cast<int>(team)]; }
    int Wood(Team team) const { return wood[static_cast<int>(team)]; }
    int& Food(Team team) { return food[static_cast<int>(team)]; }
    int Food(Team team) const { return food[static_cast<int>(team)]; }
    int& Stone(Team team) { return stone[static_cast<int>(team)]; }
    int Stone(Team team) const { return stone[static_cast<int>(team)]; }
    int& Stock(Team team, ResourceKind kind) {
        switch (kind) {
        case ResourceKind::Wood:  return Wood(team);
        case ResourceKind::Food:  return Food(team);
        case ResourceKind::Stone: return Stone(team);
        case ResourceKind::Gold:
        default:                  return Gold(team);
        }
    }
    int Stock(Team team, ResourceKind kind) const {
        switch (kind) {
        case ResourceKind::Wood:  return Wood(team);
        case ResourceKind::Food:  return Food(team);
        case ResourceKind::Stone: return Stone(team);
        case ResourceKind::Gold:
        default:                  return Gold(team);
        }
    }
    void Notify(const std::string& text) { notice = text; noticeTimer = 2.5f; }
};
