/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class EnderEyeItem : public Item {
public:
	EnderEyeItem(const std::string& name, int id);
	bool isThrowable() const override { return true; }
};
