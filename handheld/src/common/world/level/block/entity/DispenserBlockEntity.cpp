/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/DispenserBlockEntity.h"
#include "world/level/block/Block.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Random.h"
#include <vector>

DispenserBlockEntity::DispenserBlockEntity(const BlockPos& pos)
	: DispenserBlockEntity(BlockEntityType::Dispenser, pos, "Dispenser", ContainerType::DISPENSER) {
}

DispenserBlockEntity::DispenserBlockEntity(BlockEntityType type, const BlockPos& pos, const std::string& id, ContainerType containerType)
	: BlockEntity(type, pos, id)
	, Container(containerType, id, false) {
	mRendererId = TR_DEFAULT_RENDERER;
}

void DispenserBlockEntity::load(const CompoundTag& tag) {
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
}

bool DispenserBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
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

void DispenserBlockEntity::onRemoved(BlockSource& region) {
	for (auto& slot : mItems) {
		if (!slot.isNull() && slot.getStackSize() > 0) {
			if (Block::mDispenser) {
				Block::mDispenser->popResource(region, mPosition, slot);
			}
			slot.setNull();
		}
	}
	BlockEntity::onRemoved(region);
}

ItemInstance* DispenserBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return &mItems[slot];
}

void DispenserBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void DispenserBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].getStackSize() <= 0) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string DispenserBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.dispenser";
}

int DispenserBlockEntity::getRandomSlot() {
	std::vector<int> nonEmpty;
	for (int i = 0; i < CONTAINER_SIZE; ++i) {
		if (!mItems[i].isNull() && mItems[i].getStackSize() > 0) {
			nonEmpty.push_back(i);
		}
	}
	if (nonEmpty.empty()) {
		return -1;
	}
	static Random sRand;
	return nonEmpty[sRand.nextInt(static_cast<int>(nonEmpty.size()))];
}

int DispenserBlockEntity::addItem(ItemInstance& item) {
	Container::addItem(&item);
	setChanged();
	return item.isNull() ? 0 : item.getStackSize();
}

int DispenserBlockEntity::getRedstoneSignalFromContainer() const {
	return const_cast<DispenserBlockEntity*>(this)->Container::getRedstoneSignalFromContainer();
}
