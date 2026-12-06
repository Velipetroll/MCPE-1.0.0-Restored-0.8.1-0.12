/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include "world/level/block/DoorBlock.h"

class Material;

class DoorItem : public Item {
public:
	DoorItem(const std::string& name, int id, const Material& mat, DoorBlock::DoorType type);

	static bool place(BlockSource* region, int x, int y, int z, int dir, const Block* block);
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;

private:
	DoorBlock::DoorType mType = DoorBlock::OAK;
};
