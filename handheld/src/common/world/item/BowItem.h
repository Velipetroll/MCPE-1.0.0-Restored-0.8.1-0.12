/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class BowItem : public Item {
public:
	BowItem(const std::string& name, int id);

	int getEnchantSlot() const override;
	int getEnchantValue() const override { return 1; }
	int getAnimationFrameFor(Mob& holder) const override;
	Item& setIcon(const std::string& name, int id = 0) override;
	const TextureUVCoordinateSet& getIcon(int auxValue, int frame, bool inInventoryPane = false) const override;

private:
	const TextureAtlasItem* mPullingAtlas = nullptr;
};
