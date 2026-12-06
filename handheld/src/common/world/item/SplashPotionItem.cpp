/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/SplashPotionItem.h"
#include "world/item/UseAnim.h"

SplashPotionItem::SplashPotionItem(const std::string& name, int id)
	: PotionItem(name, id) {
	setUseAnimation(UseAnimation::None);
	setMaxUseDuration(0);
}

ItemInstance& SplashPotionItem::use(ItemInstance& instance, Player& player) {
	UNUSED_PARAMETER(player);
	return instance;
}
