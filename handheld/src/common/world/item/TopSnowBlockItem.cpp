/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/TopSnowBlockItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/TopSnowBlock.h"
#include "world/phys/AABB.h"

TopSnowBlockItem::TopSnowBlockItem(const std::string& name, int id)
	: BlockItem(name, id) {
}

bool TopSnowBlockItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	if (instance.isEmptyStack()) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	BlockPos pos(x, y, z);
	FullBlock current = region.getBlockAndData(pos);
	if (Block::mTopSnow && current.id != Block::mTopSnow->mID && face < Facing::MAX) {
		BlockPos adj = pos.relative(face);
		FullBlock adjFb = region.getBlockAndData(adj);
		if (adjFb.id == Block::mTopSnow->mID) {
			pos = adj;
			current = adjFb;
		}
	}

	if (Block::mTopSnow && current.id == Block::mTopSnow->mID) {
		int height = TopSnowBlock::dataIDToHeight(current.data);
		if (height < TopSnowBlock::MAX_HEIGHT) {
			DataID newData = TopSnowBlock::buildData(region, pos, height + 1, false);
			AABB tmpAABB;
			const AABB& nextBB = Block::mTopSnow->getAABB(region, pos, tmpAABB, newData, true, newData);
			if ((nextBB.isEmpty() || region.isUnobstructedByEntities(nextBB)) &&
			    region.setBlockAndData(pos, FullBlock(Block::mTopSnow->mID, newData), Block::UPDATE_ALL, &entity)) {
				entity.useItem(instance);
				return true;
			}
			return false;
		}
	}

	return BlockItem::useOn(instance, entity, x, y, z, face, clickX, clickY, clickZ);
}
