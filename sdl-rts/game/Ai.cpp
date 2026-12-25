#include "game/Ai.h"
#include <algorithm>
#include <cmath>
#include "Sight.h"
#include "game/Fog.h"
#include "game/PathService.h"
#include "game/Wildlife.h"
Unit* FindNearestFoe(GameState& g, const Unit& self, float radius, EntityId ignore) {
    Unit* best = nullptr;
    float bestDist = radius;
    for (auto& o : g.units) {
        if (!o.IsAlive() || o.id == ignore || !IsPrey(self, o)) continue;
        if (self.team == Team::Player && !IsUnitVisibleToPlayer(g, o)) continue;
        if (self.naval != o.naval && !self.IsRanged() && !self.InAttackRange(o)) continue;
        const float d = self.DistanceTo(o);
        if (d > bestDist) continue;
        if (self.team != Team::Player && !sight::HasSightLine(g.map, self.x, self.y, o.x, o.y)) continue;
        bestDist = d;
        best = &o;
    }
    return best;
}
Building* FindNearestFoeBuilding(GameState& g, const Unit& self, float radius, EntityId ignore) {
    Building* best = nullptr;
    float bestDist = radius;
    if (self.IsAnimal()) return nullptr;
    for (auto& b : g.buildings) {
        if (AreAllied(b.team, self.team) || !b.IsAlive() || b.id == ignore) continue;
        if (self.team == Team::Player && !IsBuildingVisibleToPlayer(g, b)) continue;
        const float d = self.GapToStructure(b);
        if (d <= bestDist) { bestDist = d; best = &b; }
    }
    return best;
}
Unit* FindFoeInReach(GameState& g, const Unit& self, EntityId ignore) {
    Unit* best = nullptr;
    float bestDist = 1e18f;
    for (auto& o : g.units) {
        if (!o.IsAlive() || o.id == ignore || !IsPrey(self, o) || !self.InAttackRange(o)) continue;
        if (self.team == Team::Player && !IsUnitVisibleToPlayer(g, o)) continue;
        const float d = self.DistanceTo(o);
        if (d >= bestDist) continue;
        if (self.team != Team::Player && !sight::HasSightLine(g.map, self.x, self.y, o.x, o.y)) continue;
        bestDist = d;
        best = &o;
    }
    return best;
}
namespace {
    void EngageAuto(Unit& u, EntityId foeId) {
        u.OrderAttack(foeId, true);
        if (u.IsAttackMoving()) u.attackMoveEngaged = true;
    }
}
namespace {
    bool StraightLineWalkable(const TileMap& map, bool naval, float x0, float y0, float x1, float y1) {
        const float len = std::hypot(x1 - x0, y1 - y0);
        const int steps = std::max(1, static_cast<int>(std::ceil(len / 8.0f)));
        for (int i = 1; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            if (!CanStandAt(map, naval, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t)) return false;
        }
        return true;
    }
}
void UpdateKiting(GameState& g, Unit& u, const Unit* target) {
    if (u.kiting) {
        if (u.path.empty() || !target || !target->IsAlive() || !u.InAttackRange(*target)) {
            if (!u.path.empty()) u.path.clear();
            u.kiting = false;
        }
        return;
    }
    const bool attacking = u.state == UnitState::Attack;
    if (!u.IsRanged() || !target || !target->IsAlive() || !u.IsAlive() || (attacking && !u.hitDone) || u.state == UnitState::Dead) return;
    if (u.IsHolding() || u.hasMoveGoal || u.cooldownLeft < kKiteMinCooldown) return;
    const Unit* threat = nullptr;
    float bestGap = kKiteTriggerGap;
    for (const auto& o : g.units) {
        if (AreAllied(o.team, u.team) || !o.IsAlive() || o.state == UnitState::Dead) continue;
        const float gap = u.HitGapTo(o);
        if (gap < bestGap) { bestGap = gap; threat = &o; }
    }
    if (!threat) return;
    float ax = u.x - threat->x, ay = u.y - threat->y;
    float len = std::hypot(ax, ay);
    if (len < 0.001f) { ax = u.x - target->x; ay = u.y - target->y; len = std::hypot(ax, ay); }
    if (len < 0.001f) { ax = 0.0f; ay = 1.0f; len = 1.0f; }
    ax /= len; ay /= len;
    static const float kAngles[] = { 0.0f, 0.6f, -0.6f, 1.2f, -1.2f };
    static const float kSteps[] = { 1.0f, 0.66f, 0.4f };
    const float reach = u.Range + (u.hitSize + target->hitSize) * 0.5f - 4.0f;
    const float footDy = u.HitCenterY() - u.y;
    for (float a : kAngles) for (float f : kSteps) {
        const float c = std::cos(a), s = std::sin(a);
        const float dx = ax * c - ay * s, dy = ax * s + ay * c;
        const float nx = u.x + dx * kKiteStep * f, ny = u.y + dy * kKiteStep * f;
        if (std::hypot(target->HitCenterX() - nx, target->HitCenterY() - (ny + footDy)) > reach) continue;
        if (!StraightLineWalkable(g.map, u.naval, u.x, u.y, nx, ny)) continue;
        u.CancelPathRequest();
        u.path.assign(std::vector<Waypoint>{ { nx, ny } });
        u.ResetProgressMonitor();
        u.kiting = true;
        u.CancelAttackRecovery();
        return;
    }
}
int CallForHelp(GameState& g, const Unit& victim, EntityId attackerId) {
    if (!IsAiTeam(victim.team)) return 0;
    const Unit* attacker = g.FindUnit(attackerId);
    if (!attacker || !attacker->IsAlive() || AreAllied(attacker->team, victim.team)) return 0;
    int answered = 0;
    for (auto& a : g.units) {
        if (a.team != victim.team || a.id == victim.id || !a.IsAlive() || a.state == UnitState::Dead) continue;
        if (a.AggroRange <= 0.0f || a.IsHolding() || a.HasTarget()) continue;
        if (a.unreachableTargetId == attackerId) continue;
        if (a.DistanceTo(victim) > kCallForHelpRadius || a.DistanceTo(*attacker) > kCalledLeash) continue;
        EngageAuto(a, attackerId);
        a.calledToHelp = true;
        ++answered;
    }
    return answered;
}
void AutoAcquireTarget(GameState& g, Unit& u, float dt) {
    if (u.helpCallPending) {
        u.helpCallPending = false;
        if (IsAiTeam(u.team)) CallForHelp(g, u, u.lastAttackerId);
    }
    if (!u.IsAlive() || u.state == UnitState::Dead) return;
    const bool aiControlled = (u.team != Team::Player);
    if (u.temper == Temper::Flee) {
        if (u.HasTarget()) u.ClearTarget();
        if (u.lastAttackerId != kNoEntity) {
            const Unit* attacker = g.FindUnit(u.lastAttackerId);
            if (attacker && attacker->IsAlive()) FleeFrom(g, u, *attacker);
            u.lastAttackerId = kNoEntity;
            u.spookTimer = -1.0f;
            return;
        }
        UpdateSpook(g, u, dt);
        return;
    }
    const float leash = std::max(u.AggroRange * kLeashFactor, u.temper == Temper::Defend ? kDefendLeash : 0.0f);
    if (u.unreachableTimer > 0.0f) {
        u.unreachableTimer -= dt;
        if (u.unreachableTimer <= 0.0f) u.unreachableTargetId = kNoEntity;
    }
    if (IsHunterAnimal(u) && UpdateHuntCheck(g, u, dt)) return;
    if (u.HasTarget()) {
        const Entity* target = g.FindTarget(u.attackTargetId);
        if (!target || !target->IsAlive()) { u.ClearTarget(); }
        else if (u.autoTarget && u.ReachDistanceTo(*target) > std::max(leash, u.calledToHelp ? kCalledLeash : 0.0f)) {
            u.ClearTarget(); u.lastAttackerId = kNoEntity;
        }
        else if (u.IsHolding() && u.state != UnitState::Attack && !u.InAttackRange(*target)) {
            u.ClearTarget();
        }
    }
    if (IsDefenderAnimal(u)) UpdateDefenderHome(g, u, dt);
    if (u.HasTarget()) {
        // Dang tu pha nha ma co linh doi phuong thi quay sang danh linh truoc.
        if (!u.autoTarget || !g.FindBuilding(u.attackTargetId)) return;
        u.scanTimer -= dt;
        if (u.scanTimer > 0.0f) return;
        u.scanTimer = kScanInterval;
        if (const Unit* foe = FindNearestFoe(g, u, u.AggroRange, u.unreachableTargetId)) EngageAuto(u, foe->id);
        return;
    }
    if (u.IsAttackMoving()) {
        if (u.attackMoveEngaged) {
            if (u.state != UnitState::Attack) OrderAttackMoveTo(g, u, u.attackMoveGoal.x, u.attackMoveGoal.y);
        }
        else if (!u.hasMoveGoal && u.path.empty() && !u.pathPending) {
            u.ResetCombatMode();
        }
    }
    if (!aiControlled && !u.IsAttackMoving() && (u.hasMoveGoal || !u.path.empty() || u.job.kind != JobKind::None)) return;
    if (u.IsHolding() && u.AggroRange <= 0.0f) return;
    if (u.lastAttackerId != kNoEntity) {
        const Unit* attacker = g.FindUnit(u.lastAttackerId);
        if (attacker && attacker->IsAlive() && attacker->id != u.unreachableTargetId &&
            (u.IsHolding() ? u.InAttackRange(*attacker) : u.DistanceTo(*attacker) <= leash)) {
            EngageAuto(u, attacker->id);
            return;
        }
        u.lastAttackerId = kNoEntity;
    }
    u.scanTimer -= dt;
    if (u.scanTimer > 0.0f) return;
    u.scanTimer = kScanInterval;
    const Unit* foe = u.IsHolding() ? FindFoeInReach(g, u, u.unreachableTargetId)
        : FindNearestFoe(g, u, u.AggroRange, u.unreachableTargetId);
    if (foe) {
        EngageAuto(u, foe->id);
        return;
    }
    if (u.IsAttackMoving() && u.AggroRange > 0.0f) {
        if (const Building* b = FindNearestFoeBuilding(g, u, u.AggroRange, u.unreachableTargetId)) {
            EngageAuto(u, b->id);
            return;
        }
    }
    if (aiControlled && u.hasHome && u.job.kind == JobKind::None && u.huntCheckTimer < 0.0f && !u.hasMoveGoal && u.path.empty() && u.state != UnitState::Attack &&
        std::hypot(u.home.x - u.x, u.home.y - u.y) > kHomeArriveDist) {
        OrderMoveTo(g, u, u.home.x, u.home.y);
    }
}
