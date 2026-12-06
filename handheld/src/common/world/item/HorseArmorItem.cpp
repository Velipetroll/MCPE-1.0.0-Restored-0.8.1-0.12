/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/HorseArmorItem.h"
#include "world/item/ItemInstance.h"
#include "nbt/CompoundTag.h"

const int HorseArmorItem::mHealthPerTier[5] = { 0, 3, 5, 7, 11 };

HorseArmorItem::HorseArmorItem(const std::string& name, int id, int modelIndex, HorseArmorTier tier)
	: Item(name, static_cast<short>(id))
	, mModelIndex(modelIndex)
	, mTier(tier) {
	setMaxStackSize(1);
}

Color HorseArmorItem::getColor(const ItemInstance& instance) const {
	if (mTier == HorseArmorTier::TIER_LEATHER) {
		if (instance.hasUserData()) {
			CompoundTag* tag = instance.getUserData().get();
			if (tag && tag->contains("customColor")) {
				return Color::fromARGB(tag->getInt("customColor"));
			}
		}
		return Color::fromARGB(0xA06540);
	}
	return Color::WHITE;
}

void HorseArmorItem::setColor(ItemInstance& instance, const Color& color) const {
	if (mTier != HorseArmorTier::TIER_LEATHER) {
		return;
	}
	Unique<CompoundTag> tag = instance.hasUserData() ? instance.getUserData()->clone() : make_unique<CompoundTag>();
	tag->putInt("customColor", color.toARGB());
	instance.setUserData(std::move(tag));
}

void HorseArmorItem::clearColor(ItemInstance& instance) const {
	if (!instance.hasUserData()) {
		return;
	}
	Unique<CompoundTag> tag = instance.getUserData()->clone();
	tag->remove("customColor");
	instance.setUserData(tag->isEmpty() ? nullptr : std::move(tag));
}
