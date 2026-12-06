/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/DropperBlockEntity.h"
#include "world/level/block/DropperBlock.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/block/entity/HopperBlockEntity.h"
#include "world/level/block/entity/BrewingStandBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"

namespace {
Container* asContainer(BlockEntity* be) {
	if (!be) return nullptr;
	switch (be->getType()) {
	case BlockEntityType::Chest:
	case BlockEntityType::EnderChest:
		return static_cast<ChestBlockEntity*>(be);
	case BlockEntityType::Furnace:
		return static_cast<FurnaceBlockEntity*>(be);
	case BlockEntityType::Hopper:
		return static_cast<HopperBlockEntity*>(be);
	case BlockEntityType::Dispenser:
		return static_cast<DispenserBlockEntity*>(be);
	case BlockEntityType::Dropper:
		return static_cast<DropperBlockEntity*>(be);
	case BlockEntityType::BrewingStand:
		return static_cast<BrewingStandBlockEntity*>(be);
	default:
		return nullptr;
	}
}
}

DropperBlockEntity::DropperBlockEntity(const BlockPos& pos)
	: DispenserBlockEntity(BlockEntityType::Dropper, pos, "Dropper", ContainerType::DROPPER) {
}

std::string DropperBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.dropper";
}

Container* DropperBlockEntity::getAttachedContainer(BlockSource& region) {
	FacingID face = static_cast<FacingID>(DropperBlock::getAttachedFace(region.getData(mPosition)));
	BlockPos targetPos = mPosition.neighbor(face);
	return asContainer(region.getBlockEntity(targetPos));
}

bool DropperBlockEntity::pushOutItems(BlockSource& region, Container* container) {
	if (!container) {
		return false;
	}
	int slot = getRandomSlot();
	if (slot < 0) {
		return false;
	}
	ItemInstance* src = getItem(slot);
	if (!src || src->isNull() || src->getStackSize() <= 0) {
		return false;
	}

	FacingID face = static_cast<FacingID>(DropperBlock::getAttachedFace(region.getData(mPosition)));
	FacingID intoFace = Facing::OPPOSITE_FACING[face];

	ItemInstance single(*src);
	single.setStackSize(1);

	for (int i = 0; i < container->getContainerSize(); ++i) {
		if (!container->canPushInItem(region, i, intoFace, &single)) {
			continue;
		}
		ItemInstance* dst = container->getItem(i);
		if (!dst || dst->isNull()) {
			container->setItem(i, &single);
			removeItem(slot, 1);
			return true;
		}
		int maxStack = std::min(container->getMaxStackSize(), static_cast<int>(dst->getMaxStackSize()));
		if (dst->sameItemAndAux(&single) && dst->getStackSize() < maxStack) {
			dst->add(1);
			container->setItem(i, dst);
			removeItem(slot, 1);
			return true;
		}
	}
	return false;
}

bool DropperBlockEntity::pushOutItems(BlockSource& region, const BlockPos& pos, FacingID face) {
	BlockPos targetPos = pos.neighbor(face);
	return pushOutItems(region, asContainer(region.getBlockEntity(targetPos)));
}
