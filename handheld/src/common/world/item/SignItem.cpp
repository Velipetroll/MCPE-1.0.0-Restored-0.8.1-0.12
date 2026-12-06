/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/SignItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"
#include "util/Math.h"

SignItem::SignItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(16);
}

bool SignItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (face == Facing::DOWN || instance.isEmptyStack()) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	if (!region.getMaterial(pos).isSolid()) {
		return false;
	}

	const BlockPos placePos = pos.relative(face);
	if (face == Facing::UP) {
		if (Block::mSign && Block::mSign->mayPlace(region, placePos)) {
			int rot = Math::floor(((entity.mRot.y + 180.0f) * 16.0f / 360.0f) + 0.5f) & 15;
			if (region.setBlockAndData(placePos, FullBlock(Block::mSign->mID, static_cast<DataID>(rot)), Block::UPDATE_ALL, &entity)) {
				entity.useItem(instance);
				return true;
			}
		}
	} else {
		if (Block::mWallSign && Block::mWallSign->mayPlace(region, placePos)) {
			if (region.setBlockAndData(placePos, FullBlock(Block::mWallSign->mID, static_cast<DataID>(face)), Block::UPDATE_ALL, &entity)) {
				entity.useItem(instance);
				return true;
			}
		}
	}
	return false;
}
