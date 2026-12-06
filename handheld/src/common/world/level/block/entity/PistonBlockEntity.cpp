/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/PistonBlockEntity.h"
#include "world/level/block/entity/MovingBlockEntity.h"
#include "world/level/block/PistonBlock.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/block/Block.h"
#include "world/redstone/circuit/CircuitSystem.h"
#include "world/Facing.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "nbt/IntTag.h"
#include <algorithm>

PistonBlockEntity::PistonBlockEntity(const BlockPos& pos, bool isSticky)
	: BlockEntity(BlockEntityType::PistonArm, pos, "PistonArm")
	, mSticky(isSticky) {
	mRendererId = TR_PISTONARM_RENDERER;
}

void PistonBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mProgress = tag.getFloat("Progress");
	mLastProgress = tag.contains("LastProgress") ? tag.getFloat("LastProgress") : mProgress;
	mState = static_cast<PistonState>(tag.getByte("State"));
	mNewState = static_cast<PistonState>(tag.getByte("NewState"));
	mSticky = tag.getBoolean("Sticky");

	mAttachedBlocks.clear();
	if (const ListTag* list = tag.getList("AttachedBlocks")) {
		for (int i = 0; i + 2 < list->size(); i += 3) {
			mAttachedBlocks.emplace_back(list->getInt(i), list->getInt(i + 1), list->getInt(i + 2));
		}
	}
	mBreakBlocks.clear();
	if (const ListTag* list = tag.getList("BreakBlocks")) {
		for (int i = 0; i + 2 < list->size(); i += 3) {
			mBreakBlocks.emplace_back(list->getInt(i), list->getInt(i + 1), list->getInt(i + 2));
		}
	}
}

bool PistonBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putFloat("Progress", mProgress);
	tag.putFloat("LastProgress", mLastProgress);
	tag.putByte("State", static_cast<char>(mState));
	tag.putByte("NewState", static_cast<char>(mNewState));
	tag.putBoolean("Sticky", mSticky);

	auto attached = make_unique<ListTag>();
	for (const BlockPos& p : mAttachedBlocks) {
		attached->add(make_unique<IntTag>("", p.x));
		attached->add(make_unique<IntTag>("", p.y));
		attached->add(make_unique<IntTag>("", p.z));
	}
	tag.put("AttachedBlocks", std::move(attached));

	auto breaks = make_unique<ListTag>();
	for (const BlockPos& p : mBreakBlocks) {
		breaks->add(make_unique<IntTag>("", p.x));
		breaks->add(make_unique<IntTag>("", p.y));
		breaks->add(make_unique<IntTag>("", p.z));
	}
	tag.put("BreakBlocks", std::move(breaks));
	return true;
}

float PistonBlockEntity::getProgress(float alpha) const {
	float val = mLastProgress + (mProgress - mLastProgress) * alpha;
	return Math::clamp(val, 0.0f, 1.0f);
}

BlockPos PistonBlockEntity::getFacingDir(BlockSource& region) const {
	return PistonBlock::getFacingDir(region.getData(mPosition));
}

bool PistonBlockEntity::_hasBlockAttached(const BlockPos& pos) const {
	return std::find(mAttachedBlocks.begin(), mAttachedBlocks.end(), pos) != mAttachedBlocks.end();
}

bool PistonBlockEntity::_attachedBlockWalker(BlockSource& region, const BlockPos& curPos, FacingID curDir, FacingID pistonDir) {
	if (curPos.y <= 0 || curPos.y >= region.getMaxHeight() - 1) {
		return false;
	}

	const FullBlock fb = region.getBlockAndData(curPos);
	if (fb.id == BlockID::AIR) {
		return true;
	}
	const Block* block = Block::mBlocks[fb.id];
	if (!block || block->hasProperty(BlockProperty::Immovable)) {
		return false;
	}
	if (fb.id == Block::mPistonArm->mID) {
		return false;
	}
	if ((Block::mPiston && fb.id == Block::mPiston->mID) || (Block::mStickyPiston && fb.id == Block::mStickyPiston->mID)) {
		if (BlockEntity* be = region.getBlockEntity(curPos)) {
			auto* otherPiston = static_cast<PistonBlockEntity*>(be);
			if (!otherPiston->isRetracted()) {
				return false;
			}
		}
	}

	if (block->hasProperty(BlockProperty::BreakOnPush)) {
		if (std::find(mBreakBlocks.begin(), mBreakBlocks.end(), curPos) == mBreakBlocks.end()) {
			mBreakBlocks.push_back(curPos);
		}
		return true;
	}

	if (_hasBlockAttached(curPos)) {
		return true;
	}
	if (static_cast<int>(mAttachedBlocks.size()) >= MAX_PUSH_BLOCKS) {
		return false;
	}
	mAttachedBlocks.push_back(curPos);

	BlockPos nextPos = curPos.neighbor(pistonDir);
	if (!_attachedBlockWalker(region, nextPos, pistonDir, pistonDir)) {
		return false;
	}

	if (Block::mSlimeBlock && fb.id == Block::mSlimeBlock->mID) {
		for (int f = 0; f < 6; ++f) {
			FacingID side = static_cast<FacingID>(f);
			if (side == pistonDir || side == Facing::OPPOSITE_FACING[curDir]) {
				continue;
			}
			BlockPos adjPos = curPos.neighbor(side);
			if (adjPos != mPosition && !region.isEmptyBlock(adjPos) && !_hasBlockAttached(adjPos)) {
				if (!_attachedBlockWalker(region, adjPos, side, pistonDir)) {
					return false;
				}
			}
		}
	}

	return true;
}

void PistonBlockEntity::_spawnMovingBlocks(BlockSource& region) {
	FacingID facing = PistonBlock::getFacing(region.getData(mPosition));
	FacingID pushFacing = Facing::isHorizontal(facing) ? Facing::OPPOSITE_FACING[facing] : facing;
	FacingID moveDir = (mState == PistonState::Expanding) ? pushFacing : Facing::OPPOSITE_FACING[pushFacing];

	for (const BlockPos& bp : mBreakBlocks) {
		FullBlock fb = region.getBlockAndData(bp);
		if (const Block* blk = Block::mBlocks[fb.id]) {
			blk->spawnResources(region, bp, fb.data, 1.0f, 0);
		}
		region.setBlock(bp, BlockID::AIR, Block::UPDATE_ALL);
	}

	struct MovedSnapshot {
		BlockPos oldPos;
		BlockPos newPos;
		FullBlock block;
		Unique<CompoundTag> entityTag;
	};
	std::vector<MovedSnapshot> moved;
	moved.reserve(mAttachedBlocks.size());

	for (const BlockPos& oldPos : mAttachedBlocks) {
		FullBlock fb = region.getBlockAndData(oldPos);
		Unique<CompoundTag> beTag;
		if (BlockEntity* be = region.getBlockEntity(oldPos)) {
			auto tag = make_unique<CompoundTag>();
			if (be->save(*tag)) {
				beTag = std::move(tag);
			}
		}
		moved.push_back({ oldPos, oldPos.neighbor(moveDir), fb, std::move(beTag) });
	}

	for (const auto& entry : moved) {
		region.setBlockAndData(entry.oldPos, FullBlock::AIR, Block::UPDATE_ALL);
	}

	if (mState == PistonState::Expanding && Block::mPistonArm && Block::mMovingBlock) {
		BlockPos armPos = mPosition.neighbor(pushFacing);
		DataID armData = 0;
		Block::mPistonArm->getBlockState(BlockState::FacingDirection).set(armData, facing);
		auto mbe = make_unique<MovingBlockEntity>(armPos);
		mbe->setBlock(FullBlock(Block::mPistonArm->mID, armData));
		mbe->setPistonPos(mPosition);
		region.setBlockAndData(armPos, FullBlock(Block::mMovingBlock->mID, 0), Block::UPDATE_CLIENTS, nullptr, std::move(mbe));
	}

	for (auto& entry : moved) {
		if (Block::mMovingBlock) {
			auto mbe = make_unique<MovingBlockEntity>(entry.newPos);
			mbe->setBlock(entry.block);
			mbe->setPistonPos(mPosition);
			if (entry.entityTag) {
				mbe->setMovingEntity(std::move(entry.entityTag));
			}
			region.setBlockAndData(entry.newPos, FullBlock(Block::mMovingBlock->mID, 0), Block::UPDATE_CLIENTS, nullptr, std::move(mbe));
		}
	}
}

void PistonBlockEntity::_spawnBlocks(BlockSource& region, bool wasExpanding) {
	FacingID facing = PistonBlock::getFacing(region.getData(mPosition));
	FacingID pushFacing = Facing::isHorizontal(facing) ? Facing::OPPOSITE_FACING[facing] : facing;
	FacingID moveDir = wasExpanding ? pushFacing : Facing::OPPOSITE_FACING[pushFacing];

	if (wasExpanding && Block::mPistonArm) {
		BlockPos armPos = mPosition.neighbor(pushFacing);
		if (BlockEntity* be = region.getBlockEntity(armPos)) {
			if (be->getType() == BlockEntityType::MovingBlock) {
				FullBlock fb = static_cast<MovingBlockEntity*>(be)->getBlock();
				region.setBlockAndData(armPos, fb, Block::UPDATE_ALL);
			}
		}
	}

	for (const BlockPos& oldPos : mAttachedBlocks) {
		BlockPos dstPos = oldPos.neighbor(moveDir);
		if (BlockEntity* be = region.getBlockEntity(dstPos)) {
			if (be->getType() == BlockEntityType::MovingBlock) {
				auto* mbe = static_cast<MovingBlockEntity*>(be);
				FullBlock fb = mbe->getBlock();
				Unique<CompoundTag> entityTag = mbe->takeMovingEntity();
				region.setBlockAndData(dstPos, fb, Block::UPDATE_ALL);
				if (entityTag) {
					if (BlockEntity* restored = region.getBlockEntity(dstPos)) {
						entityTag->putInt("x", dstPos.x);
						entityTag->putInt("y", dstPos.y);
						entityTag->putInt("z", dstPos.z);
						restored->load(*entityTag);
						restored->setChanged();
					}
				}
			}
		}
	}

	_clear();
}

void PistonBlockEntity::_clear() {
	mAttachedBlocks.clear();
	mBreakBlocks.clear();
}

void PistonBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	mLastProgress = mProgress;

	const FullBlock self = region.getBlockAndData(mPosition);
	if (!Block::mPiston || (self.id != Block::mPiston->mID && (!Block::mStickyPiston || self.id != Block::mStickyPiston->mID))) {
		return;
	}
	mSticky = (Block::mStickyPiston && self.id == Block::mStickyPiston->mID);

	if (mState == PistonState::Expanding) {
		mProgress += 0.5f;
		if (mProgress >= 1.0f) {
			mProgress = 1.0f;
			mState = PistonState::Expanded;
			mNewState = PistonState::Expanded;
			if (!region.getLevel().isClientSide()) {
				_spawnBlocks(region, true);
			}
		}
		return;
	}

	if (mState == PistonState::Retracting) {
		mProgress -= 0.5f;
		if (mProgress <= 0.0f) {
			if (!region.getLevel().isClientSide()) {
				_spawnBlocks(region, false);
			}
			mProgress = 0.0f;
			mLastProgress = 0.0f;
			mState = PistonState::Retracted;
			mNewState = PistonState::Retracted;
		}
		return;
	}

	if (region.getLevel().isClientSide()) {
		return;
	}

	bool powered = region.getDimension().getCircuitSystem().getStrength(mPosition) > 0;
	FacingID facing = PistonBlock::getFacing(self.data);
	FacingID pushFacing = Facing::isHorizontal(facing) ? Facing::OPPOSITE_FACING[facing] : facing;

	if (powered && mState == PistonState::Retracted) {
		_clear();
		BlockPos frontPos = mPosition.neighbor(pushFacing);
		if (_attachedBlockWalker(region, frontPos, pushFacing, pushFacing)) {
			mState = PistonState::Expanding;
			mNewState = PistonState::Expanded;
			mProgress = 0.0f;
			mLastProgress = 0.0f;
			_spawnMovingBlocks(region);
			setChanged();
		}
	} else if (!powered && mState == PistonState::Expanded) {
		_clear();
		mState = PistonState::Retracting;
		mNewState = PistonState::Retracted;
		mProgress = 1.0f;
		mLastProgress = 1.0f;
		BlockPos armPos = mPosition.neighbor(pushFacing);
		if (Block::mPistonArm && region.getBlockID(armPos) == Block::mPistonArm->mID) {
			region.setBlock(armPos, BlockID::AIR, Block::UPDATE_ALL);
		}
		if (mSticky) {
			BlockPos pullPos = armPos.neighbor(pushFacing);
			const Block& pullBlock = region.getBlock(pullPos);
			if (!pullBlock.isType(Block::mAir) && !pullBlock.hasProperty(BlockProperty::Immovable)) {
				if (!_attachedBlockWalker(region, pullPos, Facing::OPPOSITE_FACING[pushFacing], Facing::OPPOSITE_FACING[pushFacing])) {
					_clear();
				}
			}
		}
		_spawnMovingBlocks(region);
		setChanged();
	}
}
