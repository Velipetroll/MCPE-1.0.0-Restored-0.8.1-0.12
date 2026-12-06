/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

enum class SkullType : int {
	SKELETON = 0,
	WITHER = 1,
	ZOMBIE = 2,
	CHAR = 3,
	CREEPER = 4,
	DRAGON = 5,
	_count = 6
};

class SkullItem : public Item {
public:
	SkullItem(const std::string& name, int id);
	bool isValidAuxValue(int auxValue) const override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
