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
        if (!o.IsAlive() || o.id == ignore || !IsPrey(self, o)) continue; // cùng phe / thú hiền: không tự gây sự; sư tử thì săn cả nai (game/Wildlife.h)
        if (self.team == Team::Player && !IsUnitVisibleToPlayer(g, o)) continue; // lính phe ta không tự đánh kẻ địch đang khuất trong sương mù
        const float d = self.DistanceTo(o);
        if (d > bestDist) continue;
        if (self.team != Team::Player && !sight::HasSightLine(g.map, self.x, self.y, o.x, o.y)) continue; // lính địch / thú không thấy kẻ bị công trình / cây / đá che
        bestDist = d;
        best = &o;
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
    // Ra lệnh đánh một mục tiêu do bộ não tự chọn. Lính đang AttackMove thì nhớ là đang bận đánh giữa đường để xong còn đi tiếp.
    void EngageAuto(Unit& u, EntityId foeId) {
        u.OrderAttack(foeId, true);
        if (u.IsAttackMoving()) u.attackMoveEngaged = true;
    }
}

namespace {
    // Đi thẳng từ (x0, y0) tới (x1, y1) mà ô vẽ không chạm tường / công trình / mép bản đồ (lấy mẫu mỗi 8 px).
    bool StraightLineWalkable(const TileMap& map, float x0, float y0, float x1, float y1) {
        const float len = std::hypot(x1 - x0, y1 - y0);
        const int steps = std::max(1, static_cast<int>(std::ceil(len / 8.0f)));
        for (int i = 1; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            if (!map.CanBoxStandAt(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, kSquareSize)) return false;
        }
        return true;
    }
}

void UpdateKiting(GameState& g, Unit& u, const Unit* target) {
    if (u.kiting) {
        // Bước lùi đã xong (hoặc bị bỏ vì kẹt), hoặc mục tiêu mất / ra khỏi tầm: thôi lùi.
        if (u.path.empty() || !target || !target->IsAlive() || !u.InAttackRange(*target)) {
            if (!u.path.empty()) u.path.clear();
            u.kiting = false;
        }
        return;
    }
    // Đang ra đòn: chỉ lùi được khi tên đã rời dây (qua khung bắn), bỏ phần thu đòn còn lại.
    const bool attacking = u.state == UnitState::Attack;
    if (!u.IsRanged() || !target || !target->IsAlive() || !u.IsAlive() || (attacking && !u.hitDone) || u.state == UnitState::Dead) return;
    if (u.IsHolding() || u.hasMoveGoal || u.cooldownLeft < kKiteMinCooldown) return;

    // Kẻ địch áp sát nhất (không nhất thiết là mục tiêu).
    const Unit* threat = nullptr;
    float bestGap = kKiteTriggerGap;
    for (const auto& o : g.units) {
        if (o.team == u.team || !o.IsAlive() || o.state == UnitState::Dead) continue;
        const float gap = u.HitGapTo(o); // khoảng hở giữa hai hit box
        if (gap < bestGap) { bestGap = gap; threat = &o; }
    }
    if (!threat) return;

    float ax = u.x - threat->x, ay = u.y - threat->y;
    float len = std::hypot(ax, ay);
    if (len < 0.001f) { ax = u.x - target->x; ay = u.y - target->y; len = std::hypot(ax, ay); }
    if (len < 0.001f) { ax = 0.0f; ay = 1.0f; len = 1.0f; }
    ax /= len; ay /= len;

    // Ưu tiên lùi thẳng (bước ngắn lại cho vừa tầm bắn) rồi mới tới lệch hướng.
    static const float kAngles[] = { 0.0f, 0.6f, -0.6f, 1.2f, -1.2f };   // radian: thẳng, lệch ~35°, ~70°
    static const float kSteps[] = { 1.0f, 0.66f, 0.4f };                  // phần của kKiteStep
    const float reach = u.Range + (u.hitSize + target->hitSize) * 0.5f - 4.0f; // khoảng cách tâm hit box tối đa còn bắn tới mục tiêu (chừa 4 px)
    const float footDy = u.HitCenterY() - u.y;                                   // tâm hit box thấp hơn tâm ô vẽ chừng này (lùi tới (nx, ny) thì tâm hit box ở (nx, ny + footDy))
    for (float a : kAngles) for (float f : kSteps) {
        const float c = std::cos(a), s = std::sin(a);
        const float dx = ax * c - ay * s, dy = ax * s + ay * c;
        const float nx = u.x + dx * kKiteStep * f, ny = u.y + dy * kKiteStep * f;
        if (std::hypot(target->HitCenterX() - nx, target->HitCenterY() - (ny + footDy)) > reach) continue; // lùi xong mà bắn không tới thì vô ích
        if (!StraightLineWalkable(g.map, u.x, u.y, nx, ny)) continue;
        u.CancelPathRequest();      // đường đuổi theo đang chờ (nếu có) không còn cần
        u.path.assign(std::vector<Waypoint>{ { nx, ny } });
        u.ResetProgressMonitor();
        u.kiting = true;
        u.CancelAttackRecovery();
        return;
    }
}

int CallForHelp(GameState& g, const Unit& victim, EntityId attackerId) {
    if (victim.team != Team::Enemy) return 0;
    const Unit* attacker = g.FindUnit(attackerId);
    if (!attacker || !attacker->IsAlive() || attacker->team == victim.team) return 0;
    int answered = 0;
    for (auto& a : g.units) {
        if (a.team != victim.team || a.id == victim.id || !a.IsAlive() || a.state == UnitState::Dead) continue;
        if (a.AggroRange <= 0.0f || a.IsHolding() || a.HasTarget()) continue;      // thợ không đánh; lính giữ vị trí không rời chỗ; lính đang có việc đánh thì thôi
        if (a.unreachableTargetId == attackerId) continue;                          // đã biết không có đường lại gần kẻ này
        if (a.DistanceTo(victim) > kCallForHelpRadius || a.DistanceTo(*attacker) > kCalledLeash) continue;
        EngageAuto(a, attackerId);
        a.calledToHelp = true;
        ++answered;
    }
    return answered;
}

void AutoAcquireTarget(GameState& g, Unit& u, float dt) {
    // Vừa bị đánh: gọi đồng bọn (kể cả khi chính đòn đó giết chết mình, nên làm trước khi xét còn sống hay không).
    if (u.helpCallPending) {
        u.helpCallPending = false;
        if (u.team == Team::Enemy) CallForHelp(g, u, u.lastAttackerId);
    }
    if (!u.IsAlive() || u.state == UnitState::Dead) return;
    const bool aiControlled = (u.team != Team::Player); // lính địch và thú hoang

    // Thú hiền (temper flee) không bao giờ đánh: bị đánh thì bỏ chạy (game/Wildlife.h).
    if (u.temper == Temper::Flee) {
        if (u.HasTarget()) u.ClearTarget();
        if (u.lastAttackerId != kNoEntity) {
            const Unit* attacker = g.FindUnit(u.lastAttackerId);
            if (attacker && attacker->IsAlive()) FleeFrom(g, u, *attacker);
            u.lastAttackerId = kNoEntity;
        }
        return;
    }
    // Đánh trả / đuổi theo được bao xa: theo tầm phát hiện; thú temper defend (AggroRange = 0) thì theo kDefendLeash.
    const float leash = std::max(u.AggroRange * kLeashFactor, u.temper == Temper::Defend ? kDefendLeash : 0.0f);

    // Hết thời hạn "không với tới" thì cho phép chọn lại mục tiêu đó.
    if (u.unreachableTimer > 0.0f) {
        u.unreachableTimer -= dt;
        if (u.unreachableTimer <= 0.0f) u.unreachableTargetId = kNoEntity;
    }

    // 0. Mục tiêu đã chết hoặc đã biến mất khỏi thế giới -> hết lệnh.
    if (u.HasTarget()) {
        const Unit* target = g.FindUnit(u.attackTargetId);
        if (!target || !target->IsAlive()) {
            u.ClearTarget();
        }
        // 1. Mục tiêu tự chọn mà chạy quá xa -> bỏ cuộc (lệnh do người chơi ra thì đuổi tới cùng). Lính được đồng bọn gọi tới giúp được đuổi xa hơn (kCalledLeash).
        else if (u.autoTarget && u.DistanceTo(*target) > std::max(leash, u.calledToHelp ? kCalledLeash : 0.0f)) {
            u.ClearTarget();
            u.lastAttackerId = kNoEntity; // bỏ luôn mối thù, nếu không sẽ bị kéo lại ngay tick sau
        }
        // 1b. Giữ vị trí: mục tiêu đã bước ra khỏi tầm đánh thì thôi, không đuổi theo (đòn đang ra thì để đánh nốt).
        else if (u.IsHolding() && u.state != UnitState::Attack && !u.InAttackRange(*target)) {
            u.ClearTarget();
        }
    }
    if (u.HasTarget()) return; // đã có việc để làm

    // 1c. AttackMove: không còn mục tiêu giữa đường -> đi tiếp tới đích (đòn đang ra thì đợi đánh nốt); không đang bận đánh mà cũng hết đường đi -> đã tới nơi (hoặc không đi tiếp được): lệnh xong.
    if (u.IsAttackMoving()) {
        if (u.attackMoveEngaged) {
            if (u.state != UnitState::Attack) OrderAttackMoveTo(g, u, u.attackMoveGoal.x, u.attackMoveGoal.y);
        }
        else if (!u.hasMoveGoal && u.path.empty() && !u.pathPending) {
            u.ResetCombatMode();
        }
    }

    // 2. Lính phe ta đang theo lệnh đi (kể cả lúc còn chờ đường) hoặc đang làm việc (thợ) thì không tự ý đổi ý.
    //    AI địch thì không có lệnh nào khác. Riêng AttackMove là lệnh "vừa đi vừa đánh" nên vẫn tự chọn mục tiêu giữa đường.
    if (!aiControlled && !u.IsAttackMoving() && (u.hasMoveGoal || !u.path.empty() || u.job.kind != JobKind::None)) return;

    // Lính không tự đánh ai (AggroRange = 0, như thợ) thì giữ vị trí cũng chỉ là đứng yên.
    if (u.IsHolding() && u.AggroRange <= 0.0f) return;

    // 3. Đánh trả kẻ vừa đánh mình, miễn là nó chưa đứng quá xa (nếu không sẽ bị bỏ cuộc ngay ở bước 1). Đang giữ vị trí thì chỉ đánh trả kẻ đã lọt vào tầm đánh (không đuổi theo).
    if (u.lastAttackerId != kNoEntity) {
        const Unit* attacker = g.FindUnit(u.lastAttackerId);
        if (attacker && attacker->IsAlive() && attacker->id != u.unreachableTargetId &&
            (u.IsHolding() ? u.InAttackRange(*attacker) : u.DistanceTo(*attacker) <= leash)) {
            EngageAuto(u, attacker->id);
            return;
        }
        u.lastAttackerId = kNoEntity;
    }

    // 4. Quét định kỳ tìm kẻ địch: trong tầm phát hiện (đang giữ vị trí thì chỉ trong tầm đánh).
    u.scanTimer -= dt;
    if (u.scanTimer > 0.0f) return;
    u.scanTimer = kScanInterval;
    const Unit* foe = u.IsHolding() ? FindFoeInReach(g, u, u.unreachableTargetId)
        : FindNearestFoe(g, u, u.AggroRange, u.unreachableTargetId);
    if (foe) {
        EngageAuto(u, foe->id);
        return;
    }

    // 5. Không còn việc gì: AI quay về chỗ cũ.
    if (aiControlled && u.hasHome && !u.hasMoveGoal && u.path.empty() && u.state != UnitState::Attack &&
        std::hypot(u.home.x - u.x, u.home.y - u.y) > kHomeArriveDist) {
        OrderMoveTo(g, u, u.home.x, u.home.y);
    }
}