#include "Building.h"
#include "../Color.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
Building::Building(const BuildingType& type, int typeIndex, int row, int col, float tileSize, Team teamOwner, bool isComplete)
    : Entity(0.0f, 0.0f, tileSize * static_cast<float>(std::max(type.width, type.height))) {
    typeId = typeIndex;
    label = type.DisplayName();
    fp = Footprint::Make(row, col, type.width, type.height, tileSize);
    x = fp.CenterX();
    y = fp.CenterY();
    SnapPrevToCurrent();
    team = teamOwner;
    buildTime = type.buildTime;
    accepts = type.accepts;
    dropoff = type.IsDropoff();
    producesUnits = !type.produces.empty();
    supplyProvided = type.supply;
    HpMax = type.hpMax;
    Armor = type.armor;
    Cost = type.cost;
    WoodCost = type.woodCost;
    complete = isComplete;
    progress = isComplete ? 1.0f : 0.0f;
    HpValue = isComplete ? HpMax : std::max(1, HpMax / 10);
}
bool Building::AdvanceConstruction(float fraction) {
    if (complete || fraction <= 0.0f) return false;
    progress = std::min(1.0f, progress + fraction);
    if (progress >= 1.0f) {
        complete = true;
        HpValue = HpMax;
        return true;
    }
    const float hp = static_cast<float>(HpMax) * (0.1f + 0.9f * progress);
    HpValue = std::clamp(static_cast<int>(hp), 1, HpMax);
    return false;
}
void Building::Render(SDL_Renderer* r, float camX, float camY, bool debug, RenderLod lod) const {
    const SDL_FRect box = { fp.left - camX, fp.top - camY, fp.right - fp.left, fp.bottom - fp.top };
    const SDL_FRect bodyRect = { box.x + 3.0f, box.y + 3.0f, box.w - 6.0f, box.h - 6.0f };
    const bool isEnemy = (team == Team::Enemy);
    const Color body = isEnemy ? colors::building::kEnemyBody : colors::building::kPlayerBody;
    if (lod == RenderLod::Minimal) {
        // Thu nhỏ hết cỡ: khối màu phe (nhạt nếu đang xây), viền trắng nếu đang chọn.
        SetDrawColor(r, complete ? body : body.WithAlpha(colors::building::kMinimalFoundationAlpha));
        SDL_RenderFillRect(r, &bodyRect);
        SetDrawColor(r, selected ? colors::kSelectOutline : body.Halved());
        SDL_RenderRect(r, &bodyRect);
        if (selected) RenderHealthBar(r, box);
        return;
    }
    const bool simple = (lod == RenderLod::Simple);
    if (!simple) {
        SDL_FRect shadow = { box.x + 6.0f, box.y + box.h - 6.0f, box.w - 6.0f, 8.0f };
        SetDrawColor(r, colors::kShadow);
        SDL_RenderFillRect(r, &shadow);
    }
    if (complete) {
        SetDrawColor(r, body);
        SDL_RenderFillRect(r, &bodyRect);
        SetDrawColor(r, body.Halved());
        SDL_RenderRect(r, &bodyRect);
        if (dropoff) {
            SDL_FRect mark = { bodyRect.x + 6.0f, bodyRect.y + 6.0f, 12.0f, 12.0f };
            SetDrawColor(r, colors::building::kDropoffMark);
            SDL_RenderFillRect(r, &mark);
        }
    }
    else {
        SetDrawColor(r, body.WithAlpha(colors::building::kFoundationAlpha));
        SDL_RenderFillRect(r, &bodyRect);
        SetDrawColor(r, colors::building::kFoundationOutline);
        SDL_RenderRect(r, &bodyRect);
        SDL_FRect back = { bodyRect.x + 8.0f, bodyRect.y + bodyRect.h * 0.5f - 5.0f, bodyRect.w - 16.0f, 10.0f };
        SDL_FRect fill = { back.x, back.y, back.w * progress, back.h };
        SetDrawColor(r, colors::building::kBarBack);
        SDL_RenderFillRect(r, &back);
        SetDrawColor(r, colors::building::kBuildProgress);
        SDL_RenderFillRect(r, &fill);
    }
    if (!simple) { // chữ 8px bị thu quá nhỏ để đọc khi zoom nhỏ
        SetDrawColor(r, colors::building::kLabel);
        SDL_RenderDebugText(r, box.x + (box.w - static_cast<float>(label.size()) * 8.0f) * 0.5f, box.y + 8.0f, label.c_str());
    }
    if (complete && !queue.empty()) {
        SDL_FRect back = { bodyRect.x + 6.0f, bodyRect.y + bodyRect.h - 14.0f, bodyRect.w - 12.0f, 7.0f };
        SetDrawColor(r, colors::building::kBarBack);
        SDL_RenderFillRect(r, &back);
        const float ratio = queue.front().Ratio();
        if (ratio > 0.0f) {
            SDL_FRect fill = { back.x, back.y, back.w * std::clamp(ratio, 0.0f, 1.0f), back.h };
            SetDrawColor(r, colors::building::kTrainProgress);
            SDL_RenderFillRect(r, &fill);
        }
    }
    RenderHealthBar(r, box);
    if (debug && !simple) {
        char text[48];
        std::snprintf(text, sizeof(text), "id %u  q%d", id, static_cast<int>(queue.size()));
        SetDrawColor(r, colors::building::kLabel);
        SDL_RenderDebugText(r, box.x + 4.0f, box.y + box.h + 2.0f, text);
    }
}
