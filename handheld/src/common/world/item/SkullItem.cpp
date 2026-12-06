/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/SkullItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/Facing.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/entity/SkullBlockEntity.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include "locale/I18n.h"

SkullItem::SkullItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
}

bool SkullItem::isValidAuxValue(int auxValue) const {
	return auxValue >= 0 && auxValue < enum_cast(SkullType::_count);
}

std::string SkullItem::buildDescriptionName(const ItemInstance& instance) const {
	static const char* kSkullNames[6] = {
		"skeleton", "wither", "zombie", "char", "creeper", "dragon"
	};
	int aux = instance.getAuxValue();
	if (aux < 0 || aux >= 6) aux = 0;
	return I18n::get(std::string("item.skull.") + kSkullNames[aux] + ".name");
}

bool SkullItem::useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) {
	UNUSED_PARAMETER(clickX, clickY, clickZ);
	if (instance.isEmptyStack() || face == Facing::DOWN || face >= Facing::MAX || !Block::mSkull) {
		return false;
	}
	BlockSource& region = entity.getRegion();
	BlockPos hitPos(x, y, z);
	if (!region.getMaterial(hitPos).isSolid()) {
		return false;
	}
	BlockPos placePos = region.getBlock(hitPos).canBeBuiltOver(region, hitPos) ? hitPos : hitPos.relative(face);
	if (placePos.y < 0 || placePos.y >= static_cast<int>(region.getDimension().getHeight())) {
		return false;
	}
	if (!region.getBlock(placePos).canBeBuiltOver(region, placePos)) {
		return false;
	}
	DataID data = 0;
	Block::mSkull->getBlockState(BlockState::FacingDirection).set(data, face);
	if (!region.setBlockAndData(placePos, FullBlock(Block::mSkull->mID, data), Block::UPDATE_ALL, &entity)) {
		return false;
	}
	if (BlockEntity* be = region.getBlockEntity(placePos); be && be->isType(BlockEntityType::Skull)) {
		auto* skull = static_cast<SkullBlockEntity*>(be);
		int aux = std::clamp(static_cast<int>(instance.getAuxValue()), 0, enum_cast(SkullType::_count) - 1);
		skull->setSkullType(static_cast<SkullBlockEntity::SkullType>(aux));
		if (face == Facing::UP) {
			int rot16 = Math::floor((entity.getRotation().y * 16.0f / 360.0f) + 0.5f) & 15;
			skull->setRotation(rot16);
		}
		skull->setChanged();
	}
	entity.useItem(instance);
	return true;
}
