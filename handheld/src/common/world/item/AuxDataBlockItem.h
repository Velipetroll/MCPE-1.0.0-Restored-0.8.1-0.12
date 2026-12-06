/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/BlockItem.h"

class Block;

class AuxDataBlockItem : public BlockItem {
public:
	AuxDataBlockItem(const std::string& name, int id, const Block* parentBlock);

	int getLevelDataForAuxValue(int auxValue) const override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;

protected:
	const Block* mParentBlock = nullptr;
};
