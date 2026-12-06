/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/AuxDataBlockItem.h"
#include "world/item/ItemInstance.h"
#include "world/level/block/Block.h"

AuxDataBlockItem::AuxDataBlockItem(const std::string& name, int id, const Block* parentBlock)
	: BlockItem(name, id)
	, mParentBlock(parentBlock) {
	setStackedByData(true);
}

int AuxDataBlockItem::getLevelDataForAuxValue(int auxValue) const {
	return auxValue;
}

std::string AuxDataBlockItem::buildDescriptionName(const ItemInstance& instance) const {
	if (mParentBlock) {
		return mParentBlock->buildDescriptionName(static_cast<DataID>(instance.getAuxValue()));
	}
	return BlockItem::buildDescriptionName(instance);
}
