/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class BottleItem : public Item {
public:
	BottleItem(const std::string& name, int id);

	bool isLiquidClipItem(int auxValue) const override {
		UNUSED_PARAMETER(auxValue);
		return true;
	}
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
