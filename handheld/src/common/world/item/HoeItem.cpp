/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/HoeItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"

HoeItem::HoeItem(const std::string& name, int id, const Tier& tier)
	: Item(name, static_cast<short>(id))
	, mTier(tier) {
	setMaxStackSize(1);
	setMaxDamage(tier.getUses());
	setHandEquipped();
}

int HoeItem::getEnchantSlot() const {
	return EnchantSlot::Hoe;
}

int HoeItem::getEnchantValue() const {
	return mTier.getEnchantmentValue();
}

bool HoeItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (face == Facing::DOWN || instance.isEmptyStack() || !Block::mFarmland) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	BlockID bid = region.getBlockID(pos);
	bool validGround = (Block::mGrass && bid == Block::mGrass->mID) ||
	                   (Block::mDirt && bid == Block::mDirt->mID) ||
	                   (Block::mGrassPathBlock && bid == Block::mGrassPathBlock->mID);
	if (validGround && region.isEmptyBlock(pos.above())) {
		if (region.setBlockAndData(pos, FullBlock(Block::mFarmland->mID, 0), Block::UPDATE_ALL, &entity)) {
			instance.hurtAndBreak(1, &entity);
			return true;
		}
	}
	return false;
}
