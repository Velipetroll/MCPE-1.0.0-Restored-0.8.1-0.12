/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/HopperBlockEntity.h"
#include "world/level/block/HopperBlock.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/block/entity/DispenserBlockEntity.h"
#include "world/level/block/entity/DropperBlockEntity.h"
#include "world/level/block/entity/BrewingStandBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/Facing.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

HopperBlockEntity::HopperBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Hopper, pos, "Hopper")
	, Container(ContainerType::HOPPER, "Hopper", false) {
	mRendererId = TR_DEFAULT_RENDERER;
}

void HopperBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	for (auto& slot : mItems) {
		slot.setNull();
	}
	if (tag.contains("CustomName")) {
		setCustomName(tag.getString("CustomName"));
	}
	if (const ListTag* items = tag.getList("Items")) {
		for (int i = 0; i < items->size(); ++i) {
			const Tag* entry = items->get(i);
			if (!entry || entry->getId() != Tag::Type::Compound) continue;
			const auto* itemTag = static_cast<const CompoundTag*>(entry);
			int slot = itemTag->getByte("Slot") & 0xFF;
			if (slot >= 0 && slot < CONTAINER_SIZE) {
				mItems[slot].load(*itemTag);
			}
		}
	}
	mTransferCooldown = tag.getInt("TransferCooldown");
}

bool HopperBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
	tag.putInt("TransferCooldown", mTransferCooldown);
	auto itemsList = make_unique<ListTag>();
	for (int i = 0; i < CONTAINER_SIZE; ++i) {
		if (!mItems[i].isNull()) {
			if (auto itemTag = mItems[i].save()) {
				itemTag->putByte("Slot", static_cast<char>(i));
				itemsList->add(std::move(itemTag));
			}
		}
	}
	tag.put("Items", std::move(itemsList));
	return true;
}

Container* HopperBlockEntity::_getContainerAt(BlockSource& region, const BlockPos& pos) {
	BlockEntity* be = region.getBlockEntity(pos);
	if (!be) return nullptr;
	switch (be->getType()) {
	case BlockEntityType::Chest:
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

bool HopperBlockEntity::_pushOutItems(BlockSource& region) {
	FacingID face = static_cast<FacingID>(HopperBlock::getAttachedFace(region.getData(mPosition)));
	Container* target = _getContainerAt(region, mPosition.neighbor(face));
	if (!target) {
		return false;
	}
	FacingID intoFace = Facing::OPPOSITE_FACING[face];
	for (int slot = 0; slot < CONTAINER_SIZE; ++slot) {
		ItemInstance* src = getItem(slot);
		if (!src || src->isNull() || src->getStackSize() <= 0) {
			continue;
		}
		ItemInstance single(*src);
		single.setStackSize(1);
		for (int t = 0; t < target->getContainerSize(); ++t) {
			if (!target->canPushInItem(region, t, intoFace, &single)) {
				continue;
			}
			ItemInstance* dst = target->getItem(t);
			if (!dst || dst->isNull()) {
				target->setItem(t, &single);
				removeItem(slot, 1);
				return true;
			}
			int maxStack = std::min(target->getMaxStackSize(), static_cast<int>(dst->getMaxStackSize()));
			if (dst->sameItemAndAux(&single) && dst->getStackSize() < maxStack) {
				dst->add(1);
				target->setItem(t, dst);
				removeItem(slot, 1);
				return true;
			}
		}
	}
	return false;
}

bool HopperBlockEntity::_pullInItems(BlockSource& region) {
	Container* source = _getContainerAt(region, mPosition.above());
	if (!source) {
		ItemInstance single;
		if (Level::pullWorldItemForHopper(mPosition, single) && !single.isNull()) {
			for (int dstSlot = 0; dstSlot < CONTAINER_SIZE; ++dstSlot) {
				if (!canPushInItem(region, dstSlot, Facing::UP, &single)) {
					continue;
				}
				ItemInstance* dst = getItem(dstSlot);
				if (!dst || dst->isNull()) {
					setItem(dstSlot, &single);
					return true;
				}
				int maxStack = std::min(getMaxStackSize(), static_cast<int>(dst->getMaxStackSize()));
				if (dst->sameItemAndAux(&single) && dst->getStackSize() < maxStack) {
					dst->add(1);
					setItem(dstSlot, dst);
					return true;
				}
			}
		}
		return false;
	}
	for (int s = 0; s < source->getContainerSize(); ++s) {
		ItemInstance* src = source->getItem(s);
		if (!src || src->isNull() || src->getStackSize() <= 0) {
			continue;
		}
		if (!source->canPullOutItem(region, s, Facing::DOWN, src)) {
			continue;
		}
		ItemInstance single(*src);
		single.setStackSize(1);
		for (int dstSlot = 0; dstSlot < CONTAINER_SIZE; ++dstSlot) {
			if (!canPushInItem(region, dstSlot, Facing::UP, &single)) {
				continue;
			}
			ItemInstance* dst = getItem(dstSlot);
			if (!dst || dst->isNull()) {
				setItem(dstSlot, &single);
				source->removeItem(s, 1);
				return true;
			}
			int maxStack = std::min(getMaxStackSize(), static_cast<int>(dst->getMaxStackSize()));
			if (dst->sameItemAndAux(&single) && dst->getStackSize() < maxStack) {
				dst->add(1);
				setItem(dstSlot, dst);
				source->removeItem(s, 1);
				return true;
			}
		}
	}
	return false;
}

bool HopperBlockEntity::_tryMoveItems(BlockSource& region) {
	if (mTransferCooldown > 0) {
		return false;
	}
	if (!HopperBlock::isTurnedOn(region.getData(mPosition))) {
		return false;
	}
	bool changed = _pushOutItems(region);
	changed = _pullInItems(region) || changed;
	if (changed) {
		mTransferCooldown = MOVE_ITEM_SPEED;
		setChanged();
	}
	return changed;
}

void HopperBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if (region.getLevel().isClientSide()) {
		return;
	}
	--mTransferCooldown;
	if (mTransferCooldown <= 0) {
		mTransferCooldown = 0;
		_tryMoveItems(region);
	}
}

ItemInstance* HopperBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return &mItems[slot];
}

void HopperBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void HopperBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].getStackSize() <= 0) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string HopperBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.hopper";
}

int HopperBlockEntity::getRedstoneSignalFromContainer() const {
	return const_cast<HopperBlockEntity*>(this)->Container::getRedstoneSignalFromContainer();
}

void HopperBlockEntity::checkForSmeltEverythingAchievement(BlockSource& region) {
	UNUSED_PARAMETER(region);
}

void HopperBlockEntity::onRemoved(BlockSource& region) {
	for (auto& slot : mItems) {
		if (!slot.isNull() && slot.getStackSize() > 0) {
			if (Block::mHopper) {
				Block::mHopper->popResource(region, mPosition, slot);
			}
			slot.setNull();
		}
	}
	BlockEntity::onRemoved(region);
}
