/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/BlockItem.h"

class WaterLilyBlockItem : public BlockItem {
public:
	WaterLilyBlockItem(const std::string& name, int id);

	bool isLiquidClipItem(int auxValue) const override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
