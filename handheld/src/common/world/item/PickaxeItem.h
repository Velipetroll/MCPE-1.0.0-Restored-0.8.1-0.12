/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/DiggerItem.h"

class PickaxeItem : public DiggerItem {
public:
	PickaxeItem(const std::string& name, int id, const Tier& tier);

	bool canDestroySpecial(const Block* block) const override;
	float getDestroySpeed(ItemInstance* instance, const Block* block) override;
	int getEnchantSlot() const override;
};
