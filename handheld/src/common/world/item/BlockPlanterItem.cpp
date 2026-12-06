/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BlockPlanterItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/phys/Vec3.h"

BlockPlanterItem::BlockPlanterItem(const std::string& name, int id, const Block* block, bool usePlacementData)
	: Item(name, static_cast<short>(id))
	, mBlock(block)
	, mUsePlacementData(usePlacementData) {
}

bool BlockPlanterItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	if (!mBlock || instance.isEmptyStack()) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	BlockPos placePos(x, y, z);
	if (!region.getBlock(placePos).canBeBuiltOver(region, placePos)) {
		placePos = placePos.relative(face);
	} else {
		face = Facing::UP;
	}
	if (!mBlock->mayPlace(region, placePos, face)) {
		return false;
	}
	DataID data = 0;
	if (mUsePlacementData) {
		data = static_cast<DataID>(mBlock->getPlacementDataValue(entity, placePos, face, Vec3(clickX, clickY, clickZ), instance.getAuxValue()));
	}
	if (region.setBlockAndData(placePos, FullBlock(mBlock->mID, data), Block::UPDATE_ALL, &entity)) {
		entity.useItem(instance);
		return true;
	}
	return false;
}
