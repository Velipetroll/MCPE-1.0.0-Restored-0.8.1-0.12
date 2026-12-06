/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/item/ItemInstance.h"

class ItemFrameBlockEntity : public BlockEntity {
public:
	explicit ItemFrameBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	float getShadowRadius(BlockSource& region) const override { return 0.0f; }

	ItemInstance& getItem() { return mItem; }
	const ItemInstance& getItem() const { return mItem; }
	ItemInstance& getFramedItem() { return mItem; }
	const ItemInstance& getFramedItem() const { return mItem; }
	void setItem(BlockSource& region, const ItemInstance& item);

	int getRotation() const { return mRotation; }
	void setRotation(int rotation);
	void rotateFramedItem(BlockSource& region);
	void dropFramedItem(BlockSource& region, bool dropFrame = true);

	int getClockFrame() const { return mClockFrame; }
	int getComparatorSignal() const;

private:
	ItemInstance mItem;
	int mRotation = 0;
	float mItemDropChance = 1.0f;
	int mClockFrame = 0;
};
