/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class EnchantedBookItem : public Item {
public:
	EnchantedBookItem(const std::string& name, int id);
	bool isGlint(const ItemInstance* instance) const override {
		UNUSED_PARAMETER(instance);
		return true;
	}
	int getEnchantSlot() const override;
};
