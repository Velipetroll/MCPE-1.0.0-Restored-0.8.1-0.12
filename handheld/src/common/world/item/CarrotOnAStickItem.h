/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class CarrotOnAStickItem : public Item {
public:
	CarrotOnAStickItem(const std::string& name, int id);
	bool requiresInteract() const override { return true; }
	int getEnchantSlot() const override;
};
