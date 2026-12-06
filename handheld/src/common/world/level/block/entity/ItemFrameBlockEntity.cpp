/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/ItemFrameBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/level/block/LevelEvent.h"
#include "world/item/Item.h"
#include "nbt/CompoundTag.h"

ItemFrameBlockEntity::ItemFrameBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::ItemFrame, pos, "ItemFrame") {
	mRendererId = TR_ITEMFRAME_RENDERER;
}

void ItemFrameBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	mItem.setNull();
	if (const CompoundTag* itemTag = tag.getCompound("Item")) {
		mItem.load(*itemTag);
	}
	if (tag.contains("ItemRotation", Tag::Type::Float)) {
		mRotation = static_cast<int>(tag.getFloat("ItemRotation")) % 8;
	} else {
		mRotation = tag.getInt("ItemRotation") % 8;
	}
	if (mRotation < 0) {
		mRotation += 8;
	}
	mItemDropChance = tag.contains("ItemDropChance") ? tag.getFloat("ItemDropChance") : 1.0f;
}

bool ItemFrameBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (!mItem.isNull()) {
		if (auto itemTag = mItem.save()) {
			tag.putCompound("Item", std::move(itemTag));
		}
		tag.putFloat("ItemRotation", static_cast<float>(mRotation));
		tag.putFloat("ItemDropChance", mItemDropChance);
	}
	return true;
}

void ItemFrameBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if (!mItem.isNull() && mItem.getItem() == Item::mClock) {
		mClockFrame = static_cast<int>(region.getLevel().getTime() % 64);
	}
}

void ItemFrameBlockEntity::setItem(BlockSource& region, const ItemInstance& item) {
	if (item.isNull()) {
		mItem.setNull();
	} else {
		mItem = item;
		mItem.setStackSize(1);
	}
	mRotation = 0;
	setChanged();
	region.updateNeighborsAt(mPosition);
	if (!mItem.isNull()) {
		region.getLevel().broadcastDimensionEvent(region, LevelEvent::SoundItemFrameAddItem, Vec3(mPosition) + Vec3(0.5f), 0);
	}
}

void ItemFrameBlockEntity::setRotation(int rotation) {
	mRotation = ((rotation % 8) + 8) % 8;
	setChanged();
}

void ItemFrameBlockEntity::rotateFramedItem(BlockSource& region) {
	if (mItem.isNull()) {
		return;
	}
	mRotation = (mRotation + 1) % 8;
	setChanged();
	region.updateNeighborsAt(mPosition);
	region.getLevel().broadcastDimensionEvent(region, LevelEvent::SoundItemFrameRotateItem, Vec3(mPosition) + Vec3(0.5f), 0);
}

void ItemFrameBlockEntity::dropFramedItem(BlockSource& region, bool dropFrame) {
	if (!region.getLevel().isClientSide()) {
		if (!mItem.isNull() && mItemDropChance > 0.0f) {
			if (const Block* dropper = Block::mItemFrame ? Block::mItemFrame : Block::mAir) {
				dropper->popResource(region, mPosition, mItem);
			}
			mItem.setNull();
			mRotation = 0;
			setChanged();
			region.updateNeighborsAt(mPosition);
			region.getLevel().broadcastDimensionEvent(region, LevelEvent::SoundItemFrameRemoveItem, Vec3(mPosition) + Vec3(0.5f), 0);
		}
		if (dropFrame && Item::mItemFrame) {
			if (const Block* dropper = Block::mItemFrame ? Block::mItemFrame : Block::mAir) {
				dropper->popResource(region, mPosition, ItemInstance(Item::mItemFrame, 1));
			}
		}
	}
}

int ItemFrameBlockEntity::getComparatorSignal() const {
	if (mItem.isNull()) {
		return 0;
	}
	return 1 + (mRotation % 8);
}
