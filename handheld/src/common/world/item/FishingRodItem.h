/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class FishingRodItem : public Item {
public:
	FishingRodItem(const std::string& name, int id);

	bool requiresInteract() const override { return true; }
	std::string getInteractText(const Player& player) const override;
	int getEnchantSlot() const override;
	int getEnchantValue() const override { return 1; }
};
