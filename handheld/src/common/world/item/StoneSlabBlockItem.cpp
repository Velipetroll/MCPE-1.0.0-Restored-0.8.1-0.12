/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/StoneSlabBlockItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/SlabBlock.h"
#include "world/phys/AABB.h"

StoneSlabBlockItem::StoneSlabBlockItem(const std::string& name, int id)
	: AuxDataBlockItem(name, id, Block::mBlocks[id + 256]) {
}

bool StoneSlabBlockItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	if (instance.isEmptyStack()) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	FullBlock current = region.getBlockAndData(pos);
	const Block* doubleSlab = (Block::mStoneSlab && current.id == Block::mStoneSlab->mID) ? Block::mDoubleStoneSlab
	                        : (Block::mStoneSlab2 && current.id == Block::mStoneSlab2->mID) ? Block::mDoubleStoneSlab2
	                        : nullptr;
	if (doubleSlab && current.id == mBlockId) {
		int itemVariant = instance.getAuxValue() & 0x7;
		int curVariant = current.data & 0x7;
		bool bottom = SlabBlock::isBottomSlab(current.data);
		if (itemVariant == curVariant && ((face == Facing::UP && bottom) || (face == Facing::DOWN && !bottom))) {
			AABB tmpAABB;
			bool unobstructed = region.isUnobstructedByEntities(doubleSlab->getAABB(region, pos, tmpAABB));
			if (unobstructed && region.setBlockAndData(pos, FullBlock(doubleSlab->mID, static_cast<DataID>(curVariant)), Block::UPDATE_ALL, &entity)) {
				entity.useItem(instance);
				return true;
			}
			return false;
		}
	}

	return BlockItem::useOn(instance, entity, x, y, z, face, clickX, clickY, clickZ);
}
