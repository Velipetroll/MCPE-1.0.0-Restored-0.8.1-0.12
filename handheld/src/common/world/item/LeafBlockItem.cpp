/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/LeafBlockItem.h"

LeafBlockItem::LeafBlockItem(const std::string& name, int id, const Block* parentBlock)
	: AuxDataBlockItem(name, id, parentBlock) {
}

int LeafBlockItem::getLevelDataForAuxValue(int auxValue) const {
	return auxValue | 4;
}
