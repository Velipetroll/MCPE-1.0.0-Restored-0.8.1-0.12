/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class BucketItem : public Item {
public:
	BucketItem(const std::string& name, int id);

	byte getMaxStackSize(const ItemInstance* item) override;
	bool isLiquidClipItem(int auxValue) const override { return auxValue == 0; }
	bool isEmissive(int data) const override;
	bool isValidAuxValue(int auxValue) const override;
	ItemInstance& use(ItemInstance& instance, Player& player) override;
	void useTimeDepleted(ItemInstance* inoutInstance, Level* level, Player* player) override;
	bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override;
};
