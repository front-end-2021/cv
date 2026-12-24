#include "Unit.h"
#include "../Color.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
Unit::Unit(float x, float y, float sz) : Entity(x, y, sz) {}
namespace {
    float LungeOffset(int frame, const AnimClip& clip) {
        static const float kWindUp[3] = { -3.0f, -5.0f, 0.0f };
        const int hit = clip.hitFrame >= 0 ? clip.hitFrame : clip.frameCount;
        if (frame > hit) return 4.0f;
        if (frame == hit) return 10.0f;
        return kWindUp[frame * 3 / hit];
    }
    float SlashLength(int frame, const AnimClip& clip) {
        if (clip.hitFrame < 0) return 0.0f;
        if (frame == clip.hitFrame - 1) return 14.0f;
        if (frame == clip.hitFrame) return 26.0f;
        if (frame > clip.hitFrame) return 18.0f;
        return 0.0f;
    }
    float RecoilOffset(int frame, const AnimClip& clip) {
        if (clip.hitFrame < 0 || frame < clip.hitFrame) return 0.0f;
        return frame == clip.hitFrame ? -4.0f : -2.0f;
    }
}
void Unit::ApplyType(const UnitType& type, int typeIndex) {
    typeId = typeIndex;
    HpMax = type.hpMax;
    HpValue = type.hpMax;
    Armor = type.armor;
    Shield = type.shield;
    Damage = type.damage;
    Cooldown = type.cooldown;
    Range = type.range;
    MoveSpeed = type.moveSpeed;
    AggroRange = type.aggroRange;
    Vision = type.vision;
    hitSize = std::min(type.hitSize, squareSize);
    naval = type.naval;
    hullLength = type.length;
    UpdateHull();
    Cost = type.cost;
    Supply = type.supply;
    BuildSpeed = type.buildSpeed;
    carryCapacity = type.carry;
    projectileSpeed = type.projectileSpeed;
    huntRange = type.huntRange;
    huntProjectile = type.huntProjectile;
    foodYield = type.food;
    foodDecay = type.foodDecay;
    temper = type.temper;
    hasBodyColor = type.hasColor;
    bodyR = type.colorR; bodyG = type.colorG; bodyB = type.colorB;
    clips = type.clips;
}
void Unit::UpdateHull() {
    const float extra = (hullLength - 1.0f) * squareSize * 0.5f;
    const bool sideways = facing == Facing::Left || facing == Facing::Right;
    hullX = sideways ? extra : 0.0f;
    hullY = sideways ? 0.0f : extra;
}
void Unit::SetFacing(float dx, float dy) {
    facing = FacingFromVector(dx, dy);
    UpdateHull();
}
void Unit::ClearTarget() {
    attackTargetId = kNoEntity;
    autoTarget = false;
    calledToHelp = false;
    kiting = false;
    path.clear();
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
}
void Unit::OrderStop() {
    CancelJob();
    ClearTarget();
    ResetCombatMode();
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}
void Unit::OrderHold() {
    CancelJob();
    path.clear();
    kiting = false;
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
    combatMode = CombatMode::Hold;
    attackMoveEngaged = false;
    if (HasTarget()) autoTarget = true;
}
void Unit::EnterAttackMove(float goalX, float goalY) {
    combatMode = CombatMode::AttackMove;
    attackMoveGoal = { goalX, goalY };
    attackMoveEngaged = false;
}
void Unit::OrderMove(std::vector<Waypoint> newPath) {
    ClearTarget();
    ResetCombatMode();
    if (!newPath.empty()) {
        hasMoveGoal = true;
        moveGoal = newPath.back();
    }
    path.assign(std::move(newPath));
    ResetProgressMonitor();
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}
void Unit::StartMoveOrder(float goalX, float goalY) {
    ClearTarget();
    ResetCombatMode();
    hasMoveGoal = true;
    moveGoal = { goalX, goalY };
    ResetProgressMonitor();
    avoidTimer = 0.0f;
    ClearBumpMemory();
    if (state == UnitState::Attack) EnterState(UnitState::Idle);
}
void Unit::OrderAttack(EntityId target, bool automatic) {
    if (!automatic) ResetCombatMode();
    attackTargetId = target;
    autoTarget = automatic;
    path.clear();
    kiting = false;
    hasMoveGoal = false;
    unstickCount = 0;
    CancelPathRequest();
    repathTimer = 0.0f;
}
bool Unit::IsGone() const { return state == UnitState::Dead && anim.Finished(clips[UnitState::Dead]); }
bool Unit::InAttackRange(const Entity& t) const { return t.IsStructure() ? GapToStructure(t) <= Range : HitGapTo(t) <= RangeAgainst(t); }
bool Unit::InAttackRange(const Unit& t) const { return HitGapTo(t) <= RangeAgainst(t); }
void Unit::EnterState(UnitState s) { state = s; anim.Restart(); }
bool Unit::UpdateState(float dt, const Entity* target, bool targetInRange) {
    if (state != UnitState::Dead && !IsAlive()) {
        path.clear();
        kiting = false;
        hasMoveGoal = false;
        CancelPathRequest();
        attackTargetId = kNoEntity;
        autoTarget = false;
        lastAttackerId = kNoEntity;
        selected = false;
        ResetCombatMode();
        EnterState(UnitState::Dead);
    }
    if (state == UnitState::Dead) {
        anim.Update(dt, clips[UnitState::Dead]);
        return false;
    }
    cooldownLeft = std::max(0.0f, cooldownLeft - dt);
    const bool hasTarget = target && target->IsAlive();
    if (state == UnitState::Attack && anim.Finished(clips[UnitState::Attack])) {
        EnterState(path.empty() ? UnitState::Idle : UnitState::Walk);
    }
    if (state != UnitState::Attack) {
        if (hasTarget && targetInRange && !naval) {
            SetFacing(target->x - x, target->y - y);
        }
        if (hasTarget && targetInRange && cooldownLeft <= 0.0f) {
            EnterState(UnitState::Attack);
            cooldownLeft = Cooldown;
            hitDone = false;
        }
        else if (!path.empty()) {
            if (state != UnitState::Walk) EnterState(UnitState::Walk);
            const float dx = path.front().x - x;
            const float dy = path.front().y - y;
            if (dx * dx + dy * dy > 0.01f) SetFacing(dx, dy);
        }
        else if (state != UnitState::Idle) { EnterState(UnitState::Idle); }
    }
    const AnimClip& clip = clips[state];
    anim.Update(dt, clip);
    if (state == UnitState::Attack && !hitDone && clip.hitFrame >= 0 && anim.frame >= clip.hitFrame) {
        hitDone = true;
        return true;
    }
    return false;
}
void Unit::RenderShip(SDL_Renderer* r, const SDL_FRect& rect, const Color& teamColor, bool simple) const {
    float fx = 0.0f, fy = 1.0f;
    FacingVector(facing, fx, fy);
    const bool sideways = facing == Facing::Left || facing == Facing::Right;
    const float cx = rect.x + rect.w * 0.5f, cy = rect.y + rect.h * 0.5f;
    const float length = sideways ? rect.w : rect.h;
    const float width = sideways ? rect.h : rect.w;
    auto part = [&](float from, float to, float widthRatio, const Color& color) {
        const float mid = (from + to) * 0.5f * length;
        const float len = (to - from) * length, wide = width * widthRatio;
        const float px = cx + fx * mid, py = cy + fy * mid;
        const float w = sideways ? len : wide, h = sideways ? wide : len;
        const SDL_FRect box = { px - w * 0.5f, py - h * 0.5f, w, h };
        SetDrawColor(r, color);
        SDL_RenderFillRect(r, &box);
    };
    const Color hull = hurtTimer > 0.0f ? colors::unit::kHurt : colors::unit::kShipHull;
    part(-0.5f, -0.38f, 0.65f, hull);
    part(-0.38f, 0.22f, 0.9f, hull);
    part(0.22f, 0.36f, 0.65f, hull);
    part(0.36f, 0.5f, 0.3f, hull);
    part(-0.36f, 0.2f, 0.62f, colors::unit::kShipDeck);
    const bool firing = state == UnitState::Attack && anim.frame == clips[UnitState::Attack].hitFrame;
    part(-0.12f, 0.06f, 0.95f, firing ? colors::unit::kHitFlash : teamColor);
    if (!simple) part(-0.05f, -0.01f, 0.12f, colors::unit::kShipMast);
}
void Unit::Render(SDL_Renderer* r, float camX, float camY, float alpha, bool debug, const Entity* attackTarget, RenderLod lod) const {
    if (IsGone()) return;
    const float half = squareSize * 0.5f;
    const float rx = RenderX(alpha);
    const float ry = RenderY(alpha);
    const SDL_FRect baseRect = BodyRect(rx - camX, ry - camY);
    const bool isEnemy = (team == Team::Enemy);
    const Color teamColor = hasBodyColor ? Color{ bodyR, bodyG, bodyB, 255 }
                                         : (isEnemy ? colors::unit::kEnemyBody : colors::unit::kPlayerBody);
    float fx = 0.0f, fy = 1.0f;
    FacingVector(facing, fx, fy);
    const AnimClip& clip = clips[state];
    const int frame = anim.frame;
    const bool throwing = attackTarget && ThrowsAt(*attackTarget);
    const bool rangedNow = IsRanged() || throwing;
    if (state == UnitState::Dead) {
        const float t = static_cast<float>(frame) / static_cast<float>(clip.frameCount);
        SDL_FRect corpse = baseRect;
        corpse.h = baseRect.h * (1.0f - 0.7f * t);
        corpse.y = baseRect.y + baseRect.h - corpse.h;
        corpse.w = baseRect.w * (1.0f + 0.3f * t);
        corpse.x = baseRect.x - (corpse.w - baseRect.w) * 0.5f;
        SetDrawColor(r, teamColor.ScaleAlpha(1.0f - t));
        SDL_RenderFillRect(r, &corpse);
        return;
    }
    if (lod == RenderLod::Minimal) {
        SetDrawColor(r, hurtTimer > 0.0f ? colors::unit::kHurt : teamColor);
        SDL_RenderFillRect(r, &baseRect);
        if (selected) {
            SetDrawColor(r, colors::kSelectOutline);
            SDL_RenderRect(r, &baseRect);
            RenderHealthBar(r, baseRect);
        }
        return;
    }
    const bool simple = (lod == RenderLod::Simple);
    SDL_FRect body = baseRect;
    if (naval) {
        RenderShip(r, baseRect, teamColor, simple);
    }
    else {
        SDL_FRect shadow = { baseRect.x + 4.0f, baseRect.y + baseRect.h - 6.0f, baseRect.w - 8.0f, 8.0f };
        SetDrawColor(r, colors::kUnitShadow);
        if (!simple) SDL_RenderFillRect(r, &shadow);
        switch (state) {
        case UnitState::Idle: {
            static const float kBreath[4] = { 0.0f, 1.0f, 2.0f, 1.0f };
            const float b = kBreath[std::clamp(frame * 4 / std::max(clip.frameCount, 1), 0, 3)];
            body.y -= b;
            body.h += b;
            break;
        }
        case UnitState::Walk: {
            const float t = (static_cast<float>(frame) + 0.5f) / static_cast<float>(clip.frameCount);
            body.y -= 5.0f * std::abs(std::sin(t * 6.2831853f));
            break;
        }
        case UnitState::Attack: {
            const float l = rangedNow ? RecoilOffset(frame, clip) : LungeOffset(frame, clip);
            body.x += fx * l;
            body.y += fy * l;
            break;
        }
        default: break;
        }
        if (hurtTimer > 0.0f) {
            SetDrawColor(r, colors::unit::kHurt);
        }
        else if (state == UnitState::Attack && frame == clip.hitFrame) {
            SetDrawColor(r, colors::unit::kHitFlash);
        }
        else {
            SetDrawColor(r, teamColor);
        }
        SDL_RenderFillRect(r, &body);
        if (IsAnimal()) {
            SetDrawColor(r, colors::unit::kAnimalOutline);
            SDL_RenderRect(r, &body);
        }
        const float cx = body.x + body.w * 0.5f;
        const float cy = body.y + body.h * 0.5f;
        SDL_FRect eye = {
                cx + fx * (half - 8.0f) - 5.0f,
                cy + fy * (half - 8.0f) - 5.0f,
                10.0f, 10.0f };
        SetDrawColor(r, colors::unit::kEye);
        SDL_RenderFillRect(r, &eye);
        if (IsRanged()) {
            const float px = -fy, py = fx;
            const float bx = cx + fx * (half + 3.0f);
            const float by = cy + fy * (half + 3.0f);
            SetDrawColor(r, colors::unit::kBow);
            for (int k = 0; k <= 1; ++k) {
                const float o = static_cast<float>(k);
                SDL_RenderLine(r, bx - px * 13.0f + fx * o, by - py * 13.0f + fy * o, bx + px * 13.0f + fx * o, by + py * 13.0f + fy * o);
            }
            if (state == UnitState::Attack && clip.hitFrame >= 0 && frame < clip.hitFrame) {
                SetDrawColor(r, colors::unit::kBowString);
                SDL_RenderLine(r, cx, cy, bx + fx * 8.0f, by + fy * 8.0f);
            }
        }
        if (!simple && throwing && state == UnitState::Attack && clip.hitFrame >= 0 && frame < clip.hitFrame) {
            const float px = -fy, py = fx;
            const float hx = cx + px * 8.0f, hy = cy + py * 8.0f;
            SetDrawColor(r, colors::unit::kJavelinShaft);
            SDL_RenderLine(r, hx - fx * 14.0f, hy - fy * 14.0f, hx + fx * 18.0f, hy + fy * 18.0f);
            SetDrawColor(r, colors::unit::kJavelinTip);
            SDL_RenderLine(r, hx + fx * 18.0f, hy + fy * 18.0f, hx + fx * 23.0f, hy + fy * 23.0f);
        }
        const float len = (state == UnitState::Attack && !rangedNow) ? SlashLength(frame, clip) : 0.0f;
        if (len > 0.0f) {
            const float px = -fy, py = fx;
            const float sx = cx + fx * (half + 2.0f);
            const float sy = cy + fy * (half + 2.0f);
            if (frame == clip.hitFrame) SetDrawColor(r, colors::unit::kSlashHit);
            else                        SetDrawColor(r, colors::unit::kSlash);
            for (int k = -1; k <= 1; ++k) {
                const float ox = px * static_cast<float>(k) * 1.5f;
                const float oy = py * static_cast<float>(k) * 1.5f;
                SDL_RenderLine(r, sx + ox, sy + oy, sx + fx * len + ox, sy + fy * len + oy);
            }
        }
    }
    if (carrying > 0) {
        const SDL_FRect nugget = { body.x + 3.0f, body.y + 3.0f, 9.0f, 9.0f };
        SetDrawColor(r, colors::unit::kCargo);
        SDL_RenderFillRect(r, &nugget);
        SetDrawColor(r, colors::unit::kCargoOutline);
        SDL_RenderRect(r, &nugget);
    }
    if (IsHolding()) {
        const SDL_FRect mark = { baseRect.x + baseRect.w - 11.0f, baseRect.y + baseRect.h - 11.0f, 9.0f, 9.0f };
        SetDrawColor(r, colors::unit::kHoldMark);
        SDL_RenderFillRect(r, &mark);
        SetDrawColor(r, colors::unit::kHoldOutline);
        SDL_RenderRect(r, &mark);
    }
    if (team != Team::Enemy) RenderHealthBar(r, baseRect);
    if (debug && !simple) {
        static const char* const kNames[] = { "Idle", "Walk", "Attack", "Dead" };
        static const char* const kJobs[] = { "", " G", " B" };
        static const char* const kModes[] = { "", " Hold", " AM" };
        char label[48];
        std::snprintf(label, sizeof(label), "%s %d%s%s", kNames[static_cast<int>(state)], frame,
            kJobs[static_cast<int>(job.kind)], kModes[static_cast<int>(combatMode)]);
        SetDrawColor(r, colors::unit::kDebugText);
        SDL_RenderDebugText(r, baseRect.x, baseRect.y - 24.0f, label);
        const float hitHalf = hitSize * 0.5f;
        const float hitCx = rx - camX;
        const float hitCy = ry + (squareSize - hitSize) * 0.5f - camY;
        const SDL_FRect hitRect = { hitCx - hitHalf - hullX, hitCy - hitHalf - hullY, hitSize + 2.0f * hullX, hitSize + 2.0f * hullY };
        SetDrawColor(r, colors::unit::kDebugHitBox);
        SDL_RenderRect(r, &hitRect);
        const SDL_FRect hitDot = { hitCx - 1.0f, hitCy - 1.0f, 3.0f, 3.0f };
        SDL_RenderFillRect(r, &hitDot);
        if (attackTarget && attackTarget->IsAlive()) {
            SetDrawColor(r, colors::unit::kDebugTargetLine);
            SDL_RenderLine(r, hitCx, hitCy,
                attackTarget->RenderX(alpha) - camX,
                attackTarget->RenderY(alpha) + (attackTarget->squareSize - attackTarget->hitSize) * 0.5f - camY);
        }
    }
}
