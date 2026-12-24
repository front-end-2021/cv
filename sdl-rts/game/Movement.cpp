#include "game/Movement.h"
#include <algorithm>
#include <cmath>
#include "game/PathService.h"
namespace {
    constexpr float kStuckWindow = 0.5f;
    constexpr float kStuckProgressRatio = 0.3f;
    constexpr float kHardStuckDist = 4.0f;
    constexpr int kHardStuckWindowsToAct = 3;
    constexpr int kNearGoalPoorWindows = 2;
    constexpr int kPoorWindowsToAct = 6;
    constexpr float kArriveSlack = 2.0f * kSquareSize;
    constexpr int kMaxUnstick = 2;
    constexpr int kBlockedTicksToRepath = 4;
    constexpr float kWaypointReach = kSquareSize;
    constexpr float kBumpFraction = 0.25f;
    constexpr int kUnitBlockTicksToRepath = 3;
    constexpr float kAvoidCooldown = 0.4f;
    constexpr int kAvoidsBeforePass = 3;
    constexpr float kAvoidMemory = 2.5f;
    constexpr float kGhostAfterInCombat = 0.8f;
    constexpr float kGhostAfter = 5.0f;
    constexpr float kJobBlockedGiveUp = 1.0f;
    constexpr int kJobSoftFailuresBeforeGhost = 2;
    constexpr float kAvoidEpisodeLimit = 6.0f;
    constexpr float kGhostTime = 1.8f;
    constexpr float kCrowdedGoalRadius = 4.0f * kSquareSize;
    constexpr float kTouchSlop = 0.25f;
    enum class StepResult { Full, Partial, None };
    StepResult StepTo(const TileMap& map, Unit& u, float nx, float ny) {
        if (!CanStandAt(map, u.naval, u.x, u.y)) { u.x = nx; u.y = ny; return StepResult::Full; }
        if (CanStandAt(map, u.naval, nx, ny)) { u.x = nx; u.y = ny; return StepResult::Full; }
        bool moved = false;
        if (nx != u.x && CanStandAt(map, u.naval, nx, u.y)) { u.x = nx; moved = true; }
        if (ny != u.y && CanStandAt(map, u.naval, u.x, ny)) { u.y = ny; moved = true; }
        return moved ? StepResult::Partial : StepResult::None;
    }
    float UnitClearFraction(const GameState& g, const Unit& u, float dx, float dy, const Unit*& blocker) {
        blocker = nullptr;
        const float a = dx * dx + dy * dy;
        if (a < 1e-9f) return 1.0f;
        const float cx = u.HitCenterX(), cy = u.HitCenterY();
        float best = 1.0f;
        for (const Unit& o : g.units) {
            if (&o == &u || !o.IsAlive() || o.naval != u.naval) continue;
            const float minDist = (u.hitSize + o.hitSize) * 0.5f;
            const float hx = u.hullX + o.hullX, hy = u.hullY + o.hullY;
            const float rx = cx - o.HitCenterX(), ry = cy - o.HitCenterY();
            const float px = rx - std::clamp(rx, -hx, hx);
            const float py = ry - std::clamp(ry, -hy, hy);
            if (std::abs(px) > minDist + std::abs(dx) + 1.0f || std::abs(py) > minDist + std::abs(dy) + 1.0f) continue;
            const float b = px * dx + py * dy;
            if (b >= 0.0f) continue;
            const float c = px * px + py * py - minDist * minDist;
            float t = 0.0f;
            if (c > 0.0f) {
                const float disc = b * b - a * c;
                if (disc < 0.0f) continue;
                t = std::max(0.0f, (-b - std::sqrt(disc)) / a);
                if (t >= 1.0f) continue;
            }
            if (t < best) { best = t; blocker = &o; }
        }
        return best;
    }
    const Unit* NewlyOverlapping(const GameState& g, const Unit& u, float ox, float oy) {
        const float cx = u.HitCenterX(), cy = u.HitCenterY();
        const float shiftX = u.x - ox, shiftY = u.y - oy;
        for (const Unit& o : g.units) {
            if (&o == &u || !o.IsAlive() || o.naval != u.naval) continue;
            const float minDist = (u.hitSize + o.hitSize) * 0.5f;
            const float qx = o.HitCenterX(), qy = o.HitCenterY();
            const float hx = u.hullX + o.hullX, hy = u.hullY + o.hullY;
            auto gap = [&](float dx, float dy) { return std::hypot(std::max(0.0f, std::abs(dx) - hx), std::max(0.0f, std::abs(dy) - hy)); };
            const float nowD = gap(cx - qx, cy - qy);
            if (nowD >= minDist - kTouchSlop) continue;
            const float beforeD = gap(cx - shiftX - qx, cy - shiftY - qy);
            if (nowD < beforeD - 1e-3f) return &o;
        }
        return nullptr;
    }
    bool TrySqueeze(GameState& g, Unit& u, float nx, float ny, const Unit& blocker) {
        const float mx = nx - u.x, my = ny - u.y;
        const float len = std::hypot(mx, my);
        if (len < 1e-4f) return false;
        float cx = u.HitCenterX() - blocker.HitCenterX(), cy = u.HitCenterY() - blocker.HitCenterY();
        const float cl = std::hypot(cx, cy);
        if (cl < 1e-3f) return false;
        cx /= cl; cy /= cl;
        const float ax = -cy, ay = cx;
        const float along = (mx * ax + my * ay) / len;
        float tx = ax, ty = ay;
        if (std::abs(along) > 0.2f) {
            if (along < 0.0f) { tx = -ax; ty = -ay; }
        }
        else {
            const float rx = -my / len, ry = mx / len;
            if (rx * ax + ry * ay < 0.0f) { tx = -ax; ty = -ay; }
        }
        const float step = len * 0.8f;
        const Unit* other = nullptr;
        const float f = UnitClearFraction(g, u, tx * step, ty * step, other);
        if (f < 0.5f) return false;
        const float ox = u.x, oy = u.y;
        if (StepTo(g.map, u, ox + tx * step * f, oy + ty * step * f) == StepResult::None) return false;
        if (NewlyOverlapping(g, u, ox, oy)) { u.x = ox; u.y = oy; return false; }
        return std::hypot(u.x - ox, u.y - oy) > 0.2f;
    }
    StepResult StepToAvoidingUnits(GameState& g, Unit& u, float nx, float ny, const Unit*& blocker, bool& bumped, bool& squeezed) {
        bumped = false;
        squeezed = false;
        blocker = nullptr;
        if (u.ghostTimer > 0.0f) return StepTo(g.map, u, nx, ny);
        const float t = UnitClearFraction(g, u, nx - u.x, ny - u.y, blocker);
        bumped = (blocker != nullptr && t < kBumpFraction);
        if (bumped && u.squeezeTimer > 0.0f && TrySqueeze(g, u, nx, ny, *blocker)) {
            bumped = false;
            squeezed = true;
            return StepResult::Partial;
        }
        if (t < 1e-4f) return StepResult::None;
        const float ox = u.x, oy = u.y;
        StepResult r = StepTo(g.map, u, ox + (nx - ox) * t, oy + (ny - oy) * t);
        if (r == StepResult::None) return r;
        if (const Unit* hit = NewlyOverlapping(g, u, ox, oy)) {
            u.x = ox; u.y = oy;
            blocker = hit;
            bumped = true;
            return StepResult::None;
        }
        return (t < 1.0f && r == StepResult::Full) ? StepResult::Partial : r;
    }
    bool IsWorkMove(const Unit& u) { return u.job.kind != JobKind::None && u.job.moveIssued; }
    float BlockedLimit(const Unit& u) {
        return u.HasTarget() ? kGhostAfterInCombat : IsWorkMove(u) ? kJobBlockedGiveUp : kGhostAfter;
    }
    void OnBlockedTooLong(Unit& u) {
        u.unitBlockTime = 0.0f;
        u.unitBlockTicks = 0;
        if (IsWorkMove(u) && u.job.softFailures < kJobSoftFailuresBeforeGhost) {
            u.job.blockedByUnits = true;
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            u.CancelPathRequest();
        }
        else if (u.hasMoveGoal && !IsWorkMove(u) && std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y) <= kCrowdedGoalRadius) {
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            u.CancelPathRequest();
        }
        else {
            u.ghostTimer = kGhostTime;
        }
    }
    void HandleBump(GameState& g, Unit& u, const Unit& blocker) {
        u.avoidTimer = kAvoidMemory;
        u.bumpId = blocker.id;
        u.RememberBump(blocker.id);
        if (u.pathPending || u.avoidCooldown > 0.0f) return;
        const bool mutual = blocker.unitBlockTicks > 0 && blocker.bumpId == u.id && (!blocker.path.empty() || blocker.pathPending);
        if (mutual && blocker.id > u.id) return;
        if (u.hasMoveGoal && !IsWorkMove(u)) {
            const float toGoal = std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y);
            const bool blockerStill = blocker.path.empty() && !blocker.pathPending;
            const bool goalTaken = blockerStill && toGoal <= kCrowdedGoalRadius &&
                std::hypot(blocker.x - u.moveGoal.x, blocker.y - u.moveGoal.y) <= kArriveSlack;
            if (toGoal <= kArriveSlack || goalTaken) {
                u.path.clear();
                u.hasMoveGoal = false;
                u.unstickCount = 0;
                u.CancelPathRequest();
                return;
            }
        }
        if (u.avoidCount >= kAvoidsBeforePass) {
            u.avoidCount = 0;
            u.unitBlockTime = 0.0f;
            u.unitBlockTicks = 0;
            u.ghostTimer = kGhostTime;
            return;
        }
        if (u.hasMoveGoal) {
            ++u.avoidCount;
            u.avoidCooldown = kAvoidCooldown;
            RequestPath(g, u, u.moveGoal.x, u.moveGoal.y, PathPurpose::Unstick);
        }
        else if (u.HasTarget()) {
            const Entity* target = g.FindTarget(u.attackTargetId);
            if (!target || !target->IsAlive()) return;
            const float gx = target->IsStructure() ? u.chaseGoalX : target->x;
            const float gy = target->IsStructure() ? u.chaseGoalY : target->y;
            ++u.avoidCount;
            u.avoidCooldown = kAvoidCooldown;
            RequestPath(g, u, gx, gy, PathPurpose::Chase);
            u.chaseGoalX = gx;
            u.chaseGoalY = gy;
            u.repathTimer = 0.25f;
        }
    }
    void RepathOrGiveUp(GameState& g, Unit& u) {
        if (u.pathPending) return;
        if (u.unstickCount >= kMaxUnstick) {
            u.path.clear();
            u.hasMoveGoal = false;
            u.unstickCount = 0;
            return;
        }
        ++u.unstickCount;
        RequestPath(g, u, u.moveGoal.x, u.moveGoal.y, PathPurpose::Unstick);
    }
    void HandleStuck(GameState& g, Unit& u, bool nearGoalCountsAsArrived) {
        if (u.hasMoveGoal) {
            const float toGoal = std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y);
            if (nearGoalCountsAsArrived && toGoal <= kArriveSlack) {
                u.path.clear();
                u.hasMoveGoal = false;
                u.unstickCount = 0;
                u.CancelPathRequest();
                return;
            }
            RepathOrGiveUp(g, u);
        }
        else {
            u.path.clear();
            u.repathTimer = 0.0f;
        }
    }
    void MonitorProgress(GameState& g, Unit& u, float dt) {
        if (u.path.empty() || u.state == UnitState::Attack) {
            u.ResetProgressMonitor();
            return;
        }
        u.stuckTimer += dt;
        if (u.stuckTimer < kStuckWindow) return;
        const float moved = std::hypot(u.x - u.stuckRefX, u.y - u.stuckRefY);
        const float expected = u.MoveSpeed * u.stuckTimer;
        u.stuckTimer = 0.0f;
        u.stuckRefX = u.x;
        u.stuckRefY = u.y;
        if (moved >= expected * kStuckProgressRatio) {
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            u.unstickCount = 0;
            return;
        }
        if (u.unitBlockTicks > 0 || u.unitBlockTime > 0.0f || u.squeezeTimer > 0.0f || u.ghostTimer > 0.0f) {
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            return;
        }
        ++u.poorWindows;
        u.hardStuckWindows = (moved < kHardStuckDist) ? u.hardStuckWindows + 1 : 0;
        if (u.hasMoveGoal && u.path.size() <= 2 && u.poorWindows >= kNearGoalPoorWindows &&
            std::hypot(u.moveGoal.x - u.x, u.moveGoal.y - u.y) <= kArriveSlack) {
            HandleStuck(g, u, true);
            return;
        }
        if (u.hardStuckWindows >= kHardStuckWindowsToAct || u.poorWindows >= kPoorWindowsToAct) {
            u.hardStuckWindows = 0;
            u.poorWindows = 0;
            HandleStuck(g, u, true);
        }
    }
}
void MoveUnitAlongPath(GameState& g, Unit& u, float dt) {
    if (u.state == UnitState::Dead) return;
    u.avoidTimer = std::max(0.0f, u.avoidTimer - dt);
    if (u.avoidTimer <= 0.0f && u.bumpHistory[0] != kNoEntity) u.ClearBumpMemory();
    u.avoidCooldown = std::max(0.0f, u.avoidCooldown - dt);
    u.ghostTimer = std::max(0.0f, u.ghostTimer - dt);
    u.squeezeTimer = std::max(0.0f, u.squeezeTimer - dt);
    if (u.avoidTimer > 0.0f && !u.path.empty()) {
        u.avoidEpisode += dt;
        if (u.avoidEpisode >= kAvoidEpisodeLimit) { u.avoidEpisode = 0.0f; OnBlockedTooLong(u); }
    }
    else {
        u.avoidEpisode = 0.0f;
    }
    if (u.state != UnitState::Attack && !u.path.empty()) {
        float budget = u.MoveSpeed * dt;
        bool refused = false;
        bool bumped = false;
        bool squeezed = false;
        const Unit* blocker = nullptr;
        for (int guard = 0; guard < 8 && budget > 0.0f && !u.path.empty(); ++guard) {
            const Waypoint wp = u.path.front();
            const float dx = wp.x - u.x;
            const float dy = wp.y - u.y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (u.path.size() > 1 && dist > budget && dist <= kWaypointReach) {
                const Waypoint& next = *(u.path.begin() + 1);
                const Unit* shortcutBlocker = nullptr;
                if (HasClearLine(g.map, u.naval, u.x, u.y, next.x, next.y) &&
                    (u.ghostTimer > 0.0f || UnitClearFraction(g, u, next.x - u.x, next.y - u.y, shortcutBlocker) >= 1.0f)) {
                    u.path.pop_front();
                    continue;
                }
            }
            if (dist <= budget) {
                const StepResult r = StepToAvoidingUnits(g, u, wp.x, wp.y, blocker, bumped, squeezed);
                if (r == StepResult::Full) {
                    budget -= dist;
                    u.path.pop_front();
                    continue;
                }
                refused = (r == StepResult::None) && !bumped;
            }
            else {
                const float k = budget / dist;
                refused = (StepToAvoidingUnits(g, u, u.x + dx * k, u.y + dy * k, blocker, bumped, squeezed) == StepResult::None) && !bumped;
            }
            break;
        }
        u.blockedTicks = refused ? u.blockedTicks + 1 : 0;
        if (u.blockedTicks >= kBlockedTicksToRepath) {
            u.blockedTicks = 0;
            HandleStuck(g, u, false);
        }
        if (bumped && blocker) {
            ++u.unitBlockTicks;
            u.unitBlockTime += dt;
            u.bumpId = blocker->id;
            if (u.unitBlockTicks >= kUnitBlockTicksToRepath) HandleBump(g, u, *blocker);
            if (u.unitBlockTime >= BlockedLimit(u)) OnBlockedTooLong(u);
        }
        else if (squeezed && blocker) {
            u.unitBlockTicks = 0;
            u.unitBlockTime += dt;
            if (u.unitBlockTime >= BlockedLimit(u)) OnBlockedTooLong(u);
        }
        else {
            u.unitBlockTicks = 0;
            u.unitBlockTime = 0.0f;
        }
    }
    else {
        u.blockedTicks = 0;
        u.unitBlockTicks = 0;
        u.unitBlockTime = 0.0f;
    }
    MonitorProgress(g, u, dt);
    if (u.hasMoveGoal && u.path.empty() && !u.pathPending && !u.HasTarget()) {
        u.hasMoveGoal = false;
        u.unstickCount = 0;
    }
}
