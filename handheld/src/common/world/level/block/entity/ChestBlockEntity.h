#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include <array>

class Player;

class ChestBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 27;

	std::array<ItemInstance, CONTAINER_SIZE> mItems;
	bool mHasPair = false;
	bool mIsMainSubchest = false;
	int mPairX = 0;
	int mPairZ = 0;
	float mOpenness = 0.0f;
	float mOldOpenness = 0.0f;
	int mOpenCount = 0;

	ChestBlockEntity(BlockEntityType type, const std::string& id, BlockEntityRendererId rendererId, const BlockPos& pos);
	~ChestBlockEntity() override = default;

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onRemoved(BlockSource& region) override;
	void onMove() override { BlockEntity::onMove(); }
	void onMove(BlockSource& region, const BlockPos& from, const BlockPos& to);
	void triggerEvent(int b0, int b1) override;
	void clearCache() override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void setItem(int slot, const ItemInstance& item);
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override;
	void stopOpen(Player& player) override;

	void pairWith(ChestBlockEntity* chest, bool lead);
	void tryPairWithNeighbors(BlockSource& region);
	void unpair(BlockSource& region);
	void unpair();
	bool isLargeChest() const { return mHasPair; }
	bool isMainSubchest() const { return mIsMainSubchest; }
	BlockPos getPairedChestPosition() const;
	bool canPairWith(ChestBlockEntity* other) const;

	bool canOpen(BlockSource& region) const;
	void openBy(Player& player);
	int getOpenCount() const { return mOpenCount; }
	float getOpenness() const { return mOpenness; }
	float getOldOpenness() const { return mOldOpenness; }
	bool isEnderChest() const { return mType == BlockEntityType::EnderChest; }

private:
	ChestBlockEntity* mPairedChest = nullptr;
	bool mCheckedPair = false;
};
