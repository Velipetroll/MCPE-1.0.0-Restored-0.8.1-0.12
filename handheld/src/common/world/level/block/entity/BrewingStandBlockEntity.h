/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include <array>

class BrewingStandBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 4;
	static constexpr int BREW_TIME = 400;

	explicit BrewingStandBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onChanged(BlockSource& region) override;
	void onRemoved(BlockSource& region) override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override {}
	void stopOpen(Player& player) override {}

	bool canPushInItem(BlockSource& region, int slot, int face, ItemInstance* item) override;
	bool canPullOutItem(BlockSource& region, int slot, int face, ItemInstance* item) override;

	int getBrewTime() const { return mBrewTime; }
	void setBrewTime(int time) { mBrewTime = time; }

	bool isBrewable() const;
	void brew();
	void brew(BlockSource& region);
	int getRedstoneSignalFromContainer() const;

private:
	mutable std::array<ItemInstance, CONTAINER_SIZE> mItems;
	int mBrewTime = 0;
	int mLastPotionCount = 0;
	int mIngredientId = 0;
};
