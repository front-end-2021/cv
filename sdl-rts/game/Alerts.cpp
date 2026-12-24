#include "game/Alerts.h"
#include <algorithm>
#include <cmath>
#include "game/GameState.h"
#include "game/Minimap.h"
namespace {
    bool LastAlertStillMatters(const GameState& g) {
        if (g.lastAlertUntracked || g.lastAlertVictims.empty()) return true;
        for (EntityId id : g.lastAlertVictims) {
            const Entity* victim = g.FindTarget(id);
            if (victim && victim->IsAlive()) return true;
        }
        return false;
    }
}
void RegisterAttackAlert(GameState& g, float x, float y, bool isBuilding, EntityId victim) {
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    const bool samePlace = g.hasLastAlert && std::hypot(g.lastAlertPos.x - x, g.lastAlertPos.y - y) <= kAlertMergeRadius;
    if (!samePlace) {
        g.lastAlertVictims.clear();
        g.lastAlertUntracked = false;
    }
    if (victim == kNoEntity) g.lastAlertUntracked = true;
    else if (std::find(g.lastAlertVictims.begin(), g.lastAlertVictims.end(), victim) == g.lastAlertVictims.end()) g.lastAlertVictims.push_back(victim);
    g.hasLastAlert = true;
    g.lastAlertPos = { x, y };
    AttackAlert* nearest = nullptr;
    float bestDist = kAlertMergeRadius;
    for (auto& a : g.alerts) {
        const float d = std::hypot(a.x - x, a.y - y);
        if (d <= bestDist) { bestDist = d; nearest = &a; }
    }
    if (nearest) {
        nearest->x = x;
        nearest->y = y;
        nearest->age = 0.0f;
        ++nearest->hits;
        nearest->building = nearest->building || isBuilding;
        return;
    }
    if (g.alerts.size() >= kMaxAlerts) {
        auto oldest = std::max_element(g.alerts.begin(), g.alerts.end(),
            [](const AttackAlert& a, const AttackAlert& b) { return a.age < b.age; });
        g.alerts.erase(oldest);
    }
    AttackAlert a;
    a.x = x;
    a.y = y;
    a.building = isBuilding;
    g.alerts.push_back(a);
    g.alertText = isBuilding ? "Your building is under attack!" : "Your units are under attack!";
    g.alertTextTimer = kAlertBannerTime;
}
void UpdateAlerts(GameState& g, float dt) {
    if (dt < 0.0f) dt = 0.0f;
    for (auto& a : g.alerts) a.age += dt;
    g.alerts.erase(std::remove_if(g.alerts.begin(), g.alerts.end(),
        [](const AttackAlert& a) { return a.age >= kAlertLifetime; }), g.alerts.end());
    g.alertTextTimer = std::max(0.0f, g.alertTextTimer - dt);
}
void ClearAlerts(GameState& g) {
    g.alerts.clear();
    g.hasLastAlert = false;
    g.lastAlertPos = { 0.0f, 0.0f };
    g.lastAlertVictims.clear();
    g.lastAlertUntracked = false;
    g.alertText.clear();
    g.alertTextTimer = 0.0f;
}
bool IsPlayerUnderAttack(const GameState& g) {
    return !g.alerts.empty() && g.hasLastAlert && LastAlertStillMatters(g);
}
bool FocusCameraOnLastAlert(GameState& g, int windowW, int windowH) {
    if (g.hasLastAlert && !LastAlertStillMatters(g)) {
        g.hasLastAlert = false;
        g.lastAlertVictims.clear();
    }
    if (!g.hasLastAlert) {
        g.Notify("No recent attacks");
        return false;
    }
    CenterCameraOn(g, g.lastAlertPos.x, g.lastAlertPos.y, windowW, windowH);
    return true;
}
AlertMarker ComputeAlertMarker(const AttackAlert& a, float camX, float camY, float viewW, float viewH, float margin) {
    AlertMarker m;
    const float sx = a.x - camX;
    const float sy = a.y - camY;
    if (!(viewW > 0.0f) || !(viewH > 0.0f)) return m;
    if (sx >= 0.0f && sx < viewW && sy >= 0.0f && sy < viewH) {
        m.onScreen = true;
        m.x = sx;
        m.y = sy;
        return m;
    }
    const float cx = viewW * 0.5f;
    const float cy = viewH * 0.5f;
    const float dx = sx - cx;
    const float dy = sy - cy;
    const float len = std::hypot(dx, dy);
    if (!(len > 1e-4f)) return m;
    m.dirX = dx / len;
    m.dirY = dy / len;
    const float inset = std::clamp(margin, 0.0f, std::min(cx, cy));
    const float hx = cx - inset;
    const float hy = cy - inset;
    const float tx = std::abs(m.dirX) > 1e-6f ? hx / std::abs(m.dirX) : 1e30f;
    const float ty = std::abs(m.dirY) > 1e-6f ? hy / std::abs(m.dirY) : 1e30f;
    const float t = std::min(tx, ty);
    m.x = cx + m.dirX * t;
    m.y = cy + m.dirY * t;
    return m;
}
