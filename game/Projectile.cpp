#include "game/Projectile.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Alerts.h"
#include "game/GameState.h"

void ApplyHit(GameState& g, EntityId attackerId, Team attackerTeam, int damage, Unit& target) {
    const bool wasAlive = target.IsAlive();
    target.TakeDamage(damage, attackerId); // truyền ID kẻ đánh để nạn nhân biết đường đánh trả
    if (wasAlive && damage > 0 && target.team == Team::Player && attackerTeam != Team::Player) {
        RegisterAttackAlert(g, target.x, target.y, false); // phe ta bị đánh trúng: báo cho người chơi, kể cả khi đòn này giết chết nạn nhân
    }
    if (wasAlive && !target.IsAlive()) {
        target.killerId = attackerId; // thú hoang: thợ kết liễu nó thì tự đi lấy thịt (game/Wildlife.h)
        // Quân (không phải thợ, không phải thú) kết liễu thú thì xác thối luôn; sư tử săn nai thì xác vẫn tươi.
        // Ghi ngay lúc này vì kẻ đánh có thể biến mất trước khi xét xác. Kẻ đánh đã không còn trong thế giới (cung thủ chết
        // trong lúc tên đang bay) thì cũng là quân: thợ và thú chỉ đánh gần.
        if (attackerId != kNoEntity) {
            const Unit* attacker = g.FindUnit(attackerId);
            target.killedByMilitary = !attacker || (!attacker->IsWorker() && !attacker->IsAnimal());
        }
        SDL_Log("%s bi ha guc.", target.team == Team::Enemy ? "Linh dich" : (target.team == Team::Neutral ? "Thu hoang" : "Linh phe ta"));
    }
}

void FireProjectile(GameState& g, const Unit& shooter, const Unit& target) {
    Projectile p;
    p.team = shooter.team;
    p.shooterId = shooter.id;
    p.targetId = target.id;
    p.damage = shooter.Damage;
    p.speed = shooter.projectileSpeed;
    // Đạn rời tay ở mép hitbox phía mục tiêu (không phải từ tâm), để đạn bắn sát mặt vẫn thấy được đường bay.
    const float dx = target.x - shooter.x;
    const float dy = target.y - shooter.y;
    const float d = std::hypot(dx, dy);
    const float off = d > 0.001f ? std::min(shooter.squareSize * 0.5f, d) / d : 0.0f;
    p.x = p.prevX = shooter.x + dx * off;
    p.y = p.prevY = shooter.y + dy * off;
    p.aimX = target.x;
    p.aimY = target.y;
    g.projectiles.push_back(p);
}

void UpdateProjectiles(GameState& g, float dt) {
    for (auto& p : g.projectiles) {
        p.prevX = p.x;
        p.prevY = p.y;
        p.life += dt;

        Unit* target = g.FindUnit(p.targetId);
        const bool targetAlive = target && target->IsAlive();
        if (targetAlive) { p.aimX = target->x; p.aimY = target->y; }

        const float dx = p.aimX - p.x;
        const float dy = p.aimY - p.y;
        const float dist = std::hypot(dx, dy);
        const float step = p.speed * dt;
        // Tới nơi khi bước này vượt qua tâm mục tiêu hoặc đã chạm hitbox của nó.
        const float reach = targetAlive ? target->squareSize * 0.5f : 0.0f;
        if (dist <= step + reach) {
            p.x = p.aimX;
            p.y = p.aimY;
            p.done = true;
            if (targetAlive) ApplyHit(g, p.shooterId, p.team, p.damage, *target);
            continue;
        }
        p.x += dx / dist * step;
        p.y += dy / dist * step;
        if (p.life >= kProjectileMaxLife) p.done = true; // mục tiêu chạy mãi không tới: đạn rơi
    }
    g.projectiles.erase(std::remove_if(g.projectiles.begin(), g.projectiles.end(),
        [](const Projectile& p) { return p.done; }), g.projectiles.end());
}