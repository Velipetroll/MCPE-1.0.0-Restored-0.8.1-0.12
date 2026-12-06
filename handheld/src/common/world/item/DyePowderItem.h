/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include <string>

class DyePowderItem : public Item {
public:
	static const std::string COLOR_DESCS[16];

	DyePowderItem(const std::string& name, int id);

	bool isDye() const override { return true; }
	bool isValidAuxValue(int auxValue) const override { return auxValue >= 0 && auxValue < 16; }
	std::string buildDescriptionName(const ItemInstance& instance) const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
