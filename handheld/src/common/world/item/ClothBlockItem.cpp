/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ClothBlockItem.h"
#include "world/item/DyePowderItem.h"
#include "world/item/ItemInstance.h"
#include "world/level/block/ClothBlock.h"
#include "locale/I18n.h"

ClothBlockItem::ClothBlockItem(const std::string& name, int id, const Block* block)
	: AuxDataBlockItem(name, id, block) {
}

int ClothBlockItem::getLevelDataForAuxValue(int auxValue) const {
	return ClothBlock::getBlockDataForItemAuxValue(auxValue);
}

std::string ClothBlockItem::buildDescriptionName(const ItemInstance& instance) const {
	int idx = ClothBlock::getBlockDataForItemAuxValue(instance.getAuxValue()) & 15;
	return I18n::get(mDescriptionId + "." + DyePowderItem::COLOR_DESCS[idx] + ".name");
}
