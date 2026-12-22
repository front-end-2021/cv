#pragma once
#include <SDL3/SDL.h>
#include "../Common.h"
#include "Entity.h"
#include "Footprint.h"
class ResourceNode : public Entity {
public:
    Footprint fp;
    ResourceKind kind = ResourceKind::Gold;
    int amount = 0;
    int maxAmount = 0;
    bool carcass = false;
    float decayPerSec = 0.0f;
    float decayAccum = 0.0f;
    ResourceNode(int row, int col, int initialAmount, float tileSize, ResourceKind resourceKind = ResourceKind::Gold);
    bool Depleted() const { return amount <= 0; }
    void Render(SDL_Renderer* r, float camX, float camY, bool debug, RenderLod lod = RenderLod::Full) const;
private:
    void RenderGoldMine(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
    void RenderStoneMine(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
    void RenderTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
    void RenderFruitTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
    void RenderCarcass(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
};
