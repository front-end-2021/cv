#include "game/Alerts.h"
#include <algorithm>
#include <cmath>
#include "game/GameState.h"
#include "game/Minimap.h"

void RegisterAttackAlert(GameState& g, float x, float y, bool isBuilding) {
    if (!std::isfinite(x) || !std::isfinite(y)) return;

    g.hasLastAlert = true;
    g.lastAlertPos = { x, y };

    // Gộp vào cảnh báo đang sống ở gần đó (nếu có nhiều cái thì lấy cái gần nhất).
    AttackAlert* nearest = nullptr;
    float bestDist = kAlertMergeRadius;
    for (auto& a : g.alerts) {
        const float d = std::hypot(a.x - x, a.y - y);
        if (d <= bestDist) { bestDist = d; nearest = &a; }
    }
    if (nearest) {
        nearest->x = x;             // dời về chỗ vừa bị đánh: trận đánh đang lan đi đâu thì vòng nháy theo tới đó
        nearest->y = y;
        nearest->age = 0.0f;
        ++nearest->hits;
        nearest->building = nearest->building || isBuilding;
        return;
    }

    // Cảnh báo mới. Đầy chỗ thì bỏ cái cũ nhất.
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
    g.alertText.clear();
    g.alertTextTimer = 0.0f;
}

bool FocusCameraOnLastAlert(GameState& g, int windowW, int windowH) {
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
    if (!(viewW > 0.0f) || !(viewH > 0.0f)) return m;   // không có vùng nào nhìn thấy: không vẽ gì (onScreen = false, hướng 0)

    if (sx >= 0.0f && sx < viewW && sy >= 0.0f && sy < viewH) {
        m.onScreen = true;
        m.x = sx;
        m.y = sy;
        return m;
    }

    // Ngoài vùng nhìn thấy: tia từ tâm vùng tới cảnh báo cắt hình chữ nhật thu vào `margin` ở đâu thì đặt mũi tên ở đó.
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
