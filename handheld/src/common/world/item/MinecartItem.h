/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include "world/item/ItemEnums.h"

class MinecartItem : public Item {
public:
	MinecartItem(const std::string& name, int id, MinecartType type);
	MinecartType getMinecartType() const { return mType; }

private:
	MinecartType mType = MinecartType::Rideable;
};
