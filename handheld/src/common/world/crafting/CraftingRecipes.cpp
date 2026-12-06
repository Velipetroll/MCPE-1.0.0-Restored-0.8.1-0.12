#include "world/crafting/CraftingRecipes.h"
#include "world/effect/MobEffect.h"
#include "world/item/ArmorItem.h"
#include "world/item/Item.h"
#include "world/item/alchemy/Potion.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"
#include "Core/Utility/EnumCast.h"
#include <unordered_map>
#include <vector>

// --- CraftingContainer ---
CraftingContainer::CraftingContainer(int width, int height)
	: mWidth(width)
	, mHeight(height)
	, mItems(static_cast<size_t>(width * height)) {
}

ItemInstance* CraftingContainer::getItem(int x, int y) {
	if (x < 0 || y < 0 || x >= mWidth || y >= mHeight) return nullptr;
	ItemInstance& item = mItems[static_cast<size_t>(y * mWidth + x)];
	return item.isNull() ? nullptr : &item;
}

const ItemInstance* CraftingContainer::getItem(int x, int y) const {
	if (x < 0 || y < 0 || x >= mWidth || y >= mHeight) return nullptr;
	const ItemInstance& item = mItems[static_cast<size_t>(y * mWidth + x)];
	return item.isNull() ? nullptr : &item;
}

void CraftingContainer::clear() {
	for (ItemInstance& item : mItems) {
		item.setNull();
	}
}

namespace {
	bool matchesIngredient(const ItemInstance* actual, const ItemInstance& expected) {
		if (!actual || actual->isNull()) {
			return expected.isNull();
		}
		if (expected.isNull()) {
			return false;
		}
		if (actual->getId() != expected.getId()) {
			return false;
		}
		int expAux = expected.getAuxValue();
		return expAux == -1 || expAux == actual->getAuxValue();
	}
	std::vector<ItemInstance> compactIngredientList(const std::vector<ItemInstance>& list) {
		std::vector<ItemInstance> out;
		for (const ItemInstance& ing : list) {
			if (ing.isNull()) continue;
			bool merged = false;
			for (ItemInstance& existing : out) {
				if (existing.getId() == ing.getId() && existing.getAuxValue() == ing.getAuxValue()) {
					existing.add(static_cast<int>(ing.getStackSize()));
					merged = true;
					break;
				}
			}
			if (!merged) {
				out.push_back(ing);
			}
		}
		return out;
	}
}

// --- ShapedRecipe ---
ShapedRecipe::ShapedRecipe(int width, int height, std::vector<ItemInstance> ingredients, const ItemInstance& result,
                           ItemCategory category, bool stonecutter)
	: mWidth(width)
	, mHeight(height)
	, mIngredients(std::move(ingredients))
	, mResult(result)
	, mCategory(category)
	, mStonecutter(stonecutter) {
}

std::vector<ItemInstance> ShapedRecipe::getCompactIngredients() const {
	return compactIngredientList(mIngredients);
}

bool ShapedRecipe::matches(const CraftingContainer& container) const {
	for (int ox = 0; ox <= 3 - mWidth; ++ox) {
		for (int oy = 0; oy <= 3 - mHeight; ++oy) {
			if (matchesAt(container, ox, oy, false) || matchesAt(container, ox, oy, true)) {
				return true;
			}
		}
	}
	return false;
}

bool ShapedRecipe::matchesAt(const CraftingContainer& container, int offsetX, int offsetY, bool mirror) const {
	for (int x = 0; x < 3; ++x) {
		for (int y = 0; y < 3; ++y) {
			int rx = x - offsetX;
			int ry = y - offsetY;
			ItemInstance expected;
			if (rx >= 0 && ry >= 0 && rx < mWidth && ry < mHeight) {
				int idx = ry * mWidth + (mirror ? (mWidth - 1 - rx) : rx);
				if (idx >= 0 && idx < static_cast<int>(mIngredients.size())) {
					expected = mIngredients[static_cast<size_t>(idx)];
				}
			}
			const ItemInstance* actual = container.getItem(x, y);
			if (!matchesIngredient(actual, expected)) {
				return false;
			}
		}
	}
	return true;
}

ItemInstance ShapedRecipe::assemble(const CraftingContainer&) const {
	return mResult;
}

// --- ShapelessRecipe ---
ShapelessRecipe::ShapelessRecipe(std::vector<ItemInstance> ingredients, const ItemInstance& result,
                                 ItemCategory category, bool stonecutter)
	: mIngredients(std::move(ingredients))
	, mResult(result)
	, mCategory(category)
	, mStonecutter(stonecutter) {
}

std::vector<ItemInstance> ShapelessRecipe::getCompactIngredients() const {
	return compactIngredientList(mIngredients);
}

bool ShapelessRecipe::matches(const CraftingContainer& container) const {
	std::vector<ItemInstance> remaining = mIngredients;
	for (int y = 0; y < 3; ++y) {
		for (int x = 0; x < 3; ++x) {
			const ItemInstance* actual = container.getItem(x, y);
			if (!actual) continue;

			bool found = false;
			for (auto it = remaining.begin(); it != remaining.end(); ++it) {
				if (matchesIngredient(actual, *it)) {
					remaining.erase(it);
					found = true;
					break;
				}
			}
			if (!found) {
				return false;
			}
		}
	}
	return remaining.empty();
}

ItemInstance ShapelessRecipe::assemble(const CraftingContainer&) const {
	return mResult;
}

// --- Recipes ---
Recipes* Recipes::getInstance() {
	static Recipes instance;
	return &instance;
}

void Recipes::addShaped(int width, int height, std::vector<ItemInstance> ingredients, const ItemInstance& result,
                        ItemCategory category, bool stonecutter) {
	mRecipes.push_back(std::make_unique<ShapedRecipe>(width, height, std::move(ingredients), result, category, stonecutter));
}

void Recipes::addShapeless(std::vector<ItemInstance> ingredients, const ItemInstance& result,
                           ItemCategory category, bool stonecutter) {
	mRecipes.push_back(std::make_unique<ShapelessRecipe>(std::move(ingredients), result, category, stonecutter));
}

namespace {
	void ensureCraftingItemsRegistered() {
		MobEffect::initEffects();
		Potion::initPotions();
		if (!Block::mStone) {
			Block::initBlocks();
		}
		Item::addBlockItems();
		Item::registerItems();
		Item::initServerData();
	}
}

void Recipes::init() {
	if (mInitialized) return;
	mInitialized = true;

	ensureCraftingItemsRegistered();

	ItemInstance empty;
	ItemInstance logAny(Block::mLog, 1, -1);
	ItemInstance planks(Block::mWoodPlanks, 1, 0);
	ItemInstance planksAny(Block::mWoodPlanks, 1, -1);
	ItemInstance stick(Item::mStick, 1, 0);
	ItemInstance cobble(Block::mCobblestone, 1, 0);
	ItemInstance stone(Block::mStone, 1, 0);
	ItemInstance coal(Item::mCoal, 1, -1);
	ItemInstance iron(Item::mIronIngot, 1, 0);
	ItemInstance diamond(Item::mDiamond, 1, 0);
	ItemInstance wheat(Item::mWheat, 1, 0);
	ItemInstance sand(Block::mSand, 1, 0);
	ItemInstance glass(Block::mGlass, 1, 0);

	// Planks from Log (shapeless)
	addShapeless({ logAny }, ItemInstance(Block::mWoodPlanks, 4, 0), ItemCategory::Structures);

	// Sticks (1x2)
	addShaped(1, 2, { planksAny, planksAny }, ItemInstance(Item::mStick, 4, 0), ItemCategory::Structures);

	// Crafting Table (2x2)
	addShaped(2, 2, { planksAny, planksAny, planksAny, planksAny }, ItemInstance(Block::mWorkBench, 1, 0), ItemCategory::Structures);

	// Torches (1x2)
	addShaped(1, 2, { coal, stick }, ItemInstance(Block::mTorch, 4, 0), ItemCategory::Decorations);

	// Chest (3x3)
	addShaped(3, 3, {
		planksAny, planksAny, planksAny,
		planksAny, empty,     planksAny,
		planksAny, planksAny, planksAny
	}, ItemInstance(Block::mChest, 1, 0), ItemCategory::Structures);

	// Furnace (3x3)
	addShaped(3, 3, {
		cobble, cobble, cobble,
		cobble, empty,  cobble,
		cobble, cobble, cobble
	}, ItemInstance(Block::mFurnace, 1, 0), ItemCategory::Structures);

	// Stonecutter (2x2)
	addShaped(2, 2, { cobble, cobble, cobble, cobble }, ItemInstance(Block::mStonecutterBench, 1, 0), ItemCategory::Structures);

	// Tools & Weapons helper
	auto addToolSet = [&](const ItemInstance& mat, const Item* pick, const Item* axe, const Item* shovel, const Item* sword) {
		if (pick) {
			addShaped(3, 3, {
				mat,   mat,   mat,
				empty, stick, empty,
				empty, stick, empty
			}, ItemInstance(pick, 1, 0), ItemCategory::Tools);
		}
		if (axe) {
			addShaped(2, 3, {
				mat,   mat,
				mat,   stick,
				empty, stick
			}, ItemInstance(axe, 1, 0), ItemCategory::Tools);
		}
		if (shovel) {
			addShaped(1, 3, { mat, stick, stick }, ItemInstance(shovel, 1, 0), ItemCategory::Tools);
		}
		if (sword) {
			addShaped(1, 3, { mat, mat, stick }, ItemInstance(sword, 1, 0), ItemCategory::Tools);
		}
	};

	addToolSet(planksAny, Item::mPickAxe_wood, Item::mHatchet_wood, Item::mShovel_wood, Item::mSword_wood);
	addToolSet(cobble, Item::mPickAxe_stone, Item::mHatchet_stone, Item::mShovel_stone, Item::mSword_stone);
	addToolSet(iron, Item::mPickAxe_iron, Item::mHatchet_iron, Item::mShovel_iron, Item::mSword_iron);
	addToolSet(diamond, Item::mPickAxe_diamond, Item::mHatchet_diamond, Item::mShovel_diamond, Item::mSword_diamond);
	ItemInstance gold(Item::mGoldIngot, 1, 0);
	addToolSet(gold, Item::mPickAxe_gold, Item::mHatchet_gold, Item::mShovel_gold, Item::mSword_gold);

	// Armor sets helper
	auto addArmorSet = [&](const ItemInstance& mat, const Item* helm, const Item* chest, const Item* legs, const Item* boots) {
		if (helm) {
			addShaped(3, 2, {
				mat, mat,   mat,
				mat, empty, mat
			}, ItemInstance(helm, 1, 0), ItemCategory::Tools);
		}
		if (chest) {
			addShaped(3, 3, {
				mat, empty, mat,
				mat, mat,   mat,
				mat, mat,   mat
			}, ItemInstance(chest, 1, 0), ItemCategory::Tools);
		}
		if (legs) {
			addShaped(3, 3, {
				mat, mat,   mat,
				mat, empty, mat,
				mat, empty, mat
			}, ItemInstance(legs, 1, 0), ItemCategory::Tools);
		}
		if (boots) {
			addShaped(3, 2, {
				mat, empty, mat,
				mat, empty, mat
			}, ItemInstance(boots, 1, 0), ItemCategory::Tools);
		}
	};

	ItemInstance leather(Item::mLeather, 1, 0);
	addArmorSet(leather, Item::mHelmet_cloth, Item::mChestplate_cloth, Item::mLeggings_cloth, Item::mBoots_cloth);
	addArmorSet(iron, Item::mHelmet_iron, Item::mChestplate_iron, Item::mLeggings_iron, Item::mBoots_iron);
	addArmorSet(gold, Item::mHelmet_gold, Item::mChestplate_gold, Item::mLeggings_gold, Item::mBoots_gold);
	addArmorSet(diamond, Item::mHelmet_diamond, Item::mChestplate_diamond, Item::mLeggings_diamond, Item::mBoots_diamond);

	// Bread (3x1)
	addShaped(3, 1, { wheat, wheat, wheat }, ItemInstance(Item::mBread, 1, 0), ItemCategory::FoodArmor);

	// Bed (3x2)
	ItemInstance woolAny(Block::mWool, 1, -1);
	addShaped(3, 2, {
		woolAny,   woolAny,   woolAny,
		planksAny, planksAny, planksAny
	}, ItemInstance(Item::mBed, 1, 0), ItemCategory::Structures);

	// Decorative & Stonecutter Blocks
	auto isSC = [](const ItemInstance& res) -> bool {
		if (res.isNull() || res.getId() > 255) return false;
		const Block* b = Block::mBlocks[res.getId()];
		if (!b || b == Block::mLapisBlock || b == Block::mFurnace || b == Block::mStonecutterBench ||
		    (b == Block::mStoneSlab && res.getAuxValue() == 2)) {
			return false;
		}
		return b->getMaterial().isType(MaterialType::Stone) || b->getMaterial().isType(MaterialType::Sand);
	};
	auto addShaped081 = [&](int w, int h, std::vector<ItemInstance> ing, const ItemInstance& res, ItemCategory cat) {
		addShaped(w, h, std::move(ing), res, cat, isSC(res));
	};
	auto addShapeless081 = [&](std::vector<ItemInstance> ing, const ItemInstance& res, ItemCategory cat) {
		addShapeless(std::move(ing), res, cat, isSC(res));
	};

	// StructureRecipes
	addShaped081(2, 2, { sand, sand, sand, sand }, ItemInstance(Block::mSandStone, 1, 0), ItemCategory::Structures);
	addShaped081(2, 2, { ItemInstance(Block::mSandStone, 1, 0), ItemInstance(Block::mSandStone, 1, 0), ItemInstance(Block::mSandStone, 1, 0), ItemInstance(Block::mSandStone, 1, 0) }, ItemInstance(Block::mSandStone, 4, 2), ItemCategory::Structures);
	addShaped081(1, 2, { ItemInstance(Block::mStoneSlab, 1, 1), ItemInstance(Block::mStoneSlab, 1, 1) }, ItemInstance(Block::mSandStone, 1, 1), ItemCategory::Structures);
	addShaped081(2, 2, { stone, stone, stone, stone }, ItemInstance(Block::mStoneBrick, 4, 0), ItemCategory::Structures);
	addShaped081(3, 2, { glass, glass, glass, glass, glass, glass }, ItemInstance(Block::mGlassPane, 16, 0), ItemCategory::Decorations);
	if (Item::mNetherbrick && Block::mNetherBrick) {
		ItemInstance nb(Item::mNetherbrick, 1, 0);
		addShaped081(2, 2, { nb, nb, nb, nb }, ItemInstance(Block::mNetherBrick, 1, 0), ItemCategory::Structures);
	}
	if (Item::mNetherQuartz && Block::mQuartzBlock) {
		ItemInstance nq(Item::mNetherQuartz, 1, 0);
		addShaped081(2, 2, { nq, nq, nq, nq }, ItemInstance(Block::mQuartzBlock, 1, 0), ItemCategory::Structures);
		addShaped081(1, 2, { ItemInstance(Block::mStoneSlab, 1, 6), ItemInstance(Block::mStoneSlab, 1, 6) }, ItemInstance(Block::mQuartzBlock, 1, 1), ItemCategory::Structures);
		addShaped081(1, 2, { ItemInstance(Block::mQuartzBlock, 1, 0), ItemInstance(Block::mQuartzBlock, 1, 0) }, ItemInstance(Block::mQuartzBlock, 2, 2), ItemCategory::Structures);
	}

	// ToolRecipes: Hoes & Shears
	auto addHoe = [&](const ItemInstance& mat, const Item* hoe) {
		if (hoe) {
			addShaped081(2, 3, { mat, mat, empty, stick, empty, stick }, ItemInstance(hoe, 1, 0), ItemCategory::Tools);
		}
	};
	addHoe(planksAny, Item::mHoe_wood);
	addHoe(cobble, Item::mHoe_stone);
	addHoe(iron, Item::mHoe_iron);
	addHoe(diamond, Item::mHoe_diamond);
	addHoe(gold, Item::mHoe_gold);
	if (Item::mShears) {
		addShaped081(2, 2, { empty, iron, iron, empty }, ItemInstance(Item::mShears, 1, 0), ItemCategory::Tools);
	}

	// WeaponRecipes: Bow & Arrow
	if (Item::mBow && Item::mString) {
		ItemInstance str(Item::mString, 1, 0);
		addShaped081(3, 3, { empty, stick, str, stick, empty, str, empty, stick, str }, ItemInstance(Item::mBow, 1, 0), ItemCategory::Tools);
	}
	if (Item::mArrow && Item::mFlint && Item::mFeather) {
		addShaped081(1, 3, { ItemInstance(Item::mFlint, 1, 0), stick, ItemInstance(Item::mFeather, 1, 0) }, ItemInstance(Item::mArrow, 4, 0), ItemCategory::Tools);
	}

	// OreRecipes (12 recipes)
	struct OrePair { const Block* block; ItemInstance item9; };
	OrePair orePairs[] = {
		{ Block::mGoldBlock, ItemInstance(Item::mGoldIngot, 9, 0) },
		{ Block::mIronBlock, ItemInstance(Item::mIronIngot, 9, 0) },
		{ Block::mDiamondBlock, ItemInstance(Item::mDiamond, 9, 0) },
		{ Block::mLapisBlock, ItemInstance(Item::mDye_powder, 9, 4) },
		{ Block::mHayBlock, ItemInstance(Item::mWheat, 9, 0) },
		{ Block::mCoalBlock, ItemInstance(Item::mCoal, 9, 0) }
	};
	for (const auto& op : orePairs) {
		if (!op.block || op.item9.isNull()) continue;
		ItemInstance single(op.item9.getItem(), 1, op.item9.getAuxValue());
		addShaped081(3, 3, { single, single, single, single, single, single, single, single, single }, ItemInstance(op.block, 1, 0), ItemCategory::Structures);
		addShaped081(1, 1, { ItemInstance(op.block, 1, 0) }, op.item9, ItemCategory::Structures);
	}

	// FoodRecipes
	if (Item::mMushroomStew && Block::mBrownMushroom && Block::mRedMushroom && Item::mBowl) {
		addShapeless081({ ItemInstance(Block::mBrownMushroom, 1, 0), ItemInstance(Block::mRedMushroom, 1, 0), ItemInstance(Item::mBowl, 1, 0) }, ItemInstance(Item::mMushroomStew, 1, 0), ItemCategory::FoodArmor);
	}
	if (Item::mBeetrootSoup && Item::mBeetroot && Item::mBowl) {
		ItemInstance beet(Item::mBeetroot, 1, 0);
		addShaped081(2, 3, { beet, beet, beet, beet, ItemInstance(Item::mBowl, 1, 0), empty }, ItemInstance(Item::mBeetrootSoup, 1, 0), ItemCategory::FoodArmor);
	}
	if (Block::mMelon && Item::mMelon) {
		ItemInstance m(Item::mMelon, 1, 0);
		addShaped081(3, 3, { m, m, m, m, m, m, m, m, m }, ItemInstance(Block::mMelon, 1, 0), ItemCategory::FoodArmor);
		if (Item::mSeeds_melon) {
			addShaped081(1, 1, { m }, ItemInstance(Item::mSeeds_melon, 1, 0), ItemCategory::FoodArmor);
		}
	}
	if (Block::mPumpkin && Item::mSeeds_pumpkin) {
		addShaped081(1, 1, { ItemInstance(Block::mPumpkin, 1, 0) }, ItemInstance(Item::mSeeds_pumpkin, 4, 0), ItemCategory::FoodArmor);
	}
	if (Item::mPumpkinPie && Block::mPumpkin && Item::mSugar && Item::mEgg) {
		addShapeless081({ ItemInstance(Block::mPumpkin, 1, 0), ItemInstance(Item::mSugar, 1, 0), ItemInstance(Item::mEgg, 1, 0) }, ItemInstance(Item::mPumpkinPie, 1, 0), ItemCategory::FoodArmor);
	}

	// ClothDyeRecipes (32 recipes)
	if (Item::mDye_powder && Block::mWool) {
		for (int c = 0; c < 16; ++c) {
			addShapeless081({ ItemInstance(Item::mDye_powder, 1, c), ItemInstance(Block::mWool, 1, 0) }, ItemInstance(Block::mWool, 1, (~c) & 0xF), ItemCategory::Decorations);
		}
		if (Block::mYellowFlower) addShapeless081({ ItemInstance(Block::mYellowFlower, 1, 0) }, ItemInstance(Item::mDye_powder, 2, 11), ItemCategory::Decorations);
		if (Item::mBeetroot) addShapeless081({ ItemInstance(Item::mBeetroot, 1, 0) }, ItemInstance(Item::mDye_powder, 2, 1), ItemCategory::Decorations);
		if (Item::mBone) addShapeless081({ ItemInstance(Item::mBone, 1, 0) }, ItemInstance(Item::mDye_powder, 3, 15), ItemCategory::Decorations);
		auto dye = [&](int aux) { return ItemInstance(Item::mDye_powder, 1, aux); };
		addShapeless081({ dye(1), dye(15) }, ItemInstance(Item::mDye_powder, 2, 9), ItemCategory::Decorations);
		addShapeless081({ dye(1), dye(11) }, ItemInstance(Item::mDye_powder, 2, 14), ItemCategory::Decorations);
		addShapeless081({ dye(2), dye(15) }, ItemInstance(Item::mDye_powder, 2, 10), ItemCategory::Decorations);
		addShapeless081({ dye(0), dye(15) }, ItemInstance(Item::mDye_powder, 2, 8), ItemCategory::Decorations);
		addShapeless081({ dye(8), dye(15) }, ItemInstance(Item::mDye_powder, 2, 7), ItemCategory::Decorations);
		addShapeless081({ dye(0), dye(15), dye(15) }, ItemInstance(Item::mDye_powder, 3, 7), ItemCategory::Decorations);
		addShapeless081({ dye(0), dye(14) }, ItemInstance(Item::mDye_powder, 2, 3), ItemCategory::Decorations);
		addShapeless081({ dye(0), dye(1), dye(11) }, ItemInstance(Item::mDye_powder, 3, 3), ItemCategory::Decorations);
		addShapeless081({ dye(4), dye(15) }, ItemInstance(Item::mDye_powder, 2, 12), ItemCategory::Decorations);
		addShapeless081({ dye(4), dye(2) }, ItemInstance(Item::mDye_powder, 2, 6), ItemCategory::Decorations);
		addShapeless081({ dye(4), dye(1) }, ItemInstance(Item::mDye_powder, 2, 5), ItemCategory::Decorations);
		addShapeless081({ dye(5), dye(9) }, ItemInstance(Item::mDye_powder, 2, 13), ItemCategory::Decorations);
		addShapeless081({ dye(4), dye(1), dye(9) }, ItemInstance(Item::mDye_powder, 3, 13), ItemCategory::Decorations);
		addShapeless081({ dye(4), dye(1), dye(1), dye(15) }, ItemInstance(Item::mDye_powder, 4, 13), ItemCategory::Decorations);
	}

	// Base Recipes.cpp
	for (int p = 0; p < 3; ++p) {
		addShapeless081({ ItemInstance(Block::mLog, 1, p) }, ItemInstance(Block::mWoodPlanks, 4, p), ItemCategory::Structures);
		addShaped081(3, 1, { ItemInstance(Block::mWoodPlanks, 1, p), ItemInstance(Block::mWoodPlanks, 1, p), ItemInstance(Block::mWoodPlanks, 1, p) }, ItemInstance(Block::mWoodenSlab, 6, p), ItemCategory::Structures);
	}
	if (Item::mReeds && Item::mPaper) {
		addShaped081(3, 1, { ItemInstance(Item::mReeds, 1, 0), ItemInstance(Item::mReeds, 1, 0), ItemInstance(Item::mReeds, 1, 0) }, ItemInstance(Item::mPaper, 3, 0), ItemCategory::Structures);
		if (Item::mBook) {
			ItemInstance pap(Item::mPaper, 1, 0);
			addShaped081(1, 3, { pap, pap, pap }, ItemInstance(Item::mBook, 1, 0), ItemCategory::Structures);
			if (Block::mBookshelf) {
				addShaped081(3, 3, { planksAny, planksAny, planksAny, ItemInstance(Item::mBook, 1, 0), ItemInstance(Item::mBook, 1, 0), ItemInstance(Item::mBook, 1, 0), planksAny, planksAny, planksAny }, ItemInstance(Block::mBookshelf, 1, 0), ItemCategory::Decorations);
			}
		}
		if (Item::mSugar) {
			addShaped081(1, 1, { ItemInstance(Item::mReeds, 1, 0) }, ItemInstance(Item::mSugar, 1, 0), ItemCategory::FoodArmor);
		}
	}
	addShaped081(3, 2, { stick, stick, stick, stick, stick, stick }, ItemInstance(Block::mFence, 2, 0), ItemCategory::Structures);
	addShaped081(3, 2, { cobble, cobble, cobble, cobble, cobble, cobble }, ItemInstance(Block::mCobblestoneWall, 6, 0), ItemCategory::Structures);
	addShaped081(3, 2, { stick, planksAny, stick, stick, planksAny, stick }, ItemInstance(Block::mFenceGateOak, 1, 0), ItemCategory::Structures);
	if (Item::mSnowBall) addShaped081(2, 2, { ItemInstance(Item::mSnowBall, 1, 0), ItemInstance(Item::mSnowBall, 1, 0), ItemInstance(Item::mSnowBall, 1, 0), ItemInstance(Item::mSnowBall, 1, 0) }, ItemInstance(Block::mSnow, 1, 0), ItemCategory::Structures);
	if (Item::mClay) addShaped081(2, 2, { ItemInstance(Item::mClay, 1, 0), ItemInstance(Item::mClay, 1, 0), ItemInstance(Item::mClay, 1, 0), ItemInstance(Item::mClay, 1, 0) }, ItemInstance(Block::mClay, 1, 0), ItemCategory::Structures);
	if (Item::mBrick) addShaped081(2, 2, { ItemInstance(Item::mBrick, 1, 0), ItemInstance(Item::mBrick, 1, 0), ItemInstance(Item::mBrick, 1, 0), ItemInstance(Item::mBrick, 1, 0) }, ItemInstance(Block::mBrick, 1, 0), ItemCategory::Structures);
	if (Item::mYellowDust) addShaped081(2, 2, { ItemInstance(Item::mYellowDust, 1, 0), ItemInstance(Item::mYellowDust, 1, 0), ItemInstance(Item::mYellowDust, 1, 0), ItemInstance(Item::mYellowDust, 1, 0) }, ItemInstance(Block::mGlowStone, 1, 0), ItemCategory::Decorations);
	if (Item::mString) addShaped081(2, 2, { ItemInstance(Item::mString, 1, 0), ItemInstance(Item::mString, 1, 0), ItemInstance(Item::mString, 1, 0), ItemInstance(Item::mString, 1, 0) }, ItemInstance(Block::mWool, 1, 0), ItemCategory::Structures);
	if (Item::mSulphur) {
		ItemInstance gp(Item::mSulphur, 1, 0);
		addShaped081(3, 3, { gp, sand, gp, sand, gp, sand, gp, sand, gp }, ItemInstance(Block::mTNT, 1, 0), ItemCategory::Tools);
	}
	addShaped081(3, 1, { cobble, cobble, cobble }, ItemInstance(Block::mStoneSlab, 6, 3), ItemCategory::Structures);
	addShaped081(3, 1, { stone, stone, stone }, ItemInstance(Block::mStoneSlab, 6, 0), ItemCategory::Structures);
	addShaped081(3, 1, { ItemInstance(Block::mSandStone, 1, 0), ItemInstance(Block::mSandStone, 1, 0), ItemInstance(Block::mSandStone, 1, 0) }, ItemInstance(Block::mStoneSlab, 6, 1), ItemCategory::Structures);
	addShaped081(3, 1, { ItemInstance(Block::mBrick, 1, 0), ItemInstance(Block::mBrick, 1, 0), ItemInstance(Block::mBrick, 1, 0) }, ItemInstance(Block::mStoneSlab, 6, 4), ItemCategory::Structures);
	addShaped081(3, 1, { ItemInstance(Block::mStoneBrick, 1, 0), ItemInstance(Block::mStoneBrick, 1, 0), ItemInstance(Block::mStoneBrick, 1, 0) }, ItemInstance(Block::mStoneSlab, 6, 5), ItemCategory::Structures);
	addShaped081(3, 1, { ItemInstance(Block::mQuartzBlock, 1, 0), ItemInstance(Block::mQuartzBlock, 1, 0), ItemInstance(Block::mQuartzBlock, 1, 0) }, ItemInstance(Block::mStoneSlab, 6, 6), ItemCategory::Structures);
	addShaped081(3, 3, { stick, empty, stick, stick, stick, stick, stick, empty, stick }, ItemInstance(Block::mLadder, 2, 0), ItemCategory::Structures);
	if (Item::mDoor_wood) addShaped081(2, 3, { planksAny, planksAny, planksAny, planksAny, planksAny, planksAny }, ItemInstance(Item::mDoor_wood, 1, 0), ItemCategory::Structures);
	addShaped081(3, 2, { planksAny, planksAny, planksAny, planksAny, planksAny, planksAny }, ItemInstance(Block::mTrapdoor, 2, 0), ItemCategory::Structures);
	if (Item::mSign) addShaped081(3, 3, { planksAny, planksAny, planksAny, planksAny, planksAny, planksAny, empty, stick, empty }, ItemInstance(Item::mSign, 1, 0), ItemCategory::Decorations);
	if (Item::mCake && Item::mBucket && Item::mSugar && Item::mEgg) {
		ItemInstance milk(Item::mBucket, 1, 1);
		ItemInstance sug(Item::mSugar, 1, 0);
		addShaped081(3, 3, { milk, milk, milk, sug, ItemInstance(Item::mEgg, 1, 0), sug, wheat, wheat, wheat }, ItemInstance(Item::mCake, 1, 0), ItemCategory::FoodArmor);
	}
	if (Item::mBowl) addShaped081(3, 2, { planksAny, empty, planksAny, empty, planksAny, empty }, ItemInstance(Item::mBowl, 4, 0), ItemCategory::Structures);
	addShaped081(3, 3, { iron, empty, iron, iron, stick, iron, iron, empty, iron }, ItemInstance(Block::mRail, 16, 0), ItemCategory::Structures);
	if (Item::mRedStone) addShaped081(3, 3, { gold, empty, gold, gold, stick, gold, gold, ItemInstance(Item::mRedStone, 1, 0), gold }, ItemInstance(Block::mGoldenRail, 6, 0), ItemCategory::Structures);
	if (Item::mMinecart) addShaped081(3, 2, { iron, empty, iron, iron, iron, iron }, ItemInstance(Item::mMinecart, 1, 0), ItemCategory::Tools);
	addShaped081(1, 2, { ItemInstance(Block::mPumpkin, 1, 0), ItemInstance(Block::mTorch, 1, 0) }, ItemInstance(Block::mLitPumpkin, 1, 0), ItemCategory::Decorations);
	if (Item::mBucket) addShaped081(3, 2, { iron, empty, iron, empty, iron, empty }, ItemInstance(Item::mBucket, 1, 0), ItemCategory::Tools);
	if (Item::mFlintAndSteel && Item::mFlint) addShaped081(2, 2, { iron, empty, empty, ItemInstance(Item::mFlint, 1, 0) }, ItemInstance(Item::mFlintAndSteel, 1, 0), ItemCategory::Tools);
	auto addStairs = [&](const ItemInstance& mat, const Block* stair) {
		if (stair) addShaped081(3, 3, { mat, empty, empty, mat, mat, empty, mat, mat, mat }, ItemInstance(stair, 4, 0), ItemCategory::Structures);
	};
	addStairs(ItemInstance(Block::mWoodPlanks, 1, 0), Block::mOakStairs);
	addStairs(ItemInstance(Block::mWoodPlanks, 1, 1), Block::mSpruceStairs);
	addStairs(ItemInstance(Block::mWoodPlanks, 1, 2), Block::mBirchStairs);
	addStairs(cobble, Block::mStoneStairs);
	addStairs(ItemInstance(Block::mBrick, 1, 0), Block::mBrickStairs);
	addStairs(ItemInstance(Block::mSandStone, 1, 0), Block::mSandstoneStairs);
	addStairs(ItemInstance(Block::mStoneBrick, 1, 0), Block::mStoneBrickStairs);
	addStairs(ItemInstance(Block::mNetherBrick, 1, 0), Block::mNetherBrickStairs);
	if (Item::mPainting) addShaped081(3, 3, { stick, stick, stick, stick, woolAny, stick, stick, stick, stick }, ItemInstance(Item::mPainting, 1, 0), ItemCategory::Decorations);
	if (Item::mClock && Item::mRedStone) addShaped081(3, 3, { empty, gold, empty, gold, ItemInstance(Item::mRedStone, 1, 0), gold, empty, gold, empty }, ItemInstance(Item::mClock, 1, 0), ItemCategory::Tools);
	if (Item::mCompass && Item::mRedStone) addShaped081(3, 3, { empty, iron, empty, iron, ItemInstance(Item::mRedStone, 1, 0), iron, empty, iron, empty }, ItemInstance(Item::mCompass, 1, 0), ItemCategory::Tools);
	addShaped081(3, 2, { iron, iron, iron, iron, iron, iron }, ItemInstance(Block::mIronFence, 16, 0), ItemCategory::Structures);
	if (Block::mNetherReactor) addShaped081(3, 3, { iron, diamond, iron, iron, diamond, iron, iron, diamond, iron }, ItemInstance(Block::mNetherReactor, 1, 0), ItemCategory::Structures);
	if (Block::mAnvil && Block::mIronBlock) {
		ItemInstance ib(Block::mIronBlock, 1, 0);
		addShaped081(3, 3, { ib, ib, ib, empty, iron, empty, iron, iron, iron }, ItemInstance(Block::mAnvil, 1, 0), ItemCategory::Structures);
	}
	if (Block::mWoolCarpet) addShaped081(2, 1, { ItemInstance(Block::mWool, 1, 14), ItemInstance(Block::mWool, 1, 14) }, ItemInstance(Block::mWoolCarpet, 3, 14), ItemCategory::Decorations);
}

ItemInstance Recipes::findMatchingRecipe(const CraftingContainer& container, bool isStonecutter) const {
	for (const auto& recipe : mRecipes) {
		if (recipe && (!isStonecutter || recipe->isStonecutter()) && recipe->matches(container)) {
			return recipe->assemble(container);
		}
	}
	return ItemInstance();
}

namespace {
	struct ItemVisualInfo {
		const char* name;
		const char* texture;
	};

	const std::unordered_map<int, ItemVisualInfo>& getItemVisualMap() {
		static std::unordered_map<int, ItemVisualInfo> map;
		if (map.empty()) {
			Recipes::getInstance()->init();
			auto regBlock = [&](const Block* b, const char* name, const char* tex) {
				if (b) map[b->getId()] = { name, tex };
			};
			auto regItem = [&](const Item* it, const char* name, const char* tex) {
				if (it) map[it->getId()] = { name, tex };
			};

			regBlock(Block::mStone, "Stone", "textures/blocks/stone.png");
			regBlock(Block::mGrass, "Grass Block", "textures/blocks/grass_carried.png");
			regBlock(Block::mDirt, "Dirt", "textures/blocks/dirt.png");
			regBlock(Block::mCobblestone, "Cobblestone", "textures/blocks/cobblestone.png");
			regBlock(Block::mWoodPlanks, "Oak Planks", "textures/blocks/planks_oak.png");
			regBlock(Block::mSapling, "Sapling", "textures/blocks/sapling_oak.png");
			regBlock(Block::mBedrock, "Bedrock", "textures/blocks/bedrock.png");
			regBlock(Block::mSand, "Sand", "textures/blocks/sand.png");
			regBlock(Block::mGravel, "Gravel", "textures/blocks/gravel.png");
			regBlock(Block::mGoldOre, "Gold Ore", "textures/blocks/gold_ore.png");
			regBlock(Block::mIronOre, "Iron Ore", "textures/blocks/iron_ore.png");
			regBlock(Block::mCoalOre, "Coal Ore", "textures/blocks/coal_ore.png");
			regBlock(Block::mLog, "Oak Log", "textures/blocks/log_oak.png");
			regBlock(Block::mLog2, "Acacia Log", "textures/blocks/log_acacia.png");
			regBlock(Block::mLeaves, "Leaves", "textures/blocks/leaves_oak_carried.tga");
			regBlock(Block::mLeaves2, "Leaves", "textures/blocks/leaves_acacia_carried.tga");
			regBlock(Block::mSponge, "Sponge", "textures/blocks/sponge.png");
			regBlock(Block::mGlass, "Glass", "textures/blocks/glass.png");
			regBlock(Block::mLapisOre, "Lapis Lazuli Ore", "textures/blocks/lapis_ore.png");
			regBlock(Block::mLapisBlock, "Lapis Lazuli Block", "textures/blocks/lapis_block.png");
			regBlock(Block::mSandStone, "Sandstone", "textures/blocks/sandstone_normal.png");
			regBlock(Block::mWool, "Wool", "textures/blocks/wool_colored_white.png");
			regBlock(Block::mYellowFlower, "Dandelion", "textures/blocks/flower_dandelion.png");
			regBlock(Block::mRedFlower, "Poppy", "textures/blocks/flower_rose.png");
			regBlock(Block::mTallgrass, "Grass", "textures/blocks/tallgrass_carried.tga");
			regBlock(Block::mMossyCobblestone, "Moss Stone", "textures/blocks/cobblestone_mossy.png");
			regBlock(Block::mObsidian, "Obsidian", "textures/blocks/obsidian.png");
			regBlock(Block::mTorch, "Torch", "textures/blocks/torch_on.png");
			regBlock(Block::mChest, "Chest", "textures/blocks/chest_front.png");
			regBlock(Block::mDiamondOre, "Diamond Ore", "textures/blocks/diamond_ore.png");
			regBlock(Block::mWorkBench, "Crafting Table", "textures/blocks/crafting_table_top.png");
			regBlock(Block::mFurnace, "Furnace", "textures/blocks/furnace_front_off.png");
			regBlock(Block::mLitFurnace, "Furnace", "textures/blocks/furnace_front_on.png");
			regBlock(Block::mRedStoneOre, "Redstone Ore", "textures/blocks/redstone_ore.png");
			regBlock(Block::mLitRedStoneOre, "Redstone Ore", "textures/blocks/redstone_ore.png");
			regBlock(Block::mIce, "Ice", "textures/blocks/ice.png");
			regBlock(Block::mSnow, "Snow Block", "textures/blocks/snow.png");
			regBlock(Block::mCactus, "Cactus", "textures/blocks/cactus_side.tga");
			regBlock(Block::mClay, "Clay Block", "textures/blocks/clay.png");
			regBlock(Block::mReeds, "Sugar Canes", "textures/items/reeds.png");
			regBlock(Block::mPumpkin, "Pumpkin", "textures/blocks/pumpkin_face_off.png");
			regBlock(Block::mNetherrack, "Netherrack", "textures/blocks/netherrack.png");
			regBlock(Block::mSoulSand, "Soul Sand", "textures/blocks/soul_sand.png");
			regBlock(Block::mGlowStone, "Glowstone", "textures/blocks/glowstone.png");
			regBlock(Block::mStoneBrick, "Stone Bricks", "textures/blocks/stonebrick.png");
			regBlock(Block::mMelon, "Melon", "textures/blocks/melon_side.png");
			regBlock(Block::mGlassPane, "Glass Pane", "textures/blocks/glass.png");
			regBlock(Block::mWoodenSlab, "Oak Wood Slab", "textures/blocks/planks_oak.png");
			regBlock(Block::mStoneSlab, "Cobblestone Slab", "textures/blocks/cobblestone.png");
			regBlock(Block::mCobblestoneWall, "Cobblestone Wall", "textures/blocks/cobblestone.png");
			regBlock(Block::mBookshelf, "Bookshelf", "textures/blocks/bookshelf.png");
			regBlock(Block::mTNT, "TNT", "textures/blocks/tnt_side.png");
			regBlock(Block::mEmeraldOre, "Emerald Ore", "textures/blocks/emerald_ore.png");
			regBlock(Block::mQuartzOre, "Nether Quartz Ore", "textures/blocks/quartz_ore.png");
			regBlock(Block::mHardenedClay, "Hardened Clay", "textures/blocks/hardened_clay.png");
			regBlock(Block::mCoalBlock, "Block of Coal", "textures/blocks/coal_block.png");
			regBlock(Block::mStonecutterBench, "Stonecutter", "textures/blocks/stonecutter_top.png");
			regBlock(Block::mBrick, "Bricks", "textures/blocks/brick.png");
			regBlock(Block::mBed, "Bed", "textures/items/bed.png");
			regBlock(Block::mTrapdoor, "Oak Trapdoor", "textures/blocks/trapdoor.png");
			regBlock(Block::mIronTrapdoor, "Iron Trapdoor", "textures/blocks/iron_trapdoor.png");
			regBlock(Block::mFence, "Oak Fence", "textures/blocks/planks_oak.png");
			regBlock(Block::mNetherFence, "Nether Brick Fence", "textures/blocks/nether_brick.png");
			regBlock(Block::mSpuceFenceGate, "Spruce Fence Gate", "textures/blocks/planks_spruce.png");
			regBlock(Block::mBirchFenceGate, "Birch Fence Gate", "textures/blocks/planks_birch.png");
			regBlock(Block::mJungleFenceGate, "Jungle Fence Gate", "textures/blocks/planks_jungle.png");
			regBlock(Block::mAcaciaFenceGate, "Acacia Fence Gate", "textures/blocks/planks_acacia.png");
			regBlock(Block::mDarkOakFenceGate, "Dark Oak Fence Gate", "textures/blocks/planks_big_oak.png");
			regBlock(Block::mIronFence, "Iron Bars", "textures/blocks/iron_bars.png");
			regBlock(Block::mLadder, "Ladder", "textures/blocks/ladder.png");
			regBlock(Block::mRail, "Rail", "textures/blocks/rail_normal.png");
			regBlock(Block::mGoldenRail, "Powered Rail", "textures/blocks/rail_golden.png");
			regBlock(Block::mDetectorRail, "Detector Rail", "textures/blocks/rail_detector.png");
			regBlock(Block::mActivatorRail, "Activator Rail", "textures/blocks/rail_activator.png");
			regBlock(Block::mGoldBlock, "Block of Gold", "textures/blocks/gold_block.png");
			regBlock(Block::mIronBlock, "Block of Iron", "textures/blocks/iron_block.png");
			regBlock(Block::mDiamondBlock, "Block of Diamond", "textures/blocks/diamond_block.png");
			regBlock(Block::mEmeraldBlock, "Block of Emerald", "textures/blocks/emerald_block.png");
			regBlock(Block::mRedstoneBlock, "Block of Redstone", "textures/blocks/redstone_block.png");
			regBlock(Block::mQuartzBlock, "Block of Quartz", "textures/blocks/quartz_block_side.png");
			regBlock(Block::mNetherBrick, "Nether Brick", "textures/blocks/nether_brick.png");
			regBlock(Block::mWeb, "Cobweb", "textures/blocks/web.png");
			regBlock(Block::mDeadBush, "Dead Bush", "textures/blocks/deadbush.png");
			regBlock(Block::mBrownMushroom, "Brown Mushroom", "textures/blocks/mushroom_brown.png");
			regBlock(Block::mRedMushroom, "Red Mushroom", "textures/blocks/mushroom_red.png");
			regBlock(Block::mLitPumpkin, "Jack o'Lantern", "textures/blocks/pumpkin_face_on.png");
			regBlock(Block::mTopSnow, "Snow", "textures/blocks/snow.png");
			regBlock(Block::mPackedIce, "Packed Ice", "textures/blocks/ice_packed.png");
			regBlock(Block::mMycelium, "Mycelium", "textures/blocks/mycelium_top.png");
			regBlock(Block::mPodzol, "Podzol", "textures/blocks/dirt_podzol_top.png");
			regBlock(Block::mHayBlock, "Hay Bale", "textures/blocks/hay_block_side.png");
			regBlock(Block::mWoolCarpet, "Carpet", "textures/blocks/wool_colored_white.png");
			regBlock(Block::mStainedClay, "Stained Clay", "textures/blocks/hardened_clay.png");
			regBlock(Block::mRedSandstone, "Red Sandstone", "textures/blocks/red_sandstone_normal.png");
			regBlock(Block::mPrismarine, "Prismarine", "textures/blocks/prismarine_rough.png");
			regBlock(Block::mSeaLantern, "Sea Lantern", "textures/blocks/sea_lantern.png");
			regBlock(Block::mEndStone, "End Stone", "textures/blocks/end_stone.png");
			regBlock(Block::mEndBrick, "End Stone Bricks", "textures/blocks/end_bricks.png");
			regBlock(Block::mPurpurBlock, "Purpur Block", "textures/blocks/purpur_block.png");
			regBlock(Block::mVine, "Vines", "textures/blocks/vine_carried.png");
			regBlock(Block::mWaterlily, "Lily Pad", "textures/blocks/waterlily.png");
			regBlock(Block::mAnvil, "Anvil", "textures/blocks/anvil_base.png");
			regBlock(Block::mTrappedChest, "Trapped Chest", "textures/blocks/chest_front.png");
			regBlock(Block::mOakStairs, "Oak Wood Stairs", "textures/blocks/planks_oak.png");
			regBlock(Block::mSpruceStairs, "Spruce Wood Stairs", "textures/blocks/planks_spruce.png");
			regBlock(Block::mBirchStairs, "Birch Wood Stairs", "textures/blocks/planks_birch.png");
			regBlock(Block::mJungleStairs, "Jungle Wood Stairs", "textures/blocks/planks_jungle.png");
			regBlock(Block::mAcaciaStairs, "Acacia Wood Stairs", "textures/blocks/planks_acacia.png");
			regBlock(Block::mDarkOakStairs, "Dark Oak Wood Stairs", "textures/blocks/planks_big_oak.png");
			regBlock(Block::mStoneStairs, "Cobblestone Stairs", "textures/blocks/cobblestone.png");
			regBlock(Block::mBrickStairs, "Brick Stairs", "textures/blocks/brick.png");
			regBlock(Block::mStoneBrickStairs, "Stone Brick Stairs", "textures/blocks/stonebrick.png");
			regBlock(Block::mSandstoneStairs, "Sandstone Stairs", "textures/blocks/sandstone_normal.png");
			regBlock(Block::mRedSandstoneStairs, "Red Sandstone Stairs", "textures/blocks/red_sandstone_normal.png");
			regBlock(Block::mNetherBrickStairs, "Nether Brick Stairs", "textures/blocks/nether_brick.png");
			regBlock(Block::mQuartzStairs, "Quartz Stairs", "textures/blocks/quartz_block_side.png");
			regBlock(Block::mLitRedStoneTorch, "Redstone Torch", "textures/blocks/redstone_torch_on.png");
			regBlock(Block::mBeacon, "Beacon", "");
			regBlock(Block::mStoneSlab2, "Red Sandstone Slab", "");
			regBlock(Block::mPurpurStairs, "Purpur Stairs", "");
			regBlock(Block::mChorusPlantBlock, "Chorus Plant", "textures/blocks/chorus_plant.png");
			regBlock(Block::mChorusFlowerBlock, "Chorus Flower", "textures/blocks/chorus_flower.png");
			regBlock(Block::mEndRod, "End Rod", "textures/blocks/end_rod.png");
			regBlock(Block::mEndPortalFrame, "End Portal Frame", "");
			regBlock(Block::mNote, "Note Block", "");
			regBlock(Block::mLever, "Lever", "");
			regBlock(Block::mUnlitRedStoneLamp, "Redstone Lamp", "");
			regBlock(Block::mWoodPressurePlate, "Wooden Pressure Plate", "");
			regBlock(Block::mStonePressurePlate, "Stone Pressure Plate", "");
			regBlock(Block::mLightWeightedPressurePlate, "Weighted Pressure Plate (Light)", "");
			regBlock(Block::mHeavyWeightedPressurePlate, "Weighted Pressure Plate (Heavy)", "");
			regBlock(Block::mWoodButton, "Wooden Button", "");
			regBlock(Block::mStoneButton, "Stone Button", "");
			regBlock(Block::mDaylightDetector, "Daylight Sensor", "");
			regBlock(Block::mTripwireHook, "Tripwire Hook", "");
			regBlock(Block::mDispenser, "Dispenser", "");
			regBlock(Block::mDropper, "Dropper", "");
			regBlock(Block::mPiston, "Piston", "");
			regBlock(Block::mStickyPiston, "Sticky Piston", "");
			regBlock(Block::mObserver, "Observer", "");
			regBlock(Block::mDragonEgg, "Dragon Egg", "textures/blocks/dragon_egg.png");
			regBlock(Block::mMobSpawner, "Monster Spawner", "");
			regBlock(Block::mEnchantingTable, "Enchantment Table", "");
			regBlock(Block::mSlimeBlock, "Slime Block", "");
			regBlock(Block::mEnderChest, "Ender Chest", "");
			regBlock(Block::mMonsterStoneEgg, "Monster Egg", "");
			regBlock(Block::mDoublePlant, "Tall Flower", "");
			regBlock(Block::mBrownMushroomBlock, "Brown Mushroom Block", "");
			regBlock(Block::mRedMushroomBlock, "Red Mushroom Block", "");

			// Materials & misc items
			regItem(Item::mArrow, "Arrow", "textures/items/arrow.png");
			regItem(Item::mBed, "Bed", "textures/items/bed.png");
			regItem(Item::mStick, "Stick", "textures/items/stick.png");
			regItem(Item::mBowl, "Bowl", "textures/items/bowl.png");
			regItem(Item::mBow, "Bow", "textures/items/bow_standby.png");
			regItem(Item::mFlintAndSteel, "Flint and Steel", "textures/items/flint_and_steel.png");
			regItem(Item::mDoor_wood, "Oak Door", "textures/items/door_wood.png");
			regItem(Item::mDoor_spruce, "Spruce Door", "textures/items/door_spruce.png");
			regItem(Item::mDoor_birch, "Birch Door", "textures/items/door_birch.png");
			regItem(Item::mDoor_jungle, "Jungle Door", "textures/items/door_jungle.png");
			regItem(Item::mDoor_acacia, "Acacia Door", "textures/items/door_acacia.png");
			regItem(Item::mDoor_darkoak, "Dark Oak Door", "textures/items/door_dark_oak.png");
			regItem(Item::mDoor_iron, "Iron Door", "textures/items/door_iron.png");
			regItem(Item::mSign, "Sign", "textures/items/sign.png");
			regItem(Item::mPainting, "Painting", "textures/items/painting.png");
			regItem(Item::mBucket, "Bucket", "textures/items/bucket_empty.png");
			regItem(Item::mMinecart, "Minecart", "textures/items/minecart_normal.png");
			regItem(Item::mBoat, "Boat", "textures/items/boat.png");
			regItem(Item::mClock, "Clock", "textures/items/clock_item.png");
			regItem(Item::mCompass, "Compass", "textures/items/compass_item.png");
			regItem(Item::mSnowBall, "Snowball", "textures/items/snowball.png");
			regItem(Item::mEgg, "Egg", "textures/items/egg.png");
			regItem(Item::mCake, "Cake", "textures/items/cake.png");
			regItem(Item::mReeds, "Sugar Canes", "textures/items/reeds.png");
			regItem(Item::mSlimeBall, "Slimeball", "textures/items/slimeball.png");
			regItem(Item::mMobPlacer, "Spawn Egg", "textures/items/spawn_egg.png");
			regItem(Item::mHoe_wood, "Wooden Hoe", "textures/items/wood_hoe.png");
			regItem(Item::mHoe_stone, "Stone Hoe", "textures/items/stone_hoe.png");
			regItem(Item::mHoe_iron, "Iron Hoe", "textures/items/iron_hoe.png");
			regItem(Item::mHoe_diamond, "Diamond Hoe", "textures/items/diamond_hoe.png");
			regItem(Item::mHoe_gold, "Golden Hoe", "textures/items/gold_hoe.png");
			regItem(Item::mFishingRod, "Fishing Rod", "textures/items/fishing_rod_uncast.png");
			regBlock(Block::mFenceGateOak, "Oak Fence Gate", "textures/blocks/planks_oak.png");
			regItem(Item::mCoal, "Coal", "textures/items/coal.png");
			regItem(Item::mIronIngot, "Iron Ingot", "textures/items/iron_ingot.png");
			regItem(Item::mGoldIngot, "Gold Ingot", "textures/items/gold_ingot.png");
			regItem(Item::mDiamond, "Diamond", "textures/items/diamond.png");
			regItem(Item::mWheat, "Wheat", "textures/items/wheat.png");
			regItem(Item::mClay, "Clay", "textures/items/clay_ball.png");
			regItem(Item::mBrick, "Brick", "textures/items/brick.png");
			regItem(Item::mFlint, "Flint", "textures/items/flint.png");
			regItem(Item::mLeather, "Leather", "textures/items/leather.png");
			regItem(Item::mString, "String", "textures/items/string.png");
			regItem(Item::mFeather, "Feather", "textures/items/feather.png");
			regItem(Item::mSulphur, "Gunpowder", "textures/items/gunpowder.png");
			regItem(Item::mRedStone, "Redstone", "textures/items/redstone_dust.png");
			regItem(Item::mYellowDust, "Glowstone Dust", "textures/items/glowstone_dust.png");
			regItem(Item::mDye_powder, "Dye", "textures/items/dye_powder_white.png");
			regItem(Item::mBone, "Bone", "textures/items/bone.png");
			regItem(Item::mSugar, "Sugar", "textures/items/sugar.png");
			regItem(Item::mPaper, "Paper", "textures/items/paper.png");
			regItem(Item::mBook, "Book", "textures/items/book_normal.png");
			regItem(Item::mEmerald, "Emerald", "textures/items/emerald.png");
			regItem(Item::mNetherbrick, "Nether Brick", "textures/items/netherbrick.png");
			regItem(Item::mNetherQuartz, "Nether Quartz", "textures/items/quartz.png");
			regItem(Item::mSeeds_wheat, "Wheat Seeds", "textures/items/seeds_wheat.png");
			regItem(Item::mShears, "Shears", "textures/items/shears.png");
			regItem(Item::mEnderpearl, "Ender Pearl", "textures/items/ender_pearl.png");
			regItem(Item::mGold_nugget, "Gold Nugget", "textures/items/gold_nugget.png");
			regItem(Item::mPotion, "Potion", "textures/items/potion_bottle_drinkable.png");
			regItem(Item::mExperiencePotionItem, "Bottle o' Enchanting", "textures/items/experience_bottle.png");
			regItem(Item::mSplash_potion, "Splash Potion", "textures/items/potion_bottle_splash.png");
			regItem(Item::mLingering_potion, "Lingering Potion", "textures/items/potion_bottle_lingering.png");

			// Food items
			regItem(Item::mApple, "Apple", "textures/items/apple.png");
			regItem(Item::mApple_gold, "Golden Apple", "textures/items/apple_golden.png");
			regItem(Item::mApple_enchanted, "Enchanted Golden Apple", "textures/items/apple_golden.png");
			regItem(Item::mMushroomStew, "Mushroom Stew", "textures/items/mushroom_stew.png");
			regItem(Item::mBread, "Bread", "textures/items/bread.png");
			regItem(Item::mPorkChop_raw, "Raw Porkchop", "textures/items/porkchop_raw.png");
			regItem(Item::mPorkChop_cooked, "Cooked Porkchop", "textures/items/porkchop_cooked.png");
			regItem(Item::mFish_raw_cod, "Raw Fish", "textures/items/fish_raw.png");
			regItem(Item::mFish_cooked_cod, "Cooked Fish", "textures/items/fish_cooked.png");
			regItem(Item::mFish_raw_salmon, "Raw Salmon", "textures/items/fish_salmon_raw.png");
			regItem(Item::mFish_cooked_salmon, "Cooked Salmon", "textures/items/fish_salmon_cooked.png");
			regItem(Item::mFish_raw_clownfish, "Clownfish", "textures/items/fish_clownfish_raw.png");
			regItem(Item::mFish_raw_pufferfish, "Pufferfish", "textures/items/fish_pufferfish_raw.png");
			regItem(Item::mChorusFruit, "Chorus Fruit", "textures/items/chorus_fruit.png");
			regItem(Item::mChorusFruitPopped, "Popped Chorus Fruit", "textures/items/chorus_fruit_popped.png");
			regItem(Item::mCookie, "Cookie", "textures/items/cookie.png");
			regItem(Item::mMelon, "Melon", "textures/items/melon.png");
			regItem(Item::mBeef_raw, "Raw Beef", "textures/items/beef_raw.png");
			regItem(Item::mBeef_cooked, "Steak", "textures/items/beef_cooked.png");
			regItem(Item::mChicken_raw, "Raw Chicken", "textures/items/chicken_raw.png");
			regItem(Item::mChicken_cooked, "Cooked Chicken", "textures/items/chicken_cooked.png");
			regItem(Item::mRotten_flesh, "Rotten Flesh", "textures/items/rotten_flesh.png");
			regItem(Item::mSpider_eye, "Spider Eye", "textures/items/spider_eye.png");
			regItem(Item::mCarrot, "Carrot", "textures/items/carrot.png");
			regItem(Item::mPotato, "Potato", "textures/items/potato.png");
			regItem(Item::mPotatoBaked, "Baked Potato", "textures/items/potato_baked.png");
			regItem(Item::mPoisonous_potato, "Poisonous Potato", "textures/items/potato_poisonous.png");
			regItem(Item::mGoldenCarrot, "Golden Carrot", "textures/items/carrot_golden.png");
			regItem(Item::mPumpkinPie, "Pumpkin Pie", "textures/items/pumpkin_pie.png");
			regItem(Item::mRabbitRaw, "Raw Rabbit", "textures/items/rabbit_raw.png");
			regItem(Item::mRabbitCooked, "Cooked Rabbit", "textures/items/rabbit_cooked.png");
			regItem(Item::mRabbitStew, "Rabbit Stew", "textures/items/rabbit_stew.png");
			regItem(Item::mMutton_raw, "Raw Mutton", "textures/items/mutton_raw.png");
			regItem(Item::mMutton_cooked, "Cooked Mutton", "textures/items/mutton_cooked.png");
			regItem(Item::mBeetroot, "Beetroot", "textures/items/beetroot.png");
			regItem(Item::mBeetrootSoup, "Beetroot Soup", "textures/items/beetroot_soup.png");

			// Tools & Weapons
			regItem(Item::mPickAxe_wood, "Wooden Pickaxe", "textures/items/wood_pickaxe.png");
			regItem(Item::mHatchet_wood, "Wooden Axe", "textures/items/wood_axe.png");
			regItem(Item::mShovel_wood, "Wooden Shovel", "textures/items/wood_shovel.png");
			regItem(Item::mSword_wood, "Wooden Sword", "textures/items/wood_sword.png");

			regItem(Item::mPickAxe_stone, "Stone Pickaxe", "textures/items/stone_pickaxe.png");
			regItem(Item::mHatchet_stone, "Stone Axe", "textures/items/stone_axe.png");
			regItem(Item::mShovel_stone, "Stone Shovel", "textures/items/stone_shovel.png");
			regItem(Item::mSword_stone, "Stone Sword", "textures/items/stone_sword.png");

			regItem(Item::mPickAxe_iron, "Iron Pickaxe", "textures/items/iron_pickaxe.png");
			regItem(Item::mHatchet_iron, "Iron Axe", "textures/items/iron_axe.png");
			regItem(Item::mShovel_iron, "Iron Shovel", "textures/items/iron_shovel.png");
			regItem(Item::mSword_iron, "Iron Sword", "textures/items/iron_sword.png");

			regItem(Item::mPickAxe_diamond, "Diamond Pickaxe", "textures/items/diamond_pickaxe.png");
			regItem(Item::mHatchet_diamond, "Diamond Axe", "textures/items/diamond_axe.png");
			regItem(Item::mShovel_diamond, "Diamond Shovel", "textures/items/diamond_shovel.png");
			regItem(Item::mSword_diamond, "Diamond Sword", "textures/items/diamond_sword.png");

			regItem(Item::mPickAxe_gold, "Golden Pickaxe", "textures/items/gold_pickaxe.png");
			regItem(Item::mHatchet_gold, "Golden Axe", "textures/items/gold_axe.png");
			regItem(Item::mShovel_gold, "Golden Shovel", "textures/items/gold_shovel.png");
			regItem(Item::mSword_gold, "Golden Sword", "textures/items/gold_sword.png");

			// Armor
			regItem(Item::mHelmet_cloth, "Leather Cap", "textures/items/leather_helmet.tga");
			regItem(Item::mChestplate_cloth, "Leather Tunic", "textures/items/leather_chestplate.png");
			regItem(Item::mLeggings_cloth, "Leather Pants", "textures/items/leather_leggings.tga");
			regItem(Item::mBoots_cloth, "Leather Boots", "textures/items/leather_boots.tga");

			regItem(Item::mHelmet_chain, "Chain Helmet", "textures/items/chainmail_helmet.png");
			regItem(Item::mChestplate_chain, "Chain Chestplate", "textures/items/chainmail_chestplate.png");
			regItem(Item::mLeggings_chain, "Chain Leggings", "textures/items/chainmail_leggings.png");
			regItem(Item::mBoots_chain, "Chain Boots", "textures/items/chainmail_boots.png");

			regItem(Item::mHelmet_iron, "Iron Helmet", "textures/items/iron_helmet.png");
			regItem(Item::mChestplate_iron, "Iron Chestplate", "textures/items/iron_chestplate.png");
			regItem(Item::mLeggings_iron, "Iron Leggings", "textures/items/iron_leggings.png");
			regItem(Item::mBoots_iron, "Iron Boots", "textures/items/iron_boots.png");

			regItem(Item::mHelmet_diamond, "Diamond Helmet", "textures/items/diamond_helmet.png");
			regItem(Item::mChestplate_diamond, "Diamond Chestplate", "textures/items/diamond_chestplate.png");
			regItem(Item::mLeggings_diamond, "Diamond Leggings", "textures/items/diamond_leggings.png");
			regItem(Item::mBoots_diamond, "Diamond Boots", "textures/items/diamond_boots.png");

			regItem(Item::mHelmet_gold, "Golden Helmet", "textures/items/gold_helmet.png");
			regItem(Item::mChestplate_gold, "Golden Chestplate", "textures/items/gold_chestplate.png");
			regItem(Item::mLeggings_gold, "Golden Leggings", "textures/items/gold_leggings.png");
			regItem(Item::mBoots_gold, "Golden Boots", "textures/items/gold_boots.png");

			// Extra 1.0.2.1 Items & Gear
			regItem(Item::mElytra, "Elytra", "textures/items/elytra.png");
			regItem(Item::mShulkerShell, "Shulker Shell", "textures/items/shulker_shell.png");
			regItem(Item::mEnderEye, "Eye of Ender", "textures/items/ender_eye.png");
			regItem(Item::mEndCrystal, "End Crystal", "textures/items/end_crystal.png");
			regItem(Item::mPrismarineShard, "Prismarine Shard", "textures/items/prismarine_shard.png");
			regItem(Item::mPrismarineCrystals, "Prismarine Crystals", "textures/items/prismarine_crystals.png");
			regItem(Item::mNetherStar, "Nether Star", "textures/items/nether_star.png");
			regItem(Item::mEnchanted_book, "Enchanted Book", "textures/items/book_enchanted.png");
			regItem(Item::mLead, "Lead", "textures/items/lead.png");
			regItem(Item::mNameTag, "Name Tag", "textures/items/name_tag.png");
			regItem(Item::mMagma_cream, "Magma Cream", "textures/items/magma_cream.png");
			regItem(Item::mBlazeRod, "Blaze Rod", "textures/items/blaze_rod.png");
			regItem(Item::mSpeckled_melon, "Glistering Melon", "textures/items/melon_speckled.png");
			regItem(Item::mRabbitFoot, "Rabbit's Foot", "textures/items/rabbit_foot.png");
			regItem(Item::mRabbitHide, "Rabbit Hide", "textures/items/rabbit_hide.png");
			regItem(Item::mGhast_tear, "Ghast Tear", "textures/items/ghast_tear.png");
			regItem(Item::mBlazePowder, "Blaze Powder", "textures/items/blaze_powder.png");
			regItem(Item::mNether_wart, "Nether Wart", "textures/items/nether_wart.png");
			regItem(Item::mFermented_spider_eye, "Fermented Spider Eye", "textures/items/spider_eye_fermented.png");
			regItem(Item::mDragon_breath, "Dragon's Breath", "textures/items/dragons_breath.png");
			regItem(Item::mSkull, "Skeleton Skull", "textures/items/skull_skeleton.png");
			regItem(Item::mCarrotOnAStick, "Carrot on a Stick", "textures/items/carrot_on_a_stick.png");
			regItem(Item::mChestMinecart, "Minecart with Chest", "textures/items/minecart_chest.png");
			regItem(Item::mHopperMinecart, "Minecart with Hopper", "textures/items/minecart_hopper.png");
			regItem(Item::mTNTMinecart, "Minecart with TNT", "textures/items/minecart_tnt.png");
			regItem(Item::mSaddle, "Saddle", "textures/items/saddle.png");
			regItem(Item::mLeatherHorseArmor, "Leather Horse Armor", "textures/items/leather_horse_armor.tga");
			regItem(Item::mIronHorseArmor, "Iron Horse Armor", "textures/items/iron_horse_armor.png");
			regItem(Item::mGoldHorseArmor, "Gold Horse Armor", "textures/items/gold_horse_armor.png");
			regItem(Item::mDiamondHorseArmor, "Diamond Horse Armor", "textures/items/diamond_horse_armor.png");
			regItem(Item::mFlowerPot, "Flower Pot", "textures/items/flower_pot.png");
			regItem(Item::mFireCharge, "Fire Charge", "textures/items/fireball.png");
			regItem(Item::mEmptyMap, "Empty Map", "textures/items/map_empty.png");
			regItem(Item::mItemFrame, "Item Frame", "textures/items/item_frame.png");
			regItem(Item::mBrewing_stand, "Brewing Stand", "textures/items/brewing_stand.png");
			regItem(Item::mCauldron, "Cauldron", "textures/items/cauldron.png");
			regItem(Item::mRepeater, "Redstone Repeater", "textures/items/repeater.png");
			regItem(Item::mComparator, "Redstone Comparator", "textures/items/comparator.png");
			regItem(Item::mHopper, "Hopper", "textures/items/hopper.png");
			regItem(Item::mGlass_bottle, "Glass Bottle", "textures/items/potion_bottle_empty.png");
			regItem(Item::mSeeds_pumpkin, "Pumpkin Seeds", "textures/items/seeds_pumpkin.png");
			regItem(Item::mSeeds_melon, "Melon Seeds", "textures/items/seeds_melon.png");
			regItem(Item::mSeeds_beetroot, "Beetroot Seeds", "textures/items/seeds_beetroot.png");
		}
		return map;
	}
}

static std::string getPotionEffectLabel(const Potion* pot) {
	if (!pot) return "Water";
	const std::string& n = pot->getDescriptionId();
	if (n == "water") return "Water Bottle";
	if (n == "mundane" || n == "mundane.extended") return "Mundane";
	if (n == "thick") return "Thick";
	if (n == "awkward") return "Awkward";
	if (n == "nightVision") return "Night Vision";
	if (n == "invisibility") return "Invisibility";
	if (n == "jump") return "Leaping";
	if (n == "fireResistance") return "Fire Resistance";
	if (n == "moveSpeed") return "Swiftness";
	if (n == "moveSlowdown") return "Slowness";
	if (n == "waterBreathing") return "Water Breathing";
	if (n == "heal") return "Healing";
	if (n == "harm") return "Harming";
	if (n == "poison") return "Poison";
	if (n == "regeneration") return "Regeneration";
	if (n == "damageBoost") return "Strength";
	if (n == "weakness") return "Weakness";
	if (n == "wither") return "Decay";
	return n;
}

static std::string prettifyRawName(const std::string& raw) {
	std::string out;
	bool capNext = true;
	for (char c : raw) {
		if (c == '_') {
			out.push_back(' ');
			capNext = true;
		} else {
			if (capNext && c >= 'a' && c <= 'z') {
				out.push_back(static_cast<char>(c - 'a' + 'A'));
			} else {
				out.push_back(c);
			}
			capNext = false;
		}
	}
	return out;
}

std::string getItemDisplayName(const ItemInstance& item) {
	if (item.isNull()) return "";
	int id = item.getId();
	short aux = item.getAuxValue();
	if (Item::mCoal && id == Item::mCoal->getId() && aux == 1) {
		return "Charcoal";
	}
	if (Item::mDye_powder && id == Item::mDye_powder->getId()) {
		static const char* dyeNames[16] = {
			"Ink Sac", "Rose Red", "Cactus Green", "Cocoa Beans",
			"Lapis Lazuli", "Purple Dye", "Cyan Dye", "Light Gray Dye",
			"Gray Dye", "Pink Dye", "Lime Dye", "Dandelion Yellow",
			"Light Blue Dye", "Magenta Dye", "Orange Dye", "Bone Meal"
		};
		if (aux >= 0 && aux < 16) return dyeNames[aux];
	}
	if (Item::mBucket && id == Item::mBucket->getId()) {
		if (aux == 1) return "Milk Bucket";
		if (Block::mFlowingWater && aux == Block::mFlowingWater->mID) return "Water Bucket";
		if (Block::mFlowingLava && aux == Block::mFlowingLava->mID) return "Lava Bucket";
		return "Bucket";
	}
	if (Item::mMobPlacer && id == Item::mMobPlacer->getId()) {
		switch (aux) {
			case 10: return "Spawn Chicken";
			case 11: return "Spawn Cow";
			case 12: return "Spawn Pig";
			case 13: return "Spawn Sheep";
			case 14: return "Spawn Wolf";
			case 15: return "Spawn Villager";
			case 16: return "Spawn Mooshroom";
			case 17: return "Spawn Squid";
			case 18: return "Spawn Rabbit";
			case 19: return "Spawn Bat";
			case 22: return "Spawn Ocelot";
			case 23: return "Spawn Horse";
			case 24: return "Spawn Donkey";
			case 25: return "Spawn Mule";
			case 26: return "Spawn Skeleton Horse";
			case 27: return "Spawn Zombie Horse";
			case 28: return "Spawn Polar Bear";
			case 32: return "Spawn Zombie";
			case 33: return "Spawn Creeper";
			case 34: return "Spawn Skeleton";
			case 35: return "Spawn Spider";
			case 36: return "Spawn Zombie Pigman";
			case 37: return "Spawn Slime";
			case 38: return "Spawn Enderman";
			case 39: return "Spawn Silverfish";
			case 40: return "Spawn Cave Spider";
			case 41: return "Spawn Ghast";
			case 42: return "Spawn Magma Cube";
			case 43: return "Spawn Blaze";
			case 44: return "Spawn Zombie Villager";
			case 45: return "Spawn Witch";
			case 46: return "Spawn Stray";
			case 47: return "Spawn Husk";
			case 48: return "Spawn Wither Skeleton";
			case 49: return "Spawn Guardian";
			case 50: return "Spawn Elder Guardian";
			case 51: return "Spawn NPC";
			case 54: return "Spawn Shulker";
			case 55: return "Spawn Endermite";
			default: return "Spawn Egg";
		}
	}
	if ((Item::mPotion && id == Item::mPotion->getId()) ||
	    (Item::mSplash_potion && id == Item::mSplash_potion->getId()) ||
	    (Item::mLingering_potion && id == Item::mLingering_potion->getId())) {
		auto pot = Potion::getPotion(aux);
		if (pot) {
			std::string prefix = (Item::mSplash_potion && id == Item::mSplash_potion->getId()) ? "Splash "
			                   : (Item::mLingering_potion && id == Item::mLingering_potion->getId()) ? "Lingering " : "";
			if (pot->getMobEffectId() == 0) {
				if (pot->getPotionId() == 0) return prefix + "Water Bottle";
				return prefix + getPotionEffectLabel(pot.get()) + " Potion";
			}
			std::string ampSuffix = (pot->getMobEffect().getAmplifier() > 0) ? " II" : "";
			return prefix + "Potion of " + getPotionEffectLabel(pot.get()) + ampSuffix;
		}
	}
	if (Item::mArrow && id == Item::mArrow->getId() && aux >= 6) {
		if (auto pot = Potion::getPotion(aux - 1)) {
			if (pot->getMobEffectId() != 0) {
				std::string ampSuffix = (pot->getMobEffect().getAmplifier() > 0) ? " II" : "";
				return "Arrow of " + getPotionEffectLabel(pot.get()) + ampSuffix;
			}
		}
	}
	if (Item::mSkull && id == Item::mSkull->getId()) {
		static const char* skullNames[6] = {
			"Skeleton Skull", "Wither Skeleton Skull", "Zombie Head", "Head", "Creeper Head", "Dragon Head"
		};
		if (aux >= 0 && aux < 6) return skullNames[aux];
	}
	if (Item::mBoat && id == Item::mBoat->getId()) {
		static const char* boatNames[6] = {
			"Oak Boat", "Spruce Boat", "Birch Boat", "Jungle Boat", "Acacia Boat", "Dark Oak Boat"
		};
		if (aux >= 0 && aux < 6) return boatNames[aux];
	}
	if (Block::mStone && id == Block::mStone->getId()) {
		static const char* stoneNames[7] = {
			"Stone", "Granite", "Polished Granite", "Diorite", "Polished Diorite", "Andesite", "Polished Andesite"
		};
		if (aux >= 0 && aux < 7) return stoneNames[aux];
	}
	if (Block::mPrismarine && id == Block::mPrismarine->getId()) {
		static const char* prismNames[3] = { "Prismarine", "Prismarine Bricks", "Dark Prismarine" };
		if (aux >= 0 && aux < 3) return prismNames[aux];
	}
	if (Block::mStainedClay && id == Block::mStainedClay->getId()) {
		static const char* clayColors[16] = {
			"White Terracotta", "Orange Terracotta", "Magenta Terracotta", "Light Blue Terracotta",
			"Yellow Terracotta", "Lime Terracotta", "Pink Terracotta", "Gray Terracotta",
			"Light Gray Terracotta", "Cyan Terracotta", "Purple Terracotta", "Blue Terracotta",
			"Brown Terracotta", "Green Terracotta", "Red Terracotta", "Black Terracotta"
		};
		if (aux >= 0 && aux < 16) return clayColors[aux];
	}
	if (Block::mWoolCarpet && id == Block::mWoolCarpet->getId()) {
		static const char* carpetColors[16] = {
			"White Carpet", "Orange Carpet", "Magenta Carpet", "Light Blue Carpet",
			"Yellow Carpet", "Lime Carpet", "Pink Carpet", "Gray Carpet",
			"Light Gray Carpet", "Cyan Carpet", "Purple Carpet", "Blue Carpet",
			"Brown Carpet", "Green Carpet", "Red Carpet", "Black Carpet"
		};
		if (aux >= 0 && aux < 16) return carpetColors[aux];
	}
	if (Block::mWool && id == Block::mWool->getId()) {
		static const char* woolColors[16] = {
			"White Wool", "Orange Wool", "Magenta Wool", "Light Blue Wool",
			"Yellow Wool", "Lime Wool", "Pink Wool", "Gray Wool",
			"Light Gray Wool", "Cyan Wool", "Purple Wool", "Blue Wool",
			"Brown Wool", "Green Wool", "Red Wool", "Black Wool"
		};
		if (aux >= 0 && aux < 16) return woolColors[aux];
	}
	if (Block::mWoodPlanks && id == Block::mWoodPlanks->getId()) {
		static const char* plankNames[6] = {
			"Oak Planks", "Spruce Planks", "Birch Planks", "Jungle Planks", "Acacia Planks", "Dark Oak Planks"
		};
		if (aux >= 0 && aux < 6) return plankNames[aux];
	}
	const auto& map = getItemVisualMap();
	auto it = map.find(id);
	if (it != map.end()) {
		return it->second.name;
	}
	if (const Item* rawIt = item.getItem()) {
		if (!rawIt->getRawNameId().empty()) {
			return prettifyRawName(rawIt->getRawNameId());
		}
	}
	return "Item #" + std::to_string(id);
}

std::string getItemDescription(const ItemInstance& item) {
	if (item.isNull()) return "";
	int id = item.getId();
	if (Block::mWoodPlanks && id == Block::mWoodPlanks->getId()) return "Basic building material.";
	if (Item::mStick && id == Item::mStick->getId()) return "Used to craft tools and torches.";
	if (Block::mWorkBench && id == Block::mWorkBench->getId()) return "Unlocks 3x3 crafting recipes.";
	if (Block::mTorch && id == Block::mTorch->getId()) return "Lights up dark caves.";
	if (Block::mChest && id == Block::mChest->getId()) return "Stores items safely.";
	if (Block::mFurnace && id == Block::mFurnace->getId()) return "Smelts ores and cooks food.";
	if (Block::mStonecutterBench && id == Block::mStonecutterBench->getId()) return "Crafts stone blocks.";
	if (Block::mStoneBrick && id == Block::mStoneBrick->getId()) return "Decorative stone blocks for building.";
	if (Block::mSandStone && id == Block::mSandStone->getId()) return "Compressed sand blocks.";
	if (Block::mCobblestoneWall && id == Block::mCobblestoneWall->getId()) return "Keeps mobs out of your yard.";
	if (Block::mStoneSlab && id == Block::mStoneSlab->getId()) return "Half-height stone building block.";
	if (Block::mWoodenSlab && id == Block::mWoodenSlab->getId()) return "Half-height wooden building block.";
	if (Block::mGlassPane && id == Block::mGlassPane->getId()) return "Thin transparent window.";
	if (getFoodInfo(item).isFood) return "Restores hunger.";
	int armorSlot = getArmorSlotForItem(item);
	if (armorSlot == 0) return "Protects your head.";
	if (armorSlot == 1) return "Protects your chest.";
	if (armorSlot == 2) return "Protects your legs.";
	if (armorSlot == 3) return "Protects your feet.";
	return "Craftable item.";
}

std::string getItemTexturePath(const ItemInstance& item) {
	if (item.isNull()) return "";
	int id = item.getId();
	short aux = item.getAuxValue();
	if (Item::mCoal && id == Item::mCoal->getId() && aux == 1) {
		return "textures/items/charcoal.png";
	}
	if (Item::mDye_powder && id == Item::mDye_powder->getId()) {
		static const char* dyeTex[16] = {
			"textures/items/dye_powder_black.png", "textures/items/dye_powder_red.png",
			"textures/items/dye_powder_green.png", "textures/items/dye_powder_brown.png",
			"textures/items/dye_powder_blue.png", "textures/items/dye_powder_purple.png",
			"textures/items/dye_powder_cyan.png", "textures/items/dye_powder_silver.png",
			"textures/items/dye_powder_gray.png", "textures/items/dye_powder_pink.png",
			"textures/items/dye_powder_lime.png", "textures/items/dye_powder_yellow.png",
			"textures/items/dye_powder_light_blue.png", "textures/items/dye_powder_magenta.png",
			"textures/items/dye_powder_orange.png", "textures/items/dye_powder_white.png"
		};
		if (aux >= 0 && aux < 16) return dyeTex[aux];
	}
	if (Item::mBucket && id == Item::mBucket->getId()) {
		if (aux == 1) return "textures/items/bucket_milk.png";
		if (Block::mFlowingWater && aux == Block::mFlowingWater->mID) return "textures/items/bucket_water.png";
		if (Block::mFlowingLava && aux == Block::mFlowingLava->mID) return "textures/items/bucket_lava.png";
		return "textures/items/bucket_empty.png";
	}
	if (Item::mMobPlacer && id == Item::mMobPlacer->getId()) {
		switch (aux) {
			case 10: return "textures/items/egg_chicken.png";
			case 11: return "textures/items/egg_cow.png";
			case 12: return "textures/items/egg_pig.png";
			case 13: return "textures/items/egg_sheep.png";
			case 14: return "textures/items/egg_wolf.png";
			case 15: return "textures/items/egg_villager.png";
			case 16: return "textures/items/egg_mushroomcow.png";
			case 17: return "textures/items/egg_squid.png";
			case 18: return "textures/items/egg_rabbit.png";
			case 19: return "textures/items/egg_bat.png";
			case 22: return "textures/items/egg_ocelot.png";
			case 23: return "textures/items/egg_horse.png";
			case 24: return "textures/items/egg_donkey.png";
			case 25: return "textures/items/egg_mule.png";
			case 26: return "textures/items/egg_skeletonhorse.png";
			case 27: return "textures/items/egg_zombiehorse.png";
			case 28: return "textures/items/egg_polarbear.png";
			case 32: return "textures/items/egg_zombie.png";
			case 33: return "textures/items/egg_creeper.png";
			case 34: return "textures/items/egg_skeleton.png";
			case 35: return "textures/items/egg_spider.png";
			case 36: return "textures/items/egg_pigzombie.png";
			case 37: return "textures/items/egg_slime.png";
			case 38: return "textures/items/egg_enderman.png";
			case 39: return "textures/items/egg_silverfish.png";
			case 40: return "textures/items/egg_cave_spider.png";
			case 41: return "textures/items/egg_ghast.png";
			case 42: return "textures/items/egg_lava_slime.png";
			case 43: return "textures/items/egg_blaze.png";
			case 44: return "textures/items/egg_zombie.png";
			case 45: return "textures/items/egg_witch.png";
			case 46: return "textures/items/egg_stray.png";
			case 47: return "textures/items/egg_husk.png";
			case 48: return "textures/items/egg_wither.png";
			case 49: return "textures/items/egg_guardian.png";
			case 50: return "textures/items/egg_elderguardian.png";
			case 51: return "textures/items/egg_npc.png";
			case 54: return "textures/items/egg_shulker.png";
			case 55: return "textures/items/egg_endermite.png";
			default: return "textures/items/egg_null.png";
		}
	}
	if ((Item::mPotion && id == Item::mPotion->getId()) ||
	    (Item::mSplash_potion && id == Item::mSplash_potion->getId()) ||
	    (Item::mLingering_potion && id == Item::mLingering_potion->getId())) {
		const bool isSplash = (Item::mSplash_potion && id == Item::mSplash_potion->getId());
		const bool isLinger = (Item::mLingering_potion && id == Item::mLingering_potion->getId());
		const char* prefix = isSplash ? "textures/items/potion_bottle_splash"
		                   : (isLinger ? "textures/items/potion_bottle_lingering" : "textures/items/potion_bottle");
		auto pot = Potion::getPotion(aux);
		if (!pot || pot->getMobEffectId() == 0) {
			return isSplash ? "textures/items/potion_bottle_splash.png"
			     : (isLinger ? "textures/items/potion_bottle_lingering.png" : "textures/items/potion_bottle_drinkable.png");
		}
		const std::string& pName = pot->getDescriptionId();
		if (pName == "jump" || pName == "nightVision" || pName == "invisibility" ||
		    pName == "fireResistance" || pName == "moveSpeed" || pName == "moveSlowdown" ||
		    pName == "waterBreathing" || pName == "heal" || pName == "harm" ||
		    pName == "poison" || pName == "regeneration" || pName == "damageBoost" ||
		    pName == "weakness" || pName == "wither") {
			return std::string(prefix) + "_" + pName + ".png";
		}
		return isSplash ? "textures/items/potion_bottle_splash.png"
		     : (isLinger ? "textures/items/potion_bottle_lingering.png" : "textures/items/potion_bottle_drinkable.png");
	}
	if (Item::mArrow && id == Item::mArrow->getId() && aux >= 6) {
		if (auto pot = Potion::getPotion(aux - 1)) {
			const std::string& pName = pot->getDescriptionId();
			if (pName == "nightVision") return "textures/items/tipped_arrow_nightvision.png";
			if (pName == "invisibility") return "textures/items/tipped_arrow_invisibility.png";
			if (pName == "jump") return "textures/items/tipped_arrow_leaping.png";
			if (pName == "fireResistance") return "textures/items/tipped_arrow_fireres.png";
			if (pName == "moveSpeed") return "textures/items/tipped_arrow_swift.png";
			if (pName == "moveSlowdown") return "textures/items/tipped_arrow_slow.png";
			if (pName == "waterBreathing") return "textures/items/tipped_arrow_waterbreathing.png";
			if (pName == "heal") return "textures/items/tipped_arrow_healing.png";
			if (pName == "harm") return "textures/items/tipped_arrow_harm.png";
			if (pName == "poison") return "textures/items/tipped_arrow_poison.png";
			if (pName == "regeneration") return "textures/items/tipped_arrow_regen.png";
			if (pName == "damageBoost") return "textures/items/tipped_arrow_strength.png";
			if (pName == "weakness") return "textures/items/tipped_arrow_weakness.png";
		}
		return "textures/items/tipped_arrow.png";
	}
	if (Item::mSkull && id == Item::mSkull->getId()) {
		static const char* skullTex[6] = {
			"textures/items/skull_skeleton.png", "textures/items/skull_wither.png",
			"textures/items/skull_zombie.png", "textures/items/skull_steve.png",
			"textures/items/skull_creeper.png", "textures/items/skull_dragon.png"
		};
		if (aux >= 0 && aux < 6) return skullTex[aux];
	}
	if (Item::mBoat && id == Item::mBoat->getId()) {
		static const char* boatTex[6] = {
			"textures/items/boat_oak.png", "textures/items/boat_spruce.png",
			"textures/items/boat_birch.png", "textures/items/boat_jungle.png",
			"textures/items/boat_acacia.png", "textures/items/boat_darkoak.png"
		};
		if (aux >= 0 && aux < 6) return boatTex[aux];
	}
	if ((Block::mWool && id == Block::mWool->getId()) || (Block::mWoolCarpet && id == Block::mWoolCarpet->getId())) {
		static const char* woolTex[16] = {
			"textures/blocks/wool_colored_white.png", "textures/blocks/wool_colored_orange.png",
			"textures/blocks/wool_colored_magenta.png", "textures/blocks/wool_colored_light_blue.png",
			"textures/blocks/wool_colored_yellow.png", "textures/blocks/wool_colored_lime.png",
			"textures/blocks/wool_colored_pink.png", "textures/blocks/wool_colored_gray.png",
			"textures/blocks/wool_colored_silver.png", "textures/blocks/wool_colored_cyan.png",
			"textures/blocks/wool_colored_purple.png", "textures/blocks/wool_colored_blue.png",
			"textures/blocks/wool_colored_brown.png", "textures/blocks/wool_colored_green.png",
			"textures/blocks/wool_colored_red.png", "textures/blocks/wool_colored_black.png"
		};
		if (aux >= 0 && aux < 16) return woolTex[aux];
	}
	if ((Block::mWoodPlanks && id == Block::mWoodPlanks->getId()) || (Block::mWoodenSlab && id == Block::mWoodenSlab->getId())) {
		static const char* plankTex[6] = {
			"textures/blocks/planks_oak.png", "textures/blocks/planks_spruce.png",
			"textures/blocks/planks_birch.png", "textures/blocks/planks_jungle.png",
			"textures/blocks/planks_acacia.png", "textures/blocks/planks_big_oak.png"
		};
		if (aux >= 0 && aux < 6) return plankTex[aux];
	}
	if (Block::mLog && id == Block::mLog->getId()) {
		static const char* logTex[4] = {
			"textures/blocks/log_oak.png", "textures/blocks/log_spruce.png",
			"textures/blocks/log_birch.png", "textures/blocks/log_jungle.png"
		};
		if (aux >= 0 && aux < 4) return logTex[aux];
	}
	if (Block::mLog2 && id == Block::mLog2->getId()) {
		return (aux == 1) ? "textures/blocks/log_big_oak.png" : "textures/blocks/log_acacia.png";
	}
	if (Block::mStoneBrick && id == Block::mStoneBrick->getId()) {
		if (aux == 1) return "textures/blocks/stonebrick_mossy.png";
		if (aux == 2) return "textures/blocks/stonebrick_cracked.png";
		if (aux == 3) return "textures/blocks/stonebrick_carved.png";
	}
	if (Block::mQuartzBlock && id == Block::mQuartzBlock->getId()) {
		if (aux == 1) return "textures/blocks/quartz_block_chiseled.png";
		if (aux == 2) return "textures/blocks/quartz_block_lines.png";
	}
	const auto& map = getItemVisualMap();
	auto it = map.find(id);
	if (it != map.end()) {
		return it->second.texture;
	}
	return "";
}

BlockRenderInfo getBlockRenderInfo(const ItemInstance& item) {
	BlockRenderInfo info;
	if (item.isNull()) return info;
	int id = item.getId();
	if (id <= 0 || id >= 256) return info;

	// Flat 2D blocks in inventory
	if ((Block::mTorch && id == Block::mTorch->getId()) ||
	    (Block::mLitRedStoneTorch && id == Block::mLitRedStoneTorch->getId()) ||
	    (Block::mGlassPane && id == Block::mGlassPane->getId()) ||
	    (Block::mSapling && id == Block::mSapling->getId()) ||
	    (Block::mYellowFlower && id == Block::mYellowFlower->getId()) ||
	    (Block::mRedFlower && id == Block::mRedFlower->getId()) ||
	    (Block::mTallgrass && id == Block::mTallgrass->getId()) ||
	    (Block::mDeadBush && id == Block::mDeadBush->getId()) ||
	    (Block::mBrownMushroom && id == Block::mBrownMushroom->getId()) ||
	    (Block::mRedMushroom && id == Block::mRedMushroom->getId()) ||
	    (Block::mWeb && id == Block::mWeb->getId()) ||
	    (Block::mLadder && id == Block::mLadder->getId()) ||
	    (Block::mRail && id == Block::mRail->getId()) ||
	    (Block::mGoldenRail && id == Block::mGoldenRail->getId()) ||
	    (Block::mDetectorRail && id == Block::mDetectorRail->getId()) ||
	    (Block::mActivatorRail && id == Block::mActivatorRail->getId()) ||
	    (Block::mIronFence && id == Block::mIronFence->getId()) ||
	    (Block::mVine && id == Block::mVine->getId()) ||
	    (Block::mWaterlily && id == Block::mWaterlily->getId()) ||
	    (Block::mReeds && id == Block::mReeds->getId())) {
		return info;
	}

	info.is3D = true;
	std::string baseTex = getItemTexturePath(item);
	info.topTex = baseTex;
	info.frontTex = baseTex;
	info.sideTex = baseTex;

	if (Block::mGrass && id == Block::mGrass->getId()) {
		info.topTex = "textures/blocks/grass_carried.png";
		info.frontTex = "textures/blocks/grass_side_carried.png";
		info.sideTex = "textures/blocks/grass_side_carried.png";
	} else if (Block::mLog && id == Block::mLog->getId()) {
		info.topTex = "textures/blocks/log_oak_top.png";
		info.frontTex = "textures/blocks/log_oak.png";
		info.sideTex = "textures/blocks/log_oak.png";
	} else if (Block::mLog2 && id == Block::mLog2->getId()) {
		info.topTex = "textures/blocks/log_acacia_top.png";
		info.frontTex = "textures/blocks/log_acacia.png";
		info.sideTex = "textures/blocks/log_acacia.png";
	} else if (Block::mChest && id == Block::mChest->getId()) {
		info.topTex = "textures/blocks/chest_top.png";
		info.frontTex = "textures/blocks/chest_front.png";
		info.sideTex = "textures/blocks/chest_side.png";
	} else if (Block::mWorkBench && id == Block::mWorkBench->getId()) {
		info.topTex = "textures/blocks/crafting_table_top.png";
		info.frontTex = "textures/blocks/crafting_table_front.png";
		info.sideTex = "textures/blocks/crafting_table_side.png";
	} else if ((Block::mFurnace && id == Block::mFurnace->getId()) ||
	           (Block::mLitFurnace && id == Block::mLitFurnace->getId())) {
		info.topTex = "textures/blocks/furnace_top.png";
		info.frontTex = (Block::mLitFurnace && id == Block::mLitFurnace->getId())
			? "textures/blocks/furnace_front_on.png"
			: "textures/blocks/furnace_front_off.png";
		info.sideTex = "textures/blocks/furnace_side.png";
	} else if (Block::mSandStone && id == Block::mSandStone->getId()) {
		info.topTex = "textures/blocks/sandstone_top.png";
		info.frontTex = "textures/blocks/sandstone_normal.png";
		info.sideTex = "textures/blocks/sandstone_normal.png";
	} else if (Block::mStonecutterBench && id == Block::mStonecutterBench->getId()) {
		info.topTex = "textures/blocks/stonecutter_top.png";
		info.frontTex = "textures/blocks/stonecutter_side.png";
		info.sideTex = "textures/blocks/stonecutter_other_side.png";
	} else if (Block::mStoneSlab && id == Block::mStoneSlab->getId()) {
		info.isSlab = true;
		info.topTex = "textures/blocks/stone_slab_top.png";
		info.frontTex = "textures/blocks/stone_slab_side.png";
		info.sideTex = "textures/blocks/stone_slab_side.png";
	} else if (Block::mWoodenSlab && id == Block::mWoodenSlab->getId()) {
		info.isSlab = true;
	} else if (Block::mBookshelf && id == Block::mBookshelf->getId()) {
		info.topTex = "textures/blocks/planks_oak.png";
		info.frontTex = "textures/blocks/bookshelf.png";
		info.sideTex = "textures/blocks/bookshelf.png";
	} else if (Block::mTNT && id == Block::mTNT->getId()) {
		info.topTex = "textures/blocks/tnt_top.png";
		info.frontTex = "textures/blocks/tnt_side.png";
		info.sideTex = "textures/blocks/tnt_side.png";
	} else if (Block::mPumpkin && id == Block::mPumpkin->getId()) {
		info.topTex = "textures/blocks/pumpkin_top.png";
		info.frontTex = "textures/blocks/pumpkin_face_off.png";
		info.sideTex = "textures/blocks/pumpkin_side.png";
	} else if (Block::mMelon && id == Block::mMelon->getId()) {
		info.topTex = "textures/blocks/melon_top.png";
		info.frontTex = "textures/blocks/melon_side.png";
		info.sideTex = "textures/blocks/melon_side.png";
	} else if (Block::mCactus && id == Block::mCactus->getId()) {
		info.topTex = "textures/blocks/cactus_top.tga";
		info.frontTex = "textures/blocks/cactus_side.tga";
		info.sideTex = "textures/blocks/cactus_side.tga";
	} else if ((Block::mGlass && id == Block::mGlass->getId()) ||
	           (Block::mIce && id == Block::mIce->getId()) ||
	           (Block::mLeaves && id == Block::mLeaves->getId()) ||
	           (Block::mLeaves2 && id == Block::mLeaves2->getId())) {
		info.isTransparent = true;
	}

	return info;
}

namespace {
	struct ArmorMeta {
		const Item* item;
		int slot;
		int defense;
		int maxDurability;
	};

	const std::vector<ArmorMeta>& getArmorTable() {
		static std::vector<ArmorMeta> table;
		if (table.empty()) {
			Recipes::getInstance()->init();
			table = {
				{ Item::mHelmet_cloth, 0, 1, 55 },
				{ Item::mChestplate_cloth, 1, 3, 80 },
				{ Item::mLeggings_cloth, 2, 2, 75 },
				{ Item::mBoots_cloth, 3, 1, 65 },
				{ Item::mHelmet_chain, 0, 2, 165 },
				{ Item::mChestplate_chain, 1, 5, 240 },
				{ Item::mLeggings_chain, 2, 4, 225 },
				{ Item::mBoots_chain, 3, 1, 195 },
				{ Item::mHelmet_iron, 0, 2, 165 },
				{ Item::mChestplate_iron, 1, 6, 240 },
				{ Item::mLeggings_iron, 2, 5, 225 },
				{ Item::mBoots_iron, 3, 2, 195 },
				{ Item::mHelmet_gold, 0, 2, 77 },
				{ Item::mChestplate_gold, 1, 5, 112 },
				{ Item::mLeggings_gold, 2, 3, 105 },
				{ Item::mBoots_gold, 3, 1, 91 },
				{ Item::mHelmet_diamond, 0, 3, 363 },
				{ Item::mChestplate_diamond, 1, 8, 528 },
				{ Item::mLeggings_diamond, 2, 6, 495 },
				{ Item::mBoots_diamond, 3, 3, 429 },
			};
		}
		return table;
	}
}

int getArmorSlotForItem(const ItemInstance& item) {
	if (item.isNull()) return -1;
	if (const ArmorItem* armor = dynamic_cast<const ArmorItem*>(item.getItem())) {
		return enum_cast(armor->mSlot);
	}
	return -1;
}

int getArmorDefensePoints(const ItemInstance& item) {
	if (item.isNull()) return 0;
	int id = item.getId();
	for (const auto& entry : getArmorTable()) {
		if (entry.item && id == entry.item->getId()) return entry.defense;
	}
	return 0;
}

int getTotalArmorDefense(const std::array<ItemInstance, 4>& armorSlots) {
	int total = 0;
	for (const auto& slot : armorSlots) {
		total += getArmorDefensePoints(slot);
	}
	return std::min(20, total);
}

ToolInfo getToolInfo(const ItemInstance& item) {
	ToolInfo info;
	if (item.isNull()) return info;
	Recipes::getInstance()->init();
	int id = item.getId();

	struct ToolEntry {
		const Item* item;
		ToolType type;
		int harvestLevel;
		float speed;
		int maxDurability;
		int attackDamage;
	};
	static const ToolEntry tools[] = {
		// MCPE 1.0.2.1 total attack damage = Player base (2) + tool bonus (Pickaxe: tier+2, Axe: tier+3, Shovel: tier+1, Sword: tier+4)
		{ Item::mPickAxe_wood, ToolType::Pickaxe, 0, 2.0f, 59, 4 },
		{ Item::mPickAxe_stone, ToolType::Pickaxe, 1, 4.0f, 131, 5 },
		{ Item::mPickAxe_iron, ToolType::Pickaxe, 2, 6.0f, 250, 6 },
		{ Item::mPickAxe_diamond, ToolType::Pickaxe, 3, 8.0f, 1561, 7 },
		{ Item::mPickAxe_gold, ToolType::Pickaxe, 0, 12.0f, 32, 4 },

		{ Item::mHatchet_wood, ToolType::Axe, 0, 2.0f, 59, 5 },
		{ Item::mHatchet_stone, ToolType::Axe, 1, 4.0f, 131, 6 },
		{ Item::mHatchet_iron, ToolType::Axe, 2, 6.0f, 250, 7 },
		{ Item::mHatchet_diamond, ToolType::Axe, 3, 8.0f, 1561, 8 },
		{ Item::mHatchet_gold, ToolType::Axe, 0, 12.0f, 32, 5 },

		{ Item::mShovel_wood, ToolType::Shovel, 0, 2.0f, 59, 3 },
		{ Item::mShovel_stone, ToolType::Shovel, 1, 4.0f, 131, 4 },
		{ Item::mShovel_iron, ToolType::Shovel, 2, 6.0f, 250, 5 },
		{ Item::mShovel_diamond, ToolType::Shovel, 3, 8.0f, 1561, 6 },
		{ Item::mShovel_gold, ToolType::Shovel, 0, 12.0f, 32, 3 },

		{ Item::mSword_wood, ToolType::Sword, 0, 1.5f, 59, 6 },
		{ Item::mSword_stone, ToolType::Sword, 1, 1.5f, 131, 7 },
		{ Item::mSword_iron, ToolType::Sword, 2, 1.5f, 250, 8 },
		{ Item::mSword_diamond, ToolType::Sword, 3, 1.5f, 1561, 9 },
		{ Item::mSword_gold, ToolType::Sword, 0, 1.5f, 32, 6 },

		{ Item::mShears, ToolType::Shears, 0, 5.0f, 238, 2 },
	};
	for (const auto& t : tools) {
		if (t.item && id == t.item->getId()) {
			info.type = t.type;
			info.harvestLevel = t.harvestLevel;
			info.speedMultiplier = t.speed;
			info.maxDurability = t.maxDurability;
			info.attackDamage = t.attackDamage;
			return info;
		}
	}
	return info;
}

int getItemMaxDurability(const ItemInstance& item) {
	if (item.isNull()) return 0;
	ToolInfo t = getToolInfo(item);
	if (t.maxDurability > 0) return t.maxDurability;
	int id = item.getId();
	for (const auto& entry : getArmorTable()) {
		if (entry.item && id == entry.item->getId()) return entry.maxDurability;
	}
	return 0;
}

FoodInfo getFoodInfo(const ItemInstance& item) {
	FoodInfo info;
	if (item.isNull()) return info;
	Recipes::getInstance()->init();
	const Item* it = item.getItem();
	if (!it) return info;

	if (FoodItemComponent* food = it->getFood()) {
		info.isFood = true;
		info.nutrition = food->getNutrition();
		info.saturation = static_cast<float>(food->getNutrition()) * food->getSaturationModifier() * 2.0f;
		info.healHealth = 0;
		info.alwaysEdible = (it == Item::mApple_gold || it == Item::mApple_enchanted);
		info.returnsBowl = (food->getUsingConvertsTo() == "bowl");
		return info;
	}
	if (Item::mChorusFruit && it == Item::mChorusFruit) {
		info.isFood = true;
		info.nutrition = 4;
		info.saturation = 4.0f * 0.3f * 2.0f;
		info.alwaysEdible = true;
		return info;
	}
	return info;
}

static std::string normalizeItemKey(const std::string& s) {
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s) {
		if (c == ' ' || c == '-') out.push_back('_');
		else out.push_back(static_cast<char>(std::tolower(c)));
	}
	if (out.rfind("minecraft:", 0) == 0) {
		out = out.substr(10);
	}
	return out;
}

ItemInstance findItemOrBlockByName(const std::string& query, int count, int aux) {
	Recipes::getInstance()->init();
	std::string key = normalizeItemKey(query);
	if (key.empty()) return ItemInstance();

	// Numeric ID lookup
	bool allDigits = true;
	for (unsigned char c : key) {
		if (!std::isdigit(c)) { allDigits = false; break; }
	}
	if (allDigits) {
		int id = std::atoi(key.c_str());
		if (id > 0 && id < 256 && Block::mBlocks[id]) {
			return ItemInstance(Block::mBlocks[id], count, aux);
		}
		if (id >= 256 && id < 4096 && Item::mItems[id]) {
			return ItemInstance(Item::mItems[id], count, aux);
		}
		return ItemInstance();
	}

	for (int id = 1; id < 256; ++id) {
		if (Block::mBlocks[id]) {
			ItemInstance cand(Block::mBlocks[id], count, aux);
			if (normalizeItemKey(getItemDisplayName(cand)) == key) return cand;
		}
	}
	for (int id = 256; id < 512; ++id) {
		if (Item::mItems[id]) {
			ItemInstance cand(Item::mItems[id], count, aux);
			if (normalizeItemKey(getItemDisplayName(cand)) == key) return cand;
		}
	}
	return ItemInstance();
}
