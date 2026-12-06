/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/EntityTypes.h"
#include "world/level/BlockPos.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

class BlockSource;
class ItemInstance;
class PathNavigation;
class Random;

struct MobPeerSnapshot {
	int id = 0;
	EntityType entityType = EntityType::Undefined;
	std::vector<std::string> families;
	Vec3 pos = Vec3::ZERO;
	float halfWidth = 0.3f;
	float height = 1.0f;
	bool isBaby = false;
	bool isDying = false;
	bool inLove = false;
	bool isTamed = false;
	bool hasTarget = false;
	bool isHostile = false;
};

struct MobAIContext {
	// Inputs (synced per 20 Hz tick from WorldMobEntity & world)
	BlockSource* region = nullptr;
	PathNavigation* nav = nullptr;
	Random* rng = nullptr;

	int selfId = 0;
	int selfIndex = -1;
	EntityType entityType = EntityType::Undefined;
	std::vector<std::string> typeFamilies;

	Vec3 pos = Vec3::ZERO;
	Vec3 vel = Vec3::ZERO;
	float bodyYaw = 0.0f;
	float headYaw = 0.0f;
	float halfWidth = 0.3f;
	float height = 1.8f;
	float baseMoveSpeed = 0.25f;
	int attackDamage = 3;

	bool onGround = false;
	bool inWater = false;
	bool inLava = false;
	bool isBaby = false;
	bool isSheared = false;
	bool isTamed = false;
	bool isSitting = false;
	bool isAngry = false;
	bool isCreatedByPlayer = false;
	bool hasPlayerRider = false;
	bool burnsInDaylight = false;
	bool onFire = false;
	bool hasRangedWeapon = true;

	float panicTimer = 0.0f;
	float inLoveTimer = 0.0f;
	float breedCooldown = 0.0f;
	int hurtByPlayerTicks = 0;
	int silverfishWakeFriendsTicks = 0;
	int lastHurtByMobId = 0;
	int lastPlayerAttackedMobId = 0;
	int lastMobHurtPlayerId = 0;

	Vec3 spawnOrigin = Vec3::ZERO;
	Vec3 ownerPos = Vec3::ZERO;
	bool hasOwner = false;

	Vec3 playerFeet = Vec3::ZERO;
	Vec3 playerEyePos = Vec3::ZERO;
	AABB playerBB;
	float sunFactor = 1.0f;
	bool isCreative = false;
	bool allowCombat = true;
	int difficulty = 2;
	const ItemInstance* playerHeld = nullptr;
	float dt = 0.05f;

	std::vector<MobPeerSnapshot> peers;

	// Persistent target state
	bool hasTargetPlayer = false;
	bool canSeeTargetPlayer = false;
	int targetMobIndex = -1;

	// Outputs (read back after GoalSelector::tick())
	float desiredSpeed = 0.0f;
	float moveDirX = 0.0f;
	float moveDirY = 0.0f;
	float moveDirZ = 0.0f;
	float targetBodyYaw = 0.0f;
	float targetHeadYaw = 0.0f;
	float targetHeadPitch = 0.0f;
	bool wantsJump = false;
	bool isClimbing = false;
	bool attackTriggered = false;
	bool rangedShotTriggered = false;
	Vec3 rangedTargetPos = Vec3::ZERO;
	bool explodeTriggered = false;
	float fuseProgress = 0.0f;
	bool isSwellActive = false;
	bool standingActive = false;
	bool hasAteGrass = false;
	BlockPos ateGrassBlockPos = BlockPos::ZERO;
	int breedPartnerIndex = -1;
	bool alertSameTypeRequested = false;
	bool teleportToOwnerRequested = false;
	bool isBegging = false;
	bool isSittingOnBlock = false;
	bool silverfishWakeFriendsRequested = false;
	bool silverfishMergeRequested = false;
	BlockPos silverfishMergeBlockPos = BlockPos::ZERO;
	int silverfishMergeBlockData = 0;

	void resetTickOutputs() {
		desiredSpeed = 0.0f;
		moveDirX = 0.0f;
		moveDirY = 0.0f;
		moveDirZ = 0.0f;
		wantsJump = false;
		isClimbing = false;
		attackTriggered = false;
		rangedShotTriggered = false;
		explodeTriggered = false;
		hasAteGrass = false;
		breedPartnerIndex = -1;
		alertSameTypeRequested = false;
		teleportToOwnerRequested = false;
		isBegging = false;
		isSittingOnBlock = false;
		silverfishWakeFriendsRequested = false;
		silverfishMergeRequested = false;
	}

	float calcMcpeSpeed(float multiplier) const {
		float s = baseMoveSpeed * multiplier;
		return 30.22f * s * s;
	}

	bool hasFamily(const std::string& fam) const {
		for (const auto& f : typeFamilies) {
			if (f == fam) return true;
		}
		return false;
	}

	static float dirToMcpeYaw(float dx, float dz) {
		constexpr float kRadToDeg = 57.29577951f;
		return std::atan2(dz, dx) * kRadToDeg - 90.0f;
	}

	static float wrapDegrees(float deg) {
		while (deg >= 180.0f) deg -= 360.0f;
		while (deg < -180.0f) deg += 360.0f;
		return deg;
	}
};
