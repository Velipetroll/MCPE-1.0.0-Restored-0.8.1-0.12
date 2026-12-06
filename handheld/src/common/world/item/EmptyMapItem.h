/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class EmptyMapItem : public Item {
public:
	EmptyMapItem();
	bool isComplex() const override { return true; }
	bool requiresInteract() const override { return true; }
};
