/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include <array>

class HopperBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 5;
	static constexpr int MOVE_ITEM_SPEED = 8;

	explicit HopperBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onRemoved(BlockSource& region) override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override {}
	void stopOpen(Player& player) override {}

	int getRedstoneSignalFromContainer() const;
	void checkForSmeltEverythingAchievement(BlockSource& region);

private:
	bool _tryMoveItems(BlockSource& region);
	bool _pushOutItems(BlockSource& region);
	bool _pullInItems(BlockSource& region);
	Container* _getContainerAt(BlockSource& region, const BlockPos& pos);

	mutable std::array<ItemInstance, CONTAINER_SIZE> mItems;
	int mTransferCooldown = -1;
};
