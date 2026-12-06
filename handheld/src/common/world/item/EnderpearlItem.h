/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class EnderpearlItem : public Item {
public:
	EnderpearlItem(const std::string& name, int id);
	bool isThrowable() const override { return true; }
	CooldownType getCooldownType() const override { return CooldownType::EnderPearl; }
	int getCooldownTime() const override { return 20; }
};
