/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/SeedItemComponent.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/phys/Vec3.h"

bool SeedItemComponent::init(Json::Value& data) {
	if (!data.isObject()) {
		return false;
	}
	std::string cropName = data["crop_result"].asString("");
	std::string landName = data["plant_at"].asString("");
	const Block* crop = !cropName.empty() ? Block::lookupByName(cropName, true) : nullptr;
	const Block* land = !landName.empty() ? Block::lookupByName(landName, true) : nullptr;
	if (crop && land) {
		mResult = crop->mID;
		mTargetLand = land->mID;
		return true;
	}
	return false;
}

bool SeedItemComponent::useOn(ItemInstance& instance, Entity& entity, const BlockPos& pos, FacingID face, const Vec3& clickPos) {
	UNUSED_PARAMETER(clickPos);
	if (face != Facing::UP || mResult == BlockID::AIR) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	BlockPos above = pos.above();
	if (region.getBlockID(pos) == mTargetLand && region.isEmptyBlock(above)) {
		region.setBlockAndData(above, FullBlock(mResult, 0), Block::UPDATE_ALL, &entity);
		entity.useItem(instance);
		return true;
	}
	return false;
}
