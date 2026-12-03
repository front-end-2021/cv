#pragma once
#include <SDL3/SDL.h>
#include "../Common.h"
#include "Entity.h"
#include "Footprint.h"

// Nguồn tài nguyên trên bản đồ: mỏ vàng (2x2 ô), cây lấy gỗ hoặc cây lấy quả (1x1 ô); loại nào xem `kind`.
// Chặn đường đi như công trình, nên thợ không đứng lên nó mà đứng cạnh để đào / chặt / hái. Cạn thì biến mất và trả ô lại cho bản đồ
// (game/World.cpp: RemoveDepletedResources), nên chặt hết một cây là mở được lối đi.
// Không thuộc phe nào (trường `team` của Entity bị bỏ qua).
class ResourceNode : public Entity {
public:
    Footprint fp;
    ResourceKind kind = ResourceKind::Gold;
    int amount = 0;      // còn lại
    int maxAmount = 0;   // lúc đầu

    // ---- Xác thú hoang (game/Wildlife.h): nguồn thức ăn 1x1 ô, chặn đường như cây nhưng không che tầm nhìn, hao dần theo thời gian ----
    bool carcass = false;
    float decayPerSec = 0.0f;  // thức ăn mất đi mỗi giây
    float decayAccum = 0.0f;   // phần lẻ chưa đủ 1 đơn vị

    // Kích thước (số ô) do `resourceKind` quyết định: ResourceTiles(resourceKind).
    ResourceNode(int row, int col, int initialAmount, float tileSize, ResourceKind resourceKind = ResourceKind::Gold);

    bool Depleted() const { return amount <= 0; }

    void Render(SDL_Renderer* r, float camX, float camY, bool debug) const;

private:
    void RenderGoldMine(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;
    void RenderTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;       // cây lấy gỗ
    void RenderFruitTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;  // cây lấy quả
    void RenderCarcass(SDL_Renderer* r, const SDL_FRect& box, float ratio) const;    // xác thú
};