/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BlockItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "client/renderer/block/BlockGraphics.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"

BlockItem::BlockItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	mBlockId = static_cast<BlockID>(mId);
}

bool BlockItem::isValidAuxValue(int auxValue) const {
	const Block* block = Block::mBlocks[mBlockId];
	return block ? block->isValidAuxValue(auxValue) : Item::isValidAuxValue(auxValue);
}

BlockShape BlockItem::getBlockShape() const {
	const BlockGraphics* bg = BlockGraphics::mBlocks[mBlockId];
	return bg ? bg->getBlockShape() : BlockShape::BLOCK;
}

std::string BlockItem::buildDescriptionName(const ItemInstance& instance) const {
	const Block* block = Block::mBlocks[mBlockId];
	if (block) {
		return block->buildDescriptionName(static_cast<DataID>(instance.getAuxValue()));
	}
	return Item::buildDescriptionName(instance);
}

bool BlockItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	const Block* block = Block::mBlocks[mBlockId];
	if (!block || instance.isEmptyStack()) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	BlockPos placePos(x, y, z);
	const Block& targetBlock = region.getBlock(placePos);
	if (!targetBlock.canBeBuiltOver(region, placePos)) {
		placePos = placePos.relative(face);
	} else {
		face = Facing::UP;
	}

	if (!block->mayPlace(region, placePos, face)) {
		return false;
	}

	DataID data = static_cast<DataID>(block->getPlacementDataValue(
		entity, placePos, face, Vec3(clickX, clickY, clickZ),
		getLevelDataForAuxValue(instance.getAuxValue())));

	AABB tmpAABB;
	const AABB& colAABB = block->getAABB(region, placePos, tmpAABB);
	if (!colAABB.isEmpty() && !region.isUnobstructedByEntities(colAABB)) {
		return false;
	}

	if (region.setBlockAndData(placePos, FullBlock(mBlockId, data), Block::UPDATE_ALL, &entity)) {
		entity.useItem(instance);
		return true;
	}
	return false;
}
