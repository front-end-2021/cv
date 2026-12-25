#include "game/Wildlife.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "Sight.h"
#include "game/Ai.h"
#include "game/PathService.h"
#include "game/Work.h"
bool IsPrey(const Unit& hunter, const Unit& o) {
    if (hunter.id == o.id) return false;
    if (hunter.IsAnimal() && hunter.temper == Temper::Normal && o.IsAnimal() && o.temper == Temper::Flee) return true;
    if (AreAllied(o.team, hunter.team)) return false;
    return !o.IsPassiveAnimal();
}
bool FleeFrom(GameState& g, Unit& u, const Unit& threat) {
    float ax = u.x - threat.x, ay = u.y - threat.y;
    float len = std::hypot(ax, ay);
    if (len < 0.001f) { ax = 0.0f; ay = 1.0f; len = 1.0f; }
    ax /= len; ay /= len;
    static const float kAngles[] = { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.6f, -1.6f };
    const float half = u.squareSize * 0.5f;
    for (float dist : { kFleeDistance, kFleeDistance * 0.5f }) {
        for (float a : kAngles) {
            const float c = std::cos(a), s = std::sin(a);
            const float nx = std::clamp(u.x + (ax * c - ay * s) * dist, half, g.map.WorldW() - half);
            const float ny = std::clamp(u.y + (ax * s + ay * c) * dist, half, g.map.WorldH() - half);
            if (std::hypot(nx - u.x, ny - u.y) < dist * 0.5f) continue;
            if (!g.map.CanBoxStandAt(nx, ny, u.squareSize)) continue;
            OrderMoveTo(g, u, nx, ny);
            u.hasHome = true;
            u.home = { nx, ny };
            return true;
        }
    }
    return false;
}
const Unit* FindSpooker(const GameState& g, const Unit& u, float radius) {
    const Unit* best = nullptr;
    float bestDist = radius;
    for (const auto& o : g.units) {
        if (o.id == u.id || !o.IsAlive() || o.IsPassiveAnimal()) continue;
        const float d = u.DistanceTo(o);
        if (d > bestDist) continue;
        if (!sight::HasSightLine(g.map, u.x, u.y, o.x, o.y)) continue;
        bestDist = d;
        best = &o;
    }
    return best;
}
void UpdateSpook(GameState& g, Unit& u, float dt) {
    if (u.spookTimer >= 0.0f) {
        u.spookTimer -= dt;
        if (u.spookTimer > 0.0f) return;
        u.spookTimer = -1.0f;
        if (const Unit* threat = FindSpooker(g, u, kSpookKeepRadius)) FleeFrom(g, u, *threat);
        return;
    }
    if (u.hasMoveGoal || !u.path.empty() || u.pathPending) return;
    u.scanTimer -= dt;
    if (u.scanTimer > 0.0f) return;
    u.scanTimer = kScanInterval;
    if (FindSpooker(g, u, kSpookRadius)) u.spookTimer = g.RandomFloat(kSpookDelayMin, kSpookDelayMax);
}
void UpdateDefenderHome(GameState& g, Unit& u, float dt) {
    if (!u.HasTarget()) { u.homeMarkTimer = -1.0f; return; }
    if (u.homeMarkTimer < 0.0f) { u.homeMarkTimer = g.RandomFloat(kHomeMarkMin, kHomeMarkMax); return; }
    u.homeMarkTimer -= dt;
    if (u.homeMarkTimer > 0.0f) return;
    u.hasHome = true;
    u.home = { u.x, u.y };
    u.homeMarkTimer = g.RandomFloat(kHomeMarkMin, kHomeMarkMax);
}
void ArmHuntCheck(GameState& g, Unit& u) { u.huntCheckTimer = g.RandomFloat(kHuntCheckMin, kHuntCheckMax); }
namespace {
    bool CanSee(const GameState& g, const Unit& u, const Unit& o) {
        return o.IsAlive() && u.DistanceTo(o) <= u.Vision && sight::HasSightLine(g.map, u.x, u.y, o.x, o.y);
    }
}
bool UpdateHuntCheck(GameState& g, Unit& u, float dt) {
    if (u.HasTarget() && u.huntCheckTimer < 0.0f) ArmHuntCheck(g, u);
    if (u.huntCheckTimer < 0.0f) return false;
    u.huntCheckTimer -= dt;
    if (u.huntCheckTimer > 0.0f) return u.HasTarget();
    u.huntCheckTimer = -1.0f;
    const Unit* target = g.FindUnit(u.attackTargetId);
    if (target && IsPrey(u, *target) && CanSee(g, u, *target)) {
        ArmHuntCheck(g, u);
        return true;
    }
    if (const Unit* foe = FindNearestFoe(g, u, u.Vision, u.unreachableTargetId)) {
        u.OrderAttack(foe->id, true);
        ArmHuntCheck(g, u);
        return true;
    }
    u.ClearTarget();
    u.lastAttackerId = kNoEntity;
    u.hasHome = true;
    u.home = { u.x, u.y };
    return true;
}
bool CanHoldCarcass(const GameState& g, int row, int col) {
    if (!g.map.IsWalkableTile(row, col)) return false;
    const float ts = g.map.tileSize;
    const float cx = (static_cast<float>(col) + 0.5f) * ts, cy = (static_cast<float>(row) + 0.5f) * ts;
    for (const auto& u : g.units) {
        if (!u.IsAlive()) continue;
        const float reach = ts * 0.5f + u.squareSize * 0.5f;
        if (std::abs(u.x - cx) < reach && std::abs(u.y - cy) < reach) return false;
    }
    static const int kRingR[8] = { -1, -1, -1, 0, 1, 1, 1, 0 };
    static const int kRingC[8] = { -1, 0, 1, 1, 1, 0, -1, -1 };
    bool walk[8];
    int walkable = 0;
    for (int i = 0; i < 8; ++i) { walk[i] = g.map.IsWalkableTile(row + kRingR[i], col + kRingC[i]); walkable += walk[i]; }
    if (walkable == 0) return true;
    int groups = 0;
    for (int i = 0; i < 8; ++i) {
        if (walk[i] && !walk[(i + 7) % 8]) ++groups;
    }
    if (groups == 0) groups = 1;
    return groups <= 1;
}
int SpawnCarcasses(GameState& g) {
    int spawned = 0;
    for (size_t i = 0; i < g.units.size(); ++i) {
        Unit& u = g.units[i];
        if (u.foodYield <= 0 || u.IsAlive() || u.carcassSpawned) continue;
        u.carcassSpawned = true;
        if (u.killedByMilitary) {
            SDL_Log("Thu bi quan linh giet, xac thoi luon (mat %d thuc an).", u.foodYield);
            continue;
        }
        const int r0 = static_cast<int>(std::floor(u.y / g.map.tileSize));
        const int c0 = static_cast<int>(std::floor(u.x / g.map.tileSize));
        int bestR = -1, bestC = -1;
        float best = 1e30f;
        for (int r = r0 - kCarcassSearchRadius; r <= r0 + kCarcassSearchRadius; ++r) {
            for (int c = c0 - kCarcassSearchRadius; c <= c0 + kCarcassSearchRadius; ++c) {
                if (!CanHoldCarcass(g, r, c)) continue;
                const float d = std::hypot((static_cast<float>(c) + 0.5f) * g.map.tileSize - u.x, (static_cast<float>(r) + 0.5f) * g.map.tileSize - u.y);
                if (d < best) { best = d; bestR = r; bestC = c; }
            }
        }
        if (bestR < 0) {
            SDL_Log("Khong co cho dat xac thu, mat %d thuc an.", u.foodYield);
            continue;
        }
        const EntityId carcassId = g.AddCarcass(bestR, bestC, u.foodYield, u.foodDecay).id;
        ++spawned;
        Unit* killer = g.FindUnit(u.killerId);
        if (killer && killer->IsAlive() && killer->IsWorker() && killer->job.kind == JobKind::None) OrderGather(*killer, carcassId);
    }
    return spawned;
}
void UpdateCarcassDecay(GameState& g, float dt) {
    for (auto& n : g.resources) {
        if (!n.carcass || n.decayPerSec <= 0.0f || n.amount <= 0) continue;
        n.decayAccum += n.decayPerSec * dt;
        const int lose = static_cast<int>(n.decayAccum);
        if (lose <= 0) continue;
        n.decayAccum -= static_cast<float>(lose);
        n.amount = std::max(0, n.amount - lose);
    }
}
