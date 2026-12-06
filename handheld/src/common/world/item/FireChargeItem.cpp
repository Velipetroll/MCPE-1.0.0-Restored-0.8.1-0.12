/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/FireChargeItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/level/block/LevelEvent.h"
#include "world/level/block/PortalBlock.h"

FireChargeItem::FireChargeItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(64);
}

bool FireChargeItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (instance.isEmptyStack()) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	const BlockPos placePos = pos.relative(face);
	if (region.getBlockID(placePos) == BlockID::AIR) {
		bool spawnedPortal = false;
		if (Block::mObsidian && Block::mPortal && region.getBlockID(pos) == Block::mObsidian->mID) {
			spawnedPortal = static_cast<const PortalBlock*>(Block::mPortal)->trySpawnPortal(region, placePos);
		}
		if (!spawnedPortal && Block::mFire) {
			region.setBlockAndData(placePos, FullBlock(Block::mFire->mID, 0), Block::UPDATE_ALL, &entity);
		}
		entity.useItem(instance);
		region.getLevel().broadcastLevelEvent(LevelEvent::SoundGhastFireball, Vec3(placePos), 0);
		return true;
	}
	return false;
}
