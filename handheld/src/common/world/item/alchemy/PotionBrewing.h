/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/ItemInstance.h"
#include "world/item/alchemy/Potion.h"
#include <memory>
#include <vector>

class Item;

class PotionBrewing {
public:
	template<typename T>
	struct Mix {
		T mFrom;
		const Item* mIngredient = nullptr;
		T mTo;
	};

	static void initPotionBrewing();
	static void shutdown();

	static bool isIngredient(const ItemInstance& item);
	static bool isFuel(const ItemInstance& item);
	static bool isContainer(const ItemInstance& item);
	static bool hasMix(const ItemInstance& source, const ItemInstance& ingredient);
	static ItemInstance mix(const ItemInstance& ingredient, const ItemInstance& source);

private:
	static void addPotionMix(const std::shared_ptr<const Potion>& from, const Item* ingredient, const std::shared_ptr<const Potion>& to);
	static void addContainerRecipe(const Item* from, const Item* ingredient, const Item* to);
	static bool hasContainerMix(const ItemInstance& source, const ItemInstance& ingredient);
	static bool hasPotionMix(const ItemInstance& source, const ItemInstance& ingredient);

	static std::vector<const Item*> mValidContainers;
	static std::vector<Mix<const Item*>> mContainerMixes;
	static std::vector<Mix<std::shared_ptr<const Potion>>> mPotionMixes;
	static bool mInitialized;
};
