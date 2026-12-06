/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include <vector>

class PistonBlockEntity : public BlockEntity {
public:
	enum class PistonState {
		Retracted = 0,
		Expanding = 1,
		Expanded = 2,
		Retracting = 3
	};

	static constexpr int MAX_PUSH_BLOCKS = 12;

	explicit PistonBlockEntity(const BlockPos& pos, bool isSticky = false);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;

	bool isSticky() const { return mSticky; }
	bool isExpanded() const { return mState == PistonState::Expanded; }
	bool isRetracted() const { return mState == PistonState::Retracted; }
	bool isRetracting() const { return mState == PistonState::Retracting; }
	bool isExpanding() const { return mState == PistonState::Expanding; }

	PistonState getState() const { return mState; }
	float getProgress(float alpha = 1.0f) const;
	BlockPos getFacingDir(BlockSource& region) const;

	const std::vector<BlockPos>& getAttachedBlocks() const { return mAttachedBlocks; }

private:
	bool _attachedBlockWalker(BlockSource& region, const BlockPos& curPos, FacingID curDir, FacingID pistonDir);
	bool _hasBlockAttached(const BlockPos& pos) const;
	void _spawnMovingBlocks(BlockSource& region);
	void _spawnBlocks(BlockSource& region, bool wasExpanding);
	void _clear();

	float mProgress = 0.0f;
	float mLastProgress = 0.0f;
	PistonState mState = PistonState::Retracted;
	PistonState mNewState = PistonState::Retracted;
	bool mSticky = false;

	std::vector<BlockPos> mAttachedBlocks;
	std::vector<BlockPos> mBreakBlocks;
};
