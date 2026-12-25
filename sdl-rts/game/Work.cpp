#include "game/Work.h"
#include <algorithm>
#include <cmath>
#include "game/Construction.h"
#include "game/Economy.h"
#include "game/PathService.h"
namespace {
    bool IsMoving(const Unit& u) { return u.hasMoveGoal || !u.path.empty() || u.pathPending; }
    void StopMoving(Unit& u) {
        u.path.clear();
        u.hasMoveGoal = false;
        u.unstickCount = 0;
        u.CancelPathRequest();
    }
    bool WithinReach(const Unit& u, const Footprint& fp) {
        return WorkGap(u, fp) <= WorkReach(u);
    }
    void SwitchLeg(Unit& u) {
        StopMoving(u);
        u.job.moveIssued = false;
        u.job.failures = 0;
        u.job.retryTimer = 0.0f;
    }
    bool GoTo(GameState& g, Unit& u, const Footprint& fp, float dt) {
        WorkJob& j = u.job;
        if (WithinReach(u, fp)) {
            if (IsMoving(u)) StopMoving(u);
            j.moveIssued = false;
            j.failures = 0;
            j.softFailures = 0;
            j.blockedByUnits = false;
            j.retryTimer = 0.0f;
            return true;
        }
        if (IsMoving(u)) return false;
        if (j.moveIssued) {
            j.moveIssued = false;
            if (j.blockedByUnits) {
                j.blockedByUnits = false;
                if (++j.softFailures >= kJobMaxSoftFailures) { ++j.failures; j.softFailures = 0; }
            }
            else {
                ++j.failures;
            }
            j.retryTimer = kJobRetryDelay;
        }
        if (j.failures >= kJobMaxFailures) {
            u.CancelJob();
            return false;
        }
        if (j.retryTimer > 0.0f) {
            j.retryTimer -= dt;
            return false;
        }
        Waypoint p;
        if (!FindApproachPoint(g, u, fp, p)) {
            ++j.failures;
            j.retryTimer = kJobRetryDelay;
            return false;
        }
        OrderMoveTo(g, u, p.x, p.y);
        j.moveIssued = true;
        return false;
    }
    void HaltForNewJob(Unit& u) {
        u.OrderMove({});
        u.CancelJob();
    }
    ResourceNode* FindNearestSource(GameState& g, float x, float y, float radius, unsigned cargo) {
        ResourceNode* best = nullptr;
        float bestDist = radius;
        for (auto& n : g.resources) {
            if (n.Depleted() || CargoBit(n.kind, n.carcass) != cargo) continue;
            const float d = n.fp.DistanceToPoint(x, y);
            if (d <= bestDist) { bestDist = d; best = &n; }
        }
        return best;
    }
    bool IsUsableDepot(const Building* d, Team team, unsigned cargo) {
        return d && d->complete && d->Accepts(cargo) && d->team == team;
    }
    void UpdateGather(GameState& g, Unit& u, float dt) {
        WorkJob& j = u.job;
        if (!j.returning) {
            ResourceNode* mine = g.FindResource(j.target);
            if (mine && mine->Depleted()) mine = nullptr;
            if (mine) { j.resource = mine->kind; j.meat = mine->carcass; }
            if (!mine) {
                mine = FindNearestSource(g, u.x, u.y, kAutoMineRadius, CargoBit(j.resource, j.meat));
                if (mine) {
                    j.target = mine->id;
                    SwitchLeg(u);
                }
            }
            const bool wrongCargo = mine && u.carrying > 0 && CargoOf(u) != CargoBit(mine->kind, mine->carcass);
            if (u.carrying >= u.carryCapacity || (!mine && u.carrying > 0) || wrongCargo) {
                j.depot = kNoEntity;
                if (wrongCargo) {
                    j.returning = false;
                    u.carrying = 0;
                } else { j.returning = true; }
                SwitchLeg(u);
            }
            else if (!mine) {
                u.CancelJob();
                return;
            }
        }
        if (j.returning) {
            Building* depot = g.FindBuilding(j.depot);
            if (!IsUsableDepot(depot, u.team, CargoOf(u))) {
                depot = FindNearestDepot(g, u.team, u.x, u.y, CargoOf(u));
                const EntityId id = depot ? depot->id : kNoEntity;
                if (id != j.depot) { j.depot = id; SwitchLeg(u); }
            }
            if (!depot) return;
            if (GoTo(g, u, depot->fp, dt)) {
                g.Stock(u.team, u.carryKind) += u.carrying;
                u.carrying = 0;
                j.returning = false;
                SwitchLeg(u);
            }
            return;
        }
        ResourceNode* mine = g.FindResource(j.target);
        if (!mine) return;
        if (GoTo(g, u, mine->fp, dt)) {
            u.gatherAccum += GatherRate(mine->kind) * BonusFactor(g.Bonus(u.team).gather[static_cast<int>(mine->kind)]) * static_cast<float>(u.BuildSpeed) / 100.0f * dt;
            const int want = static_cast<int>(u.gatherAccum);
            if (want > 0) {
                const int got = std::min({ want, u.carryCapacity - u.carrying, mine->amount });
                if (got > 0) { u.carryKind = mine->kind; u.carryMeat = mine->carcass; }
                u.carrying += got;
                mine->amount -= got;
                u.gatherAccum = (got == want) ? u.gatherAccum - static_cast<float>(want) : 0.0f;
            }
        }
    }
    void UpdateBuild(GameState& g, Unit& u, float dt) {
        Building* b = g.FindBuilding(u.job.target);
        if (!b || b->team != u.team || b->complete) {
            u.CancelJob();
            return;
        }
        if (GoTo(g, u, b->fp, dt)) {
            if (ApplyConstructionWork(*b, u, dt * BonusFactor(g.Bonus(u.team).buildSpeed))) {
                SDL_Log("Cong trinh %s da xay xong.", b->label.c_str());
            }
        }
    }
}
float WorkReach(const Unit&) {
    return kWorkReachSlack;
}
float WorkGap(const Unit& u, const Footprint& fp) {
    const float h = kSquareSize * kBoxHalfRatio;
    const float dx = std::max({ fp.left - (u.x + h), 0.0f, (u.x - h) - fp.right });
    const float dy = std::max({ fp.top - (u.y + h), 0.0f, (u.y - h) - fp.bottom });
    return std::sqrt(dx * dx + dy * dy);
}
float ApproachNudge(float tileSize) {
    return std::max(0.0f, tileSize * 0.5f - kPathClearance * kBoxHalfRatio - 0.1f);
}
bool OrderGather(Unit& u, EntityId mineId) {
    if (!u.IsWorker()) return false;
    HaltForNewJob(u);
    u.job.kind = JobKind::Gather;
    u.job.target = mineId;
    return true;
}
bool OrderBuild(Unit& u, EntityId buildingId) {
    if (!u.IsWorker()) return false;
    HaltForNewJob(u);
    u.job.kind = JobKind::Build;
    u.job.target = buildingId;
    return true;
}
bool OrderReturnCargo(Unit& u, EntityId depotId) {
    if (!u.IsWorker()) return false;
    const EntityId lastMine = (u.job.kind == JobKind::Gather) ? u.job.target : kNoEntity;
    const ResourceKind lastKind = u.carrying > 0 ? u.carryKind : (u.job.kind == JobKind::Gather ? u.job.resource : ResourceKind::Gold);
    const bool lastMeat = u.carrying > 0 ? u.carryMeat : (u.job.kind == JobKind::Gather && u.job.meat);
    HaltForNewJob(u);
    u.job.kind = JobKind::Gather;
    u.job.target = lastMine;
    u.job.resource = lastKind;
    u.job.meat = lastMeat;
    u.job.depot = depotId;
    u.job.returning = true;
    return true;
}
void UpdateWorkerJob(GameState& g, Unit& u, float dt) {
    if (u.job.kind == JobKind::None) return;
    if (!u.IsAlive() || u.state == UnitState::Dead) { u.CancelJob(); return; }
    if (!u.IsWorker()) { u.CancelJob(); return; }
    if (u.state == UnitState::Attack) return;
    switch (u.job.kind) {
    case JobKind::Gather: UpdateGather(g, u, dt); break;
    case JobKind::Build:  UpdateBuild(g, u, dt); break;
    case JobKind::None:   break;
    }
}
bool FindApproachPoint(const GameState& g, const Unit& u, const Footprint& fp, Waypoint& out) {
    const float ts = g.map.tileSize;
    const float nudge = ApproachNudge(ts);
    float best = 1e30f;
    bool found = false;
    auto consider = [&](int r, int c, float sx, float sy) {
        if (!g.map.IsWalkableTile(r, c)) return;
        const Waypoint p = { (static_cast<float>(c) + 0.5f) * ts, (static_cast<float>(r) + 0.5f) * ts };
        float crowd = 0.0f;
        for (const auto& o : g.units) {
            if (o.id == u.id || !o.IsAlive()) continue;
            if (std::hypot(o.x - p.x, o.y - p.y) < ts * 0.5f || (o.hasMoveGoal && std::hypot(o.moveGoal.x - p.x, o.moveGoal.y - p.y) < ts * 0.5f)) crowd += 1.0f;
        }
        const Waypoint q = { p.x + sx * nudge, p.y + sy * nudge };
        if (!g.map.CanBoxStandAt(q.x, q.y, kPathClearance)) return;
        const float score = std::hypot(p.x - u.x, p.y - u.y) + crowd * ts * 2.0f;
        if (score < best) {
            best = score;
            out = q;
            found = true;
        }
    };
    for (int c = fp.col; c < fp.col + fp.w; ++c) { consider(fp.row - 1, c, 0.0f, 1.0f); consider(fp.row + fp.h, c, 0.0f, -1.0f); }
    for (int r = fp.row; r < fp.row + fp.h; ++r) { consider(r, fp.col - 1, 1.0f, 0.0f); consider(r, fp.col + fp.w, -1.0f, 0.0f); }
    consider(fp.row - 1, fp.col - 1, 1.0f, 1.0f);
    consider(fp.row - 1, fp.col + fp.w, -1.0f, 1.0f);
    consider(fp.row + fp.h, fp.col - 1, 1.0f, -1.0f);
    consider(fp.row + fp.h, fp.col + fp.w, -1.0f, -1.0f);
    return found;
}
unsigned CargoOf(const Unit& u) { return CargoBit(u.carryKind, u.carryMeat); }
Building* FindNearestDepot(GameState& g, Team team, float x, float y, unsigned cargo) {
    Building* best = nullptr;
    float bestDist = 1e30f;
    for (auto& b : g.buildings) {
        if (!IsUsableDepot(&b, team, cargo)) continue;
        const float d = b.fp.DistanceToPoint(x, y);
        if (d < bestDist) { bestDist = d; best = &b; }
    }
    return best;
}
ResourceNode* FindNearestMine(GameState& g, float x, float y, float radius) {
    return FindNearestResource(g, x, y, radius, ResourceKind::Gold);
}
ResourceNode* FindNearestResource(GameState& g, float x, float y, float radius, ResourceKind kind) {
    ResourceNode* best = nullptr;
    float bestDist = radius;
    for (auto& n : g.resources) {
        if (n.Depleted() || n.kind != kind) continue;
        const float d = n.fp.DistanceToPoint(x, y);
        if (d <= bestDist) { bestDist = d; best = &n; }
    }
    return best;
}
