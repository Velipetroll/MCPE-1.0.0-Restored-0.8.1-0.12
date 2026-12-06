/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include <string>

class EnchantingTableEntity : public BlockEntity {
public:
	explicit EnchantingTableEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	const std::string& getName() const { return mName; }
	void setCustomName(const std::string& name);
	bool hasCustomName() const { return !mName.empty(); }

	int mTime = 0;
	float mFlip = 0.0f;
	float mOFlip = 0.0f;
	float mFlipT = 0.0f;
	float mFlipA = 0.0f;
	float mOpen = 0.0f;
	float mOOpen = 0.0f;
	float mRot = 0.0f;
	float mORot = 0.0f;
	float mTRot = 0.0f;

private:
	std::string mName;
};
