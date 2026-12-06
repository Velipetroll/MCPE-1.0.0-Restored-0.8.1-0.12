/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/ai/navigation/PathNavigation.h"

class WallClimberPathNavigation : public PathNavigation {
public:
	bool moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier) override;
	void tick(BlockSource& region,
	          Vec3& outMoveDir,
	          bool& outWantsJump,
	          float& outSpeed,
	          const Vec3& curPos,
	          float mobHeight,
	          float dt) override;
	bool isClimbing() const override { return mClimbing; }

private:
	Vec3 mClimbTarget = Vec3::ZERO;
	bool mHasClimbTarget = false;
	bool mClimbing = false;
};
