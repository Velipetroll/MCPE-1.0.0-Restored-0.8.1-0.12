/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include "Core/Math/Color.h"
#include <array>
#include <vector>

class BeaconBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 1;

	struct BeamSection {
		Color color;
		int height = 1;
	};

	explicit BeaconBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onRemoved(BlockSource& region) override;
	void applyImmediate(BlockSource& region);
	bool hasAlphaLayer() const override { return true; }

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 1; }
	void startOpen(Player& player) override {}
	void stopOpen(Player& player) override {}

	int getLevels() const { return mLevels; }
	int getPrimaryEffect() const { return mPrimaryEffect; }
	int getSecondaryEffect() const { return mSecondaryEffect; }
	void setPrimaryEffect(int effectId);
	void setSecondaryEffect(int effectId);

	const std::vector<BeamSection>& getBeamSections() const { return mBeamSections; }

	static bool isPaymentItem(const ItemInstance& item);
	static std::vector<int> getTierEffects(int tier);

private:
	void _checkShape(BlockSource& region);
	void _applyEffects(BlockSource& region);
	void _loadClientSideState(const CompoundTag& tag);
	void _saveClientSideState(CompoundTag& tag);

	mutable std::array<ItemInstance, CONTAINER_SIZE> mItems;
	std::vector<BeamSection> mBeamSections;
	int mLevels = 0;
	int mPrimaryEffect = 0;
	int mSecondaryEffect = 0;
};
