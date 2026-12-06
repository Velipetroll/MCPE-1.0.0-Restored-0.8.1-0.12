/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/EnchantedBookItem.h"
#include "world/item/ItemEnums.h"

EnchantedBookItem::EnchantedBookItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
}

int EnchantedBookItem::getEnchantSlot() const {
	return EnchantSlot::All;
}
