/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BottleItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/entity/player/Player.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"

BottleItem::BottleItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
}

bool BottleItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (instance.isEmptyStack() || !Item::mPotion) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	const BlockPos adj = pos.relative(face);
	if (region.getMaterial(pos).isType(MaterialType::Water) || region.getMaterial(adj).isType(MaterialType::Water)) {
		if (!entity.isCreative()) {
			ItemInstance filled(Item::mPotion, 1, 0);
			if (instance.getStackSize() <= 1) {
				instance = filled;
			} else {
				entity.useItem(instance);
				if (entity.getEntityTypeId() == EntityType::Player) {
					Player& p = static_cast<Player&>(entity);
					if (!p.mOnAddItem || !p.mOnAddItem(filled)) {
						if (Block::mBlocks[1]) Block::mBlocks[1]->popResource(region, pos, filled);
					}
				}
			}
		}
		return true;
	}
	return false;
}
