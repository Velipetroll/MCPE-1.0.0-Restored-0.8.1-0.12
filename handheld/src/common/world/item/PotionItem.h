/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include "world/item/alchemy/Potion.h"

class PotionItem : public Item {
public:
	PotionItem(const std::string& name, int id);

	bool uniqueAuxValues() const override { return true; }
	bool isValidAuxValue(int auxValue) const override;
	bool isGlint(const ItemInstance* instance) const override;
	ItemInstance& use(ItemInstance& instance, Player& player) override;
	void useTimeDepleted(ItemInstance* inoutInstance, Level* level, Player* player) override;
	std::string buildDescriptionName(const ItemInstance& instance) const override;
	void appendFormattedHovertext(const ItemInstance& item, Level& level, std::string& hovertext, const bool advancedToolTops) const override;

	virtual Potion::PotionType getPotionType() const { return Potion::PotionType::Normal; }
};
