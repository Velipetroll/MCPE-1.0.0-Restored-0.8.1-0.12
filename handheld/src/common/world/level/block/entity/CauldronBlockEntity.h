/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include "world/Container.h"
#include "world/item/ItemInstance.h"
#include "world/item/alchemy/Potion.h"
#include "Core/Math/Color.h"
#include <array>

class CauldronBlockEntity : public BlockEntity, public Container {
public:
	static constexpr int CONTAINER_SIZE = 1;
	static constexpr int SLOT_DYES = 0;

	explicit CauldronBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;
	void tick(BlockSource& region) override;
	void onChanged(BlockSource& region) override;

	ItemInstance* getItem(int slot) const override;
	void setItem(int slot, const ItemInstance* item) override;
	void removeItem(int slot, int count) override;
	std::string getName() const override;
	int getContainerSize() const override { return CONTAINER_SIZE; }
	int getMaxStackSize() const override { return 64; }
	void startOpen(Player& player) override {}
	void stopOpen(Player& player) override {}

	int getPotionId() const { return mPotionId; }
	void setPotionId(int potionId);

	Potion::PotionType getPotionType() const { return mPotionType; }
	void setPotionType(Potion::PotionType type);

	bool hasCustomColor() const { return mCustomColor != Color::NIL; }
	const Color& getCustomColor() const { return mCustomColor; }
	void setCustomColor(const Color& color);

	Color getColor() const;
	Color getPotionColor() const;
	void mixDyes();

private:
	mutable std::array<ItemInstance, CONTAINER_SIZE> mItems;
	int mPotionId = -1;
	Potion::PotionType mPotionType = Potion::PotionType::Normal;
	Color mCustomColor = Color::NIL;
};
