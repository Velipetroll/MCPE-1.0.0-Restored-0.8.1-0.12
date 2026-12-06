/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/WaterlilyBlockItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/material/Material.h"

WaterLilyBlockItem::WaterLilyBlockItem(const std::string& name, int id)
	: BlockItem(name, id) {
}

bool WaterLilyBlockItem::isLiquidClipItem(int auxValue) const {
	UNUSED_PARAMETER(auxValue);
	return true;
}

bool WaterLilyBlockItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(face, clickX, clickY, clickZ);
	if (instance.isEmptyStack()) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	const BlockPos above = pos.above();
	if (region.getMaterial(pos).isType(MaterialType::Water) && region.getData(pos) == 0 && region.isEmptyBlock(above)) {
		if (region.setBlockAndData(above, FullBlock(mBlockId, 0), Block::UPDATE_ALL, &entity)) {
			entity.useItem(instance);
			return true;
		}
	}
	return false;
}
