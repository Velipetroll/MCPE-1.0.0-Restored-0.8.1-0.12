/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/PotionItem.h"

class SplashPotionItem : public PotionItem {
public:
	SplashPotionItem(const std::string& name, int id);

	bool isThrowable() const override { return true; }
	Potion::PotionType getPotionType() const override { return Potion::PotionType::Splash; }
	ItemInstance& use(ItemInstance& instance, Player& player) override;
};
