/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include <vector>

class Block;

class DiggerItem : public Item {
public:
	DiggerItem(const std::string& name, int id, int attackDamage, const Tier& tier, const std::vector<const Block*>& blocks);

	float getDestroySpeed(ItemInstance* instance, const Block* block) override;
	int getAttackDamage() override;
	bool isHandEquipped() const override;
	int getEnchantValue() const override;
	bool isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) override;
	void hurtEnemy(ItemInstance* instance, Mob* mob, Mob* attacker) override;
	bool mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) override;

protected:
	float mSpeed = 1.0f;
	std::vector<const Block*> mBlocks;
	int mAttackDamage = 0;
	const Tier& mTier;
};
