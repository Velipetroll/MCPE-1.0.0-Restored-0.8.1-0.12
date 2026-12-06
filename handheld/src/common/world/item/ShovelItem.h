/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/DiggerItem.h"

class ShovelItem : public DiggerItem {
public:
	ShovelItem(const std::string& name, int id, const Tier& tier);

	bool canDestroySpecial(const Block* block) const override;
	int getEnchantSlot() const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
