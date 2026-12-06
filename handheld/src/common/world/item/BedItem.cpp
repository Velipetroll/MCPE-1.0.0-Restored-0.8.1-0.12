/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BedItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/BedBlock.h"
#include "util/Math.h"

BedItem::BedItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
}

bool BedItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (face != Facing::UP || instance.isEmptyStack() || !Block::mBed) {
		return false;
	}

	static const int kDirX[4] = { 0, -1, 0, 1 };
	static const int kDirZ[4] = { 1, 0, -1, 0 };

	BlockSource& region = entity.getRegion();
	BlockPos footPos(x, y, z);
	if (!region.getBlock(footPos).canBeBuiltOver(region, footPos)) {
		footPos = footPos.above();
	}

	int dir = Math::floor((entity.mRot.y * 4.0f / 360.0f) + 0.5f) & 3;
	BlockPos headPos(footPos.x + kDirX[dir], footPos.y, footPos.z + kDirZ[dir]);

	if (region.isEmptyBlock(footPos) && region.isEmptyBlock(headPos) &&
	    region.isSolidBlockingBlock(footPos.below()) && region.isSolidBlockingBlock(headPos.below())) {
		region.setBlockAndData(footPos, FullBlock(Block::mBed->mID, static_cast<DataID>(dir)), Block::UPDATE_ALL, &entity);
		region.setBlockAndData(headPos, FullBlock(Block::mBed->mID, static_cast<DataID>(dir | BedBlock::HEAD_PIECE_DATA)), Block::UPDATE_ALL, &entity);
		entity.useItem(instance);
		return true;
	}
	return false;
}
