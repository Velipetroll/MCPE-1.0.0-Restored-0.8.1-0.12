/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/ai/goal/Goal.h"
#include "world/entity/ai/goal/MobAIContext.h"
#include <string>
#include <vector>

class NearestAttackableTargetGoal : public Goal {
public:
	NearestAttackableTargetGoal(MobAIContext& ctx,
	                            const std::vector<std::string>& targetFamilies,
	                            float maxDist,
	                            bool mustSee,
	                            const std::vector<std::string>& excludedFamilies = {});
	bool isTargetGoal() const override { return true; }
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;

private:
	bool _canSeePoint(const Vec3& targetEye) const;
	bool _matchesPeer(const MobPeerSnapshot& peer) const;
	MobAIContext& mCtx;
	std::vector<std::string> mFamilies;
	std::vector<std::string> mExcludedFamilies;
	float mMaxDist = 16.0f;
	bool mMustSee = true;
	int mUnseenTicks = 0;
};

class HurtByTargetGoal : public Goal {
public:
	HurtByTargetGoal(MobAIContext& ctx,
	                 bool alertSameType,
	                 const std::vector<std::string>& excludedFamilies = {});
	bool isTargetGoal() const override { return true; }
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;

private:
	bool _canSeePoint(const Vec3& targetEye) const;
	bool _isExcludedPeer(const MobPeerSnapshot& peer) const;
	bool _isPlayerExcluded() const;
	MobAIContext& mCtx;
	bool mAlertSameType = false;
	std::vector<std::string> mExcludedFamilies;
};

class OwnerHurtTargetGoal : public Goal {
public:
	OwnerHurtTargetGoal(MobAIContext& ctx, bool hurtByOwner);
	bool isTargetGoal() const override { return true; }
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
private:
	MobAIContext& mCtx;
	bool mHurtByOwner = false;
	int mTrackedPeerId = 0;
};
