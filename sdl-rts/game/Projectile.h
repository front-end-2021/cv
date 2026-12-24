#pragma once
#include "../Common.h"
#include "entity/Team.h"
struct GameState;
class Unit;
class Entity;
struct Projectile {
    Team team = Team::Player;
    EntityId shooterId = kNoEntity;
    EntityId targetId = kNoEntity;
    int damage = 0;
    float speed = 0.0f;
    float x = 0.0f, y = 0.0f;
    float prevX = 0.0f, prevY = 0.0f;
    float aimX = 0.0f, aimY = 0.0f;
    float life = 0.0f;
    bool done = false;
    float RenderX(float alpha) const { return prevX + (x - prevX) * alpha; }
    float RenderY(float alpha) const { return prevY + (y - prevY) * alpha; }
};
constexpr float kProjectileMaxLife = 4.0f;
void ApplyHit(GameState& g, EntityId attackerId, Team attackerTeam, int damage, Entity& target);
void FireProjectile(GameState& g, const Unit& shooter, const Entity& target);
void UpdateProjectiles(GameState& g, float dt);
