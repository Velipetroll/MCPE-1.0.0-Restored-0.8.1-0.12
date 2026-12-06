/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/FlowerPotBlockEntity.h"
#include "world/level/block/Block.h"
#include "nbt/CompoundTag.h"

FlowerPotBlockEntity::FlowerPotBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::FlowerPot, pos, "FlowerPot") {
	mRendererId = TR_DEFAULT_RENDERER;
}

void FlowerPotBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	int blockId = tag.getShort("item");
	if (blockId > 0 && blockId < 256) {
		mPlant = Block::mBlocks[blockId];
	} else {
		mPlant = nullptr;
	}
	mItemData = tag.getInt("mData");
}

bool FlowerPotBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	tag.putShort("item", static_cast<short>(mPlant ? mPlant->mID : 0));
	tag.putInt("mData", mItemData);
	return true;
}

void FlowerPotBlockEntity::setPlantItem(const Block* item, int data) {
	mPlant = item;
	mItemData = data;
	setChanged();
}
