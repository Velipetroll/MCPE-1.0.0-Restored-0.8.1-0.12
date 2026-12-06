/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class Block;

class BlockPlanterItem : public Item {
public:
	BlockPlanterItem(const std::string& name, int id, const Block* block, bool usePlacementData = false);
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;

private:
	const Block* mBlock = nullptr;
	bool mUsePlacementData = false;
};
