/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ArmorItem.h"
#include "world/item/ItemInstance.h"
#include "client/renderer/texture/TextureAtlas.h"
#include "nbt/CompoundTag.h"

const int ArmorItem::mHealthPerSlot[4] = { 11, 16, 15, 13 };
const int ArmorItem::TIER_ELYTRA;

const ArmorItem::ArmorMaterial ArmorItem::CLOTH(5, 1, 3, 2, 1, 15);
const ArmorItem::ArmorMaterial ArmorItem::CHAIN(15, 2, 5, 4, 1, 12);
const ArmorItem::ArmorMaterial ArmorItem::IRON(15, 2, 6, 5, 2, 9);
const ArmorItem::ArmorMaterial ArmorItem::GOLD(7, 2, 5, 3, 1, 25);
const ArmorItem::ArmorMaterial ArmorItem::DIAMOND(33, 3, 8, 6, 3, 10);
const ArmorItem::ArmorMaterial ArmorItem::ELYTRA(27, 0, 0, 0, 0, 0);

int ArmorItem::ArmorMaterial::getHealthForSlot(ArmorSlot slot) const {
	return mDurabilityMultiplier * ArmorItem::mHealthPerSlot[enum_cast(slot)];
}

ArmorItem::ArmorItem(const std::string& name, int id, const ArmorMaterial& armorType, int modelIndex, ArmorSlot slot)
	: Item(name, static_cast<short>(id))
	, mArmorType(armorType)
	, mModelIndex(modelIndex)
	, mSlot(slot)
	, mDefense(armorType.getDefenseForSlot(slot)) {
	setMaxStackSize(1);
	setMaxDamage(armorType.getHealthForSlot(slot));
}

int ArmorItem::getDamageChance(int unbreaking) const {
	if (this == Item::mElytra) {
		return Item::getDamageChance(unbreaking);
	}
	return 60 + 40 / (unbreaking + 1);
}

int ArmorItem::getEnchantSlot() const {
	if (this == Item::mElytra) {
		return EnchantSlot::Elytra;
	}
	return 1 << enum_cast(mSlot);
}

int ArmorItem::getEnchantValue() const {
	return mArmorType.getEnchantValue();
}

ItemInstance ArmorItem::getTierItem() const {
	if (&mArmorType == &CLOTH || &mArmorType == &ELYTRA) {
		return Item::mLeather ? ItemInstance(Item::mLeather) : ItemInstance();
	}
	if (&mArmorType == &CHAIN || &mArmorType == &IRON) {
		return Item::mIronIngot ? ItemInstance(Item::mIronIngot) : ItemInstance();
	}
	if (&mArmorType == &GOLD) {
		return Item::mGoldIngot ? ItemInstance(Item::mGoldIngot) : ItemInstance();
	}
	if (&mArmorType == &DIAMOND) {
		return Item::mDiamond ? ItemInstance(Item::mDiamond) : ItemInstance();
	}
	return ItemInstance();
}

bool ArmorItem::isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) {
	UNUSED_PARAMETER(source);
	ItemInstance tierItem = getTierItem();
	return !tierItem.isNull() && tierItem.getId() == repairItem.getId();
}

Color ArmorItem::getColor(const ItemInstance& instance) const {
	if (instance.hasUserData()) {
		CompoundTag* tag = instance.getUserData().get();
		if (tag && tag->contains("customColor")) {
			return Color::fromARGB(tag->getInt("customColor"));
		}
	}
	if (&mArmorType == &CLOTH) {
		return Color::fromARGB(0xA06540);
	}
	return Color::WHITE;
}

void ArmorItem::setColor(ItemInstance& instance, const Color& color) const {
	if (&mArmorType != &CLOTH) {
		return;
	}
	Unique<CompoundTag> tag = instance.hasUserData() ? instance.getUserData()->clone() : make_unique<CompoundTag>();
	tag->putInt("customColor", color.toARGB());
	instance.setUserData(std::move(tag));
}

void ArmorItem::clearColor(ItemInstance& instance) const {
	if (!instance.hasUserData()) {
		return;
	}
	Unique<CompoundTag> tag = instance.getUserData()->clone();
	tag->remove("customColor");
	instance.setUserData(tag->isEmpty() ? nullptr : std::move(tag));
}

const TextureUVCoordinateSet& ArmorItem::getIcon(int auxValue, int frame, bool inInventoryPane) const {
	if (this == Item::mElytra && isElytraBroken(auxValue) && mItemTextureAtlas) {
		return mItemTextureAtlas->getTextureItem("elytra")[1];
	}
	return Item::getIcon(auxValue, frame, inInventoryPane);
}

bool ArmorItem::isElytra(const ItemInstance& inst) {
	return !inst.isNull() && Item::mElytra && inst.getId() == Item::mElytra->getId();
}

bool ArmorItem::isElytraBroken(int damage) {
	return damage >= 431;
}

bool ArmorItem::isFlyEnabled(const ItemInstance& inst) {
	return isElytra(inst) && !isElytraBroken(inst.getDamageValue());
}

ArmorSlot ArmorItem::getSlotForItem(const ItemInstance& item) {
	if (!item.isNull()) {
		if (const ArmorItem* armor = dynamic_cast<const ArmorItem*>(item.getItem())) {
			return armor->mSlot;
		}
	}
	return ArmorSlot::Head;
}
