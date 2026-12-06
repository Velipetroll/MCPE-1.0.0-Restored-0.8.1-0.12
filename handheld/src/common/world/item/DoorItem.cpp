/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/DoorItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"
#include "util/Math.h"

DoorItem::DoorItem(const std::string& name, int id, const Material& mat, DoorBlock::DoorType type)
	: Item(name, static_cast<short>(id))
	, mType(type) {
	UNUSED_PARAMETER(mat);
	setMaxStackSize(64);
}

bool DoorItem::place(BlockSource* region, int x, int y, int z, int dir, const Block* block) {
	if (!region || !block) {
		return false;
	}
	const BlockPos pos(x, y, z);
	const BlockPos above = pos.above();
	if (!block->mayPlace(*region, pos)) {
		return false;
	}

	static const int kDx[4] = { 0, -1, 0, 1 };
	static const int kDz[4] = { 1, 0, -1, 0 };
	int d = dir & 3;
	int xd = kDx[d];
	int zd = kDz[d];

	int solidLeft = (region->isSolidBlockingBlock(BlockPos(x - xd, y, z - zd)) ? 1 : 0) +
	                (region->isSolidBlockingBlock(BlockPos(x - xd, y + 1, z - zd)) ? 1 : 0);
	int solidRight = (region->isSolidBlockingBlock(BlockPos(x + xd, y, z + zd)) ? 1 : 0) +
	                 (region->isSolidBlockingBlock(BlockPos(x + xd, y + 1, z + zd)) ? 1 : 0);
	bool doorLeft = (region->getBlockID(BlockPos(x - xd, y, z - zd)) == block->mID) ||
	                (region->getBlockID(BlockPos(x - xd, y + 1, z - zd)) == block->mID);
	bool doorRight = (region->getBlockID(BlockPos(x + xd, y, z + zd)) == block->mID) ||
	                 (region->getBlockID(BlockPos(x + xd, y + 1, z + zd)) == block->mID);

	bool flip = false;
	if ((doorLeft && !doorRight) || solidRight > solidLeft) {
		flip = true;
	}

	region->setBlockAndData(pos, FullBlock(block->mID, static_cast<DataID>(d)), Block::UPDATE_ALL);
	region->setBlockAndData(above, FullBlock(block->mID, static_cast<DataID>(8 | (flip ? 1 : 0))), Block::UPDATE_ALL);
	return true;
}

bool DoorItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (face != Facing::UP || instance.isEmptyStack()) {
		return false;
	}

	const Block* doorBlk = Block::mWoodenDoor;
	switch (mType) {
	case DoorBlock::OAK:     doorBlk = Block::mWoodenDoor; break;
	case DoorBlock::SPRUCE:  doorBlk = Block::mWoodenDoorSpruce; break;
	case DoorBlock::BIRCH:   doorBlk = Block::mWoodenDoorBirch; break;
	case DoorBlock::JUNGLE:  doorBlk = Block::mWoodenDoorJungle; break;
	case DoorBlock::ACACIA:  doorBlk = Block::mWoodenDoorAcacia; break;
	case DoorBlock::DARKOAK: doorBlk = Block::mWoodenDoorDarkOak; break;
	case DoorBlock::IRON:    doorBlk = Block::mIronDoor; break;
	default: break;
	}
	if (!doorBlk) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	int dir = Math::floor(((entity.mRot.y + 180.0f) * 4.0f / 360.0f) - 0.5f) & 3;
	if (place(&region, x, y + 1, z, dir, doorBlk)) {
		entity.useItem(instance);
		return true;
	}
	return false;
}
