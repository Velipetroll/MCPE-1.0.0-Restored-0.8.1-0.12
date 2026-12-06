/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/level/block/MovingBlock.h"
#include "world/level/block/entity/MovingBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/material/Material.h"
#include "world/item/ItemInstance.h"

MovingBlock::MovingBlock(const std::string& nameId, int id)
	: EntityBlock(nameId, id, Material::getMaterial(MaterialType::Dirt)) {
	setSolid(false);
	mBlockEntityType = BlockEntityType::MovingBlock;
	mProperties = BlockProperty::Immovable;
	mRenderLayer = BlockRenderLayer::RENDERLAYER_OPTIONAL_ALPHATEST;
	setDestroyTime(-1.0f);
	setExplodeable(6000000.0f);
}

ItemInstance MovingBlock::asItemInstance(BlockSource& region, const BlockPos& pos, int blockData) const {
	UNUSED_PARAMETER(region, pos, blockData);
	return ItemInstance();
}

const AABB& MovingBlock::getVisualShape(BlockSource& region, const BlockPos& pos, AABB& bufferAABB, bool isClipping) const {
	auto* mbe = static_cast<MovingBlockEntity*>(region.getBlockEntity(pos));
	if (mbe && mbe->getBlock().id != BlockID::AIR) {
		if (const Block* blk = Block::mBlocks[mbe->getBlock().id]) {
			return blk->getVisualShape(region, pos, bufferAABB, isClipping);
		}
	}
	return AABB::EMPTY;
}

const AABB& MovingBlock::getAABB(BlockSource& region, const BlockPos& pos, AABB& bufferValue, int optionalData, bool isClipping, int clipData) const {
	auto* mbe = static_cast<MovingBlockEntity*>(region.getBlockEntity(pos));
	if (mbe && mbe->getBlock().id != BlockID::AIR) {
		if (const Block* blk = Block::mBlocks[mbe->getBlock().id]) {
			return blk->getAABB(region, pos, bufferValue, optionalData, isClipping, clipData);
		}
	}
	return AABB::EMPTY;
}
