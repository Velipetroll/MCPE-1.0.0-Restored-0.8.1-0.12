/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/navigation/WallClimberPathNavigation.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "util/Math.h"
#include <cmath>

bool WallClimberPathNavigation::moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier) {
	mClimbTarget = target;
	mHasClimbTarget = true;
	if (PathNavigation::moveTo(region, from, target, mobHeight, speedMultiplier)) {
		return true;
	}
	mPath.clear();
	mPath.push_back(target);
	mPathIndex = 0;
	mSpeedMultiplier = speedMultiplier;
	return true;
}

void WallClimberPathNavigation::tick(BlockSource& region,
                                     Vec3& outMoveDir,
                                     bool& outWantsJump,
                                     float& outSpeed,
                                     const Vec3& curPos,
                                     float mobHeight,
                                     float dt) {
	mClimbing = false;
	PathNavigation::tick(region, outMoveDir, outWantsJump, outSpeed, curPos, mobHeight, dt);

	if (mHasClimbTarget && outSpeed > 0.0f) {
		float dx = mClimbTarget.x - curPos.x;
		float dz = mClimbTarget.z - curPos.z;
		float len = std::sqrt(dx * dx + dz * dz);
		if (len > 0.05f) {
			BlockPos ahead(Math::floor(curPos.x + (dx / len) * 0.85f), Math::floor(curPos.y + 0.5f), Math::floor(curPos.z + (dz / len) * 0.85f));
			if (region.isSolidBlockingBlock(ahead)) {
				mClimbing = true;
				outMoveDir.y = 1.0f;
			}
		}
	}
}
