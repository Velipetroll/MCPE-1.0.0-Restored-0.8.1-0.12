/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BucketItem.h"
#include "world/item/ItemInstance.h"
#include "world/item/UseAnim.h"
#include "world/entity/Entity.h"
#include "world/entity/player/Player.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/material/Material.h"

BucketItem::BucketItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
	setMaxUseDuration(32);
	setUseAnimation(UseAnimation::Drink);
}

byte BucketItem::getMaxStackSize(const ItemInstance* item) {
	return (item && item->getAuxValue() != 0) ? 1 : 16;
}

bool BucketItem::isEmissive(int data) const {
	return Block::mFlowingLava && data == Block::mFlowingLava->mID;
}

bool BucketItem::isValidAuxValue(int auxValue) const {
	return auxValue == 0 || auxValue == 1 || auxValue == 8 || auxValue == 10;
}

ItemInstance& BucketItem::use(ItemInstance& instance, Player& player) {
	if (instance.getAuxValue() == 1) {
		player.startUsingItem(instance, 32);
	}
	return instance;
}

void BucketItem::useTimeDepleted(ItemInstance* inoutInstance, Level* level, Player* player) {
	UNUSED_PARAMETER(level);
	if (!inoutInstance || !player) {
		return;
	}
	if (inoutInstance->getAuxValue() == 1) {
		player->removeAllEffects();
		if (!player->isCreative()) {
			*inoutInstance = ItemInstance(Item::mBucket, 1, 0);
		}
	}
}

bool BucketItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (instance.isEmptyStack()) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	int aux = instance.getAuxValue();

	if (aux == 0) {
		BlockPos pickPos = pos;
		const Material* mat = &region.getMaterial(pickPos);
		if ((!mat->isType(MaterialType::Water) && !mat->isType(MaterialType::Lava)) || region.getData(pickPos) != 0) {
			pickPos = pos.relative(face);
			mat = &region.getMaterial(pickPos);
		}
		if ((mat->isType(MaterialType::Water) || mat->isType(MaterialType::Lava)) && region.getData(pickPos) == 0) {
			int fillAux = mat->isType(MaterialType::Lava)
				? (Block::mFlowingLava ? Block::mFlowingLava->mID : 10)
				: (Block::mFlowingWater ? Block::mFlowingWater->mID : 8);
			region.setBlock(pickPos, BlockID::AIR, Block::UPDATE_ALL);
			if (!entity.isCreative()) {
				ItemInstance filled(Item::mBucket, 1, static_cast<short>(fillAux));
				if (instance.getStackSize() <= 1) {
					instance = filled;
				} else {
					entity.useItem(instance);
					if (entity.getEntityTypeId() == EntityType::Player) {
						Player& p = static_cast<Player&>(entity);
						if (!p.mOnAddItem || !p.mOnAddItem(filled)) {
							if (Block::mBlocks[1]) Block::mBlocks[1]->popResource(region, pos, filled);
						}
					}
				}
			}
			return true;
		}
		return false;
	}

	if (aux == 8 || aux == 10) {
		BlockPos placePos = region.getBlock(pos).canBeBuiltOver(region, pos) ? pos : pos.relative(face);
		const Block& cur = region.getBlock(placePos);
		if (cur.mID != BlockID::AIR && !cur.getMaterial().isReplaceable() && !cur.getMaterial().isLiquid()) {
			return false;
		}
		if (aux == 8 && region.getDimension().isUltraWarm()) {
			if (!entity.isCreative()) {
				instance = ItemInstance(Item::mBucket, 1, 0);
			}
			return true;
		}
		const Block* liquidBlk = (aux == 10) ? Block::mFlowingLava : Block::mFlowingWater;
		if (liquidBlk && region.setBlockAndData(placePos, FullBlock(liquidBlk->mID, 0), Block::UPDATE_ALL, &entity)) {
			if (!entity.isCreative()) {
				instance = ItemInstance(Item::mBucket, 1, 0);
			}
			return true;
		}
	}

	return false;
}
