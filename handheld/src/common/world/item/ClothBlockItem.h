/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/AuxDataBlockItem.h"

class ClothBlockItem : public AuxDataBlockItem {
public:
	ClothBlockItem(const std::string& name, int id, const Block* block);

	int getLevelDataForAuxValue(int auxValue) const override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;
};
