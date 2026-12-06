/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class BlockItem : public Item {
public:
	BlockItem(const std::string& name, int id);

	bool isValidAuxValue(int auxValue) const override;
	BlockShape getBlockShape() const override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
