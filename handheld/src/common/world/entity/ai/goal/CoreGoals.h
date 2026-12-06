/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/ai/goal/Goal.h"
#include "world/entity/ai/goal/MobAIContext.h"
#include <json/json.h>
#include <string>
#include <vector>

class FloatGoal : public Goal {
public:
	explicit FloatGoal(MobAIContext& ctx);
	bool canUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
};

class PanicGoal : public Goal {
public:
	PanicGoal(MobAIContext& ctx, float speedMultiplier);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mSpeedMult = 1.25f;
	Vec3 mTarget = Vec3::ZERO;
	int mTicksLeft = 0;
};

class RandomStrollGoal : public Goal {
public:
	RandomStrollGoal(MobAIContext& ctx, float speedMultiplier, int interval, int xzDist, int yDist);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	int mInterval = 120;
	int mXzDist = 10;
	int mYDist = 7;
	Vec3 mWanted = Vec3::ZERO;
	int mIdleTicks = 0;
};

class FleeSunGoal : public Goal {
public:
	FleeSunGoal(MobAIContext& ctx, float speedMultiplier);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	Vec3 mShadePos = Vec3::ZERO;
};

class RestrictSunGoal : public Goal {
public:
	explicit RestrictSunGoal(MobAIContext& ctx);
	bool canUse() override;
	void start() override;
	void stop() override;
private:
	MobAIContext& mCtx;
};

class LookAtEntityGoal : public Goal {
public:
	LookAtEntityGoal(MobAIContext& ctx, float lookDistance, float probability);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mLookDistance = 6.0f;
	float mProbability = 0.02f;
	int mLookTime = 0;
};

class RandomLookAroundGoal : public Goal {
public:
	explicit RandomLookAroundGoal(MobAIContext& ctx);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mRelYaw = 0.0f;
	int mLookTime = 0;
};

class TemptGoal : public Goal {
public:
	TemptGoal(MobAIContext& ctx, float speedMultiplier, const std::vector<std::string>& items, float withinRadius);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	bool _playerHoldingTemptItem() const;
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	std::vector<std::string> mItems;
	float mWithinRadius = 10.0f;
	bool mSavedAvoidWater = false;
};

class BreedGoal : public Goal {
public:
	BreedGoal(MobAIContext& ctx, float speedMultiplier);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	int _findPartnerIndex() const;
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	int mPartnerIdx = -1;
	int mLoveTicks = 0;
};

class FollowParentGoal : public Goal {
public:
	FollowParentGoal(MobAIContext& ctx, float speedMultiplier);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	int _findParentIndex() const;
	MobAIContext& mCtx;
	float mSpeedMult = 1.1f;
	int mParentIdx = -1;
	int mTimeToRecalc = 0;
};

class EatBlockGoal : public Goal {
public:
	explicit EatBlockGoal(MobAIContext& ctx);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	int mEatTick = 0;
};

class DoorInteractGoal : public Goal {
public:
	DoorInteractGoal(MobAIContext& ctx, bool openDoor, bool breakDoor, int flags);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
protected:
	MobAIContext& mCtx;
	bool mOpenDoor = false;
	bool mBreakDoor = false;
	BlockPos mDoorPos = BlockPos::ZERO;
	int mTicks = 0;
};

class RestrictOpenDoorGoal : public Goal {
public:
	explicit RestrictOpenDoorGoal(MobAIContext& ctx);
	bool canUse() override { return mCtx.sunFactor > 0.68f; }
	void start() override;
	void stop() override;
private:
	MobAIContext& mCtx;
};

class MoveTowardsTargetGoal : public Goal {
public:
	MoveTowardsTargetGoal(MobAIContext& ctx, float speedMultiplier, float withinRadius, bool restrictionOnly);
	bool canUse() override;
	bool canContinueToUse() override;
	void tick() override;
private:
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	float mWithinRadius = 32.0f;
	bool mRestrictionOnly = false;
};

struct AvoidMobRule {
	std::vector<std::string> families;
	float maxDist = 6.0f;
	float walkMult = 1.0f;
	float sprintMult = 1.2f;
};

class AvoidMobTypeGoal : public Goal {
public:
	AvoidMobTypeGoal(MobAIContext& ctx, const std::vector<std::string>& families, float maxDist, float walkMult, float sprintMult);
	AvoidMobTypeGoal(MobAIContext& ctx, const std::vector<AvoidMobRule>& rules);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
private:
	bool _findThreat(Vec3& outThreatPos, float& outWalkMult, float& outSprintMult) const;
	MobAIContext& mCtx;
	std::vector<AvoidMobRule> mRules;
	float mActiveWalkMult = 1.0f;
	float mActiveSprintMult = 1.2f;
	Vec3 mFleePos = Vec3::ZERO;
	int mTicksLeft = 0;
};

class RaidGardenGoal : public Goal {
public:
	RaidGardenGoal(MobAIContext& ctx, float speedMult, int searchRange, float goalRadius, const std::vector<std::string>& blockNames);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
private:
	bool _isValidTarget(const BlockPos& bp) const;
	bool _findGardenBlock(BlockPos& outPos) const;
	MobAIContext& mCtx;
	float mSpeedMult = 1.0f;
	int mSearchRange = 16;
	float mGoalRadius = 0.8f;
	std::vector<std::string> mBlockNames;
	BlockPos mTargetPos = BlockPos::ZERO;
	int mCooldown = 0;
	int mTryTicks = 0;
};
