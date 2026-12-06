/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class MonsterPlacerItem : public Item {
public:
	MonsterPlacerItem(const std::string& name, int id);
	bool isLiquidClipItem(int auxValue) const override;
};
