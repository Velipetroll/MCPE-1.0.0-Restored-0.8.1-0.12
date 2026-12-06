/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ShovelItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"

ShovelItem::ShovelItem(const std::string& name, int id, const Tier& tier)
	: DiggerItem(name, id, 1, tier, {
		Block::mGrass,
		Block::mDirt,
		Block::mSand,
		Block::mGravel,
		Block::mTopSnow,
		Block::mSnow,
		Block::mClay,
		Block::mFarmland,
		Block::mMycelium,
		Block::mPodzol,
		Block::mSoulSand,
		Block::mGrassPathBlock
	}) {
}

bool ShovelItem::canDestroySpecial(const Block* block) const {
	return block && block->hasProperty(BlockProperty::Snow);
}

int ShovelItem::getEnchantSlot() const {
	return EnchantSlot::Shovel;
}

bool ShovelItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (face == Facing::DOWN || instance.isEmptyStack() || !Block::mGrassPathBlock || !Block::mGrass) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	if (region.getBlockID(pos) == Block::mGrass->mID && region.isEmptyBlock(pos.above())) {
		if (region.setBlockAndData(pos, FullBlock(Block::mGrassPathBlock->mID, 0), Block::UPDATE_ALL, &entity)) {
			instance.hurtAndBreak(1, &entity);
			return true;
		}
	}
	return false;
}
