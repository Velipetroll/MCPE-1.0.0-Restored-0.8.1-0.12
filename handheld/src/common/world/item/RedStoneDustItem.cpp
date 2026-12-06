/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/RedStoneDustItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"

RedStoneDustItem::RedStoneDustItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
}

bool RedStoneDustItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (instance.isEmptyStack() || !Block::mRedStoneDust) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	BlockPos placePos(x, y, z);
	if (!region.getBlock(placePos).canBeBuiltOver(region, placePos)) {
		placePos = placePos.relative(face);
	}
	if (region.isEmptyBlock(placePos) && Block::mRedStoneDust->mayPlace(region, placePos)) {
		if (region.setBlockAndData(placePos, FullBlock(Block::mRedStoneDust->mID, 0), Block::UPDATE_ALL, &entity)) {
			entity.useItem(instance);
			return true;
		}
	}
	return false;
}
