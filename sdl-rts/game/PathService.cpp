#include "game/PathService.h"
#include <algorithm>
#include <cmath>
#include "Pathfinder.h"
#include "ShipPathfinder.h"
#include "game/Ai.h"
bool CanStandAt(const TileMap& map, bool naval, float x, float y, float boxSize) {
    return naval ? ShipPathfinder::CanStandAt(map, x, y, boxSize) : map.CanBoxStandAt(x, y, boxSize);
}
bool HasClearLine(const TileMap& map, bool naval, float x0, float y0, float x1, float y1) {
    return naval ? ShipPathfinder::HasLineOfSight(map, x0, y0, x1, y1) : Pathfinder::HasLineOfSight(map, x0, y0, x1, y1);
}
namespace {
    PathResult FindFor(const GameState& g, const Unit& u, const PathRequest& req, const std::vector<PathObstacle>& obstacles = {}) {
        if (u.naval) return ShipPathfinder::Find(g.map, u.x, u.y, req.goalX, req.goalY, obstacles);
        return obstacles.empty() ? Pathfinder::Find(g.map, u.x, u.y, req.goalX, req.goalY)
            : Pathfinder::Find(g.map, u.x, u.y, req.goalX, req.goalY, obstacles);
    }
    bool Stationary(const Unit& o) {
        return (o.path.empty() && !o.pathPending) || o.state == UnitState::Attack || o.unitBlockTicks > 0;
    }
    void CollectObstacles(const GameState& g, const Unit& u, const PathRequest& req, bool withSidePhantom, std::vector<PathObstacle>& out) {
        out.clear();
        const EntityId ignore = (req.purpose == PathPurpose::Chase) ? u.attackTargetId : kNoEntity;
        const Unit* bump = (u.bumpId != kNoEntity) ? g.FindUnit(u.bumpId) : nullptr;
        if (bump && !bump->IsAlive()) bump = nullptr;
        const auto radiusFor = [&](const Unit& o) { return (u.hitSize + o.hitSize) * 0.5f + std::max(o.hullX, o.hullY) + kAvoidMargin; };
        std::vector<std::pair<float, const Unit*>> near;
        for (const Unit& o : g.units) {
            if (o.id == u.id || !o.IsAlive() || o.id == ignore || &o == bump || o.naval != u.naval) continue;
            if (!Stationary(o)) continue;
            const float d = std::hypot(o.x - u.x, o.y - u.y);
            if (d <= kAvoidScanRadius) near.push_back({ d, &o });
        }
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second->id < b.second->id; });
        if (bump) out.push_back({ bump->x, bump->y, radiusFor(*bump) });
        for (const EntityId hid : u.bumpHistory) {
            if (hid == kNoEntity || hid == u.id || hid == ignore || (bump && hid == bump->id)) continue;
            const Unit* h = g.FindUnit(hid);
            if (h && h->IsAlive() && Stationary(*h)) out.push_back({ h->x, h->y, radiusFor(*h) });
        }
        for (const auto& p : near) {
            if (std::any_of(out.begin(), out.end(), [&](const PathObstacle& ob) { return ob.x == p.second->x && ob.y == p.second->y; })) continue;
            if (static_cast<int>(out.size()) >= kAvoidMaxObstacles) break;
            out.push_back({ p.second->x, p.second->y, radiusFor(*p.second) });
        }
        if (withSidePhantom && bump) {
            float hx = req.goalX - u.x, hy = req.goalY - u.y;
            if (!u.path.empty()) { hx = u.path.front().x - u.x; hy = u.path.front().y - u.y; }
            const float len = std::hypot(hx, hy);
            if (len > 0.001f) {
                hx /= len; hy /= len;
                out.push_back({ bump->x + hy * kAvoidSideOffset, bump->y - hx * kAvoidSideOffset, radiusFor(*bump) });
            }
        }
    }
    float PathLength(float x, float y, const std::vector<Waypoint>& pts) {
        float len = 0.0f;
        for (const Waypoint& p : pts) { len += std::hypot(p.x - x, p.y - y); x = p.x; y = p.y; }
        return len;
    }
    void ApplyPathResult(GameState& g, Unit& u, const PathRequest& req, PathResult& res, bool avoidFailed) {
        u.pathPending = false;
        if (avoidFailed) {
            u.squeezeTimer = kAvoidSqueezeTime;
            return;
        }
        std::vector<Waypoint>& pts = res.points;
        std::size_t skip = 0;
        while (skip < pts.size() && std::hypot(pts[skip].x - u.x, pts[skip].y - u.y) < 1.0f) ++skip;
        pts.erase(pts.begin(), pts.begin() + static_cast<std::ptrdiff_t>(skip));
        switch (req.purpose) {
        case PathPurpose::Move:
        case PathPurpose::Unstick:
            if (!u.hasMoveGoal) return;
            if (pts.empty()) {
                u.path.clear();
                u.hasMoveGoal = false;
            }
            else {
                u.path.assign(std::move(pts));
                u.ResetProgressMonitor();
            }
            break;
        case PathPurpose::Chase: {
            const Entity* target = g.FindTarget(u.attackTargetId);
            if (!u.HasTarget() || !target || !target->IsAlive()) return;
            if (u.InAttackRange(*target)) return;
            if (pts.empty()) {
                u.unreachableTargetId = u.attackTargetId;
                u.unreachableTimer = kUnreachableMemory;
                u.ClearTarget();
            }
            else {
                u.path.assign(std::move(pts));
                u.ResetProgressMonitor();
            }
            break;
        }
        }
    }
}
void RequestPath(GameState& g, Unit& u, float goalX, float goalY, PathPurpose purpose) {
    ++u.pathTicket;
    u.pathPending = true;
    g.pathQueue.push_back({ u.id, goalX, goalY, u.pathTicket, purpose, u.avoidTimer > 0.0f });
}
void OrderMoveTo(GameState& g, Unit& u, float goalX, float goalY) {
    u.StartMoveOrder(goalX, goalY);
    RequestPath(g, u, goalX, goalY, PathPurpose::Move);
}
void OrderAttackMoveTo(GameState& g, Unit& u, float goalX, float goalY) {
    OrderMoveTo(g, u, goalX, goalY);
    u.EnterAttackMove(goalX, goalY);
}
void ProcessPathRequests(GameState& g) {
    int served = 0;
    int nodes = 0;
    while (!g.pathQueue.empty()) {
        if (served > 0 && (served >= kMaxPathRequestsPerTick || nodes >= kPathNodeBudgetPerTick)) break;
        const PathRequest req = g.pathQueue.front();
        g.pathQueue.pop_front();
        Unit* u = g.FindUnit(req.unit);
        if (!u || !u->IsAlive() || !u->pathPending || u->pathTicket != req.ticket) continue;
        PathResult res;
        bool avoidFailed = false;
        if (req.avoidUnits) {
            std::vector<PathObstacle> obstacles;
            CollectObstacles(g, *u, req, true, obstacles);
            res = FindFor(g, *u, req, obstacles);
            nodes += std::max(1, res.expanded);
            if (res.partial || res.points.empty()) {
                CollectObstacles(g, *u, req, false, obstacles);
                res = FindFor(g, *u, req, obstacles);
            }
            if (res.points.empty()) {
                avoidFailed = true;
            }
            else if (res.partial) {
                const Waypoint& end = res.points.back();
                if (req.purpose != PathPurpose::Chase ||
                    std::hypot(end.x - req.goalX, end.y - req.goalY) > std::hypot(u->x - req.goalX, u->y - req.goalY) - kAvoidPartialGain) avoidFailed = true;
            }
            else {
                const PathResult plain = FindFor(g, *u, req);
                nodes += std::max(1, plain.expanded);
                if (!plain.points.empty() &&
                    PathLength(u->x, u->y, res.points) > PathLength(u->x, u->y, plain.points) * kAvoidDetourRatio + kAvoidDetourSlack) {
                    avoidFailed = true;
                }
            }
        }
        else {
            res = FindFor(g, *u, req);
        }
        nodes += std::max(1, res.expanded);
        ++served;
        ApplyPathResult(g, *u, req, res, avoidFailed);
    }
}
