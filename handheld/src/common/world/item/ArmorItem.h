/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/Item.h"
#include "world/item/ItemEnums.h"

class ArmorItem : public Item {
public:
	class ArmorMaterial {
	public:
		ArmorMaterial(int durabilityMultiplier, int d0, int d1, int d2, int d3, int enchantValue)
			: mDurabilityMultiplier(durabilityMultiplier)
			, mDefense{ d0, d1, d2, d3 }
			, mEnchantValue(enchantValue) {}

		int getHealthForSlot(ArmorSlot slot) const;
		int getDefenseForSlot(ArmorSlot slot) const { return mDefense[enum_cast(slot)]; }
		int getEnchantValue() const { return mEnchantValue; }

	private:
		int mDurabilityMultiplier;
		int mDefense[4];
		int mEnchantValue;
	};

	static const int mHealthPerSlot[4];
	static const int TIER_ELYTRA = 5;

	static const ArmorMaterial CLOTH;
	static const ArmorMaterial CHAIN;
	static const ArmorMaterial IRON;
	static const ArmorMaterial GOLD;
	static const ArmorMaterial DIAMOND;
	static const ArmorMaterial ELYTRA;

	ArmorItem(const std::string& name, int id, const ArmorMaterial& armorType, int modelIndex, ArmorSlot slot);

	bool isArmor() const override { return true; }
	int getDamageChance(int unbreaking) const override;
	int getEnchantSlot() const override;
	int getEnchantValue() const override;
	bool isValidRepairItem(const ItemInstance& source, const ItemInstance& repairItem) override;
	Color getColor(const ItemInstance& instance) const override;
	void setColor(ItemInstance& instance, const Color& color) const;
	void clearColor(ItemInstance& instance) const;
	const TextureUVCoordinateSet& getIcon(int auxValue, int frame, bool inInventoryPane = false) const override;

	ItemInstance getTierItem() const;

	static bool isElytra(const ItemInstance& inst);
	static bool isElytraBroken(int damage);
	static bool isFlyEnabled(const ItemInstance& inst);
	static ArmorSlot getSlotForItem(const ItemInstance& item);

	const ArmorMaterial& mArmorType;
	int mModelIndex = 0;
	ArmorSlot mSlot = ArmorSlot::Head;
	int mDefense = 0;
};
