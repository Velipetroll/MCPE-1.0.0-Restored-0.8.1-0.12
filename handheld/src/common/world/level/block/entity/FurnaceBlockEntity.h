#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include <array>

class Player;

class FurnaceBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int SLOT_INPUT = 0;
	static constexpr int SLOT_FUEL = 1;
	static constexpr int SLOT_RESULT = 2;
	static constexpr int CONTAINER_SIZE = 3;
	static constexpr int BURN_INTERVAL = 200;

	std::array<ItemInstance, CONTAINER_SIZE> mItems;
	int mLitTime = 0;
	int mLitDuration = 0;
	int mCookingProgress = 0;

	explicit FurnaceBlockEntity(const BlockPos& pos);
	~FurnaceBlockEntity() override = default;

	static int getBurnDuration(const ItemInstance& item);
	static bool isFuel(const ItemInstance& item);
	static ItemInstance getSmeltingResult(const ItemInstance& input);

	bool isLit() const { return mLitTime > 0; }
	int getBurnProgress(int maxWidth) const { return mCookingProgress * maxWidth / BURN_INTERVAL; }
	int getLitProgress(int maxHeight) const;

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onRemoved(BlockSource& region) override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void setItem(int slot, const ItemInstance& item);
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override { UNUSED_PARAMETER(player); }
	void stopOpen(Player& player) override { UNUSED_PARAMETER(player); }

	bool canPushInItem(BlockSource& region, int slot, int face, ItemInstance* item) override;
	bool canPullOutItem(BlockSource& region, int slot, int face, ItemInstance* item) override;
};
