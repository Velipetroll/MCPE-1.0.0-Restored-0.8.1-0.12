/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class ShearsItem : public Item {
public:
	ShearsItem(const std::string& name, int id);

	bool canDestroySpecial(const Block* block) const override;
	int getEnchantSlot() const override;
	float getDestroySpeed(ItemInstance* instance, const Block* block) override;
	bool mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) override;
};
