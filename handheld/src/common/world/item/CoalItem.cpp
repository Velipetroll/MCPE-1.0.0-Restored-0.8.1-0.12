/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/CoalItem.h"
#include "world/item/ItemInstance.h"
#include "locale/I18n.h"

CoalItem::CoalItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
}

std::string CoalItem::buildDescriptionName(const ItemInstance& instance) const {
	if (instance.getAuxValue() == CHAR_COAL) {
		return I18n::get("item.charcoal.name");
	}
	return I18n::get("item.coal.name");
}
