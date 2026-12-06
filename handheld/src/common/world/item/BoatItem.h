/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class BoatItem : public Item {
public:
	BoatItem(const std::string& name, int id);
	bool isLiquidClipItem(int auxValue) const override {
		UNUSED_PARAMETER(auxValue);
		return true;
	}
	bool isValidAuxValue(int auxValue) const override {
		return auxValue >= 0 && auxValue <= 5;
	}
};
