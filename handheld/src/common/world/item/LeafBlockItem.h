/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/AuxDataBlockItem.h"

class LeafBlockItem : public AuxDataBlockItem {
public:
	LeafBlockItem(const std::string& name, int id, const Block* parentBlock);

	int getLevelDataForAuxValue(int auxValue) const override;
};
