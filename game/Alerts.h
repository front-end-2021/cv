#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include "Common.h"
struct GameState;
constexpr float kAlertLifetime = 5.0f;
constexpr float kAlertMergeRadius = 384.0f;
constexpr float kAlertBannerTime = 3.0f;
constexpr std::size_t kMaxAlerts = 8;
constexpr float kAlertPingPeriod = 1.0f;
constexpr float kAlertEdgeMargin = 24.0f;
struct AttackAlert {
    float x = 0.0f;
    float y = 0.0f;
    float age = 0.0f;
    int hits = 1;
    bool building = false;
};
inline float AlertPhase(const AttackAlert& a) {
    const float t = a.age / kAlertPingPeriod;
    return t - std::floor(t);
}
inline float AlertFade(const AttackAlert& a) {
    return std::clamp(1.0f - a.age / kAlertLifetime, 0.0f, 1.0f);
}
void RegisterAttackAlert(GameState& g, float x, float y, bool isBuilding, EntityId victim = kNoEntity);
void UpdateAlerts(GameState& g, float dt);
void ClearAlerts(GameState& g);
bool FocusCameraOnLastAlert(GameState& g, int windowW, int windowH);
// Phe ta đang bị đánh: còn cảnh báo chưa tắt và ở chỗ bị đánh gần nhất vẫn còn lính sống.
bool IsPlayerUnderAttack(const GameState& g);
struct AlertMarker {
    bool onScreen = false;
    float x = 0.0f;
    float y = 0.0f;
    float dirX = 0.0f;
    float dirY = 0.0f;
};
AlertMarker ComputeAlertMarker(const AttackAlert& a, float camX, float camY, float viewW, float viewH, float margin);
