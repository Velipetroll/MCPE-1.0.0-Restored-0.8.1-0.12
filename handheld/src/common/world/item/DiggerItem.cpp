/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/DiggerItem.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/entity/Mob.h"
#include "world/level/block/Block.h"

DiggerItem::DiggerItem(const std::string& name, int id, int attackDamage, const Tier& tier, const std::vector<const Block*>& blocks)
	: Item(name, static_cast<short>(id))
	, mSpeed(tier.getSpeed())
	, mBlocks(blocks)
	, mAttackDamage(attackDamage + tier.getAttackDamageBonus())
	, mTier(tier) {
	setMaxStackSize(1);
	setMaxDamage(tier.getUses());
	setHandEquipped();
}

float DiggerItem::getDestroySpeed(ItemInstance* instance, const Block* block) {
	if (block) {
		for (const Block* b : mBlocks) {
			if (b && b == block) {
				return mSpeed + destroySpeedBonus(instance);
			}
		}
	}
	return 1.0f;
}

int DiggerItem::getAttackDamage() {
	return mAttackDamage;
}

bool DiggerItem::isHandEquipped() const {
	return true;
}

int DiggerItem::getEnchantValue() const {
	return mTier.getEnchantmentValue();
}

bool DiggerItem::isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) {
	UNUSED_PARAMETER(source);
	return mTier.getTierItem().getId() == repairItem.getId();
}

void DiggerItem::hurtEnemy(ItemInstance* instance, Mob* mob, Mob* attacker) {
	UNUSED_PARAMETER(mob);
	if (instance) {
		instance->hurtAndBreak(2, attacker);
	}
}

bool DiggerItem::mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) {
	UNUSED_PARAMETER(x, y, z);
	const Block* block = Block::mBlocks[blockId];
	if (itemInstance && block && block->getDestroySpeed() != 0.0f) {
		itemInstance->hurtAndBreak(1, owner);
	}
	return true;
}
