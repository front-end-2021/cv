#include "game/Projectile.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "game/Alerts.h"
#include "game/GameState.h"
void ApplyHit(GameState& g, EntityId attackerId, Team attackerTeam, int damage, Entity& hit) {
    if (hit.IsStructure()) {
        if (hit.IsAlive() && damage > 0 && hit.team == Team::Player && attackerTeam != Team::Player) RegisterAttackAlert(g, hit.x, hit.y, true, hit.id);
        hit.TakeDamage(damage, attackerId);
        return;
    }
    Unit& target = static_cast<Unit&>(hit);
    const bool wasAlive = target.IsAlive();
    target.TakeDamage(damage, attackerId);
    if (wasAlive && damage > 0 && target.team == Team::Player && attackerTeam != Team::Player) {
        RegisterAttackAlert(g, target.x, target.y, false, target.id);
    }
    if (wasAlive && !target.IsAlive()) {
        target.killerId = attackerId;
        if (attackerId != kNoEntity) {
            const Unit* attacker = g.FindUnit(attackerId);
            target.killedByMilitary = !attacker || (!attacker->IsWorker() && !attacker->IsAnimal());
        }
        SDL_Log("%s bi ha guc.", IsEnemyTeam(target.team) ? "Linh dich" : (target.team == Team::Neutral ? "Thu hoang" : (IsAllyTeam(target.team) ? "Linh dong minh" : "Linh phe ta")));
    }
}
void FireProjectile(GameState& g, const Unit& shooter, const Entity& target) {
    Projectile p;
    p.team = shooter.team;
    p.shooterId = shooter.id;
    p.targetId = target.id;
    p.damage = shooter.Damage;
    p.speed = shooter.ProjectileSpeedAgainst(target);
    const float sx = shooter.HitCenterX(), sy = shooter.HitCenterY();
    const float dx = target.HitCenterX() - sx;
    const float dy = target.HitCenterY() - sy;
    const float d = std::hypot(dx, dy);
    const float off = d > 0.001f ? std::min(shooter.hitSize * 0.5f, d) / d : 0.0f;
    p.x = p.prevX = sx + dx * off;
    p.y = p.prevY = sy + dy * off;
    p.aimX = target.HitCenterX();
    p.aimY = target.HitCenterY();
    g.projectiles.push_back(p);
}
void UpdateProjectiles(GameState& g, float dt) {
    for (auto& p : g.projectiles) {
        p.prevX = p.x;
        p.prevY = p.y;
        p.life += dt;
        Entity* target = g.FindTarget(p.targetId);
        const bool targetAlive = target && target->IsAlive();
        if (targetAlive) { p.aimX = target->HitCenterX(); p.aimY = target->HitCenterY(); }
        const float dx = p.aimX - p.x;
        const float dy = p.aimY - p.y;
        const float dist = std::hypot(dx, dy);
        const float hullDist = targetAlive ? std::hypot(std::max(0.0f, std::abs(dx) - target->hullX), std::max(0.0f, std::abs(dy) - target->hullY)) : dist;
        const float step = p.speed * dt;
        const float reach = targetAlive ? target->hitSize * 0.5f : 0.0f;
        if (hullDist <= step + reach) {
            p.x = p.aimX;
            p.y = p.aimY;
            p.done = true;
            if (targetAlive) ApplyHit(g, p.shooterId, p.team, p.damage, *target);
            continue;
        }
        p.x += dx / dist * step;
        p.y += dy / dist * step;
        if (p.life >= kProjectileMaxLife) p.done = true;
    }
    g.projectiles.erase(std::remove_if(g.projectiles.begin(), g.projectiles.end(),
        [](const Projectile& p) { return p.done; }), g.projectiles.end());
}
