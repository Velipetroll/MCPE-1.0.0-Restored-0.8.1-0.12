/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include <memory>

class Potion;

class ArrowItem : public Item {
public:
	ArrowItem(const std::string& name, int id);

	bool isValidAuxValue(int auxValue) const override;
	std::shared_ptr<const Potion> getPotion(int auxValue) const;
	void appendFormattedHovertext(const ItemInstance& item, Level& level, std::string& hovertext, const bool advancedToolTops) const override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;
};
