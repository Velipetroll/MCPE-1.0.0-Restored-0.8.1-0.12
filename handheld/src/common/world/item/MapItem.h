/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class MapItem : public Item {
public:
	MapItem();
	bool isComplex() const override { return true; }
};
