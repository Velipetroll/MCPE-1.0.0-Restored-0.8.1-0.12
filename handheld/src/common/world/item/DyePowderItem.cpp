/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/DyePowderItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/OldLogBlock.h"
#include "world/phys/Vec3.h"
#include "locale/I18n.h"

const std::string DyePowderItem::COLOR_DESCS[16] = {
	"black", "red", "green", "brown",
	"blue", "purple", "cyan", "silver",
	"gray", "pink", "lime", "yellow",
	"lightBlue", "magenta", "orange", "white"
};

DyePowderItem::DyePowderItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
}

std::string DyePowderItem::buildDescriptionName(const ItemInstance& instance) const {
	int idx = instance.getAuxValue() & 15;
	return I18n::get(mDescriptionId + "." + COLOR_DESCS[idx] + ".name");
}

bool DyePowderItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	if (instance.isEmptyStack()) {
		return false;
	}

	BlockSource& region = entity.getRegion();
	const BlockPos pos(x, y, z);
	int aux = instance.getAuxValue();

	if (aux == 15) {
		const Block* block = Block::mBlocks[region.getBlockID(pos)];
		if (block && block->onFertilized(region, pos, &entity)) {
			entity.useItem(instance);
			return true;
		}
		return false;
	}

	if (aux == 3 && Block::mCocoa && Block::mLog && face >= 2) {
		FullBlock fb = region.getBlockAndData(pos);
		if (fb.id == Block::mLog->mID && (fb.data & 3) == 3) {
			BlockPos placePos = pos.relative(face);
			if (region.isEmptyBlock(placePos)) {
				DataID data = static_cast<DataID>(Block::mCocoa->getPlacementDataValue(
					entity, placePos, face, Vec3(clickX, clickY, clickZ), 0));
				if (region.setBlockAndData(placePos, FullBlock(Block::mCocoa->mID, data), Block::UPDATE_ALL, &entity)) {
					entity.useItem(instance);
					return true;
				}
			}
		}
	}

	return false;
}
