/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "world/item/BowItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/UseAnim.h"
#include "world/entity/Mob.h"
#include "world/entity/player/Player.h"
#include "client/renderer/texture/TextureAtlas.h"

BowItem::BowItem(const std::string& name, int id)
	: Item(name, static_cast<short>(id)) {
	setMaxStackSize(1);
	setMaxDamage(384);
	setUseAnimation(UseAnimation::Bow);
	setMaxUseDuration(72000);
}

int BowItem::getEnchantSlot() const {
	return EnchantSlot::Bow;
}

int BowItem::getAnimationFrameFor(Mob& holder) const {
	if (holder.getEntityTypeId() == EntityType::Player) {
		Player& player = static_cast<Player&>(holder);
		if (player.isUsingItem()) {
			int timeUsed = player.getTicksUsingItem();
			float f = static_cast<float>(timeUsed) * 0.05f;
			f = (f * f + 2.0f * f) / 3.0f;
			if (f >= 0.90f) return 3;
			if (f >= 0.65f) return 2;
			if (f > 0.0f) return 1;
		}
	}
	return 0;
}

Item& BowItem::setIcon(const std::string& name, int id) {
	Item::setIcon(name, id);
	if (mItemTextureAtlas) {
		mPullingAtlas = &mItemTextureAtlas->getTextureItem("bow_pulling");
	}
	return *this;
}

const TextureUVCoordinateSet& BowItem::getIcon(int auxValue, int frame, bool inInventoryPane) const {
	if (!inInventoryPane && frame >= 1 && frame <= 3 && mPullingAtlas) {
		return (*mPullingAtlas)[frame - 1];
	}
	return Item::getIcon(auxValue, frame, inInventoryPane);
}
