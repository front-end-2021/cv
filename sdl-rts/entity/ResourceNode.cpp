#include "ResourceNode.h"
#include "../Color.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
ResourceNode::ResourceNode(int row, int col, int initialAmount, float tileSize, ResourceKind resourceKind)
    : Entity(0.0f, 0.0f, tileSize* static_cast<float>(ResourceTiles(resourceKind))), kind(resourceKind) {
    const int tiles = ResourceTiles(resourceKind);
    fp = Footprint::Make(row, col, tiles, tiles, tileSize);
    x = fp.CenterX();
    y = fp.CenterY();
    SnapPrevToCurrent();
    amount = std::max(0, initialAmount);
    maxAmount = amount;
}
void ResourceNode::RenderGoldMine(SDL_Renderer* r, const SDL_FRect& box, float ratio) const {
    const SDL_FRect body = { box.x + 6.0f, box.y + 6.0f, box.w - 12.0f, box.h - 12.0f };
    SDL_FRect shadow = { box.x + 8.0f, box.y + box.h - 10.0f, box.w - 12.0f, 8.0f };
    SetDrawColor(r, colors::kShadow);
    SDL_RenderFillRect(r, &shadow);
    SetDrawColor(r, colors::resource::kGoldRock);
    SDL_RenderFillRect(r, &body);
    const float inset = (1.0f - ratio) * (body.w * 0.30f);
    SDL_FRect gold = { body.x + 6.0f + inset, body.y + 6.0f + inset, body.w - 12.0f - 2.0f * inset, body.h - 12.0f - 2.0f * inset };
    SetDrawColor(r, colors::resource::kGoldOre);
    SDL_RenderFillRect(r, &gold);
    SetDrawColor(r, colors::resource::kGoldShine);
    SDL_FRect glint = { gold.x + 4.0f, gold.y + 4.0f, std::max(2.0f, gold.w * 0.25f), std::max(2.0f, gold.h * 0.12f) };
    SDL_RenderFillRect(r, &glint);
    SetDrawColor(r, colors::resource::kGoldOutline);
    SDL_RenderRect(r, &body);
}
void ResourceNode::RenderStoneMine(SDL_Renderer* r, const SDL_FRect& box, float ratio) const {
    const SDL_FRect body = { box.x + 6.0f, box.y + 6.0f, box.w - 12.0f, box.h - 12.0f };
    SDL_FRect shadow = { box.x + 8.0f, box.y + box.h - 10.0f, box.w - 12.0f, 8.0f };
    SetDrawColor(r, colors::kShadow);
    SDL_RenderFillRect(r, &shadow);
    SetDrawColor(r, colors::resource::kStoneBase);
    SDL_RenderFillRect(r, &body);
    const float inset = (1.0f - ratio) * (body.w * 0.30f);
    const SDL_FRect pile = {
        body.x + 6.0f + inset,
        body.y + 6.0f + inset,
        std::max(6.0f, body.w - 12.0f - 2.0f * inset),
        std::max(6.0f, body.h - 12.0f - 2.0f * inset)
    };
    SetDrawColor(r, colors::resource::kStoneMid);
    SDL_RenderFillRect(r, &pile);
    const SDL_FRect darkChunk = { pile.x + pile.w * 0.04f, pile.y + pile.h * 0.42f, pile.w * 0.50f, pile.h * 0.54f };
    SetDrawColor(r, colors::resource::kStoneDark);
    SDL_RenderFillRect(r, &darkChunk);
    const SDL_FRect lightChunk = { pile.x + pile.w * 0.52f, pile.y + pile.h * 0.26f, pile.w * 0.44f, pile.h * 0.70f };
    SetDrawColor(r, colors::resource::kStoneLight);
    SDL_RenderFillRect(r, &lightChunk);
    const SDL_FRect glint = { pile.x + 4.0f, pile.y + 4.0f, std::max(2.0f, pile.w * 0.30f), std::max(2.0f, pile.h * 0.12f) };
    SetDrawColor(r, colors::resource::kStoneShine);
    SDL_RenderFillRect(r, &glint);
    SetDrawColor(r, colors::resource::kStoneOutline);
    SDL_RenderRect(r, &body);
    SDL_RenderRect(r, &darkChunk);
    SDL_RenderRect(r, &lightChunk);
}
void ResourceNode::RenderTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const {
    const float cx = box.x + box.w * 0.5f;
    SDL_FRect shadow = { box.x + 10.0f, box.y + box.h - 10.0f, box.w - 20.0f, 7.0f };
    SetDrawColor(r, colors::kShadow);
    SDL_RenderFillRect(r, &shadow);
    const SDL_FRect trunk = { cx - 5.0f, box.y + box.h * 0.55f, 10.0f, box.h * 0.38f };
    SetDrawColor(r, colors::resource::kTreeTrunk);
    SDL_RenderFillRect(r, &trunk);
    const float scale = 0.55f + 0.45f * ratio;
    const float lowW = (box.w - 14.0f) * scale;
    const float topW = (box.w - 26.0f) * scale;
    const SDL_FRect low = { cx - lowW * 0.5f, box.y + box.h * 0.30f, lowW, box.h * 0.32f };
    const SDL_FRect top = { cx - topW * 0.5f, box.y + box.h * 0.08f, topW, box.h * 0.30f };
    SetDrawColor(r, colors::resource::kTreeLeaves);
    SDL_RenderFillRect(r, &low);
    SetDrawColor(r, colors::resource::kTreeLeavesLight);
    SDL_RenderFillRect(r, &top);
    SetDrawColor(r, colors::resource::kTreeOutline);
    SDL_RenderRect(r, &low);
    SDL_RenderRect(r, &top);
}
void ResourceNode::RenderFruitTree(SDL_Renderer* r, const SDL_FRect& box, float ratio) const {
    const float cx = box.x + box.w * 0.5f;
    SDL_FRect shadow = { box.x + 10.0f, box.y + box.h - 10.0f, box.w - 20.0f, 7.0f };
    SetDrawColor(r, colors::kShadow);
    SDL_RenderFillRect(r, &shadow);
    const SDL_FRect trunk = { cx - 4.0f, box.y + box.h * 0.58f, 8.0f, box.h * 0.35f };
    SetDrawColor(r, colors::resource::kFruitTrunk);
    SDL_RenderFillRect(r, &trunk);
    const SDL_FRect crown = { box.x + 9.0f, box.y + box.h * 0.12f, box.w - 18.0f, box.h * 0.52f };
    SetDrawColor(r, colors::resource::kFruitLeaves);
    SDL_RenderFillRect(r, &crown);
    SetDrawColor(r, colors::resource::kFruitLeavesDark);
    SDL_RenderRect(r, &crown);
    const float fx[5] = { 0.25f, 0.65f, 0.45f, 0.20f, 0.72f };
    const float fy[5] = { 0.25f, 0.30f, 0.50f, 0.62f, 0.62f };
    const int shown = amount > 0 ? std::clamp(static_cast<int>(std::ceil(ratio * 5.0f)), 1, 5) : 0;
    SetDrawColor(r, colors::resource::kFruit);
    for (int i = 0; i < shown; ++i) {
        const SDL_FRect fruit = { crown.x + crown.w * fx[i] - 3.0f, crown.y + crown.h * fy[i] - 3.0f, 7.0f, 7.0f };
        SDL_RenderFillRect(r, &fruit);
    }
}
void ResourceNode::RenderCarcass(SDL_Renderer* r, const SDL_FRect& box, float ratio) const {
    const float scale = 0.45f + 0.55f * ratio;
    const float w = (box.w - 16.0f) * scale;
    const float h = (box.h * 0.42f) * scale;
    const SDL_FRect meat = { box.x + (box.w - w) * 0.5f, box.y + box.h * 0.62f - h * 0.5f, w, h };
    SDL_FRect shadow = { meat.x + 2.0f, meat.y + meat.h - 2.0f, meat.w, 5.0f };
    SetDrawColor(r, colors::kShadow);
    SDL_RenderFillRect(r, &shadow);
    SetDrawColor(r, colors::resource::kCarcassMeat);
    SDL_RenderFillRect(r, &meat);
    const SDL_FRect bone = { meat.x + meat.w * 0.2f, meat.y + meat.h * 0.35f, meat.w * 0.6f, std::max(2.0f, meat.h * 0.2f) };
    SetDrawColor(r, colors::resource::kCarcassBone);
    SDL_RenderFillRect(r, &bone);
    SetDrawColor(r, colors::resource::kCarcassOutline);
    SDL_RenderRect(r, &meat);
    char text[24];
    std::snprintf(text, sizeof(text), "%d", amount);
    SetDrawColor(r, colors::resource::kCarcassText);
    SDL_RenderDebugText(r, box.x + (box.w - static_cast<float>(std::strlen(text)) * 8.0f) * 0.5f, meat.y - 12.0f, text);
}
void ResourceNode::Render(SDL_Renderer* r, float camX, float camY, bool debug, RenderLod lod) const {
    const SDL_FRect box = { fp.left - camX, fp.top - camY, fp.right - fp.left, fp.bottom - fp.top };
    if (lod == RenderLod::Minimal) {
        // Thu nhỏ hết cỡ: một khối màu đặc trưng cho từng loại, không chữ, không chi tiết.
        const SDL_FRect body = { box.x + 3.0f, box.y + 3.0f, box.w - 6.0f, box.h - 6.0f };
        if (carcass)                          SetDrawColor(r, colors::resource::kCarcassMeat);
        else if (kind == ResourceKind::Wood)  SetDrawColor(r, colors::resource::kTreeLeaves);
        else if (kind == ResourceKind::Food)  SetDrawColor(r, colors::resource::kMinimalFood);
        else if (kind == ResourceKind::Stone) SetDrawColor(r, colors::resource::kStoneMid);
        else                                  SetDrawColor(r, colors::resource::kGoldOre);
        SDL_RenderFillRect(r, &body);
        return;
    }
    const float ratio = maxAmount > 0 ? std::clamp(static_cast<float>(amount) / static_cast<float>(maxAmount), 0.0f, 1.0f) : 0.0f;
    if (carcass) { RenderCarcass(r, box, ratio); }
    else switch (kind) {
    case ResourceKind::Wood: RenderTree(r, box, ratio); break;
    case ResourceKind::Food: RenderFruitTree(r, box, ratio); break;
    case ResourceKind::Stone: RenderStoneMine(r, box, ratio); break;
    case ResourceKind::Gold:
    default:                 RenderGoldMine(r, box, ratio); break;
    }
    if (debug && lod == RenderLod::Full) {
        char info[48];
        std::snprintf(info, sizeof(info), "id %u  %d", id, amount);
        SetDrawColor(r, colors::resource::kDebugText);
        SDL_RenderDebugText(r, box.x + 4.0f, box.y + box.h + 2.0f, info);
    }
}
