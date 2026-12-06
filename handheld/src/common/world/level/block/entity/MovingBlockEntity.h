/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "nbt/CompoundTag.h"

class PistonBlockEntity;

class MovingBlockEntity : public BlockEntity {
public:
	explicit MovingBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	const FullBlock& getBlock() const { return mBlock; }
	void setBlock(FullBlock block);

	const BlockPos& getPistonPos() const { return mPistonPos; }
	void setPistonPos(const BlockPos& pos);

	void setMovingEntity(Unique<CompoundTag> tag);
	Unique<CompoundTag> takeMovingEntity() { return std::move(mMovingEntity); }

	Vec3 getDrawPos(BlockSource& region, float alpha) const;
	void moveCollidedEntities(PistonBlockEntity& piston, BlockSource& region);

private:
	FullBlock mBlock = FullBlock::AIR;
	BlockPos mPistonPos = BlockPos::ZERO;
	Unique<CompoundTag> mMovingEntity;
};
