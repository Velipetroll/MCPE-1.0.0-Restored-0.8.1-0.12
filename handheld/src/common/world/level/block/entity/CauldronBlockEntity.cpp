/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/block/entity/CauldronBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/effect/MobEffect.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"

namespace {
const int DYE_RGB[16] = {
	0x1D1D21, // 0: Black (Ink Sac)
	0xB02E26, // 1: Red
	0x5E7C16, // 2: Green
	0x835432, // 3: Brown (Cocoa)
	0x3C44AA, // 4: Blue (Lapis)
	0x8932B8, // 5: Purple
	0x169C9C, // 6: Cyan
	0x9D9D97, // 7: Light Gray
	0x474F52, // 8: Gray
	0xF38BAA, // 9: Pink
	0x80C71F, // 10: Lime
	0xFED83D, // 11: Yellow
	0x3AB3DA, // 12: Light Blue
	0xC74EBD, // 13: Magenta
	0xF9801D, // 14: Orange
	0xF9FFFE  // 15: White (Bone Meal)
};
}

CauldronBlockEntity::CauldronBlockEntity(const BlockPos& pos)
	: BlockEntity(BlockEntityType::Cauldron, pos, "Cauldron")
	, Container(ContainerType::CAULDRON, "Cauldron", false) {
	mRendererId = TR_DEFAULT_RENDERER;
}

void CauldronBlockEntity::load(const CompoundTag& tag) {
	BlockEntity::load(tag);
	for (auto& slot : mItems) {
		slot.setNull();
	}
	if (tag.contains("CustomName")) {
		setCustomName(tag.getString("CustomName"));
	}
	if (const ListTag* items = tag.getList("Items")) {
		for (int i = 0; i < items->size(); ++i) {
			const Tag* entry = items->get(i);
			if (!entry || entry->getId() != Tag::Type::Compound) continue;
			const auto* itemTag = static_cast<const CompoundTag*>(entry);
			int slot = itemTag->getByte("Slot") & 0xFF;
			if (slot >= 0 && slot < CONTAINER_SIZE) {
				mItems[slot].load(*itemTag);
			}
		}
	}
	mPotionId = tag.contains("PotionId") ? static_cast<int>(tag.getShort("PotionId")) : -1;
	if (tag.contains("PotionType")) {
		mPotionType = static_cast<Potion::PotionType>(tag.getShort("PotionType"));
	} else {
		mPotionType = tag.getBoolean("IsSplash") ? Potion::PotionType::Splash : Potion::PotionType::Normal;
	}
	if (tag.contains("CustomColor")) {
		mCustomColor = Color::fromARGB(tag.getInt("CustomColor"));
	} else {
		mCustomColor = Color::NIL;
	}
}

bool CauldronBlockEntity::save(CompoundTag& tag) {
	if (!BlockEntity::save(tag)) {
		return false;
	}
	if (hasCustomName()) {
		tag.putString("CustomName", mName);
	}
	auto itemsList = make_unique<ListTag>();
	for (int i = 0; i < CONTAINER_SIZE; ++i) {
		if (!mItems[i].isNull()) {
			if (auto itemTag = mItems[i].save()) {
				itemTag->putByte("Slot", static_cast<char>(i));
				itemsList->add(std::move(itemTag));
			}
		}
	}
	tag.put("Items", std::move(itemsList));
	tag.putShort("PotionId", static_cast<short>(mPotionId));
	tag.putShort("PotionType", static_cast<short>(mPotionType));
	tag.putBoolean("IsSplash", mPotionType == Potion::PotionType::Splash);
	if (hasCustomColor()) {
		tag.putInt("CustomColor", mCustomColor.toARGB());
	}
	return true;
}

void CauldronBlockEntity::tick(BlockSource& region) {
	BlockEntity::tick(region);
}

void CauldronBlockEntity::onChanged(BlockSource& region) {
	region.fireBlockEntityChanged(*this);
}

ItemInstance* CauldronBlockEntity::getItem(int slot) const {
	if (slot < 0 || slot >= CONTAINER_SIZE) return nullptr;
	return &mItems[slot];
}

void CauldronBlockEntity::setItem(int slot, const ItemInstance* item) {
	if (slot < 0 || slot >= CONTAINER_SIZE) return;
	if (item && !item->isNull()) {
		mItems[slot] = *item;
	} else {
		mItems[slot].setNull();
	}
	setChanged();
}

void CauldronBlockEntity::removeItem(int slot, int count) {
	if (slot < 0 || slot >= CONTAINER_SIZE || mItems[slot].isNull()) return;
	mItems[slot].remove(count);
	if (mItems[slot].getStackSize() <= 0) {
		mItems[slot].setNull();
	}
	setChanged();
}

std::string CauldronBlockEntity::getName() const {
	return hasCustomName() ? mName : "container.cauldron";
}

void CauldronBlockEntity::setPotionId(int potionId) {
	mPotionId = potionId;
	setChanged();
}

void CauldronBlockEntity::setPotionType(Potion::PotionType type) {
	mPotionType = type;
	setChanged();
}

void CauldronBlockEntity::setCustomColor(const Color& color) {
	mCustomColor = color;
	setChanged();
}

Color CauldronBlockEntity::getPotionColor() const {
	if (mPotionId < 0) {
		return Color::fromARGB(0xff385dc6);
	}
	auto potion = Potion::getPotion(mPotionId);
	if (!potion) {
		return Color::fromARGB(0xff385dc6);
	}
	if (const MobEffect* effect = MobEffect::getById(potion->getMobEffectId())) {
		return Color::fromARGB(static_cast<int>(0xff000000u | static_cast<unsigned int>(effect->getColor())));
	}
	return Color::fromARGB(0xff385dc6);
}

Color CauldronBlockEntity::getColor() const {
	if (mPotionId >= 0) {
		return getPotionColor();
	}
	if (hasCustomColor()) {
		return mCustomColor;
	}
	return Color::fromARGB(0xff3f76e4);
}

void CauldronBlockEntity::mixDyes() {
	ItemInstance& dye = mItems[SLOT_DYES];
	if (dye.isNull()) {
		return;
	}
	int aux = Math::clamp(static_cast<int>(dye.getAuxValue()), 0, 15);
	int rgb = DYE_RGB[aux];
	float r = static_cast<float>((rgb >> 16) & 0xFF) / 255.0f;
	float g = static_cast<float>((rgb >> 8) & 0xFF) / 255.0f;
	float b = static_cast<float>(rgb & 0xFF) / 255.0f;

	if (!hasCustomColor()) {
		mCustomColor = Color(r, g, b, 1.0f);
	} else {
		float nr = (mCustomColor.r + r) * 0.5f;
		float ng = (mCustomColor.g + g) * 0.5f;
		float nb = (mCustomColor.b + b) * 0.5f;
		mCustomColor = Color(nr, ng, nb, 1.0f);
	}

	dye.setNull();
	setChanged();
}
