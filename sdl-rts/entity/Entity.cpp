#include "Entity.h"
#include "../Color.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
Entity::Entity(float x, float y, float sz) : x(x), y(y), prevX(x), prevY(y), squareSize(sz), hitSize(std::min(sz, kHitBoxSize)) {}
void Entity::RenderHealthBar(SDL_Renderer* r, const SDL_FRect& rect, bool always) const {
    if (HpMax <= 0 || (HpValue >= HpMax && !selected && !always)) return;
    const float ratio = std::clamp(static_cast<float>(HpValue) / static_cast<float>(HpMax), 0.0f, 1.0f);
    SDL_FRect back = { rect.x, rect.y - 12.0f, rect.w, 5.0f };
    SDL_FRect fill = { rect.x, rect.y - 12.0f, rect.w * ratio, 5.0f };
    SetDrawColor(r, colors::kHealthBack);
    SDL_RenderFillRect(r, &back);
    if (ratio > 0.5f)       SetDrawColor(r, colors::kHealthHigh);
    else if (ratio > 0.25f) SetDrawColor(r, colors::kHealthMid);
    else                    SetDrawColor(r, colors::kHealthLow);
    SDL_RenderFillRect(r, &fill);
}
void Entity::TakeDamage(int amount, EntityId attacker) {
    if (amount <= 0 || !IsAlive()) return;
    int remaining = amount;
    if (Shield > 0) {
        const int absorbed = std::min(Shield, remaining);
        Shield -= absorbed;
        remaining -= absorbed;
    }
    if (remaining > 0) {
        HpValue = std::max(0, HpValue - std::max(1, remaining - Armor));
    }
    hurtTimer = 0.12f;
    if (attacker != kNoEntity && attacker != id) {
        lastAttackerId = attacker;
        grudgeTimer = kGrudgeTime;
        helpCallPending = true;
    }
}
float Entity::DistanceTo(const Entity& other) const { return std::hypot(other.x - x, other.y - y);}
