/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class HorseArmorItem : public Item {
public:
	enum class HorseArmorTier : int {
		TIER_NONE = 0,
		TIER_LEATHER = 1,
		TIER_IRON = 2,
		TIER_GOLD = 3,
		TIER_DIAMOND = 4
	};

	static const int mHealthPerTier[5];

	HorseArmorItem(const std::string& name, int id, int modelIndex, HorseArmorTier tier);

	HorseArmorTier getTier() const { return mTier; }
	int getDefense() const { return mHealthPerTier[enum_cast(mTier)]; }
	int getModelIndex() const { return mModelIndex; }
	Color getColor(const ItemInstance& instance) const override;
	void setColor(ItemInstance& instance, const Color& color) const;
	void clearColor(ItemInstance& instance) const;

private:
	int mModelIndex = 0;
	HorseArmorTier mTier = HorseArmorTier::TIER_NONE;
};
