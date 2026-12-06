/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include <array>

class DispenserBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 9;

	explicit DispenserBlockEntity(const BlockPos& pos);
	DispenserBlockEntity(BlockEntityType type, const BlockPos& pos, const std::string& id, ContainerType containerType);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void onRemoved(BlockSource& region) override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override {}
	void stopOpen(Player& player) override {}

	int getRandomSlot();
	int addItem(ItemInstance& item);
	int getRedstoneSignalFromContainer() const;

protected:
	mutable std::array<ItemInstance, CONTAINER_SIZE> mItems;
};
