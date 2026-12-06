/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/BlockItem.h"

class TopSnowBlockItem : public BlockItem {
public:
	TopSnowBlockItem(const std::string& name, int id);

	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
