#include "game/Simulation.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Ages.h"
#include "game/Ai.h"
#include "game/Alerts.h"
#include "game/Fog.h"
#include "game/Movement.h"
#include "game/PathService.h"
#include "game/Projectile.h"
#include "game/Production.h"
#include "game/Wildlife.h"
#include "game/Work.h"
#include "game/World.h"
namespace {
    constexpr float kMeleeDodgeSlack = 24.0f;
    void UpdateUnit(GameState& g, Unit& u, float dt) {
        u.hurtTimer = std::max(0.0f, u.hurtTimer - dt);
        if (u.state == UnitState::Dead || !u.IsAlive()) {
            u.UpdateState(dt, nullptr, false);
            return;
        }
        if (u.grudgeTimer > 0.0f) {
            u.grudgeTimer -= dt;
            if (u.grudgeTimer <= 0.0f) u.lastAttackerId = kNoEntity;
        }
        Unit* target = g.FindUnit(u.attackTargetId);
        if (u.HasTarget() && (!target || !target->IsAlive())) {
            u.ClearTarget();
            target = nullptr;
        }
        UpdateKiting(g, u, target);
        if (target && u.state != UnitState::Attack && !u.InAttackRange(*target)) {
            u.repathTimer -= dt;
            const float tx = target->x;
            const float ty = target->y;
            const bool targetMoved = std::hypot(tx - u.chaseGoalX, ty - u.chaseGoalY) > g.map.tileSize * 0.5f;
            const bool needPath = (u.path.empty() && !u.pathPending) || targetMoved;
            if (needPath && u.repathTimer <= 0.0f) {
                RequestPath(g, u, tx, ty, PathPurpose::Chase);
                u.chaseGoalX = tx;
                u.chaseGoalY = ty;
                u.repathTimer = 0.25f;
            }
        }
        MoveUnitAlongPath(g, u, dt);
        bool inRange = false;
        if (target && target->IsAlive()) {
            inRange = u.InAttackRange(*target);
            if (inRange && !u.kiting) {
                u.path.clear();
                u.CancelPathRequest();
            }
        }
        if (u.UpdateState(dt, target, inRange) && target) {
            if (IsHunterAnimal(u)) ArmHuntCheck(g, u);
            if (u.RangedAgainst(*target)) FireProjectile(g, u, *target);
            else if (u.HitGapTo(*target) <= u.Range + kMeleeDodgeSlack) {
                ApplyHit(g, u.id, u.team, u.Damage, *target);
            }
        }
    }
}
void StepSimulation(GameState& g, float dt) {
    const float half = kSquareSize * 0.5f;
    for (auto& u : g.units) u.SnapPrevToCurrent();
    ProcessPathRequests(g);
    for (auto& u : g.units) {
        AutoAcquireTarget(g, u, dt);
        UpdateWorkerJob(g, u, dt);
        UpdateUnit(g, u, dt);
    }    
    UpdateProjectiles(g, dt);
    SpawnCarcasses(g);
    UpdateCarcassDecay(g, dt);
    for (auto& u : g.units) {
        u.x = std::clamp(u.x, half, g.map.WorldW() - half);
        u.y = std::clamp(u.y, half, g.map.WorldH() - half);
    }
    UpdateProduction(g, dt);
    UpdateAges(g, dt);
    RemoveDepletedResources(g);
    RemoveGoneUnits(g);
    UpdateFog(g);
    UpdateAlerts(g, dt);
    UpdateMatchResult(g);
    ++g.tickCount;
    if (g.result != MatchResult::Playing && g.matchEndTick == 0) g.matchEndTick = g.tickCount;
}
