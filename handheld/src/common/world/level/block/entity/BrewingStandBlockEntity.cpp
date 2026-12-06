/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/BrewingStandBlockEntity.h"
#include "world/item/alchemy/PotionBrewing.h"
#include "world/item/Item.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/level/block/LevelEvent.h"
#include "world/Facing.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

BrewingStandBlockEntity::BrewingStandBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::BrewingStand, pos, "BrewingStand")
	, Container(ContainerType::BREWING_STAND, "BrewingStand", false) {
	mRendererId = TR_DEFAULT_RENDERER;
}

void BrewingStandBlockEntity::load(const CompoundTag& tag) {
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
	mBrewTime = tag.getShort("CookTime");
}

bool BrewingStandBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
	tag.putShort("CookTime", static_cast<short>(mBrewTime));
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

bool BrewingStandBlockEntity::isBrewable() const {
	const ItemInstance& ingredient = mItems[0];
	if (ingredient.isNull() || ingredient.getStackSize() <= 0) {
		return false;
	}
	if (!PotionBrewing::isIngredient(ingredient)) {
		return false;
	}
	for (int i = 1; i <= 3; ++i) {
		if (!mItems[i].isNull() && PotionBrewing::hasMix(mItems[i], ingredient)) {
			return true;
		}
	}
	return false;
}

void BrewingStandBlockEntity::brew() {
	if (!isBrewable()) {
		return;
	}
	ItemInstance& ingredient = mItems[0];
	for (int i = 1; i <= 3; ++i) {
		if (!mItems[i].isNull() && PotionBrewing::hasMix(mItems[i], ingredient)) {
			mItems[i] = PotionBrewing::mix(ingredient, mItems[i]);
			mItems[i].setJustBrewed(true);
		}
	}

	if (ingredient.getItem() == Item::mDragon_breath && Item::mGlass_bottle && ingredient.getStackSize() == 1) {
		ingredient = ItemInstance(Item::mGlass_bottle, 1);
	} else {
		ingredient.remove(1);
		if (ingredient.getStackSize() <= 0) {
			ingredient.setNull();
		}
	}
	setChanged();
}

void BrewingStandBlockEntity::brew(BlockSource& region) {
	if (!isBrewable()) {
		return;
	}
	const bool hadMultipleDragonBreath = (mItems[0].getItem() == Item::mDragon_breath && Item::mGlass_bottle && mItems[0].getStackSize() > 1);
	brew();
	if (hadMultipleDragonBreath && Block::mBrewingStand) {
		Block::mBrewingStand->popResource(region, mPosition, ItemInstance(Item::mGlass_bottle, 1));
	}
	Level::playSoundAt("random.potion.brewed", Vec3(mPosition) + Vec3(0.5f), 1.0f, 1.0f);
}

void BrewingStandBlockEntity::onRemoved(BlockSource& region) {
	for (auto& slot : mItems) {
		if (!slot.isNull() && slot.getStackSize() > 0) {
			if (Block::mBrewingStand) {
				Block::mBrewingStand->popResource(region, mPosition, slot);
			}
			slot.setNull();
		}
	}
	BlockEntity::onRemoved(region);
}

void BrewingStandBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);

	int potionBits = 0;
	for (int i = 1; i <= 3; ++i) {
		if (!mItems[i].isNull() && mItems[i].getStackSize() > 0) {
			potionBits |= (1 << (i - 1));
		}
	}

	if (!region.getLevel().isClientSide()) {
		bool canBrew = isBrewable();
		if (mBrewTime > 0) {
			--mBrewTime;
			bool done = (mBrewTime == 0);
			if (done && canBrew) {
				brew(region);
				setChanged();
			} else if (!canBrew || mIngredientId != mItems[0].getId()) {
				mBrewTime = 0;
				setChanged();
			}
		} else if (canBrew) {
			mBrewTime = BREW_TIME;
			mIngredientId = mItems[0].getId();
			setChanged();
		}

		if (potionBits != mLastPotionCount) {
			mLastPotionCount = potionBits;
			FullBlock fb = region.getBlockAndData(mPosition);
			if (fb.id == Block::mBrewingStand->mID) {
				region.setBlockAndData(mPosition, fb.id, static_cast<DataID>(potionBits), Block::UPDATE_CLIENTS);
			}
		}
	}
}

void BrewingStandBlockEntity::onChanged(BlockSource& region) {
	region.updateNeighborsAt(mPosition);
}

ItemInstance* BrewingStandBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return &mItems[slot];
}

void BrewingStandBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void BrewingStandBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].getStackSize() <= 0) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string BrewingStandBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.brewing";
}

bool BrewingStandBlockEntity::canPushInItem(BlockSource& region, int slot, int face, ItemInstance* item) {
	if (!item || item->isNull()) return false;
	if (slot == 0) {
		return PotionBrewing::isIngredient(*item);
	}
	return slot >= 1 && slot <= 3 &&
		(item->getItem() == Item::mPotion || item->getItem() == Item::mSplash_potion ||
		 item->getItem() == Item::mLingering_potion || item->getItem() == Item::mGlass_bottle);
}

bool BrewingStandBlockEntity::canPullOutItem(BlockSource& region, int slot, int face, ItemInstance* item) {
	if (face == Facing::DOWN && slot == 0) {
		return true;
	}
	return slot >= 1 && slot <= 3;
}

int BrewingStandBlockEntity::getRedstoneSignalFromContainer() const {
	return const_cast<BrewingStandBlockEntity*>(this)->Container::getRedstoneSignalFromContainer();
}
