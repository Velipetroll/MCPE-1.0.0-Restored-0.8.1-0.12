/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class HoeItem : public Item {
public:
	HoeItem(const std::string& name, int id, const Tier& tier);

	int getEnchantSlot() const override;
	int getEnchantValue() const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;

private:
	const Tier& mTier;
};
