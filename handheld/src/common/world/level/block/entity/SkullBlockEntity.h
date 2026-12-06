/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class SkullBlockEntity : public BlockEntity {
public:
	enum class SkullType {
		SKELETON = 0,
		WITHER = 1,
		ZOMBIE = 2,
		CHAR = 3,
		CREEPER = 4,
		DRAGON = 5
	};

	explicit SkullBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	SkullType getSkullType() const { return mSkullType; }
	void setSkullType(SkullType type);

	int getRotation() const { return mRotation; }
	void setRotation(int rot);

	void setMouthMoving(bool moving);
	bool isMouthMoving() const { return mMouthMoving; }
	int getMouthTickCount() const { return mMouthTickCount; }

private:
	SkullType mSkullType = SkullType::SKELETON;
	int mRotation = 0;
	int mMouthTickCount = 0;
	bool mMouthMoving = false;
};
