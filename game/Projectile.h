#pragma once
#include "../Common.h"
#include "entity/Team.h"

struct GameState;
class Unit;

// Đạn của đơn vị đánh xa (Unit::IsRanged, khóa `projectile` trong Data/units.txt).
//
// Ở khung trúng đòn, lính đánh xa không gây sát thương ngay mà bắn ra một viên đạn (FireProjectile). Đạn bay thẳng
// với tốc độ cố định và BÁM theo mục tiêu (mục tiêu chạy thì đạn đổi hướng theo), tới nơi mới gây sát thương
// (ApplyHit, giống hệt đòn đánh gần). Mục tiêu chết / biến mất trước khi đạn tới thì đạn bay nốt tới chỗ cuối cùng
// thấy nó rồi rơi, không trúng ai khác. Kẻ bắn chết giữa chừng thì đạn đã bắn vẫn trúng.
// Giới hạn: đạn bay xuyên qua tường / công trình (không chặn đường đạn), không trúng nhầm người đứng giữa đường.
struct Projectile {
    Team team = Team::Player;          // phe kẻ bắn
    EntityId shooterId = kNoEntity;    // kẻ bắn: nạn nhân dùng để đánh trả (như đòn đánh gần)
    EntityId targetId = kNoEntity;
    int damage = 0;
    float speed = 0.0f;                // pixel/giây
    float x = 0.0f, y = 0.0f;          // vị trí hiện tại
    float prevX = 0.0f, prevY = 0.0f;  // vị trí tick trước (nội suy khi vẽ)
    float aimX = 0.0f, aimY = 0.0f;    // chỗ đang bay tới: tâm HIT BOX của mục tiêu ở tick gần nhất còn thấy nó
    float life = 0.0f;                 // giây đã bay; quá kProjectileMaxLife thì tự rơi
    bool done = false;                 // đã trúng / đã rơi: xóa cuối tick

    float RenderX(float alpha) const { return prevX + (x - prevX) * alpha; }
    float RenderY(float alpha) const { return prevY + (y - prevY) * alpha; }
};

constexpr float kProjectileMaxLife = 4.0f;

// Gây một đòn trúng `target` (cả đánh gần lẫn đạn tới nơi): trừ máu (nạn nhân nhớ attackerId để đánh trả), phe ta bị
// đánh trúng thì ghi cảnh báo (game/Alerts.h), ghi log khi hạ gục.
void ApplyHit(GameState& g, EntityId attackerId, Team attackerTeam, int damage, Unit& target);

// Bắn một viên đạn từ `shooter` tới `target` (gọi ở khung trúng đòn của lính đánh xa).
void FireProjectile(GameState& g, const Unit& shooter, const Unit& target);

// Một tick cho mọi viên đạn: ghi nhớ vị trí cũ, bay, trúng thì gây sát thương, xóa đạn đã xong.
void UpdateProjectiles(GameState& g, float dt);