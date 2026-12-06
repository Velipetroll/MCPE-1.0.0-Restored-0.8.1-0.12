/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/CarrotOnAStickItem.h"
#include "world/item/ItemEnums.h"

CarrotOnAStickItem::CarrotOnAStickItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
	setMaxDamage(26);
	setHandEquipped();
	setIsMirroredArt(true);
}

int CarrotOnAStickItem::getEnchantSlot() const {
	return EnchantSlot::CarrotStick;
}
