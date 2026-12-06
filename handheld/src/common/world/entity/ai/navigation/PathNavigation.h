/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/phys/Vec3.h"
#include <vector>

class BlockPos;
class BlockSource;

class PathNavigation {
public:
	virtual ~PathNavigation() = default;

	virtual bool moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier);
	virtual void tick(BlockSource& region,
	                  Vec3& outMoveDir,
	                  bool& outWantsJump,
	                  float& outSpeed,
	                  const Vec3& curPos,
	                  float mobHeight,
	                  float dt);
	virtual bool isClimbing() const { return false; }

	void stop();
	bool isDone() const { return mPathIndex >= mPath.size(); }

	void setMaxDist(float dist) { mMaxDist = dist; }
	float getMaxDist() const { return mMaxDist; }

	void setAvoidWater(bool v) { mAvoidWater = v; }
	bool getAvoidWater() const { return mAvoidWater; }

	void setCanOpenDoors(bool v) { mCanOpenDoors = v; }
	bool getCanOpenDoors() const { return mCanOpenDoors; }

	void setCanPassDoors(bool v) { mCanPassDoors = v; }
	bool getCanPassDoors() const { return mCanPassDoors; }

	void setAvoidSun(bool v) { mAvoidSun = v; }
	bool getAvoidSun() const { return mAvoidSun; }

	void setCanFloat(bool v) { mCanFloat = v; }
	bool getCanFloat() const { return mCanFloat; }

	void setAvoidPortals(bool v) { mAvoidPortals = v; }
	bool getAvoidPortals() const { return mAvoidPortals; }

protected:
	bool _isCellPassable(BlockSource& region, const BlockPos& pos, float mobHeight, bool& outOpenDoor) const;
	bool _hasDirectWalkableLine(BlockSource& region, const Vec3& from, const Vec3& to, float mobHeight) const;
	void _computeAStarPath(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight);

	float mMaxDist = 16.0f;
	bool mAvoidWater = false;
	bool mCanOpenDoors = false;
	bool mCanPassDoors = true;
	bool mAvoidSun = false;
	bool mCanFloat = false;
	bool mAvoidPortals = false;

	std::vector<Vec3> mPath;
	size_t mPathIndex = 0;
	Vec3 mTargetPos = Vec3::ZERO;
	float mSpeedMultiplier = 1.0f;
	float mRecomputeCooldown = 0.0f;
};
