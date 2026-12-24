#include "game/Simulation.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Ages.h"
#include "game/Ai.h"
#include "game/AiPlayer.h"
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
    // Diem di toi de danh cong trinh: linh danh gan chia nhau cac o sat canh nha; linh danh xa va thuyen cu di toi, vao tam thi dung.
    bool ApproachStructure(const GameState& g, const Unit& u, const Building& b, Waypoint& out) {
        out = { b.x, b.y };
        if (u.IsRanged() || u.naval) return true;
        const float ts = g.map.tileSize;
        float best = 1e30f;
        auto consider = [&](int r, int c) {
            if (!g.map.IsWalkableTile(r, c)) return;
            const Waypoint p{ (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
            float score = std::hypot(p.x - u.x, p.y - u.y);
            for (const auto& o : g.units) {
                if (o.id == u.id || !o.IsAlive()) continue;
                const bool claimed = o.attackTargetId == b.id && !o.path.empty() && std::hypot(o.chaseGoalX - p.x, o.chaseGoalY - p.y) < ts * 0.5f;
                if (claimed || (o.path.empty() && std::hypot(o.x - p.x, o.y - p.y) < ts * 0.5f)) score += ts * 3.0f;
            }
            if (score < best) { best = score; out = p; }
        };
        for (int c = b.fp.col; c < b.fp.col + b.fp.w; ++c) { consider(b.fp.row - 1, c); consider(b.fp.row + b.fp.h, c); }
        for (int r = b.fp.row; r < b.fp.row + b.fp.h; ++r) { consider(r, b.fp.col - 1); consider(r, b.fp.col + b.fp.w); }
        return best < 1e30f;
    }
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
        Entity* target = g.FindTarget(u.attackTargetId);
        if (u.HasTarget() && (!target || !target->IsAlive())) {
            u.ClearTarget();
            target = nullptr;
        }
        const bool structure = target && target->IsStructure();
        UpdateKiting(g, u, structure ? nullptr : static_cast<const Unit*>(target));
        if (target && u.state != UnitState::Attack && !u.InAttackRange(*target)) {
            u.repathTimer -= dt;
            float tx = target->x;
            float ty = target->y;
            const bool targetMoved = !structure && std::hypot(tx - u.chaseGoalX, ty - u.chaseGoalY) > g.map.tileSize * 0.5f;
            const bool needPath = (u.path.empty() && !u.pathPending) || targetMoved;
            if (needPath && u.repathTimer <= 0.0f) {
                Waypoint goal{ tx, ty };
                if (structure && !ApproachStructure(g, u, static_cast<const Building&>(*target), goal)) {
                    u.unreachableTargetId = target->id;
                    u.unreachableTimer = kUnreachableMemory;
                    u.ClearTarget();
                    target = nullptr;
                }
                else {
                    tx = goal.x;
                    ty = goal.y;
                    RequestPath(g, u, tx, ty, PathPurpose::Chase);
                    u.chaseGoalX = tx;
                    u.chaseGoalY = ty;
                    u.repathTimer = 0.25f;
                }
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
            else if (structure ? inRange : u.HitGapTo(*target) <= u.Range + kMeleeDodgeSlack) {
                ApplyHit(g, u.id, u.team, u.Damage, *target);
            }
        }
    }
}
void StepSimulation(GameState& g, float dt) {
    const float half = kSquareSize * 0.5f;
    for (auto& u : g.units) u.SnapPrevToCurrent();
    UpdateAiPlayer(g, dt);
    ProcessPathRequests(g);
    for (auto& u : g.units) {
        AutoAcquireTarget(g, u, dt);
        UpdateWorkerJob(g, u, dt);
        UpdateUnit(g, u, dt);
    }    
    UpdateProjectiles(g, dt);
    RemoveDestroyedBuildings(g);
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
