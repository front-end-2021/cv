#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <string>
#include <vector>
#include "BuildingType.h"
#include "Entity.h"
#include "Footprint.h"
struct QueuedUnit {
    int   unitType = -1;
    float timeLeft = 0.0f;
    float totalTime = 0.0f;
    float Ratio() const { return totalTime > 0.0f ? 1.0f - (timeLeft > 0.0f ? timeLeft / totalTime : 0.0f) : 1.0f; }
};
class Building : public Entity {
public:
    int typeId = -1;
    std::string label;
    Footprint fp;
    float buildTime = 0.0f;
    bool complete = true;
    float progress = 1.0f;
    bool seenByPlayer = false;
    bool dropoff = false;
    unsigned accepts = 0;
    int WoodCost = 0;
    bool Accepts(unsigned cargo) const { return (accepts & cargo) != 0; }
    bool producesUnits = false;
    int supplyProvided = 0;
    std::vector<QueuedUnit> queue;
    bool hasRally = false;
    Waypoint rally{ 0.0f, 0.0f };
    EntityId rallyResourceId = kNoEntity;
    // Đang lên đời ở công trình này (nhà chính): hàng huấn luyện bị khoá cho tới khi xong hoặc huỷ.
    bool agingUp = false;
    int ageTarget = 0;
    float ageTimeLeft = 0.0f;
    float ageTotalTime = 0.0f;
    int agePaidFood = 0, agePaidGold = 0, agePaidWood = 0;
    float AgeRatio() const { return ageTotalTime > 0.0f ? std::clamp(1.0f - ageTimeLeft / ageTotalTime, 0.0f, 1.0f) : 1.0f; }
    Building(const BuildingType& type, int typeIndex, int row, int col, float tileSize, Team team, bool complete);
    bool AdvanceConstruction(float fraction);
    void Render(SDL_Renderer* r, float camX, float camY, bool debug) const;
};
