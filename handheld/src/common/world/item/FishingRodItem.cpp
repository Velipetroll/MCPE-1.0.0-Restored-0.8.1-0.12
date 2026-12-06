/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/FishingRodItem.h"
#include "world/item/ItemEnums.h"

FishingRodItem::FishingRodItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
	setMaxDamage(384);
	setHandEquipped();
	setIsMirroredArt(true);
}

std::string FishingRodItem::getInteractText(const Player& player) const {
	UNUSED_PARAMETER(player);
	return "action.interact.fishing";
}

int FishingRodItem::getEnchantSlot() const {
	return EnchantSlot::FishingRod;
}
