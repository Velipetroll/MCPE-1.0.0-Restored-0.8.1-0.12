/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class ExperiencePotionItem : public Item {
public:
	ExperiencePotionItem(const std::string& name, int id);
	bool isThrowable() const override { return true; }
	bool isGlint(const ItemInstance* instance) const override {
		UNUSED_PARAMETER(instance);
		return true;
	}
};
