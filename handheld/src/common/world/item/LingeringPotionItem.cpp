/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/LingeringPotionItem.h"
#include "world/item/UseAnim.h"

LingeringPotionItem::LingeringPotionItem(const std::string& name, int id)
	: PotionItem(name, id) {
	setUseAnimation(UseAnimation::None);
	setMaxUseDuration(0);
}

ItemInstance& LingeringPotionItem::use(ItemInstance& instance, Player& player) {
	UNUSED_PARAMETER(player);
	return instance;
}
