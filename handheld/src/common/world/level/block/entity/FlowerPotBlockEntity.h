/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"

class Block;

class FlowerPotBlockEntity : public BlockEntity {
public:
	explicit FlowerPotBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;

	const Block* getPlantItem() const { return mPlant; }
	int getItemData() const { return mItemData; }
	void setPlantItem(const Block* item, int data);

private:
	const Block* mPlant = nullptr;
	int mItemData = 0;
};
