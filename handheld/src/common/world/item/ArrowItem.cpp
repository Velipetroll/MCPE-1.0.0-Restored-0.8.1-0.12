/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ArrowItem.h"
#include "world/item/ItemInstance.h"
#include "world/item/alchemy/Potion.h"
#include "locale/I18n.h"

ArrowItem::ArrowItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setStackedByData(true);
}

bool ArrowItem::isValidAuxValue(int auxValue) const {
	return auxValue == 0 || (auxValue > 0 && Potion::getPotion(auxValue - 1) != nullptr);
}

std::shared_ptr<const Potion> ArrowItem::getPotion(int auxValue) const {
	return auxValue > 0 ? Potion::getPotion(auxValue - 1) : nullptr;
}

std::string ArrowItem::buildDescriptionName(const ItemInstance& instance) const {
	int aux = instance.getAuxValue();
	if (aux > 0) {
		if (auto pot = getPotion(aux)) {
			if (pot->getMobEffectId() != 0) {
				return I18n::get("tipped_arrow.effect." + pot->getDescriptionId());
			}
			return I18n::get("item.tipped_arrow.name");
		}
	}
	return Item::buildDescriptionName(instance);
}

void ArrowItem::appendFormattedHovertext(const ItemInstance& item, Level& level, std::string& hovertext, const bool advancedToolTops) const {
	Item::appendFormattedHovertext(item, level, hovertext, advancedToolTops);
	int aux = item.getAuxValue();
	if (aux > 0) {
		if (auto pot = getPotion(aux)) {
			pot->appendFormattedPotionText(hovertext, Potion::PotionType::Normal, 0.125f);
		}
	}
}
