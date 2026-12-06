/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/ai/goal/Goal.h"
#include "world/entity/ai/goal/MobAIContext.h"

class MeleeAttackGoal : public Goal {
public:
	MeleeAttackGoal(MobAIContext& ctx, float speedMultiplier, float reachMultiplier, bool trackTarget, bool isStomp = false);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	bool _resolveTarget(Vec3& outFeet, Vec3& outEye, AABB& outBB) const;
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	float mReachMult = 1.0f;
	bool mTrackTarget = false;
	bool mIsStomp = false;
	int mAttackTicks = 0;
};

class RangedAttackGoal : public Goal {
public:
	RangedAttackGoal(MobAIContext& ctx, float attackIntervalMin, float attackIntervalMax, float attackRadius, int burstShots, float burstInterval);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mIntervalMin = 1.0f;
	float mIntervalMax = 3.0f;
	float mAttackRadius = 15.0f;
	int mBurstShots = 1;
	float mBurstInterval = 0.25f;
	int mCooldownTicks = 20;
	int mBurstRemaining = 0;
	int mBurstTimerTicks = 0;
	bool _resolveTarget(Vec3& outFeet, Vec3& outEye) const;
};

class SwellGoal : public Goal {
public:
	SwellGoal(MobAIContext& ctx, float startDistance, float stopDistance);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mStartDist = 2.0f;
	float mStopDist = 6.0f;
};

class LeapAtTargetGoal : public Goal {
public:
	LeapAtTargetGoal(MobAIContext& ctx, float yd);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
private:
	MobAIContext& mCtx;
	float mYd = 0.4f;
};

class SitGoal : public Goal {
public:
	explicit SitGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.isTamed && mCtx.isSitting && !mCtx.inWater; }
	void start() override;
private:
	MobAIContext& mCtx;
};

class OcelotSitOnBlockGoal : public Goal {
public:
	OcelotSitOnBlockGoal(MobAIContext& ctx, float speedMult);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	bool _isValidTarget(const BlockPos& bp) const;
	bool _findNearestBlock(BlockPos& outPos) const;
	MobAIContext& mCtx;
	float mSpeedMult = 0.8f;
	BlockPos mTargetPos = BlockPos::ZERO;
	int mNextStartTick = 0;
	int mTryTicks = 0;
	int mMaxStayTicks = 1200;
	bool mIsOnBlock = false;
};

class FollowOwnerGoal : public Goal {
public:
	FollowOwnerGoal(MobAIContext& ctx, float speedMult, float startDist, float stopDist);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	float mStartDist = 10.0f;
	float mStopDist = 2.0f;
	bool mSavedAvoidWater = false;
};

class SlimeFloatGoal : public Goal {
public:
	explicit SlimeFloatGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.inWater || mCtx.inLava; }
	void tick() override { mCtx.wantsJump = true; }
private:
	MobAIContext& mCtx;
};

class SlimeAttackGoal : public Goal {
public:
	explicit SlimeAttackGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.hasTargetPlayer; }
	void tick() override;
private:
	MobAIContext& mCtx;
};

class SlimeRandomDirectionGoal : public Goal {
public:
	explicit SlimeRandomDirectionGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.onGround && !mCtx.hasTargetPlayer; }
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mChosenYaw = 0.0f;
	int mNextTurnTicks = 0;
};

class SlimeKeepOnJumpingGoal : public Goal {
public:
	explicit SlimeKeepOnJumpingGoal(MobAIContext& ctx);
	bool canUse() override { return true; }
	void tick() override;
private:
	MobAIContext& mCtx;
	int mJumpDelay = 10;
};

class SilverfishWakeUpFriendsGoal : public Goal {
public:
	explicit SilverfishWakeUpFriendsGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.silverfishWakeFriendsTicks > 0; }
	bool canContinueToUse() override { return mCtx.silverfishWakeFriendsTicks > 0; }
	void tick() override;
private:
	MobAIContext& mCtx;
};

class SilverfishMergeWithStoneGoal : public Goal {
public:
	explicit SilverfishMergeWithStoneGoal(MobAIContext& ctx);
	bool canUse() override;
	bool canContinueToUse() override { return false; }
	void start() override;
private:
	MobAIContext& mCtx;
	BlockPos mTargetPos = BlockPos::ZERO;
	int mTargetData = 0;
	bool mDoMerge = false;
};

enum class SimpleBehaviorMode {
	Disabled,
	Beg,
	RunAroundLikeCrazy,
	ControlledByPlayer,
	PlayerRideTamed
};

class SimpleBehaviorGoal : public Goal {
public:
	SimpleBehaviorGoal(MobAIContext& ctx, int controlFlags, SimpleBehaviorMode mode = SimpleBehaviorMode::Disabled, float speedMult = 1.0f);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	SimpleBehaviorMode mMode = SimpleBehaviorMode::Disabled;
	float mSpeedMult = 1.0f;
	Vec3 mCrazyTarget = Vec3::ZERO;
	bool mHasCrazyTarget = false;
	int mCrazyRetargetTicks = 0;
};
