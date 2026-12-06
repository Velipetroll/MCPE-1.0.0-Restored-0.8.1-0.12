/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/MinecartItem.h"

MinecartItem::MinecartItem(const std::string& name, int id, MinecartType type)
	: Item(name, static_cast<short>(id))
	, mType(type) {
	setMaxStackSize(1);
}
