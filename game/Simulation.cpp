#include "game/Simulation.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Ai.h"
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
    // Đòn đánh gần trúng nếu ở khung trúng đòn mục tiêu còn cách (cạnh - cạnh) không quá Range + chừng này; chạy xa hơn thì trượt.
    constexpr float kMeleeDodgeSlack = 24.0f;

    // Một tick logic cho một Unit (cả hai phe): lệnh tấn công -> di chuyển -> state machine.
    // Con trỏ `target` tra từ ID chỉ sống trong hàm này (vector units không đổi kích thước giữa chừng).
    void UpdateUnit(GameState& g, Unit& u, float dt) {
        u.hurtTimer = std::max(0.0f, u.hurtTimer - dt);

        // 0. Đã chết (hoặc vừa hết máu): chỉ chạy animation chết.
        if (u.state == UnitState::Dead || !u.IsAlive()) {
            u.UpdateState(dt, nullptr, false);
            return;
        }
        if (u.grudgeTimer > 0.0f) {
            u.grudgeTimer -= dt;
            if (u.grudgeTimer <= 0.0f) u.lastAttackerId = kNoEntity; // hết hạn đánh trả
        }

        // 1. Lệnh tấn công: mục tiêu chết/biến mất thì hết lệnh; ngoài tầm thì xin đường đuổi theo.
        Unit* target = g.FindUnit(u.attackTargetId);
        if (u.HasTarget() && (!target || !target->IsAlive())) {
            u.ClearTarget();
            target = nullptr;
        }
        // 1b. Lính đánh xa bị áp sát: lùi lại giữ khoảng cách (game/Ai.h).
        UpdateKiting(g, u, target);

        if (target && u.state != UnitState::Attack && !u.InAttackRange(*target)) {
            u.repathTimer -= dt;
            // Xin đường khi chưa có đường (và chưa xin), hoặc khi mục tiêu đã chạy đi chỗ khác.
            const float tx = target->x;
            const float ty = target->y;
            const bool targetMoved = std::hypot(tx - u.chaseGoalX, ty - u.chaseGoalY) > g.map.tileSize * 0.5f;
            const bool needPath = (u.path.empty() && !u.pathPending) || targetMoved;
            if (needPath && u.repathTimer <= 0.0f) {
                // Đường được tính ở đầu tick kế tiếp (xem ProcessPathRequests). Trong lúc chờ lính cứ đi tiếp
                // theo đường cũ (nếu có). Không có đường tới -> ApplyPathResult sẽ bỏ lệnh.
                RequestPath(g, u, tx, ty, PathPurpose::Chase);
                u.chaseGoalX = tx;
                u.chaseGoalY = ty;
                u.repathTimer = 0.25f;
            }
        }

        // 2. Di chuyển dọc đường đi (không di chuyển khi đang ra đòn): kiểm tra tường, phát hiện kẹt.
        MoveUnitAlongPath(g, u, dt);

        // 3. Tới tầm đánh thì dừng lại.
        bool inRange = false;
        if (target && target->IsAlive()) {
            inRange = u.InAttackRange(*target);
            if (inRange && !u.kiting) { // đang lùi giữ khoảng cách thì cứ lùi nốt (vẫn bắn được vì mục tiêu trong tầm)
                u.path.clear();
                u.CancelPathRequest(); // yêu cầu đuổi theo đang chờ (nếu có) không còn cần nữa
            }
        }

        // 4. State machine; trả về true ở khung trúng đòn -> đánh gần: gây sát thương ngay; đánh xa: bắn đạn (sát thương khi đạn tới, game/Projectile.h).
        if (u.UpdateState(dt, target, inRange) && target) {
            if (u.IsRanged()) FireProjectile(g, u, *target);
            else if (u.DistanceTo(*target) - (u.squareSize + target->squareSize) * 0.5f <= u.Range + kMeleeDodgeSlack) {
                ApplyHit(g, u.id, u.team, u.Damage, *target);
            } // mục tiêu đã chạy ra khỏi tầm trong lúc vung đòn: đòn đánh gần trượt
        }
    }
}

void StepSimulation(GameState& g, float dt) {
    const float half = kSquareSize * 0.5f;

    // Ghi nhớ vị trí tick trước để nội suy khi vẽ.
    for (auto& u : g.units) u.SnapPrevToCurrent();

    // 0. Phục vụ các yêu cầu tìm đường đã xếp hàng (trong ngân sách của một tick), để lính nhận đường rồi đi luôn tick này.
    ProcessPathRequests(g);

    // 1. Mỗi Unit (cả hai phe): tự chọn mục tiêu -> việc của thợ -> lệnh/di chuyển/trạng thái (Idle/Walk/Attack/Dead)
    for (auto& u : g.units) {
        AutoAcquireTarget(g, u, dt);
        UpdateWorkerJob(g, u, dt);
        UpdateUnit(g, u, dt);
    }

    // 1b. Đạn đang bay (kể cả đạn vừa bắn ở bước 1): bay, trúng thì gây sát thương
    UpdateProjectiles(g, dt);

    // 1c. Thú hoang vừa chết thì để lại xác (nguồn thức ăn); xác hao dần theo thời gian (game/Wildlife.h)
    SpawnCarcasses(g);
    UpdateCarcassDecay(g, dt);

    // 2. Tách va chạm để các ô không đè lên nhau, kể cả khi cùng đang đi (xem game/Movement.cpp)
    ResolveUnitCollisions(g);

    // 3. Kẹp biên bản đồ cho từng Unit
    for (auto& u : g.units) {
        u.x = std::clamp(u.x, half, g.map.WorldW() - half);
        u.y = std::clamp(u.y, half, g.map.WorldH() - half);
    }

    // 4. Công trình: hàng đợi sản xuất (có thể thêm lính mới), dọn mỏ đã cạn
    UpdateProduction(g, dt);
    RemoveDepletedResources(g);

    // 5. Xóa hẳn xác đã tan khỏi danh sách, tính lại sương mù (lính chết thôi cho tầm nhìn, lính đi / mới ra cho tầm nhìn mới) và
    //    cho các cảnh báo bị tấn công già thêm một tick, rồi xét thắng/thua
    RemoveGoneUnits(g);
    UpdateFog(g);
    UpdateAlerts(g, dt);
    UpdateMatchResult(g);
    ++g.tickCount;
    if (g.result != MatchResult::Playing && g.matchEndTick == 0) g.matchEndTick = g.tickCount;   // ván vừa ngã ngũ: đồng hồ header dừng ở đây
}