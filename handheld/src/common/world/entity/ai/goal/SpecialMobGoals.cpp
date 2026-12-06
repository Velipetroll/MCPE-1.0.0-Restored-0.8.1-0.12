/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/goal/SpecialMobGoals.h"
#include "world/entity/ai/navigation/PathNavigation.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/MonsterEggBlock.h"
#include "util/Math.h"
#include "util/Random.h"
#include <algorithm>
#include <cmath>

// MeleeAttackGoal (0x3)
MeleeAttackGoal::MeleeAttackGoal(MobAIContext& ctx, float speedMultiplier, float reachMultiplier, bool trackTarget, bool isStomp)
	: mCtx(ctx), mSpeedMult(speedMultiplier), mReachMult(reachMultiplier), mTrackTarget(trackTarget), mIsStomp(isStomp) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool MeleeAttackGoal::_resolveTarget(Vec3& outFeet, Vec3& outEye, AABB& outBB) const {
	if (mCtx.targetMobIndex >= 0 && mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		const MobPeerSnapshot& p = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		if (p.isDying) return false;
		outFeet = p.pos;
		outEye = Vec3(p.pos.x, p.pos.y + p.height * 0.85f, p.pos.z);
		outBB = AABB(p.pos.x - p.halfWidth, p.pos.y, p.pos.z - p.halfWidth,
		             p.pos.x + p.halfWidth, p.pos.y + p.height, p.pos.z + p.halfWidth);
		return true;
	}
	if (mCtx.hasTargetPlayer && mCtx.allowCombat && !mCtx.isCreative) {
		outFeet = mCtx.playerFeet;
		outEye = mCtx.playerEyePos;
		outBB = mCtx.playerBB;
		return true;
	}
	return false;
}
bool MeleeAttackGoal::canUse() {
	if (mCtx.isSitting || mCtx.hasPlayerRider) return false;
	if (mCtx.hasRangedWeapon && (mCtx.entityType == EntityType::Skeleton || mCtx.entityType == EntityType::Stray)) {
		return false;
	}
	Vec3 tf, te; AABB tb;
	return _resolveTarget(tf, te, tb);
}
bool MeleeAttackGoal::canContinueToUse() {
	if (mCtx.hasRangedWeapon && (mCtx.entityType == EntityType::Skeleton || mCtx.entityType == EntityType::Stray)) {
		return false;
	}
	Vec3 tf, te; AABB tb;
	if (!_resolveTarget(tf, te, tb)) return false;
	const float maxDist = (mCtx.entityType == EntityType::EnderMan) ? 64.0f : 32.0f;
	return mTrackTarget || (tf - mCtx.pos).lengthSquared() <= maxDist * maxDist;
}
void MeleeAttackGoal::start() { mAttackTicks = 0; }
void MeleeAttackGoal::stop() {
	if (mCtx.nav) mCtx.nav->stop();
	mCtx.standingActive = false;
}
void MeleeAttackGoal::tick() {
	if (mAttackTicks > 0) --mAttackTicks;

	Vec3 tFeet, tEye; AABB tBB;
	if (!_resolveTarget(tFeet, tEye, tBB)) return;

	float dx = tFeet.x - mCtx.pos.x;
	float dz = tFeet.z - mCtx.pos.z;
	float dy = tEye.y - (mCtx.pos.y + mCtx.height * 0.85f);
	float dist = std::sqrt(dx * dx + dz * dz);
	float yaw = MobAIContext::dirToMcpeYaw(dx, dz);
	mCtx.targetHeadYaw = yaw;
	mCtx.targetHeadPitch = std::clamp(std::atan2(-dy, std::max(0.5f, dist)) * 57.29578f, -38.0f, 38.0f);

	if (mIsStomp) {
		mCtx.standingActive = (dist < 3.0f);
	}

	if (mCtx.region && dist > 0.85f) {
		Vec3 dir = Vec3::ZERO;
		bool jump = false;
		float mult = mSpeedMult;
		if (mCtx.nav) {
			mCtx.nav->moveTo(*mCtx.region, mCtx.pos, tFeet, mCtx.height, mSpeedMult);
			mCtx.nav->tick(*mCtx.region, dir, jump, mult, mCtx.pos, mCtx.height, mCtx.dt);
			mCtx.isClimbing = mCtx.nav->isClimbing();
		}
		if (dir.x == 0.0f && dir.z == 0.0f && dist > 0.05f) {
			dir.x = dx / dist;
			dir.z = dz / dist;
		}
		mCtx.moveDirX = dir.x;
		mCtx.moveDirY = dir.y;
		mCtx.moveDirZ = dir.z;
		mCtx.wantsJump = mCtx.wantsJump || jump;
		mCtx.desiredSpeed = mCtx.calcMcpeSpeed(mult);
		mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(dir.x, dir.z);
	} else {
		mCtx.desiredSpeed = 0.0f;
		mCtx.targetBodyYaw = yaw;
	}

	float reach = 2.0f * mReachMult;
	bool yOverlap = (tBB.max.y > mCtx.pos.y) && (tBB.min.y < mCtx.pos.y + mCtx.height);
	if (dist < reach && yOverlap && mAttackTicks <= 0) {
		mAttackTicks = 20;
		mCtx.attackTriggered = true;
	}
}

// RangedAttackGoal (0x3)
RangedAttackGoal::RangedAttackGoal(MobAIContext& ctx, float attackIntervalMin, float attackIntervalMax, float attackRadius, int burstShots, float burstInterval)
	: mCtx(ctx)
	, mIntervalMin(attackIntervalMin)
	, mIntervalMax(std::max(attackIntervalMin, attackIntervalMax))
	, mAttackRadius(attackRadius)
	, mBurstShots(std::max(1, burstShots))
	, mBurstInterval(burstInterval) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool RangedAttackGoal::_resolveTarget(Vec3& outFeet, Vec3& outEye) const {
	if (mCtx.targetMobIndex >= 0 && mCtx.targetMobIndex < static_cast<int>(mCtx.peers.size())) {
		const MobPeerSnapshot& p = mCtx.peers[static_cast<size_t>(mCtx.targetMobIndex)];
		if (p.isDying) return false;
		outFeet = p.pos;
		outEye = Vec3(p.pos.x, p.pos.y + p.height * 0.85f, p.pos.z);
		return true;
	}
	if (mCtx.hasTargetPlayer && mCtx.allowCombat && !mCtx.isCreative) {
		outFeet = mCtx.playerFeet;
		outEye = mCtx.playerEyePos;
		return true;
	}
	return false;
}
bool RangedAttackGoal::canUse() {
	if (!mCtx.hasRangedWeapon) return false;
	Vec3 tf, te;
	return _resolveTarget(tf, te);
}
bool RangedAttackGoal::canContinueToUse() { return canUse(); }
void RangedAttackGoal::start() {
	mCooldownTicks = 20;
	mBurstRemaining = 0;
	mBurstTimerTicks = 0;
}
void RangedAttackGoal::stop() {
	if (mCtx.nav) mCtx.nav->stop();
}
void RangedAttackGoal::tick() {
	Vec3 tFeet, tEye;
	if (!_resolveTarget(tFeet, tEye)) return;
	float dx = tFeet.x - mCtx.pos.x;
	float dz = tFeet.z - mCtx.pos.z;
	float dist = std::sqrt(dx * dx + dz * dz);
	float yaw = MobAIContext::dirToMcpeYaw(dx, dz);
	mCtx.targetHeadYaw = yaw;
	float dy = tEye.y - (mCtx.pos.y + mCtx.height * 0.85f);
	mCtx.targetHeadPitch = std::clamp(std::atan2(-dy, std::max(0.5f, dist)) * 57.29578f, -38.0f, 38.0f);

	bool inRangeLOS = mCtx.canSeeTargetPlayer && dist <= mAttackRadius;
	if (!inRangeLOS && mCtx.region) {
		Vec3 dir = Vec3::ZERO;
		bool jump = false;
		float mult = 1.0f;
		if (mCtx.nav) {
			mCtx.nav->moveTo(*mCtx.region, mCtx.pos, tFeet, mCtx.height, 1.0f);
			mCtx.nav->tick(*mCtx.region, dir, jump, mult, mCtx.pos, mCtx.height, mCtx.dt);
		}
		if (dir.x == 0.0f && dir.z == 0.0f && dist > 0.05f) {
			dir.x = dx / dist;
			dir.z = dz / dist;
		}
		mCtx.moveDirX = dir.x;
		mCtx.moveDirZ = dir.z;
		mCtx.wantsJump = mCtx.wantsJump || jump;
		mCtx.desiredSpeed = mCtx.calcMcpeSpeed(mult);
		mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(dir.x, dir.z);
		return;
	}

	mCtx.desiredSpeed = 0.0f;
	mCtx.targetBodyYaw = yaw;
	mCtx.rangedTargetPos = tEye;

	if (mBurstRemaining > 0) {
		if (--mBurstTimerTicks <= 0) {
			mCtx.rangedShotTriggered = true;
			--mBurstRemaining;
			mBurstTimerTicks = std::max(1, static_cast<int>(mBurstInterval * 20.0f));
		}
		return;
	}

	if (--mCooldownTicks <= 0) {
		mCtx.rangedShotTriggered = true;
		mBurstRemaining = mBurstShots - 1;
		mBurstTimerTicks = std::max(1, static_cast<int>(mBurstInterval * 20.0f));
		float ratio = std::clamp(dist / std::max(1.0f, mAttackRadius), 0.1f, 1.0f);
		float secs = mIntervalMin + ratio * (mIntervalMax - mIntervalMin);
		mCooldownTicks = std::max(10, static_cast<int>(secs * 20.0f));
	}
}

// SwellGoal (0x1)
SwellGoal::SwellGoal(MobAIContext& ctx, float startDistance, float stopDistance)
	: mCtx(ctx), mStartDist(startDistance), mStopDist(stopDistance) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool SwellGoal::canUse() {
	if (!mCtx.hasTargetPlayer || !mCtx.canSeeTargetPlayer) return mCtx.isSwellActive;
	float d2 = (mCtx.playerFeet - mCtx.pos).lengthSquared();
	return mCtx.isSwellActive || d2 < mStartDist * mStartDist;
}
bool SwellGoal::canContinueToUse() { return mCtx.isSwellActive; }
void SwellGoal::start() {
	mCtx.isSwellActive = true;
	if (mCtx.nav) mCtx.nav->stop();
}
void SwellGoal::stop() {
	mCtx.isSwellActive = false;
}
void SwellGoal::tick() {
	float d2 = (mCtx.playerFeet - mCtx.pos).lengthSquared();
	if (!mCtx.hasTargetPlayer || !mCtx.canSeeTargetPlayer || d2 > mStopDist * mStopDist) {
		mCtx.isSwellActive = false;
		mCtx.fuseProgress = std::max(0.0f, mCtx.fuseProgress - 0.05f);
		return;
	}
	mCtx.desiredSpeed = 0.0f;
	mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(mCtx.playerFeet.x - mCtx.pos.x, mCtx.playerFeet.z - mCtx.pos.z);
	mCtx.fuseProgress += 0.05f;
	if (mCtx.fuseProgress >= 1.5f) {
		mCtx.explodeTriggered = true;
	}
}

// LeapAtTargetGoal (0x5)
LeapAtTargetGoal::LeapAtTargetGoal(MobAIContext& ctx, float yd) : mCtx(ctx), mYd(yd) {
	setRequiredControlFlags(MOVE_CONTROL | JUMP_CONTROL);
}
bool LeapAtTargetGoal::canUse() {
	if (!mCtx.hasTargetPlayer || !mCtx.onGround || !mCtx.rng) return false;
	float d2 = (mCtx.playerFeet - mCtx.pos).lengthSquared();
	return d2 >= 4.0f && d2 <= 16.0f && mCtx.rng->nextInt(5) == 0;
}
bool LeapAtTargetGoal::canContinueToUse() { return !mCtx.onGround; }
void LeapAtTargetGoal::start() {
	float dx = mCtx.playerFeet.x - mCtx.pos.x;
	float dz = mCtx.playerFeet.z - mCtx.pos.z;
	float d = std::sqrt(dx * dx + dz * dz);
	if (d > 0.05f) {
		mCtx.moveDirX = dx / d;
		mCtx.moveDirZ = dz / d;
		mCtx.desiredSpeed = mCtx.calcMcpeSpeed(1.6f);
	}
	mCtx.moveDirY = mYd;
	mCtx.wantsJump = true;
}

// SitGoal (0x5)
SitGoal::SitGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL | JUMP_CONTROL);
}
void SitGoal::start() {
	if (mCtx.nav) mCtx.nav->stop();
	mCtx.desiredSpeed = 0.0f;
}

// OcelotSitOnBlockGoal (0x3) — Ocelot/Cat seeks nearby chest, bed, or lit furnace and sits on top
OcelotSitOnBlockGoal::OcelotSitOnBlockGoal(MobAIContext& ctx, float speedMult)
	: mCtx(ctx), mSpeedMult(speedMult) {
	setRequiredControlFlags(MOVE_CONTROL | JUMP_CONTROL);
}
bool OcelotSitOnBlockGoal::_isValidTarget(const BlockPos& bp) const {
	if (!mCtx.region) return false;
	if (mCtx.region->isSolidBlockingBlock(bp.above())) return false;
	BlockID bid = mCtx.region->getBlockID(bp);
	return (Block::mChest && bid == Block::mChest->mID) ||
	       (Block::mBed && bid == Block::mBed->mID) ||
	       (Block::mLitFurnace && bid == Block::mLitFurnace->mID);
}
bool OcelotSitOnBlockGoal::_findNearestBlock(BlockPos& outPos) const {
	if (!mCtx.region) return false;
	int cx = Math::floor(mCtx.pos.x);
	int cy = Math::floor(mCtx.pos.y);
	int cz = Math::floor(mCtx.pos.z);
	int bestD2 = 8 * 8 + 1;
	bool found = false;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -8; dx <= 8; ++dx) {
			for (int dz = -8; dz <= 8; ++dz) {
				int d2 = dx * dx + dz * dz;
				if (d2 >= bestD2) continue;
				BlockPos bp(cx + dx, cy + dy, cz + dz);
				if (_isValidTarget(bp)) {
					bestD2 = d2;
					outPos = bp;
					found = true;
				}
			}
		}
	}
	return found;
}
bool OcelotSitOnBlockGoal::canUse() {
	if (mCtx.isSitting || mCtx.panicTimer > 0.0f || mCtx.inWater || !mCtx.region) return false;
	if (mCtx.hasTargetPlayer || mCtx.targetMobIndex >= 0) return false;
	if (mNextStartTick > 0) {
		--mNextStartTick;
		return false;
	}
	mNextStartTick = 100 + (mCtx.rng ? mCtx.rng->nextInt(100) : 60);
	return _findNearestBlock(mTargetPos);
}
bool OcelotSitOnBlockGoal::canContinueToUse() {
	if (mCtx.isSitting || mCtx.panicTimer > 0.0f || mCtx.inWater) return false;
	if (mCtx.hasTargetPlayer || mCtx.targetMobIndex >= 0) return false;
	return mTryTicks < mMaxStayTicks && _isValidTarget(mTargetPos);
}
void OcelotSitOnBlockGoal::start() {
	mTryTicks = 0;
	mMaxStayTicks = 1200 + (mCtx.rng ? mCtx.rng->nextInt(1200) : 600);
	mIsOnBlock = false;
}
void OcelotSitOnBlockGoal::stop() {
	if (mCtx.nav) mCtx.nav->stop();
	mIsOnBlock = false;
	mCtx.isSittingOnBlock = false;
	mNextStartTick = 100 + (mCtx.rng ? mCtx.rng->nextInt(100) : 60);
}
void OcelotSitOnBlockGoal::tick() {
	++mTryTicks;
	Vec3 targetTop(static_cast<float>(mTargetPos.x) + 0.5f,
	               static_cast<float>(mTargetPos.y) + 1.0f,
	               static_cast<float>(mTargetPos.z) + 0.5f);
	float dx = targetTop.x - mCtx.pos.x;
	float dz = targetTop.z - mCtx.pos.z;
	float d2 = dx * dx + dz * dz;
	if (d2 <= 1.0f && std::abs(mCtx.pos.y - static_cast<float>(mTargetPos.y)) <= 1.5f) {
		mIsOnBlock = true;
		mCtx.isSittingOnBlock = true;
		mCtx.desiredSpeed = 0.0f;
		if (mCtx.nav) mCtx.nav->stop();
		return;
	}
	mIsOnBlock = false;
	mCtx.isSittingOnBlock = false;
	if (mTryTicks > 200) {
		mTryTicks = mMaxStayTicks;
		return;
	}
	Vec3 dir = Vec3::ZERO;
	bool jump = false;
	float mult = mSpeedMult;
	if (mCtx.nav && mCtx.region) {
		mCtx.nav->moveTo(*mCtx.region, mCtx.pos, targetTop, mCtx.height, mSpeedMult);
		mCtx.nav->tick(*mCtx.region, dir, jump, mult, mCtx.pos, mCtx.height, mCtx.dt);
	}
	float dist = std::sqrt(d2);
	if (dir.x == 0.0f && dir.z == 0.0f && dist > 0.05f) {
		dir.x = dx / dist;
		dir.z = dz / dist;
	}
	if (targetTop.y > mCtx.pos.y + 0.35f && d2 < 2.5f && mCtx.onGround) {
		jump = true;
	}
	mCtx.moveDirX = dir.x;
	mCtx.moveDirZ = dir.z;
	mCtx.wantsJump = mCtx.wantsJump || jump;
	mCtx.desiredSpeed = mCtx.calcMcpeSpeed(mult);
	mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(dir.x, dir.z);
	mCtx.targetHeadYaw = mCtx.targetBodyYaw;
}

// FollowOwnerGoal (0x3)
FollowOwnerGoal::FollowOwnerGoal(MobAIContext& ctx, float speedMult, float startDist, float stopDist)
	: mCtx(ctx), mSpeedMult(speedMult), mStartDist(startDist), mStopDist(stopDist) {
	setRequiredControlFlags(MOVE_CONTROL | LOOK_CONTROL);
}
bool FollowOwnerGoal::canUse() {
	if (!mCtx.isTamed || mCtx.isSitting || !mCtx.hasOwner) return false;
	return (mCtx.ownerPos - mCtx.pos).lengthSquared() >= mStartDist * mStartDist;
}
bool FollowOwnerGoal::canContinueToUse() {
	if (!mCtx.isTamed || mCtx.isSitting || !mCtx.hasOwner) return false;
	return (mCtx.ownerPos - mCtx.pos).lengthSquared() > mStopDist * mStopDist;
}
void FollowOwnerGoal::start() {
	if (mCtx.nav) {
		mSavedAvoidWater = mCtx.nav->getAvoidWater();
		mCtx.nav->setAvoidWater(false);
	}
}
void FollowOwnerGoal::stop() {
	if (mCtx.nav) {
		mCtx.nav->setAvoidWater(mSavedAvoidWater);
		mCtx.nav->stop();
	}
}
void FollowOwnerGoal::tick() {
	float d2 = (mCtx.ownerPos - mCtx.pos).lengthSquared();
	if (d2 >= 144.0f) {
		mCtx.teleportToOwnerRequested = true;
		return;
	}
	float dx = mCtx.ownerPos.x - mCtx.pos.x;
	float dz = mCtx.ownerPos.z - mCtx.pos.z;
	float len = std::sqrt(dx * dx + dz * dz);
	if (len > 0.1f) {
		mCtx.moveDirX = dx / len;
		mCtx.moveDirZ = dz / len;
		mCtx.desiredSpeed = mCtx.calcMcpeSpeed(mSpeedMult);
		mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(mCtx.moveDirX, mCtx.moveDirZ);
		mCtx.targetHeadYaw = mCtx.targetBodyYaw;
	}
}

// Slime goals
SlimeFloatGoal::SlimeFloatGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL | JUMP_CONTROL);
}
SlimeAttackGoal::SlimeAttackGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(LOOK_CONTROL);
}
void SlimeAttackGoal::tick() {
	float yaw = MobAIContext::dirToMcpeYaw(mCtx.playerFeet.x - mCtx.pos.x, mCtx.playerFeet.z - mCtx.pos.z);
	mCtx.targetBodyYaw = yaw;
	mCtx.targetHeadYaw = yaw;
}
SlimeRandomDirectionGoal::SlimeRandomDirectionGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(LOOK_CONTROL);
}
void SlimeRandomDirectionGoal::start() {
	mChosenYaw = mCtx.rng ? (mCtx.rng->nextFloat() * 360.0f - 180.0f) : mCtx.bodyYaw;
	mNextTurnTicks = 40 + (mCtx.rng ? mCtx.rng->nextInt(60) : 0);
}
void SlimeRandomDirectionGoal::tick() {
	if (--mNextTurnTicks <= 0) start();
	mCtx.targetBodyYaw = mChosenYaw;
	mCtx.targetHeadYaw = mChosenYaw;
}
SlimeKeepOnJumpingGoal::SlimeKeepOnJumpingGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL | JUMP_CONTROL);
}
void SlimeKeepOnJumpingGoal::tick() {
	float rad = (mCtx.bodyYaw + 90.0f) * 0.01745329f;
	mCtx.moveDirX = std::cos(rad);
	mCtx.moveDirZ = std::sin(rad);
	mCtx.desiredSpeed = mCtx.calcMcpeSpeed(1.0f);
	if (--mJumpDelay <= 0 && mCtx.onGround) {
		mCtx.wantsJump = true;
		mJumpDelay = mCtx.hasTargetPlayer ? 4 : (10 + (mCtx.rng ? mCtx.rng->nextInt(20) : 10));
	}
}

// Silverfish goals
SilverfishWakeUpFriendsGoal::SilverfishWakeUpFriendsGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(0);
}
void SilverfishWakeUpFriendsGoal::tick() {
	if (mCtx.silverfishWakeFriendsTicks == 1) {
		mCtx.silverfishWakeFriendsRequested = true;
	}
}

SilverfishMergeWithStoneGoal::SilverfishMergeWithStoneGoal(MobAIContext& ctx) : mCtx(ctx) {
	setRequiredControlFlags(MOVE_CONTROL);
}
bool SilverfishMergeWithStoneGoal::canUse() {
	mDoMerge = false;
	if (!mCtx.region || !mCtx.rng || mCtx.hasTargetPlayer || mCtx.targetMobIndex >= 0) {
		return false;
	}
	if (mCtx.nav && !mCtx.nav->isDone()) {
		return false;
	}
	if (mCtx.rng->nextInt(10) != 0) {
		return false;
	}
	static constexpr int kDx[6] = { 0, 0, 0, 0, -1, 1 };
	static constexpr int kDy[6] = { -1, 1, 0, 0, 0, 0 };
	static constexpr int kDz[6] = { 0, 0, -1, 1, 0, 0 };
	const int dir = mCtx.rng->nextInt(6);
	BlockPos bp(Math::floor(mCtx.pos.x) + kDx[dir],
	            Math::floor(mCtx.pos.y + 0.5f) + kDy[dir],
	            Math::floor(mCtx.pos.z) + kDz[dir]);
	FullBlock fb = mCtx.region->getBlockAndData(bp);
	if (MonsterEggBlock::isCompatibleHostBlock(fb.id, fb.data)) {
		mTargetPos = bp;
		mTargetData = MonsterEggBlock::getDataForHostBlock(fb.id, fb.data);
		mDoMerge = true;
		return true;
	}
	return false;
}
void SilverfishMergeWithStoneGoal::start() {
	if (mDoMerge) {
		mCtx.silverfishMergeRequested = true;
		mCtx.silverfishMergeBlockPos = mTargetPos;
		mCtx.silverfishMergeBlockData = mTargetData;
		mDoMerge = false;
	}
}

// SimpleBehaviorGoal
SimpleBehaviorGoal::SimpleBehaviorGoal(MobAIContext& ctx, int controlFlags, SimpleBehaviorMode mode, float speedMult)
	: mCtx(ctx), mMode(mode), mSpeedMult(speedMult) {
	setRequiredControlFlags((mode == SimpleBehaviorMode::Disabled) ? 0 : controlFlags);
}
bool SimpleBehaviorGoal::canUse() {
	switch (mMode) {
	case SimpleBehaviorMode::Beg: {
		if (mCtx.entityType != EntityType::Wolf || mCtx.isAngry || !mCtx.playerHeld || mCtx.playerHeld->isNull()) {
			return false;
		}
		const Item* held = mCtx.playerHeld->getItem();
		bool begItem = (held && (held == Item::mBone || held == Item::mPorkChop_raw || held == Item::mPorkChop_cooked ||
		                         held == Item::mBeef_raw || held == Item::mBeef_cooked || held == Item::mChicken_raw ||
		                         held == Item::mChicken_cooked || held == Item::mMutton_raw || held == Item::mMutton_cooked ||
		                         held == Item::mRabbitRaw || held == Item::mRabbitCooked || held == Item::mRotten_flesh));
		return begItem && (mCtx.playerFeet - mCtx.pos).lengthSquared() <= 64.0f;
	}
	case SimpleBehaviorMode::RunAroundLikeCrazy:
		return mCtx.hasPlayerRider && !mCtx.isTamed;
	case SimpleBehaviorMode::ControlledByPlayer:
		return mCtx.hasPlayerRider;
	case SimpleBehaviorMode::PlayerRideTamed:
		return mCtx.hasPlayerRider && mCtx.isTamed;
	case SimpleBehaviorMode::Disabled:
	default:
		return false;
	}
}
bool SimpleBehaviorGoal::canContinueToUse() {
	return canUse();
}
void SimpleBehaviorGoal::start() {
	mHasCrazyTarget = false;
	mCrazyRetargetTicks = 0;
}
void SimpleBehaviorGoal::stop() {
	mHasCrazyTarget = false;
	mCrazyRetargetTicks = 0;
	if (mMode == SimpleBehaviorMode::RunAroundLikeCrazy && mCtx.nav) {
		mCtx.nav->stop();
	}
}
void SimpleBehaviorGoal::tick() {
	if (mMode == SimpleBehaviorMode::Beg) {
		mCtx.isBegging = true;
		float dx = mCtx.playerFeet.x - mCtx.pos.x;
		float dz = mCtx.playerFeet.z - mCtx.pos.z;
		float dy = mCtx.playerEyePos.y - (mCtx.pos.y + mCtx.height * 0.85f);
		float hDist = std::sqrt(dx * dx + dz * dz);
		mCtx.targetHeadYaw = MobAIContext::dirToMcpeYaw(dx, dz);
		mCtx.targetHeadPitch = std::clamp(std::atan2(-dy, std::max(0.5f, hDist)) * 57.29578f, -35.0f, 35.0f);
	} else if (mMode == SimpleBehaviorMode::RunAroundLikeCrazy) {
		--mCrazyRetargetTicks;
		float dxT = mCrazyTarget.x - mCtx.pos.x;
		float dzT = mCrazyTarget.z - mCtx.pos.z;
		if (!mHasCrazyTarget || mCrazyRetargetTicks <= 0 || (dxT * dxT + dzT * dzT) < 1.5f) {
			if (mCtx.rng && mCtx.region) {
				bool found = false;
				for (int tries = 0; tries < 10; ++tries) {
					int tx = Math::floor(mCtx.pos.x) + mCtx.rng->nextInt(11) - 5;
					int ty = Math::floor(mCtx.pos.y) + mCtx.rng->nextInt(9) - 4;
					int tz = Math::floor(mCtx.pos.z) + mCtx.rng->nextInt(11) - 5;
					if (ty < 2 || ty >= mCtx.region->getMaxHeight() - 2) continue;
					if (!mCtx.region->isSolidBlockingBlock(tx, ty - 1, tz)) continue;
					if (mCtx.region->isSolidBlockingBlock(tx, ty, tz) || mCtx.region->isSolidBlockingBlock(tx, ty + 1, tz)) continue;
					mCrazyTarget = Vec3(static_cast<float>(tx) + 0.5f, static_cast<float>(ty), static_cast<float>(tz) + 0.5f);
					found = true;
					break;
				}
				if (!found) {
					float ang = mCtx.rng->nextFloat() * 6.2831853f;
					mCrazyTarget = Vec3(mCtx.pos.x + std::cos(ang) * 5.0f, mCtx.pos.y, mCtx.pos.z + std::sin(ang) * 5.0f);
				}
				mHasCrazyTarget = true;
				mCrazyRetargetTicks = 20 + mCtx.rng->nextInt(20);
				if (mCtx.nav) {
					mCtx.nav->moveTo(*mCtx.region, mCtx.pos, mCrazyTarget, mCtx.height, mSpeedMult);
				}
			}
		}
		if (mHasCrazyTarget) {
			float ddx = mCrazyTarget.x - mCtx.pos.x;
			float ddz = mCrazyTarget.z - mCtx.pos.z;
			float dist = std::sqrt(ddx * ddx + ddz * ddz);
			if (dist > 0.2f) {
				mCtx.moveDirX = ddx / dist;
				mCtx.moveDirZ = ddz / dist;
				mCtx.desiredSpeed = mCtx.baseMoveSpeed * mSpeedMult * 20.0f;
				mCtx.targetBodyYaw = MobAIContext::dirToMcpeYaw(mCtx.moveDirX, mCtx.moveDirZ);
				mCtx.targetHeadYaw = mCtx.targetBodyYaw;
			}
		}
	}
}
