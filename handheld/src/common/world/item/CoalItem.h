/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class CoalItem : public Item {
public:
	static const int STONE_COAL = 0;
	static const int CHAR_COAL = 1;

	CoalItem(const std::string& name, int id);
	bool isValidAuxValue(int auxValue) const override { return auxValue == STONE_COAL || auxValue == CHAR_COAL; }
	std::string buildDescriptionName(const ItemInstance& instance) const override;
};
