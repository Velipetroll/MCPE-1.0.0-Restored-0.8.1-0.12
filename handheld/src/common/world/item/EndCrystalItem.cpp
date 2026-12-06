/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/EndCrystalItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"

EndCrystalItem::EndCrystalItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(64);
}

bool EndCrystalItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(face, clickX, clickY, clickZ);
	if (instance.isEmptyStack()) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	BlockID bid = region.getBlockID(pos);
	bool validBase = (Block::mObsidian && bid == Block::mObsidian->mID) ||
	                 (Block::mBedrock && bid == Block::mBedrock->mID);
	if (validBase && region.isEmptyBlock(pos.above()) && region.isEmptyBlock(pos.above(2))) {
		entity.useItem(instance);
		return true;
	}
	return false;
}
