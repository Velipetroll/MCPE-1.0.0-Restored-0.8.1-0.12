/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/ShearsItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/ItemInstance.h"
#include "world/entity/Entity.h"
#include "world/level/block/Block.h"

ShearsItem::ShearsItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
	setMaxDamage(238);
}

bool ShearsItem::canDestroySpecial(const Block* block) const {
	return block && Block::mWeb && block->mID == Block::mWeb->mID;
}

int ShearsItem::getEnchantSlot() const {
	return EnchantSlot::Shears;
}

float ShearsItem::getDestroySpeed(ItemInstance* instance, const Block* block) {
	if (!block) {
		return 1.0f;
	}
	float bonus = destroySpeedBonus(instance);
	if ((Block::mWeb && block->mID == Block::mWeb->mID) || block->hasProperty(BlockProperty::Leaf)) {
		return 15.0f + bonus;
	}
	if (Block::mWool && block->mID == Block::mWool->mID) {
		return 5.0f + bonus;
	}
	return 1.0f;
}

bool ShearsItem::mineBlock(ItemInstance* itemInstance, BlockID blockId, int x, int y, int z, Entity* owner) {
	const Block* block = Block::mBlocks[blockId];
	if (itemInstance && block &&
	    (block->hasProperty(BlockProperty::Leaf) ||
	     (Block::mWeb && blockId == Block::mWeb->mID) ||
	     (Block::mTallgrass && blockId == Block::mTallgrass->mID) ||
	     (Block::mDoublePlant && blockId == Block::mDoublePlant->mID) ||
	     (Block::mVine && blockId == Block::mVine->mID))) {
		itemInstance->hurtAndBreak(1, owner);
		return true;
	}
	return Item::mineBlock(itemInstance, blockId, x, y, z, owner);
}
