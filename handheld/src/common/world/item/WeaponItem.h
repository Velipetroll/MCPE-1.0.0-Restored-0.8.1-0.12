/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"

class WeaponItem : public Item {
public:
	WeaponItem(const std::string& name, int id, const Tier& tier);

	int getAttackDamage() override;
	float getDestroySpeed(ItemInstance* instance, const Block* block) override;
	bool canDestroySpecial(const Block* block) const override;
	bool canDestroyInCreative() const override;
	void hurtEnemy(ItemInstance* instance, Mob* mob, Mob* attacker) override;
	bool mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) override;
	int getEnchantSlot() const override;
	int getEnchantValue() const override;
	bool isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) override;

private:
	int mDamage = 4;
	const Tier& mTier;
};
