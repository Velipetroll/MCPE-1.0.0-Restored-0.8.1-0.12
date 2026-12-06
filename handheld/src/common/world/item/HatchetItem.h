/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/DiggerItem.h"

class HatchetItem : public DiggerItem {
public:
	HatchetItem(const std::string& name, int id, const Tier& tier);

	float getDestroySpeed(ItemInstance* instance, const Block* block) override;
	int getEnchantSlot() const override;
};
