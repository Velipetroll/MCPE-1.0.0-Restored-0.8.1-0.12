/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/navigation/WaterBoundPathNavigation.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include <cmath>

bool WaterBoundPathNavigation::moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier) {
	UNUSED_PARAMETER(mobHeight);
	BlockPos dst(Math::floor(target.x), Math::floor(target.y), Math::floor(target.z));
	if (!region.getMaterial(dst).isLiquid()) {
		return false;
	}
	float dist = (target - from).length();
	if (dist > mMaxDist) {
		return false;
	}
	mPath.clear();
	mPath.push_back(target);
	mPathIndex = 0;
	mTargetPos = target;
	mSpeedMultiplier = speedMultiplier;
	return true;
}

void WaterBoundPathNavigation::tick(BlockSource& region,
                                    Vec3& outMoveDir,
                                    bool& outWantsJump,
                                    float& outSpeed,
                                    const Vec3& curPos,
                                    float mobHeight,
                                    float dt) {
	UNUSED_PARAMETER(region);
	UNUSED_PARAMETER(outWantsJump);
	UNUSED_PARAMETER(mobHeight);
	UNUSED_PARAMETER(dt);

	if (mPathIndex >= mPath.size()) {
		outMoveDir = Vec3::ZERO;
		outSpeed = 0.0f;
		return;
	}

	const Vec3& wp = mPath[mPathIndex];
	Vec3 delta = wp - curPos;
	float dist = delta.length();
	if (dist < 0.7f) {
		++mPathIndex;
		outMoveDir = Vec3::ZERO;
		outSpeed = 0.0f;
		return;
	}

	outMoveDir = delta / dist;
	outSpeed = mSpeedMultiplier;
}
