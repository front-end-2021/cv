#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "../Common.h"
#include "Team.h"
struct HitBox {
	float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
	float CenterX() const { return (left + right) * 0.5f; }
	float CenterY() const { return (top + bottom) * 0.5f; }
};
class Entity
{
public:
	EntityId id = kNoEntity;
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float prevX = 0.0f;
	float prevY = 0.0f;
	float squareSize;
	float hitSize;
	float hullX = 0.0f;
	float hullY = 0.0f;
	bool selected = false;
	Team team = Team::Player;
	Entity(float x, float y, float size);
	Entity(const Entity&) = default;
	Entity& operator=(const Entity&) = default;
	Entity(Entity&&) = default;
	Entity& operator=(Entity&&) = default;
	virtual ~Entity() = default;
	virtual bool IsStructure() const { return false; }
	float HitCenterX() const { return x; }
	float HitCenterY() const { return y + (squareSize - hitSize) * 0.5f; }
	HitBox GetHitBox() const {
		const float cy = HitCenterY(), h = hitSize * 0.5f;
		return { x - h - hullX, cy - h - hullY, x + h + hullX, cy + h + hullY };
	}
	float HitDistanceTo(const Entity& other) const {
		return std::hypot(std::max(0.0f, std::abs(other.HitCenterX() - HitCenterX()) - hullX - other.hullX),
			std::max(0.0f, std::abs(other.HitCenterY() - HitCenterY()) - hullY - other.hullY));
	}
	SDL_FRect BodyRect(float cx, float cy) const {
		const float hw = squareSize * 0.5f + hullX, hh = squareSize * 0.5f + hullY;
		return { cx - hw, cy - hh, hw * 2.0f, hh * 2.0f };
	}
	float HitGapTo(const Entity& other) const { return HitDistanceTo(other) - (hitSize + other.hitSize) * 0.5f; }
	float HitGapToRect(float left, float top, float right, float bottom) const {
		const HitBox b = GetHitBox();
		const float dx = std::max({ left - b.right, 0.0f, b.left - right });
		const float dy = std::max({ top - b.bottom, 0.0f, b.top - bottom });
		return std::sqrt(dx * dx + dy * dy);
	}
	// Khoang cach tu than minh toi canh mot cong trinh (hullX, hullY = nua be rong / be cao cua no).
	float GapToStructure(const Entity& s) const {
		const float half = kSquareSize * kBoxHalfRatio;
		return std::hypot(std::max(0.0f, std::abs(s.x - x) - s.hullX - hullX - half), std::max(0.0f, std::abs(s.y - y) - s.hullY - hullY - half));
	}
	// Dung cho tam phat hien va day xich: toi tam voi unit, toi canh voi cong trinh.
	float ReachDistanceTo(const Entity& t) const { return t.IsStructure() ? GapToStructure(t) : DistanceTo(t); }
	float RenderX(float alpha) const { return prevX + (x - prevX) * alpha; }
	float RenderY(float alpha) const { return prevY + (y - prevY) * alpha; }
	void SnapPrevToCurrent() { prevX = x; prevY = y; }
	void RenderHealthBar(SDL_Renderer* r, const SDL_FRect& rect, bool always = false) const;
	float MoveSpeed = 300.0f;
	float Vision = 320.0f;
	float Detection = 0.0f;
	float AggroRange = 192.0f;
	int Cost = 0;
	int Supply = 1;
	int BuildSpeed = 0;
	int HpValue = 100;
	int HpMax = 100;
	int Armor = 1;
	int Shield = 0;
	int Damage = 10;
	float Cooldown = 1.0f;
	float Range = 20.0f;
	float hurtTimer = 0.0f;
	EntityId lastAttackerId = kNoEntity;
	float grudgeTimer = 0.0f;
	static constexpr float kGrudgeTime = 4.0f;
	bool helpCallPending = false;
	bool IsAlive() const { return HpValue > 0; }
	void TakeDamage(int amount, EntityId attacker = kNoEntity);
	float DistanceTo(const Entity& other) const;
};
