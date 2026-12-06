/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/BeaconBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/block/Block.h"
#include "world/entity/Mob.h"
#include "world/effect/MobEffect.h"
#include "world/effect/MobEffectInstance.h"
#include "world/item/Item.h"
#include "world/phys/AABB.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

namespace {
bool isBeaconBaseBlock(BlockID id) {
	return (Block::mIronBlock && id == Block::mIronBlock->mID) ||
	       (Block::mGoldBlock && id == Block::mGoldBlock->mID) ||
	       (Block::mDiamondBlock && id == Block::mDiamondBlock->mID) ||
	       (Block::mEmeraldBlock && id == Block::mEmeraldBlock->mID);
}

Color stainedGlassColor(int data) {
	static const Color kDyeColors[16] = {
		Color(1.0f, 1.0f, 1.0f, 1.0f),       // 0 White
		Color(0.85f, 0.50f, 0.20f, 1.0f),    // 1 Orange
		Color(0.70f, 0.30f, 0.85f, 1.0f),    // 2 Magenta
		Color(0.40f, 0.60f, 0.85f, 1.0f),    // 3 Light Blue
		Color(0.90f, 0.90f, 0.20f, 1.0f),    // 4 Yellow
		Color(0.50f, 0.80f, 0.10f, 1.0f),    // 5 Lime
		Color(0.95f, 0.50f, 0.65f, 1.0f),    // 6 Pink
		Color(0.30f, 0.30f, 0.30f, 1.0f),    // 7 Gray
		Color(0.60f, 0.60f, 0.60f, 1.0f),    // 8 Light Gray
		Color(0.30f, 0.50f, 0.60f, 1.0f),    // 9 Cyan
		Color(0.50f, 0.25f, 0.70f, 1.0f),    // 10 Purple
		Color(0.20f, 0.30f, 0.70f, 1.0f),    // 11 Blue
		Color(0.40f, 0.30f, 0.20f, 1.0f),    // 12 Brown
		Color(0.40f, 0.50f, 0.20f, 1.0f),    // 13 Green
		Color(0.60f, 0.20f, 0.20f, 1.0f),    // 14 Red
		Color(0.10f, 0.10f, 0.10f, 1.0f)     // 15 Black
	};
	return kDyeColors[data & 15];
}
}

BeaconBlockEntity::BeaconBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Beacon, pos, "Beacon")
	, Container(ContainerType::BEACON, "Beacon", false) {
	mRendererId = TR_BEACON_RENDERER;
}

void BeaconBlockEntity::_loadClientSideState(const CompoundTag& tag) {
	mPrimaryEffect = tag.getInt("primary");
	mSecondaryEffect = tag.getInt("secondary");
}

void BeaconBlockEntity::_saveClientSideState(CompoundTag& tag) {
	tag.putInt("primary", mPrimaryEffect);
	tag.putInt("secondary", mSecondaryEffect);
}

void BeaconBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	_loadClientSideState(tag);
	mItems[0].setNull();
	if (const ListTag* items = tag.getList("Items")) {
		for (int i = 0; i < items->size(); ++i) {
			const Tag* entry = items->get(i);
			if (!entry || entry->getId() != Tag::Type::Compound) continue;
			const auto* itemTag = static_cast<const CompoundTag*>(entry);
			int slot = itemTag->getByte("Slot") & 0xFF;
			if (slot == 0) {
				mItems[0].load(*itemTag);
			}
		}
	}
}

bool BeaconBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	_saveClientSideState(tag);
	auto itemsList = make_unique<ListTag>();
	if (!mItems[0].isNull()) {
		if (auto itemTag = mItems[0].save()) {
			itemTag->putByte("Slot", 0);
			itemsList->add(std::move(itemTag));
		}
	}
	tag.put("Items", std::move(itemsList));
	return true;
}

std::vector<int> BeaconBlockEntity::getTierEffects(int tier) {
	switch (tier) {
	case 1:
		return {
			MobEffect::MOVEMENT_SPEED ? MobEffect::MOVEMENT_SPEED->getId() : 1,
			MobEffect::DIG_SPEED ? MobEffect::DIG_SPEED->getId() : 3
		};
	case 2:
		return {
			MobEffect::DAMAGE_RESISTANCE ? MobEffect::DAMAGE_RESISTANCE->getId() : 11,
			MobEffect::JUMP ? MobEffect::JUMP->getId() : 8
		};
	case 3:
		return {
			MobEffect::DAMAGE_BOOST ? MobEffect::DAMAGE_BOOST->getId() : 5
		};
	case 4:
		return {
			MobEffect::REGENERATION ? MobEffect::REGENERATION->getId() : 10
		};
	default:
		return {};
	}
}

void BeaconBlockEntity::_checkShape(BlockSource& region) {
	mBeamSections.clear();
	mLevels = 0;

	const int maxH = region.getMaxHeight();
	Color curColor = Color::WHITE;
	bool hasTint = false;
	int segStart = mPosition.y + 1;
	bool skyClear = true;
	for (int y = mPosition.y + 1; y < maxH; ++y) {
		FullBlock fb = region.getBlockAndData(mPosition.x, y, mPosition.z);
		bool isGlass = (Block::mStainedGlass && fb.id == Block::mStainedGlass->mID) ||
		               (Block::mStainedGlassPane && fb.id == Block::mStainedGlassPane->mID);
		if (isGlass) {
			Color glassCol = stainedGlassColor(fb.data);
			if (y > segStart) {
				mBeamSections.push_back({ curColor, y - segStart });
				segStart = y;
			}
			if (!hasTint) {
				curColor = glassCol;
				hasTint = true;
			} else {
				curColor = Color(
					(curColor.r + glassCol.r) * 0.5f,
					(curColor.g + glassCol.g) * 0.5f,
					(curColor.b + glassCol.b) * 0.5f,
					1.0f);
			}
		} else if (fb.id != 0 && Block::mLightBlock[fb.id] >= 15 && (!Block::mBedrock || fb.id != Block::mBedrock->mID)) {
			skyClear = false;
			break;
		}
	}

	if (!skyClear) {
		mBeamSections.clear();
		return;
	}

	if (maxH > segStart) {
		mBeamSections.push_back({ curColor, maxH - segStart });
	}

	for (int level = 1; level <= 4; ++level) {
		int y = mPosition.y - level;
		if (y < 0) {
			break;
		}
		bool layerValid = true;
		for (int dx = -level; dx <= level && layerValid; ++dx) {
			for (int dz = -level; dz <= level; ++dz) {
				if (!isBeaconBaseBlock(region.getBlockID(mPosition.x + dx, y, mPosition.z + dz))) {
					layerValid = false;
					break;
				}
			}
		}
		if (!layerValid) {
			break;
		}
		mLevels = level;
	}

	if (mLevels == 0) {
		mBeamSections.clear();
	}
}

void BeaconBlockEntity::_applyEffects(BlockSource& region) {
	if (region.getLevel().isClientSide() || mLevels <= 0 || mPrimaryEffect <= 0) {
		return;
	}

	float range = static_cast<float>(mLevels * 10 + 10);
	int amplifier = (mLevels >= 4 && mPrimaryEffect == mSecondaryEffect) ? 1 : 0;
	int duration = (9 + mLevels * 2) * 20;

	AABB area(
		static_cast<float>(mPosition.x) - range, static_cast<float>(mPosition.y) - range, static_cast<float>(mPosition.z) - range,
		static_cast<float>(mPosition.x + 1) + range, static_cast<float>(region.getMaxHeight()), static_cast<float>(mPosition.z + 1) + range
	);

	const EntityList& players = region.getEntities(EntityType::Player, area);
	for (Entity* entity : players) {
		if (!entity || entity->isRemoved()) continue;
		Mob* mob = static_cast<Mob*>(entity);
		mob->addEffect(MobEffectInstance(mPrimaryEffect, duration, amplifier, true, true));
		if (mLevels >= 4 && mSecondaryEffect > 0 && mSecondaryEffect != mPrimaryEffect) {
			mob->addEffect(MobEffectInstance(mSecondaryEffect, duration, 0, true, true));
		}
	}
}

void BeaconBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
	if ((mTickCount % 80) == 0) {
		_checkShape(region);
		_applyEffects(region);
	}
}

void BeaconBlockEntity::applyImmediate(BlockSource& region) {
	_checkShape(region);
	_applyEffects(region);
}

void BeaconBlockEntity::onRemoved(BlockSource& region) {
	if (!mItems[0].isNull() && mItems[0].getStackSize() > 0) {
		if (Block::mBeacon) {
			Block::mBeacon->popResource(region, mPosition, mItems[0]);
		}
		mItems[0].setNull();
	}
	BlockEntity::onRemoved(region);
}

ItemInstance* BeaconBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return &mItems[slot];
}

void BeaconBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void BeaconBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].getStackSize() <= 0) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string BeaconBlockEntity::getName() const {
	return "container.beacon";
}

void BeaconBlockEntity::setPrimaryEffect(int effectId) {
	mPrimaryEffect = effectId;
	setChanged();
}

void BeaconBlockEntity::setSecondaryEffect(int effectId) {
	mSecondaryEffect = effectId;
	setChanged();
}

bool BeaconBlockEntity::isPaymentItem(const ItemInstance& item) {
	if (item.isNull()) return false;
	const Item* it = item.getItem();
	return it == Item::mEmerald || it == Item::mDiamond || it == Item::mGoldIngot || it == Item::mIronIngot;
}
