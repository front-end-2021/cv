#pragma once
#include <cstdint>
#include <vector>
#include "../Common.h"
#include "../Path.h"
#include "Entity.h"
#include "Animation.h"
#include "UnitType.h"
struct Color;
enum class JobKind : std::uint8_t {
	None, Gather, Build
};
enum class CombatMode : std::uint8_t {
	Normal, Hold, AttackMove
};
struct WorkJob {
	JobKind kind = JobKind::None;
	EntityId target = kNoEntity;
	EntityId depot = kNoEntity;
	bool returning = false;
	ResourceKind resource = ResourceKind::Gold;
	bool meat = false;
	bool moveIssued = false;
	int failures = 0;
	bool blockedByUnits = false;
	int softFailures = 0;
	float retryTimer = 0.0f;
};
class Unit : public Entity {
public:
	Path path;
	bool hasMoveGoal = false;
	Waypoint moveGoal{ 0.0f, 0.0f };
	bool pathPending = false;
	std::uint32_t pathTicket = 0;
	EntityId unreachableTargetId = kNoEntity;
	float unreachableTimer = 0.0f;
	bool kiting = false;
	bool calledToHelp = false;
	float stuckTimer = 0.0f;
	float stuckRefX = 0.0f;
	float stuckRefY = 0.0f;
	int hardStuckWindows = 0;
	int poorWindows = 0;
	int unstickCount = 0;
	int blockedTicks = 0;
	int unitBlockTicks = 0;
	float unitBlockTime = 0.0f;
	EntityId bumpId = kNoEntity;
	EntityId bumpHistory[4] = { kNoEntity, kNoEntity, kNoEntity, kNoEntity };
	int bumpHistoryNext = 0;
	void ClearBumpMemory() { for (EntityId& eid : bumpHistory) eid = kNoEntity; bumpHistoryNext = 0; bumpId = kNoEntity; avoidCount = 0; }
	void RememberBump(EntityId eid) {
		for (EntityId h : bumpHistory) if (h == eid) return;
		bumpHistory[bumpHistoryNext] = eid;
		bumpHistoryNext = (bumpHistoryNext + 1) % 4;
	}
	int avoidCount = 0;
	float avoidTimer = 0.0f;
	float avoidCooldown = 0.0f;
	float avoidEpisode = 0.0f;
	float ghostTimer = 0.0f;
	float squeezeTimer = 0.0f;
	int typeId = -1;
	bool naval = false;
	float hullLength = 1.0f;
	int foodYield = 0;
	float foodDecay = 0.0f;
	Temper temper = Temper::Normal;
	bool hasBodyColor = false;
	Uint8 bodyR = 0, bodyG = 0, bodyB = 0;
	bool carcassSpawned = false;
	EntityId killerId = kNoEntity;
	bool killedByMilitary = false;
	float projectileSpeed = 0.0f;
	float huntRange = 0.0f;
	float huntProjectile = 0.0f;
	WorkJob job;
	int carrying = 0;
	ResourceKind carryKind = ResourceKind::Gold;
	bool carryMeat = false;
	int carryCapacity = 10;
	float gatherAccum = 0.0f;
	UnitState state = UnitState::Idle;
	Facing facing = Facing::Down;
	Animator anim;
	ClipSet clips;
	EntityId attackTargetId = kNoEntity;
	bool autoTarget = false;
	float cooldownLeft = 0.0f;
	float repathTimer = 0.0f;
	float chaseGoalX = 0.0f;
	float chaseGoalY = 0.0f;
	bool hitDone = false;
	CombatMode combatMode = CombatMode::Normal;
	Waypoint attackMoveGoal{ 0.0f, 0.0f };
	bool attackMoveEngaged = false;
	float scanTimer = 0.0f;
	float spookTimer = -1.0f;
	bool hasHome = false;
	Waypoint home{ 0.0f, 0.0f };
	float homeMarkTimer = -1.0f;
	float huntCheckTimer = -1.0f;
	Unit(float x, float y, float sz);
	void ApplyType(const UnitType& type, int typeIndex);
	void OrderMove(std::vector<Waypoint> newPath);
	void StartMoveOrder(float goalX, float goalY);
	void OrderAttack(EntityId target, bool automatic = false);
	void ClearTarget();
	void OrderStop();
	void OrderHold();
	void EnterAttackMove(float goalX, float goalY);
	bool IsHolding() const { return combatMode == CombatMode::Hold; }
	bool IsAttackMoving() const { return combatMode == CombatMode::AttackMove; }
	void ResetCombatMode() { combatMode = CombatMode::Normal; attackMoveEngaged = false; }
	void CancelPathRequest() { pathPending = false; ++pathTicket; }
	void ResetProgressMonitor() { stuckTimer = 0.0f; stuckRefX = x; stuckRefY = y; hardStuckWindows = 0; poorWindows = 0; blockedTicks = 0; unitBlockTicks = 0; }
	bool HasTarget() const { return attackTargetId != kNoEntity; }
	bool IsWorker() const { return BuildSpeed > 0; }
	bool IsRanged() const { return projectileSpeed > 0.0f; }
	bool ThrowsAt(const Entity& t) const { return !IsRanged() && huntProjectile > 0.0f && huntRange > 0.0f && t.team == Team::Neutral; }
	bool RangedAgainst(const Entity& t) const { return IsRanged() || ThrowsAt(t); }
	float RangeAgainst(const Entity& t) const { return ThrowsAt(t) ? std::max(Range, huntRange) : Range; }
	float ProjectileSpeedAgainst(const Entity& t) const { return ThrowsAt(t) ? huntProjectile : projectileSpeed; }
	bool IsAnimal() const { return team == Team::Neutral; }
	bool IsPassiveAnimal() const { return IsAnimal() && temper != Temper::Normal; }
	void CancelJob() { job = WorkJob{}; gatherAccum = 0.0f; }
	void CancelAttackRecovery() { if (state == UnitState::Attack && hitDone) EnterState(UnitState::Idle); }
	bool InAttackRange(const Entity& t) const;
	bool InAttackRange(const Unit& t) const;
	bool IsGone() const;
	bool UpdateState(float dt, const Entity* target, bool targetInRange);
	void Render(SDL_Renderer* r, float camX, float camY, float alpha, bool debug, const Entity* attackTarget, RenderLod lod = RenderLod::Full) const;
private:
	void SetFacing(float dx, float dy);
	void UpdateHull();
	void RenderShip(SDL_Renderer* r, const SDL_FRect& rect, const Color& teamColor, bool simple) const;
	void EnterState(UnitState s);
};
