#include "client/ui_1021/ContainerControllers1021.h"
#include "client/ui_1021/UIScene.h"
#include "client/ui_1021/BedrockScreenController.h"
#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Options.h"
#include "locale/I18n.h"
#include "world/Container.h"
#include "world/crafting/CraftingRecipes.h"
#include "world/item/Item.h"
#include "world/item/ItemEnums.h"
#include "world/item/ItemInstance.h"
#include "world/item/alchemy/Potion.h"
#include "world/item/alchemy/PotionBrewing.h"
#include "world/entity/player/Player.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/AnvilBlock.h"
#include "world/level/block/ChestBlock.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/block/entity/BrewingStandBlockEntity.h"
#include "world/level/block/entity/BeaconBlockEntity.h"
#include "world/level/chunk/LevelChunk.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Math.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <cmath>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ui1021 {

namespace {

// ============================================================================
// Shared Backend & Display Helpers
// ============================================================================

void returnOrDropItem(GuiContext* ctx, ItemInstance& item) {
	if (!ctx || item.isNull() || item.getStackSize() <= 0) return;
	ItemInstance rem = ctx->addItemToInventoryRemainder(item);
	if (!rem.isNull() && rem.getStackSize() > 0) {
		ctx->pendingWorldDrops.push_back(rem);
	}
	item.setNull();
}

void markBlockEntityChunkDirty(BlockSource* region, const BlockPos& pos) {
	if (!region) return;
	if (LevelChunk* lc = region->getChunk(ChunkPos(pos))) {
		lc->onBlockEntityChanged();
	}
}

int encodeItemIdAux(const ItemInstance& item) {
	if (item.isNull() || item.getStackSize() <= 0) return 0;
	int id = item.getId();
	if (id <= 0) return 0;
	int aux = static_cast<int>(static_cast<uint16_t>(item.getAuxValue()));
	return (id << 16) | (aux & 0xFFFF);
}

std::string toLowerCopy(std::string s) {
	for (char& c : s) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}

const char* getEnchantDisplayName(int id) {
	switch (id) {
	case 0: return "Protection";
	case 1: return "Fire Protection";
	case 2: return "Feather Falling";
	case 3: return "Blast Protection";
	case 4: return "Projectile Protection";
	case 5: return "Thorns";
	case 6: return "Respiration";
	case 7: return "Depth Strider";
	case 8: return "Aqua Affinity";
	case 9: return "Sharpness";
	case 10: return "Smite";
	case 11: return "Bane of Arthropods";
	case 12: return "Knockback";
	case 13: return "Fire Aspect";
	case 14: return "Looting";
	case 15: return "Efficiency";
	case 16: return "Silk Touch";
	case 17: return "Unbreaking";
	case 18: return "Fortune";
	case 19: return "Power";
	case 20: return "Punch";
	case 21: return "Flame";
	case 22: return "Infinity";
	case 23: return "Luck of the Sea";
	case 24: return "Lure";
	case 25: return "Frost Walker";
	case 26: return "Mending";
	default: return "Enchantment";
	}
}

std::string romanNumeral(int lvl) {
	switch (lvl) {
	case 1: return "I";
	case 2: return "II";
	case 3: return "III";
	case 4: return "IV";
	case 5: return "V";
	default: return std::to_string(lvl);
	}
}

std::string formatItemTooltip(const ItemInstance& item) {
	if (item.isNull() || item.getStackSize() <= 0) return "";
	std::string out = item.hasCustomHoverName() ? item.getCustomName() : getItemDisplayName(item);
	if (const auto& ud = item.getUserData()) {
		if (const ListTag* enchList = ud->getList(ItemInstance::TAG_ENCHANTS)) {
			for (int i = 0; i < enchList->size(); ++i) {
				const Tag* t = enchList->get(i);
				if (!t || t->getId() != Tag::Type::Compound) continue;
				const auto* et = static_cast<const CompoundTag*>(t);
				int eid = et->getShort("id");
				int elvl = et->getShort("lvl");
				out += "\n";
				out += getEnchantDisplayName(eid);
				if (!(eid == 16 || eid == 21 || eid == 22 || eid == 8 || eid == 26)) {
					out += " " + romanNumeral(elvl);
				}
			}
		}
	}
	if ((Item::mPotion && item.getItem() == Item::mPotion) ||
	    (Item::mSplash_potion && item.getItem() == Item::mSplash_potion) ||
	    (Item::mLingering_potion && item.getItem() == Item::mLingering_potion)) {
		if (auto pot = Potion::getPotion(item.getAuxValue())) {
			Potion::PotionType ptype = Potion::PotionType::Normal;
			float durScale = 1.0f;
			if (Item::mSplash_potion && item.getItem() == Item::mSplash_potion) {
				ptype = Potion::PotionType::Splash;
			} else if (Item::mLingering_potion && item.getItem() == Item::mLingering_potion) {
				ptype = Potion::PotionType::Lingering;
				durScale = 0.25f;
			}
			std::string effStr;
			pot->appendFormattedPotionText(effStr, ptype, durScale);
			if (!effStr.empty()) {
				std::istringstream iss(effStr);
				std::string seg;
				while (std::getline(iss, seg, '\n')) {
					if (!seg.empty()) {
						out += "\n";
						out += seg;
					}
				}
			}
		}
	}
	return out;
}

bool canItemsStackTogether(const ItemInstance& a, const ItemInstance& b) {
	if (a.isNull() || b.isNull()) return false;
	return a.sameItemAndAux(&b) && a.hasSameUserData(b);
}

bool isValidBrewingBottle(const ItemInstance& item) {
	if (item.isNull()) return false;
	if (Item::mGlass_bottle && item.getItem() == Item::mGlass_bottle) return true;
	return PotionBrewing::isContainer(item);
}

bool isLapisItem(const ItemInstance& item) {
	return !item.isNull() && Item::mDye_powder && item.getItem() == Item::mDye_powder && item.getAuxValue() == 4;
}

bool isValidFuelItem(const ItemInstance& item) {
	if (item.isNull()) return false;
	if (FurnaceBlockEntity::isFuel(item)) return true;
	return Item::mBucket && item.getItem() == Item::mBucket && item.getAuxValue() == 0;
}

bool consumeCraftingIngredients(CraftingContainer& grid, GuiContext* ctx) {
	for (int i = 0; i < grid.getContainerSize(); ++i) {
		ItemInstance& cell = grid.at(i);
		if (!cell.isNull()) {
			const bool isFilledBucket = (Item::mBucket && cell.getId() == Item::mBucket->getId() && cell.getAuxValue() != 0);
			if (isFilledBucket && cell.getStackSize() == 1) {
				cell = ItemInstance(Item::mBucket, 1, 0);
			} else {
				cell.remove(1);
				if (cell.getStackSize() <= 0) cell.setNull();
				if (isFilledBucket && ctx) {
					ItemInstance emptyBucket(Item::mBucket, 1, 0);
					returnOrDropItem(ctx, emptyBucket);
				}
			}
		}
	}
	return true;
}

// ============================================================================
// Enchanting & Anvil Metadata (matches InventoryScreens.cpp 1:1)
// ============================================================================

struct EnchantMeta {
	int id;
	int maxLevel;
	int weight;
	int slotMask;
	int minCostBase;
	int minCostStep;
	int span;
};

const EnchantMeta kEnchantMetas[] = {
	{ 0,  4, 1, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 1, 11, 20 },
	{ 1,  4, 2, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 10, 8, 12 },
	{ 2,  4, 2, EnchantSlot::ArmorFeet, 5, 6, 10 },
	{ 3,  4, 4, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 5, 8, 12 },
	{ 4,  4, 2, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 3, 6, 15 },
	{ 5,  3, 8, EnchantSlot::ArmorTorso, 10, 20, 50 },
	{ 6,  3, 4, EnchantSlot::ArmorHead, 10, 10, 30 },
	{ 7,  3, 4, EnchantSlot::ArmorFeet, 10, 10, 15 },
	{ 8,  1, 4, EnchantSlot::ArmorHead, 1, 0, 40 },
	{ 9,  5, 1, EnchantSlot::Sword, 1, 11, 20 },
	{ 10, 5, 2, EnchantSlot::Sword, 5, 8, 20 },
	{ 11, 5, 2, EnchantSlot::Sword, 5, 8, 20 },
	{ 12, 2, 2, EnchantSlot::Sword, 5, 20, 50 },
	{ 13, 2, 4, EnchantSlot::Sword, 10, 20, 50 },
	{ 14, 3, 4, EnchantSlot::Sword, 15, 9, 50 },
	{ 15, 5, 1, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 1, 10, 50 },
	{ 16, 1, 8, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 15, 0, 50 },
	{ 17, 3, 2, EnchantSlot::All, 5, 8, 50 },
	{ 18, 3, 4, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 15, 9, 50 },
	{ 19, 5, 1, EnchantSlot::Bow, 1, 10, 15 },
	{ 20, 2, 4, EnchantSlot::Bow, 12, 20, 25 },
	{ 21, 1, 4, EnchantSlot::Bow, 20, 0, 30 },
	{ 22, 1, 8, EnchantSlot::Bow, 20, 0, 30 },
	{ 23, 3, 4, EnchantSlot::FishingRod, 15, 9, 50 },
	{ 24, 3, 4, EnchantSlot::FishingRod, 15, 9, 50 },
	{ 25, 2, 4, EnchantSlot::ArmorFeet, 10, 10, 15 },
	{ 26, 1, 4, EnchantSlot::All, 25, 0, 50 }
};

const EnchantMeta* findEnchantMeta(int id) {
	for (const auto& m : kEnchantMetas) {
		if (m.id == id) return &m;
	}
	return nullptr;
}

bool areEnchantsCompatible(int a, int b) {
	if (a == b) return true;
	auto isProt = [](int id) { return id == 0 || id == 1 || id == 3 || id == 4; };
	auto isDmg = [](int id) { return id == 9 || id == 10 || id == 11; };
	if (isProt(a) && isProt(b)) return false;
	if (isDmg(a) && isDmg(b)) return false;
	if ((a == 16 && b == 18) || (a == 18 && b == 16)) return false;
	if ((a == 22 && b == 26) || (a == 26 && b == 22)) return false;
	if ((a == 7 && b == 25) || (a == 25 && b == 7)) return false;
	return true;
}

bool canApplyEnchantToItem(int eid, const ItemInstance& item) {
	if (Item::mEnchanted_book && item.getItem() == Item::mEnchanted_book) return true;
	const EnchantMeta* meta = findEnchantMeta(eid);
	if (!meta) return false;
	int slot = item.getEnchantSlot();
	if (slot == EnchantSlot::NONE) return false;
	if (meta->slotMask == EnchantSlot::All) return item.isDamageableItem();
	if (eid == 9 || eid == 10 || eid == 11) {
		if (slot & (EnchantSlot::Sword | EnchantSlot::Axe)) return true;
	}
	return (slot & meta->slotMask) != 0;
}

int mergeItemEnchantsAnvil(ItemInstance& target, const ItemInstance& source, bool fromBook, int& outCost) {
	if (!source.hasUserData()) return 0;
	const ListTag* srcEnch = source.getUserData()->getList(ItemInstance::TAG_ENCHANTS);
	if (!srcEnch || srcEnch->size() <= 0) return 0;

	std::unordered_map<int, int> levels;
	if (target.hasUserData()) {
		if (const ListTag* existing = target.getUserData()->getList(ItemInstance::TAG_ENCHANTS)) {
			for (int i = 0; i < existing->size(); ++i) {
				if (const Tag* t = existing->get(i); t && t->getId() == Tag::Type::Compound) {
					const auto* ct = static_cast<const CompoundTag*>(t);
					levels[ct->getShort("id")] = std::max(levels[ct->getShort("id")], static_cast<int>(ct->getShort("lvl")));
				}
			}
		}
	}

	int appliedCount = 0;
	for (int i = 0; i < srcEnch->size(); ++i) {
		const Tag* t = srcEnch->get(i);
		if (!t || t->getId() != Tag::Type::Compound) continue;
		const auto* ct = static_cast<const CompoundTag*>(t);
		int eid = ct->getShort("id");
		int elvl = ct->getShort("lvl");
		const EnchantMeta* meta = findEnchantMeta(eid);
		int maxLvl = meta ? meta->maxLevel : 5;
		int weight = meta ? meta->weight : 1;

		if (!canApplyEnchantToItem(eid, target)) continue;
		bool compat = true;
		for (const auto& kv : levels) {
			if (kv.first != eid && !areEnchantsCompatible(kv.first, eid)) {
				compat = false;
				break;
			}
		}
		if (!compat) {
			if (!fromBook) outCost += 1;
			continue;
		}

		auto it = levels.find(eid);
		int newLvl = elvl;
		if (it != levels.end()) {
			if (it->second == elvl) newLvl = std::min(maxLvl, elvl + 1);
			else newLvl = std::min(maxLvl, std::max(it->second, elvl));
		} else {
			newLvl = std::min(maxLvl, elvl);
		}
		if (it == levels.end() || newLvl != it->second) {
			levels[eid] = newLvl;
			++appliedCount;
		}
		int mult = fromBook ? std::max(1, weight / 2) : weight;
		outCost += mult * newLvl;
	}

	if (appliedCount > 0) {
		Unique<CompoundTag> ud = target.hasUserData() ? target.getUserData()->clone() : make_unique<CompoundTag>("tag");
		auto newList = make_unique<ListTag>(ItemInstance::TAG_ENCHANTS);
		for (const auto& kv : levels) {
			auto et = make_unique<CompoundTag>();
			et->putShort("id", static_cast<short>(kv.first));
			et->putShort("lvl", static_cast<short>(kv.second));
			newList->add(std::move(et));
		}
		ud->put(ItemInstance::TAG_ENCHANTS, std::move(newList));
		target.setUserData(std::move(ud));
	}
	return appliedCount;
}

uint32_t nextLcg(uint32_t& state) {
	state = state * 1664525u + 1013904223u;
	return state;
}

int lcgNextInt(uint32_t& state, int bound) {
	if (bound <= 1) return 0;
	return static_cast<int>((nextLcg(state) >> 8) % static_cast<uint32_t>(bound));
}

float lcgNextFloat(uint32_t& state) {
	return static_cast<float>(nextLcg(state) >> 8) / 16777216.0f;
}

std::string generateSgaRunes(uint32_t& seed) {
	static const char* kWords[] = {
		"the", "elder", "scrolls", "klaatu", "berata", "niktu", "xyzzy",
		"bless", "curse", "light", "darkness", "fire", "air", "earth",
		"water", "hot", "dry", "cold", "wet", "ignite", "snuff", "embiggen",
		"twist", "shorten", "stretch", "fiddle", "destroy", "imbue",
		"galvanize", "enchant", "free", "limited", "range", "of", "towards",
		"inside", "sphere", "cube", "self", "other", "ball", "mental",
		"physical", "grow", "shrink", "demon", "elemental", "spirit",
		"animal", "creature", "beast", "humanoid", "undead", "fresh", "stale"
	};
	constexpr int kNumWords = static_cast<int>(sizeof(kWords) / sizeof(kWords[0]));
	std::string out;
	int count = 3 + lcgNextInt(seed, 2);
	for (int i = 0; i < count; ++i) {
		if (i > 0) out += ' ';
		out += kWords[lcgNextInt(seed, kNumWords)];
	}
	if (out.size() > 14) out.resize(14);
	return out;
}

// ============================================================================
// Reusable ContainerScreenController1021 (Unified PC Mouse+Keyboard for Both
// 1.0.2.1 Classic and 1.0.2.1 Pocket Layouts)
// ============================================================================

struct SlotRef {
	std::string col;
	int idx = -1;
	bool valid() const { return !col.empty() && idx >= 0; }
	bool operator==(const SlotRef& o) const { return idx == o.idx && col == o.col; }
};

class ContainerScreenController1021 : public BedrockScreenController {
public:
	ContainerScreenController1021() {
		registerCommonBindings();
	}

	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return false; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		if (mCtx) mCtx->ensureInventoryInitialized();
		mCursorItem.setNull();
		mHoveredSlot = {};
		mCustomHoverText.clear();
		mDragActive = false;
		mDragVisited.clear();
		mClosed = false;
		mElapsedSec = 0.0f;
	}

	void onLeave() override {
		if (!mClosed) {
			mClosed = true;
			returnTemporaryItems();
		}
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		float dt = ctx ? std::max(0.0f, std::min(0.1f, ctx->deltaTime)) : (1.0f / 60.0f);
		mElapsedSec += dt;
	}

	void onTreeBuilt(VisualTree& tree) override {
		mHasCursorIconControl = (tree.findControl("selected_item_icon") != nullptr);
	}

	const ItemInstance* resolveItemForControl(const UIControl& ctrl) const override {
		if (ctrl.name == "selected_item_icon") {
			return (!mCursorItem.isNull() && mCursorItem.getStackSize() > 0) ? &mCursorItem : nullptr;
		}
		if (!ctrl.inheritedCollectionName.empty() && ctrl.inheritedCollectionIndex >= 0) {
			if (const ItemInstance* ptr = getSlotItemPtr(ctrl.inheritedCollectionName, ctrl.inheritedCollectionIndex)) {
				return (!ptr->isNull() && ptr->getStackSize() > 0) ? ptr : nullptr;
			}
			ItemInstance inst = getSlotItem(ctrl.inheritedCollectionName, ctrl.inheritedCollectionIndex);
			if (!inst.isNull() && inst.getStackSize() > 0) {
				mScratchItem = inst;
				return &mScratchItem;
			}
		}
		return nullptr;
	}

	void renderOverlay(MinecraftUIRenderContext& rctx, int mouseX, int mouseY) override {
		if (!mHasCursorIconControl && !mCursorItem.isNull() && mCursorItem.getStackSize() > 0) {
			UIRect r;
			r.x = static_cast<float>(mouseX - 8);
			r.y = static_cast<float>(mouseY - 8);
			r.w = 16.0f;
			r.h = 16.0f;
			rctx.renderItemInRect(mCursorItem, r, true);
		}
	}

	std::string getHoverTooltipText() const override {
		if (!mCursorItem.isNull() && mCursorItem.getStackSize() > 0) {
			return "";
		}
		if (!mCustomHoverText.empty()) {
			return mCustomHoverText;
		}
		if (mHoveredSlot.valid()) {
			ItemInstance item = getSlotItem(mHoveredSlot.col, mHoveredSlot.idx);
			if (!item.isNull() && item.getStackSize() > 0) {
				return formatItemTooltip(item);
			}
		}
		return "";
	}

	bool handleMouseHover(UIControl* hit, int /*mouseX*/, int /*mouseY*/) override {
		mHoveredSlot = extractSlotRef(hit);
		updateCustomHover(hit);

		if (mDragActive && mHoveredSlot.valid()) {
			maybeExtendDrag(mHoveredSlot);
		}
		return false;
	}

	bool handleMouseDown(UIControl* hit, int /*mouseX*/, int /*mouseY*/, int button) override {
		if (button != 0 && button != 1) return false;

		SlotRef slot = extractSlotRef(hit);
		if (!slot.valid()) {
			// Clicking outside any interactive control drops cursor item (PC behavior)
			if (!hit && !mCursorItem.isNull() && mCursorItem.getStackSize() > 0) {
				dropCursorItems(button == 0);
				return true;
			}
			return false;
		}

		// Creative catalog slot: click spawns item / clears cursor
		if (isCreativePaletteCollection(slot.col)) {
			handleCreativePaletteClick(slot, button, mCtx && mCtx->shiftDown);
			return true;
		}

		// Output-only slot (crafting result, furnace output, anvil output)
		if (isOutputSlot(slot.col, slot.idx)) {
			bool shift = (mCtx && mCtx->shiftDown);
			if (onOutputTaken(slot.col, slot.idx, shift, button)) {
				playPop();
			}
			return true;
		}

		// Shift+Left-Click: auto-place
		if (button == 0 && mCtx && mCtx->shiftDown) {
			if (performAutoPlace(slot)) {
				playPop();
			}
			return true;
		}

		// Double-click Left on same slot -> coalesce matching stacks into cursor
		if (button == 0 && mLastClickSlot == slot && (mElapsedSec - mLastClickTime) < 0.35f) {
			mLastClickSlot = {};
			mLastClickTime = -10.0f;
			if (performCoalesce(slot)) {
				playPop();
				return true;
			}
		}

		// If carrying an item on cursor, begin drag-split tracking (commits single click if only 1 slot visited)
		if (!mCursorItem.isNull() && mCursorItem.getStackSize() > 0) {
			mDragActive = true;
			mDragButton = button;
			mDragVisited.clear();
			mDragSnapshotCursor = mCursorItem;
			mDragSnapshotSlots.clear();

			ItemInstance cur = getSlotItem(slot.col, slot.idx);
			if ((cur.isNull() || canItemsStackTogether(cur, mDragSnapshotCursor)) &&
			    canPlaceInSlot(slot.col, slot.idx, mDragSnapshotCursor)) {
				mDragVisited.push_back(slot);
				mDragSnapshotSlots.push_back(cur);
				mDragOrigSlot = slot;
				return true;
			}
			// Incompatible item -> immediate swap/click
			mDragActive = false;
			if (performSingleSlotClick(slot, button)) {
				playPop();
			}
			if (button == 0) {
				mLastClickSlot = slot;
				mLastClickTime = mElapsedSec;
			}
			return true;
		}

		// Cursor is empty: immediate pick up / half-take on mouse down
		if (performSingleSlotClick(slot, button)) {
			playPop();
		}
		if (button == 0) {
			mLastClickSlot = slot;
			mLastClickTime = mElapsedSec;
		}
		return true;
	}

	bool handleMouseUp(UIControl* /*hit*/, int /*mouseX*/, int /*mouseY*/, int button) override {
		if (!mDragActive || button != mDragButton) return false;
		mDragActive = false;
		if (mDragVisited.size() >= 2) {
			playPop();
			mDragVisited.clear();
			mDragSnapshotSlots.clear();
			return true;
		}
		SlotRef single = mDragOrigSlot;
		mDragVisited.clear();
		mDragSnapshotSlots.clear();
		if (single.valid()) {
			if (performSingleSlotClick(single, button)) {
				playPop();
			}
			if (button == 0) {
				mLastClickSlot = single;
				mLastClickTime = mElapsedSec;
			}
		}
		return true;
	}

	bool handleKeyPressed(int key) override {
		if (key == GLFW_KEY_ESCAPE || key == GLFW_KEY_E) {
			closeContainer();
			return true;
		}
		// 1..9 hotbar swap with hovered slot
		if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9 && mCtx && mHoveredSlot.valid()) {
			int hbIdx = key - GLFW_KEY_1;
			if (handleHotbarSwap(mHoveredSlot, hbIdx)) {
				playPop();
				return true;
			}
		}
		// Q drop
		if (key == GLFW_KEY_Q && mCtx) {
			bool dropAll = mCtx->shiftDown;
			if (!mCursorItem.isNull() && mCursorItem.getStackSize() > 0) {
				dropCursorItems(dropAll);
				return true;
			}
			if (mHoveredSlot.valid() && !isCreativePaletteCollection(mHoveredSlot.col) &&
			    !isOutputSlot(mHoveredSlot.col, mHoveredSlot.idx)) {
				ItemInstance cur = getSlotItem(mHoveredSlot.col, mHoveredSlot.idx);
				if (!cur.isNull() && cur.getStackSize() > 0) {
					int n = dropAll ? static_cast<int>(cur.getStackSize()) : 1;
					ItemInstance dropped(cur);
					dropped.set(n);
					mCtx->pendingWorldDrops.push_back(dropped);
					cur.remove(n);
					if (cur.getStackSize() <= 0) cur.setNull();
					setSlotItem(mHoveredSlot.col, mHoveredSlot.idx, cur);
					onSlotChanged(mHoveredSlot.col, mHoveredSlot.idx);
					playPop();
					return true;
				}
			}
		}
		return false;
	}

	bool handleBackPressed() override {
		closeContainer();
		return true;
	}

protected:
	// Zero-copy pointer lookup fast path for hot rendering & binding paths
	virtual const ItemInstance* getSlotItemPtr(const std::string& col, int idx) const {
		if (!mCtx) return nullptr;
		if (col == "hotbar_items" && idx >= 0 && idx < 9) {
			return &mCtx->inventorySlots[static_cast<size_t>(idx)];
		}
		if (col == "inventory_items" && idx >= 0 && idx < 27) {
			return &mCtx->inventorySlots[static_cast<size_t>(9 + idx)];
		}
		if (col == "combined_hotbar_and_inventory_items" && idx >= 0 && idx < 36) {
			return &mCtx->inventorySlots[static_cast<size_t>(idx)];
		}
		return nullptr;
	}

	// Overridable container-specific slot protocol
	virtual ItemInstance getSlotItem(const std::string& col, int idx) const {
		if (!mCtx) return ItemInstance();
		if (col == "hotbar_items" && idx >= 0 && idx < 9) {
			return mCtx->inventorySlots[static_cast<size_t>(idx)];
		}
		if (col == "inventory_items" && idx >= 0 && idx < 27) {
			return mCtx->inventorySlots[static_cast<size_t>(9 + idx)];
		}
		if (col == "combined_hotbar_and_inventory_items" && idx >= 0 && idx < 36) {
			return mCtx->inventorySlots[static_cast<size_t>(idx)];
		}
		return ItemInstance();
	}

	virtual void setSlotItem(const std::string& col, int idx, const ItemInstance& item) {
		if (!mCtx) return;
		if (col == "hotbar_items" && idx >= 0 && idx < 9) {
			mCtx->inventorySlots[static_cast<size_t>(idx)] = item;
		} else if (col == "inventory_items" && idx >= 0 && idx < 27) {
			mCtx->inventorySlots[static_cast<size_t>(9 + idx)] = item;
		} else if (col == "combined_hotbar_and_inventory_items" && idx >= 0 && idx < 36) {
			mCtx->inventorySlots[static_cast<size_t>(idx)] = item;
		}
	}

	virtual bool canPlaceInSlot(const std::string& col, int idx, const ItemInstance& item) const {
		(void)col; (void)idx; (void)item;
		return true;
	}

	virtual int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const {
		(void)col; (void)idx;
		return std::max(1, static_cast<int>(item.getMaxStackSize()));
	}

	virtual bool isOutputSlot(const std::string& col, int idx) const {
		(void)col; (void)idx;
		return false;
	}

	virtual bool isCreativePaletteCollection(const std::string& col) const {
		(void)col;
		return false;
	}

	virtual bool isPlayerCollection(const std::string& col) const {
		return col == "inventory_items" || col == "hotbar_items" || col == "combined_hotbar_and_inventory_items";
	}

	virtual bool onOutputTaken(const std::string& col, int idx, bool shiftClick, int button) {
		(void)button;
		ItemInstance out = getSlotItem(col, idx);
		if (out.isNull() || out.getStackSize() <= 0) return false;
		if (shiftClick) {
			if (moveIntoPlayerInventory(out)) {
				setSlotItem(col, idx, out);
				onSlotChanged(col, idx);
				return true;
			}
			return false;
		}
		if (mCursorItem.isNull()) {
			mCursorItem = out;
			setSlotItem(col, idx, ItemInstance());
			onSlotChanged(col, idx);
			return true;
		}
		if (canItemsStackTogether(mCursorItem, out)) {
			int maxS = std::max(1, static_cast<int>(mCursorItem.getMaxStackSize()));
			int space = maxS - static_cast<int>(mCursorItem.getStackSize());
			if (space > 0) {
				int mv = std::min(space, static_cast<int>(out.getStackSize()));
				mCursorItem.add(mv);
				out.remove(mv);
				if (out.getStackSize() <= 0) out.setNull();
				setSlotItem(col, idx, out);
				onSlotChanged(col, idx);
				return true;
			}
		}
		return false;
	}

	virtual void onSlotChanged(const std::string& col, int idx) {
		(void)col; (void)idx;
	}

	virtual std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const {
		(void)item;
		std::vector<SlotRef> targets;
		if (src.col == "hotbar_items") {
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
		} else if (src.col == "inventory_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
		} else if (!isPlayerCollection(src.col)) {
			// Default from any container slot -> player hotbar then main inventory
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
		}
		return targets;
	}

	virtual std::vector<SlotRef> getCoalesceSources() const {
		std::vector<SlotRef> out;
		for (int i = 0; i < 27; ++i) out.push_back({ "inventory_items", i });
		for (int i = 0; i < 9; ++i) out.push_back({ "hotbar_items", i });
		return out;
	}

	virtual void updateCustomHover(UIControl* hit) {
		(void)hit;
		mCustomHoverText.clear();
	}

	virtual void returnTemporaryItems() {
		if (mCtx) {
			returnOrDropItem(mCtx, mCursorItem);
		}
	}

	virtual void onClosingSound() {}

	void closeContainer() {
		if (mClosed) return;
		mClosed = true;
		onClosingSound();
		returnTemporaryItems();
		scheduleDeferredAction([ctx = mCtx]() {
			if (ctx) ctx->startGame();
		});
	}

	void playPop() const {
		if (mCtx) mCtx->playUISound("random.pop2", 1.0f, 0.3f);
	}

	bool moveIntoPlayerInventory(ItemInstance& src) {
		if (!mCtx || src.isNull() || src.getStackSize() <= 0) return false;
		bool moved = false;
		for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
			for (int i = 0; i < 36 && !src.isNull() && src.getStackSize() > 0; ++i) {
				ItemInstance& dst = mCtx->inventorySlots[static_cast<size_t>(i)];
				if (pass == 0) {
					if (!dst.isNull() && canItemsStackTogether(dst, src)) {
						int maxS = std::max(1, static_cast<int>(dst.getMaxStackSize()));
						int sp = maxS - static_cast<int>(dst.getStackSize());
						if (sp > 0) {
							int mv = std::min(sp, static_cast<int>(src.getStackSize()));
							dst.add(mv);
							src.remove(mv);
							if (src.getStackSize() <= 0) src.setNull();
							moved = true;
						}
					}
				} else if (dst.isNull()) {
					dst = src;
					src.setNull();
					moved = true;
				}
			}
		}
		return moved;
	}

	void dropCursorItems(bool all) {
		if (!mCtx || mCursorItem.isNull() || mCursorItem.getStackSize() <= 0) return;
		int n = all ? static_cast<int>(mCursorItem.getStackSize()) : 1;
		ItemInstance dropped(mCursorItem);
		dropped.set(n);
		mCtx->pendingWorldDrops.push_back(dropped);
		mCursorItem.remove(n);
		if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
		playPop();
	}

	ItemInstance mCursorItem;
	mutable ItemInstance mScratchItem;
	SlotRef mHoveredSlot;
	std::string mCustomHoverText;
	bool mHasCursorIconControl = false;
	bool mClosed = false;
	float mElapsedSec = 0.0f;

private:
	static bool isSlotButtonAction(const std::string& act) {
		return act == "button.container_take_all_place_all" ||
		       act == "button.container_take_half_place_one" ||
		       act == "button.container_auto_place" ||
		       act == "button.container_auto_place_one" ||
		       act == "button.container_select_slot";
	}

	SlotRef extractSlotRef(UIControl* hit) const {
		if (!hit || hit->type != UIControlType::Button) return {};
		std::string act = hit->getPrimaryClickAction();
		if (!isSlotButtonAction(act)) return {};
		if (hit->inheritedCollectionName.empty() || hit->inheritedCollectionIndex < 0) return {};
		return { hit->inheritedCollectionName, hit->inheritedCollectionIndex };
	}

	void registerCommonBindings() {
		// Wildcard slot bindings (works for ALL container collections)
		bindStringForCollection("*", "#inventory_stack_count", [this](int) { return ""; });
		bindBoolForCollection("*", "#stack_count_visible", [this](int) { return false; });
		bindBoolForCollection("*", "#item_durability_visible", [this](int) { return false; });
		bindIntForCollection("*", "#item_durability_total_amount", [this](int) { return 1; });
		bindIntForCollection("*", "#item_durability_current_amount", [this](int) { return 0; });
		bindStringForCollection("*", "#hover_text", [this](int) { return ""; });
		bindBoolForCollection("*", "#disabled_filter_visible", [this](int) { return false; });
		bindBoolForCollection("*", "#show_selected_slot", [this](int) { return false; });

		registerSlotCollectionBindings("inventory_items", 27);
		registerSlotCollectionBindings("hotbar_items", 9);
		registerSlotCollectionBindings("combined_hotbar_and_inventory_items", 36);

		// Cursor / carried item bindings (inventory_selected_icon_button)
		bindInt("#inventory_selected_item", [this]() {
			return encodeItemIdAux(mCursorItem);
		});
		bindString("#inventory_selected_item_stack_count", [this]() -> std::string {
			if (mCursorItem.isNull() || mCursorItem.getStackSize() <= 1) return "";
			return std::to_string(static_cast<int>(mCursorItem.getStackSize()));
		});
		bindBool("#selected_item_durability_visible", [this]() {
			return !mCursorItem.isNull() && mCursorItem.isDamageableItem() && mCursorItem.getAuxValue() > 0;
		});
		bindInt("#selected_item_durability_total_amount", [this]() {
			return (!mCursorItem.isNull() && mCursorItem.getMaxDamage() > 0) ? mCursorItem.getMaxDamage() : 1;
		});
		bindInt("#selected_item_durability_current_amount", [this]() {
			if (mCursorItem.isNull() || mCursorItem.getMaxDamage() <= 0) return 0;
			return std::max(0, mCursorItem.getMaxDamage() - static_cast<int>(mCursorItem.getAuxValue()));
		});

		// Common container screen globals
		bindBool("#gamepad_helper_visible", []() { return false; });
		bindBool("#inventory_focused", []() { return false; });
		bindBool("#slots_focused", []() { return true; });
		bindBool("#show_hovered_selected_inventory_slot", []() { return true; });
		bindBool("#show_hovered_selected_slot", []() { return true; });
		bindBool("#start_selected", []() { return false; });
		bindBool("#progress_bar_visible", []() { return false; });
		bindFloat("#progress_bar_total_amount", []() { return 1.0f; });
		bindFloat("#progress_bar_current_amount", []() { return 0.0f; });

		// Exit / cursor drop / creative destroy buttons
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			closeContainer();
		});
		registerButtonClickHandler("button.menu_cancel", [this](UIControl&, UIPropertyBag&) {
			closeContainer();
		});
		registerButtonClickHandler("button.cursor_drop_all", [this](UIControl&, UIPropertyBag&) {
			dropCursorItems(true);
		});
		registerButtonClickHandler("button.cursor_drop_one", [this](UIControl&, UIPropertyBag&) {
			dropCursorItems(false);
		});
		registerSecondaryClickHandler("button.cursor_drop_one", [this](UIControl&, UIPropertyBag&) {
			dropCursorItems(false);
		});
		registerButtonClickHandler("button.cursor_destroy_all", [this](UIControl&, UIPropertyBag&) {
			if (!mCursorItem.isNull()) {
				mCursorItem.setNull();
				playPop();
			}
		});
		registerButtonClickHandler("button.cursor_destroy_one", [this](UIControl&, UIPropertyBag&) {
			if (!mCursorItem.isNull()) {
				mCursorItem.remove(1);
				if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
				playPop();
			}
		});
		registerSecondaryClickHandler("button.cursor_destroy_one", [this](UIControl&, UIPropertyBag&) {
			if (!mCursorItem.isNull()) {
				mCursorItem.remove(1);
				if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
				playPop();
			}
		});
	}

protected:
	void registerSlotCollectionBindings(const std::string& col, int totalItems = -1) {
		if (totalItems >= 0) {
			bindIntForCollection(col, "#collection_total_items", [totalItems](int) { return totalItems; });
		}
		auto fetchSlot = [this, col](int idx, ItemInstance& tmp) -> const ItemInstance* {
			if (const ItemInstance* ptr = getSlotItemPtr(col, idx)) return ptr;
			tmp = getSlotItem(col, idx);
			return &tmp;
		};
		bindStringForCollection(col, "#inventory_stack_count", [fetchSlot](int idx) -> std::string {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			if (!it || it->isNull() || it->getStackSize() <= 1) return "";
			return std::to_string(static_cast<int>(it->getStackSize()));
		});
		bindBoolForCollection(col, "#stack_count_visible", [fetchSlot](int idx) {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			return it && !it->isNull() && it->getStackSize() > 1;
		});
		bindBoolForCollection(col, "#item_durability_visible", [fetchSlot](int idx) {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			return it && !it->isNull() && it->isDamageableItem() && it->getAuxValue() > 0;
		});
		bindIntForCollection(col, "#item_durability_total_amount", [fetchSlot](int idx) {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			return (it && !it->isNull() && it->getMaxDamage() > 0) ? it->getMaxDamage() : 1;
		});
		bindIntForCollection(col, "#item_durability_current_amount", [fetchSlot](int idx) {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			if (!it || it->isNull() || it->getMaxDamage() <= 0) return 0;
			return std::max(0, it->getMaxDamage() - static_cast<int>(it->getAuxValue()));
		});
		bindStringForCollection(col, "#hover_text", [fetchSlot](int idx) {
			ItemInstance tmp;
			const ItemInstance* it = fetchSlot(idx, tmp);
			return (it && !it->isNull()) ? formatItemTooltip(*it) : std::string();
		});
	}

private:
	void handleCreativePaletteClick(const SlotRef& slot, int button, bool shift) {
		ItemInstance catalog = getSlotItem(slot.col, slot.idx);
		if (catalog.isNull()) {
			if (!mCursorItem.isNull()) {
				mCursorItem.setNull();
				playPop();
			}
			return;
		}
		int maxS = std::max(1, static_cast<int>(catalog.getMaxStackSize()));
		if (shift) {
			ItemInstance full(catalog);
			full.set(maxS);
			if (moveIntoPlayerInventory(full)) playPop();
			return;
		}
		if (mCursorItem.isNull()) {
			mCursorItem = catalog;
			mCursorItem.set(button == 0 ? maxS : 1);
			playPop();
		} else if (canItemsStackTogether(mCursorItem, catalog)) {
			if (mCursorItem.getStackSize() < maxS) {
				mCursorItem.add(1);
				playPop();
			}
		} else {
			// Clicking creative grid while holding a different item deletes cursor item (vanilla PC creative)
			mCursorItem.setNull();
			playPop();
		}
	}

	bool performSingleSlotClick(const SlotRef& slot, int button) {
		ItemInstance cur = getSlotItem(slot.col, slot.idx);
		if (cur.isNull() && mCursorItem.isNull()) return false;

		if (button == 0) {
			if (cur.isNull()) {
				if (!canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
				int cap = getSlotMaxStackSize(slot.col, slot.idx, mCursorItem);
				int mv = std::min(cap, static_cast<int>(mCursorItem.getStackSize()));
				cur = mCursorItem;
				cur.set(mv);
				mCursorItem.remove(mv);
				if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
			} else if (mCursorItem.isNull()) {
				mCursorItem = cur;
				cur.setNull();
			} else if (canItemsStackTogether(cur, mCursorItem)) {
				if (!canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
				int cap = getSlotMaxStackSize(slot.col, slot.idx, cur);
				int space = cap - static_cast<int>(cur.getStackSize());
				if (space <= 0) return false;
				int mv = std::min(space, static_cast<int>(mCursorItem.getStackSize()));
				cur.add(mv);
				mCursorItem.remove(mv);
				if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
			} else {
				if (!canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
				int cap = getSlotMaxStackSize(slot.col, slot.idx, mCursorItem);
				if (static_cast<int>(mCursorItem.getStackSize()) > cap) return false;
				std::swap(cur, mCursorItem);
			}
			setSlotItem(slot.col, slot.idx, cur);
			onSlotChanged(slot.col, slot.idx);
			return true;
		}

		// Right-click (button == 1)
		if (cur.isNull()) {
			if (mCursorItem.isNull() || !canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
			cur = mCursorItem;
			cur.set(1);
			mCursorItem.remove(1);
			if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
		} else if (mCursorItem.isNull()) {
			int total = static_cast<int>(cur.getStackSize());
			int take = (total + 1) / 2;
			mCursorItem = cur;
			mCursorItem.set(take);
			cur.remove(take);
			if (cur.getStackSize() <= 0) cur.setNull();
		} else if (canItemsStackTogether(cur, mCursorItem)) {
			if (!canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
			int cap = getSlotMaxStackSize(slot.col, slot.idx, cur);
			if (static_cast<int>(cur.getStackSize()) >= cap) return false;
			cur.add(1);
			mCursorItem.remove(1);
			if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
		} else {
			if (!canPlaceInSlot(slot.col, slot.idx, mCursorItem)) return false;
			int cap = getSlotMaxStackSize(slot.col, slot.idx, mCursorItem);
			if (static_cast<int>(mCursorItem.getStackSize()) > cap) return false;
			std::swap(cur, mCursorItem);
		}
		setSlotItem(slot.col, slot.idx, cur);
		onSlotChanged(slot.col, slot.idx);
		return true;
	}

	bool performAutoPlace(const SlotRef& src) {
		ItemInstance item = getSlotItem(src.col, src.idx);
		if (item.isNull() || item.getStackSize() <= 0) return false;
		auto targets = getAutoPlaceTargets(src, item);
		if (targets.empty()) return false;

		bool moved = false;
		// Pass 0: merge into existing matching stacks; Pass 1: empty slots
		for (int pass = 0; pass < 2 && !item.isNull() && item.getStackSize() > 0; ++pass) {
			for (const SlotRef& dst : targets) {
				if (dst == src || isOutputSlot(dst.col, dst.idx)) continue;
				if (!canPlaceInSlot(dst.col, dst.idx, item)) continue;
				ItemInstance dstItem = getSlotItem(dst.col, dst.idx);
				int cap = getSlotMaxStackSize(dst.col, dst.idx, item);
				if (pass == 0) {
					if (!dstItem.isNull() && canItemsStackTogether(dstItem, item)) {
						int sp = cap - static_cast<int>(dstItem.getStackSize());
						if (sp > 0) {
							int mv = std::min(sp, static_cast<int>(item.getStackSize()));
							dstItem.add(mv);
							item.remove(mv);
							if (item.getStackSize() <= 0) item.setNull();
							setSlotItem(dst.col, dst.idx, dstItem);
							onSlotChanged(dst.col, dst.idx);
							moved = true;
						}
					}
				} else if (dstItem.isNull()) {
					int mv = std::min(cap, static_cast<int>(item.getStackSize()));
					dstItem = item;
					dstItem.set(mv);
					item.remove(mv);
					if (item.getStackSize() <= 0) item.setNull();
					setSlotItem(dst.col, dst.idx, dstItem);
					onSlotChanged(dst.col, dst.idx);
					moved = true;
				}
				if (item.isNull() || item.getStackSize() <= 0) break;
			}
		}
		if (moved) {
			setSlotItem(src.col, src.idx, item);
			onSlotChanged(src.col, src.idx);
		}
		return moved;
	}

	bool performCoalesce(const SlotRef& clickedSlot) {
		if (mCursorItem.isNull()) {
			ItemInstance cur = getSlotItem(clickedSlot.col, clickedSlot.idx);
			if (cur.isNull()) return false;
			mCursorItem = cur;
			setSlotItem(clickedSlot.col, clickedSlot.idx, ItemInstance());
			onSlotChanged(clickedSlot.col, clickedSlot.idx);
		}
		int maxS = std::max(1, static_cast<int>(mCursorItem.getMaxStackSize()));
		if (static_cast<int>(mCursorItem.getStackSize()) >= maxS) return false;

		auto sources = getCoalesceSources();
		bool pulled = false;
		// Pass 0: partial stacks first; Pass 1: full stacks
		for (int pass = 0; pass < 2 && static_cast<int>(mCursorItem.getStackSize()) < maxS; ++pass) {
			for (const SlotRef& s : sources) {
				if (isOutputSlot(s.col, s.idx) || isCreativePaletteCollection(s.col)) continue;
				ItemInstance cur = getSlotItem(s.col, s.idx);
				if (cur.isNull() || !canItemsStackTogether(cur, mCursorItem)) continue;
				if (pass == 0 && static_cast<int>(cur.getStackSize()) >= maxS) continue;
				int need = maxS - static_cast<int>(mCursorItem.getStackSize());
				int take = std::min(need, static_cast<int>(cur.getStackSize()));
				if (take > 0) {
					mCursorItem.add(take);
					cur.remove(take);
					if (cur.getStackSize() <= 0) cur.setNull();
					setSlotItem(s.col, s.idx, cur);
					onSlotChanged(s.col, s.idx);
					pulled = true;
				}
				if (static_cast<int>(mCursorItem.getStackSize()) >= maxS) break;
			}
		}
		return pulled;
	}

	bool handleHotbarSwap(const SlotRef& slot, int hbIdx) {
		if (!mCtx || hbIdx < 0 || hbIdx >= 9) return false;
		if (isCreativePaletteCollection(slot.col)) {
			ItemInstance cat = getSlotItem(slot.col, slot.idx);
			if (!cat.isNull()) {
				cat.set(std::max(1, static_cast<int>(cat.getMaxStackSize())));
				mCtx->inventorySlots[static_cast<size_t>(hbIdx)] = cat;
				return true;
			}
			return false;
		}
		if (isOutputSlot(slot.col, slot.idx)) return false;
		if ((slot.col == "hotbar_items" || slot.col == "combined_hotbar_and_inventory_items") && slot.idx == hbIdx) {
			return false;
		}
		ItemInstance slotItem = getSlotItem(slot.col, slot.idx);
		ItemInstance hbItem = mCtx->inventorySlots[static_cast<size_t>(hbIdx)];
		if (slotItem.isNull() && hbItem.isNull()) return false;
		if (!hbItem.isNull()) {
			if (!canPlaceInSlot(slot.col, slot.idx, hbItem)) return false;
			if (static_cast<int>(hbItem.getStackSize()) > getSlotMaxStackSize(slot.col, slot.idx, hbItem)) return false;
		}
		mCtx->inventorySlots[static_cast<size_t>(hbIdx)] = slotItem;
		setSlotItem(slot.col, slot.idx, hbItem);
		onSlotChanged(slot.col, slot.idx);
		return true;
	}

	void maybeExtendDrag(const SlotRef& slot) {
		if (isCreativePaletteCollection(slot.col) || isOutputSlot(slot.col, slot.idx)) return;
		for (const auto& v : mDragVisited) {
			if (v == slot) return;
		}
		ItemInstance cur = getSlotItem(slot.col, slot.idx);
		if (!cur.isNull() && !canItemsStackTogether(cur, mDragSnapshotCursor)) return;
		if (!canPlaceInSlot(slot.col, slot.idx, mDragSnapshotCursor)) return;

		mDragVisited.push_back(slot);
		mDragSnapshotSlots.push_back(cur);
		if (mDragVisited.size() < 2) return;

		// Recompute drag distribution from snapshot
		int avail = static_cast<int>(mDragSnapshotCursor.getStackSize());
		int count = static_cast<int>(mDragVisited.size());
		int perSlot = (mDragButton == 0) ? (avail / count) : 1;
		if (perSlot <= 0) {
			mDragVisited.pop_back();
			mDragSnapshotSlots.pop_back();
			return;
		}

		int remaining = avail;
		for (size_t i = 0; i < mDragVisited.size(); ++i) {
			const SlotRef& s = mDragVisited[i];
			ItemInstance dst = mDragSnapshotSlots[i];
			int cap = getSlotMaxStackSize(s.col, s.idx, mDragSnapshotCursor);
			int existing = dst.isNull() ? 0 : static_cast<int>(dst.getStackSize());
			int add = std::min(perSlot, std::min(remaining, std::max(0, cap - existing)));
			if (add > 0) {
				if (dst.isNull()) {
					dst = mDragSnapshotCursor;
					dst.set(add);
				} else {
					dst.add(add);
				}
				remaining -= add;
			}
			setSlotItem(s.col, s.idx, dst);
			onSlotChanged(s.col, s.idx);
		}
		mCursorItem = mDragSnapshotCursor;
		if (remaining <= 0) {
			mCursorItem.setNull();
		} else {
			mCursorItem.set(remaining);
		}
	}

	SlotRef mLastClickSlot;
	float mLastClickTime = -10.0f;
	bool mDragActive = false;
	int mDragButton = 0;
	SlotRef mDragOrigSlot;
	ItemInstance mDragSnapshotCursor;
	std::vector<SlotRef> mDragVisited;
	std::vector<ItemInstance> mDragSnapshotSlots;
};

// ============================================================================
// 1. Crafting / Survival / Creative Inventory Screen (inventory_screen.json)
//    Extracted from CraftingScreenController & CraftingContainerManagerController
// ============================================================================

class CraftingScreenController1021 : public ContainerScreenController1021 {
public:
	enum class Mode {
		SurvivalInventory,
		Workbench3x3,
		CreativeInventory
	};

	explicit CraftingScreenController1021(Mode mode)
		: mMode(mode)
		, mCraftGrid(mode == Mode::Workbench3x3 ? 3 : 2, mode == Mode::Workbench3x3 ? 3 : 2) {
		registerCraftingBindings();
	}

	void onOpen(GuiContext* ctx) override {
		ContainerScreenController1021::onOpen(ctx);
		Recipes::getInstance()->init();
		mCraftGrid.clear();
		mResultSlot.setNull();
		mSearchFilter.clear();
		if (mMode == Mode::CreativeInventory) {
			ensureCreativeCatalog();
			rebuildSearchResults();
		}
	}

	void addStaticScreenVars(Json::Value& vars) override {
		// Exact CraftingScreenController::addStaticScreenVars indices from 1.0.2.1 binary
		vars["$building_blocks_index"] = 1;
		vars["$decorations_index"] = 2;
		vars["$tools_index"] = 3;
		vars["$misc_index"] = 4;
		vars["$survival_index"] = 5;
		vars["$search_index"] = 6;
	}

	void onTreeBuilt(VisualTree& tree) override {
		ContainerScreenController1021::onTreeBuilt(tree);
		mCreativeRootPanel = tree.findControl("root_panel");
		if (mMode == Mode::CreativeInventory) {
			if (UIControl* defTab = tree.findControl("building_blocks_navigation_tab")) {
				tree.setRadioToggleSelected(*defTab);
			}
			// Fix search_stack_panel -> creative_label inheriting offset:[12,9] from crafting.creative_label
			if (UIControl* sp = tree.findControl("search_stack_panel")) {
				if (UIControl* lbl = sp->findChildByName("creative_label", false)) {
					lbl->offsetX = UISizeAxis::parse(Json::Value(0), false);
					lbl->offsetY = UISizeAxis::parse(Json::Value(0), false);
				}
			}
		}
	}

	bool handleMouseDown(UIControl* hit, int mouseX, int mouseY, int button) override {
		// In Creative mode, clicking empty space inside the creative dialog while carrying an item
		// destroys the carried item (matching button.cursor_destroy_all / button.cursor_destroy_one)
		if (mMode == Mode::CreativeInventory && !hit && !mCursorItem.isNull() && mCursorItem.getStackSize() > 0 &&
		    mCreativeRootPanel && mCreativeRootPanel->rect.contains(static_cast<float>(mouseX), static_cast<float>(mouseY))) {
			if (button == 1) {
				mCursorItem.remove(1);
				if (mCursorItem.getStackSize() <= 0) mCursorItem.setNull();
			} else {
				mCursorItem.setNull();
			}
			playPop();
			return true;
		}
		return ContainerScreenController1021::handleMouseDown(hit, mouseX, mouseY, button);
	}

protected:
	const ItemInstance* getSlotItemPtr(const std::string& col, int idx) const override {
		if (!mCtx) return nullptr;
		if (col == "armor_items" && idx >= 0 && idx < 4) {
			return &mCtx->armorSlots[static_cast<size_t>(idx)];
		}
		if (col == "crafting_input_items" && idx >= 0 && idx < mCraftGrid.getContainerSize()) {
			return &mCraftGrid.at(idx);
		}
		if (col == "crafting_output_items" && idx == 0) {
			return &mResultSlot;
		}
		if (const auto* vec = getCreativeList(col)) {
			if (idx >= 0 && idx < static_cast<int>(vec->size())) return &(*vec)[static_cast<size_t>(idx)];
			return nullptr;
		}
		return ContainerScreenController1021::getSlotItemPtr(col, idx);
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (!mCtx) return ItemInstance();
		if (col == "armor_items" && idx >= 0 && idx < 4) {
			return mCtx->armorSlots[static_cast<size_t>(idx)];
		}
		if (col == "crafting_input_items" && idx >= 0 && idx < mCraftGrid.getContainerSize()) {
			return mCraftGrid.at(idx);
		}
		if (col == "crafting_output_items" && idx == 0) {
			return mResultSlot;
		}
		if (const auto* vec = getCreativeList(col)) {
			if (idx >= 0 && idx < static_cast<int>(vec->size())) return (*vec)[static_cast<size_t>(idx)];
			return ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (!mCtx) return;
		if (col == "armor_items" && idx >= 0 && idx < 4) {
			mCtx->armorSlots[static_cast<size_t>(idx)] = item;
			return;
		}
		if (col == "crafting_input_items" && idx >= 0 && idx < mCraftGrid.getContainerSize()) {
			mCraftGrid.at(idx) = item;
			return;
		}
		if (col == "crafting_output_items" && idx == 0) {
			mResultSlot = item;
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "crafting_output_items") return false;
		if (col == "armor_items") {
			return !item.isNull() && getArmorSlotForItem(item) == idx;
		}
		return true;
	}

	int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "armor_items") return 1;
		return ContainerScreenController1021::getSlotMaxStackSize(col, idx, item);
	}

	bool isOutputSlot(const std::string& col, int /*idx*/) const override {
		return col == "crafting_output_items";
	}

	bool isCreativePaletteCollection(const std::string& col) const override {
		return col == "creative_building_blocks" ||
		       col == "creative_decorations" ||
		       col == "creative_tools" ||
		       col == "creative_miscellaneous" ||
		       col == "creative_search";
	}

	bool onOutputTaken(const std::string& col, int /*idx*/, bool shiftClick, int /*button*/) override {
		if (col != "crafting_output_items" || mResultSlot.isNull()) return false;
		if (shiftClick) {
			bool craftedAny = false;
			for (int guard = 0; guard < 64 && !mResultSlot.isNull(); ++guard) {
				ItemInstance out(mResultSlot);
				ItemInstance test(out);
				if (!canFitEntirelyInPlayerInventory(test)) break;
				moveIntoPlayerInventory(out);
				consumeCraftingIngredients(mCraftGrid, mCtx);
				updateCraftingResult();
				craftedAny = true;
			}
			return craftedAny;
		}
		int maxS = std::max(1, static_cast<int>(mResultSlot.getMaxStackSize()));
		if (mCursorItem.isNull()) {
			mCursorItem = mResultSlot;
		} else if (canItemsStackTogether(mCursorItem, mResultSlot) &&
		           static_cast<int>(mCursorItem.getStackSize()) + static_cast<int>(mResultSlot.getStackSize()) <= maxS) {
			mCursorItem.add(static_cast<int>(mResultSlot.getStackSize()));
		} else {
			return false;
		}
		consumeCraftingIngredients(mCraftGrid, mCtx);
		updateCraftingResult();
		return true;
	}

	void onSlotChanged(const std::string& col, int /*idx*/) override {
		if (col == "crafting_input_items") {
			updateCraftingResult();
		}
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "crafting_input_items" || src.col == "armor_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if ((src.col == "inventory_items" || src.col == "hotbar_items") && mMode != Mode::Workbench3x3) {
			int aSlot = getArmorSlotForItem(item);
			if (aSlot >= 0 && aSlot < 4 && mCtx && mCtx->armorSlots[static_cast<size_t>(aSlot)].isNull()) {
				targets.push_back({ "armor_items", aSlot });
			}
		}
		auto def = ContainerScreenController1021::getAutoPlaceTargets(src, item);
		targets.insert(targets.end(), def.begin(), def.end());
		return targets;
	}

	void returnTemporaryItems() override {
		ContainerScreenController1021::returnTemporaryItems();
		if (mCtx) {
			for (int i = 0; i < mCraftGrid.getContainerSize(); ++i) {
				returnOrDropItem(mCtx, mCraftGrid.at(i));
			}
		}
		mResultSlot.setNull();
	}

private:
	void updateCraftingResult() {
		Recipes::getInstance()->init();
		mResultSlot = Recipes::getInstance()->findMatchingRecipe(mCraftGrid);
	}

	bool canFitEntirelyInPlayerInventory(const ItemInstance& item) const {
		if (!mCtx || item.isNull()) return false;
		int rem = static_cast<int>(item.getStackSize());
		int maxS = std::max(1, static_cast<int>(item.getMaxStackSize()));
		for (int i = 0; i < 36 && rem > 0; ++i) {
			const ItemInstance& dst = mCtx->inventorySlots[static_cast<size_t>(i)];
			if (dst.isNull()) {
				rem -= maxS;
			} else if (canItemsStackTogether(dst, item)) {
				rem -= std::max(0, maxS - static_cast<int>(dst.getStackSize()));
			}
		}
		return rem <= 0;
	}

	struct CreativeCatalogCache {
		bool initialized = false;
		std::array<std::vector<ItemInstance>, 4> lists;
		std::vector<ItemInstance> allItems;
		std::vector<std::string> allLowerNames;
	};

	static const CreativeCatalogCache& getCreativeCatalogCache() {
		static CreativeCatalogCache sCache;
		if (!sCache.initialized) {
			sCache.initialized = true;
			if (Item::mCreativeList.empty()) {
				Item::initCreativeItems();
			}
			for (const ItemInstance& inst : Item::mCreativeList) {
				if (inst.isNull() || !inst.getItem()) continue;
				CreativeItemCategory cat = inst.getItem()->getCreativeCategory();
				if (cat == CreativeItemCategory::None) continue;
				switch (cat) {
				case CreativeItemCategory::BuildingBlocks:
					sCache.lists[0].push_back(inst);
					break;
				case CreativeItemCategory::Decorations:
					sCache.lists[1].push_back(inst);
					break;
				case CreativeItemCategory::Tools:
					sCache.lists[2].push_back(inst);
					break;
				case CreativeItemCategory::Miscellaneous:
				case CreativeItemCategory::All:
				default:
					sCache.lists[3].push_back(inst);
					break;
				}
			}
			size_t total = 0;
			for (int c = 0; c < 4; ++c) total += sCache.lists[c].size();
			sCache.allItems.reserve(total);
			sCache.allLowerNames.reserve(total);
			for (int c = 0; c < 4; ++c) {
				for (const ItemInstance& inst : sCache.lists[c]) {
					sCache.allItems.push_back(inst);
					sCache.allLowerNames.push_back(toLowerCopy(getItemDisplayName(inst)));
				}
			}
		}
		return sCache;
	}

	void ensureCreativeCatalog() {
		(void)getCreativeCatalogCache();
	}

	void rebuildSearchResults() {
		mSearchItems.clear();
		if (mSearchFilter.empty()) return; // getCreativeList returns static allItems directly!
		const auto& cache = getCreativeCatalogCache();
		std::string q = toLowerCopy(mSearchFilter);
		for (size_t i = 0; i < cache.allItems.size(); ++i) {
			if (cache.allLowerNames[i].find(q) != std::string::npos) {
				mSearchItems.push_back(cache.allItems[i]);
			}
		}
	}

	const std::vector<ItemInstance>* getCreativeList(const std::string& col) const {
		const auto& cache = getCreativeCatalogCache();
		if (col == "creative_building_blocks") return &cache.lists[0];
		if (col == "creative_decorations") return &cache.lists[1];
		if (col == "creative_tools") return &cache.lists[2];
		if (col == "creative_miscellaneous") return &cache.lists[3];
		if (col == "creative_search") return mSearchFilter.empty() ? &cache.allItems : &mSearchItems;
		return nullptr;
	}

	void registerCraftingBindings() {
		registerSlotCollectionBindings("armor_items", 4);
		registerSlotCollectionBindings("crafting_input_items", mCraftGrid.getContainerSize());
		registerSlotCollectionBindings("crafting_output_items", 1);

		bindBoolForCollection("armor_items", "#empty_armor_image_visible", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 4) return true;
			return mCtx->armorSlots[static_cast<size_t>(idx)].isNull();
		});

		const char* creativeCols[5] = {
			"creative_building_blocks",
			"creative_decorations",
			"creative_tools",
			"creative_miscellaneous",
			"creative_search"
		};
		for (const char* col : creativeCols) {
			std::string cname(col);
			// Creative palette slots never have stack counts > 1 or durability; wildcard "*"
			// bindings already return empty/false, and getHoverTooltipText() handles hover text.
			bindIntForCollection(cname, "#collection_total_items", [this, cname](int) {
				const auto* vec = getCreativeList(cname);
				return vec ? static_cast<int>(vec->size()) : 0;
			});
		}

		// Creative search text box
		bindString("#text_box_item_name", [this]() { return mSearchFilter; });
		bindString("#text_box_name", [this]() { return mSearchFilter; });
		bindBool("#text_box_enabled", []() { return true; });
		auto onSearchEdit = [this](UIControl&, const std::string& text, bool /*finished*/) {
			mSearchFilter = text;
			rebuildSearchResults();
		};
		registerTextEditHandler("#text_box_item_name", onSearchEdit);
		registerTextEditHandler("#text_box_name", onSearchEdit);
		registerTextEditHandler("text_edit_control", onSearchEdit);
	}

	Mode mMode;
	UIControl* mCreativeRootPanel = nullptr;
	CraftingContainer mCraftGrid;
	ItemInstance mResultSlot;
	std::array<std::vector<ItemInstance>, 4> mCreativeLists;
	std::vector<ItemInstance> mSearchItems;
	std::string mSearchFilter;
};

// ============================================================================
// 2. Chest / Large Chest / Ender Chest / Chest Minecart
// ============================================================================

class ChestScreenController1021 : public ContainerScreenController1021 {
public:
	ChestScreenController1021(const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos,
	                          const BlockCoordKey& visualPos, bool hasVisualPos, bool isEnder,
	                          Container* directContainer = nullptr, const std::string& titleOverride = "")
		: mPrimaryPos(primaryPos)
		, mSecondaryPos(secondaryPos)
		, mVisualPos(visualPos)
		, mHasVisualPos(hasVisualPos)
		, mIsDouble(isDouble)
		, mIsEnder(isEnder)
		, mDirectContainer(directContainer)
		, mTitleOverride(titleOverride) {
		int size = mDirectContainer ? mDirectContainer->getContainerSize() : (mIsDouble ? 54 : 27);
		registerSlotCollectionBindings("container_items", size);
	}

	void onOpen(GuiContext* ctx) override {
		ContainerScreenController1021::onOpen(ctx);
		if (!mOpenNotified && !mDirectContainer) {
			setChestOpenState(true);
		}
	}

	void addStaticScreenVars(Json::Value& vars) override {
		if (!mTitleOverride.empty()) {
			vars["$chest_label_text_override"] = mTitleOverride;
		} else if (mIsEnder) {
			vars["$chest_label_text_override"] = "container.enderchest";
		} else if (ChestBlockEntity* pbe = getChestBE(mPrimaryPos); pbe && pbe->hasCustomName()) {
			vars["$chest_label_text_override"] = pbe->getName();
		} else {
			vars["$chest_label_text_override"] = mIsDouble ? "container.chestDouble" : "container.chest";
		}
	}

protected:
	int getChestSize() const {
		if (mDirectContainer) return mDirectContainer->getContainerSize();
		return mIsDouble ? 54 : 27;
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "container_items") {
			if (!mCtx || idx < 0 || idx >= getChestSize()) return ItemInstance();
			if (mDirectContainer) {
				ItemInstance* it = mDirectContainer->getItem(idx);
				return it ? *it : ItemInstance();
			}
			if (mPrimaryPos.x == INT_MIN) {
				if (idx < 27) return mCtx->chests[mPrimaryPos].slots[static_cast<size_t>(idx)];
				return ItemInstance();
			}
			if (idx < 27) {
				if (ChestBlockEntity* pbe = getChestBE(mPrimaryPos)) {
					if (ItemInstance* it = pbe->getItem(idx)) return *it;
				}
			} else if (mIsDouble && idx < 54) {
				if (ChestBlockEntity* sbe = getChestBE(mSecondaryPos)) {
					if (ItemInstance* it = sbe->getItem(idx - 27)) return *it;
				}
			}
			return ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "container_items") {
			if (!mCtx || idx < 0 || idx >= getChestSize()) return;
			if (mDirectContainer) {
				mDirectContainer->setItem(idx, &item);
				return;
			}
			if (mPrimaryPos.x == INT_MIN) {
				if (idx < 27) mCtx->chests[mPrimaryPos].slots[static_cast<size_t>(idx)] = item;
				return;
			}
			if (idx < 27) {
				if (ChestBlockEntity* pbe = getChestBE(mPrimaryPos)) {
					pbe->setItem(idx, item);
					markBlockEntityChunkDirty(mCtx->activeRegion, pbe->getPosition());
				}
			} else if (mIsDouble && idx < 54) {
				if (ChestBlockEntity* sbe = getChestBE(mSecondaryPos)) {
					sbe->setItem(idx - 27, item);
					markBlockEntityChunkDirty(mCtx->activeRegion, sbe->getPosition());
				}
			}
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "container_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			int sz = getChestSize();
			for (int i = 0; i < sz; ++i) targets.push_back({ "container_items", i });
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	std::vector<SlotRef> getCoalesceSources() const override {
		auto out = ContainerScreenController1021::getCoalesceSources();
		int sz = getChestSize();
		for (int i = 0; i < sz; ++i) out.push_back({ "container_items", i });
		return out;
	}

	void onClosingSound() override {
		if (mCtx && !mDirectContainer) {
			const BlockCoordKey& sp = mHasVisualPos ? mVisualPos : mPrimaryPos;
			mCtx->playIndividualSound("chest.closed", sp.x + 0.5f, sp.y + 0.5f, sp.z + 0.5f);
		}
	}

	void returnTemporaryItems() override {
		if (mOpenNotified) {
			setChestOpenState(false);
		}
		ContainerScreenController1021::returnTemporaryItems();
	}

private:
	ChestBlockEntity* getChestBE(const BlockCoordKey& pos) const {
		if (!mCtx || !mCtx->activeRegion || pos.x == INT_MIN) return nullptr;
		BlockEntity* be = mCtx->activeRegion->getBlockEntity(BlockPos(pos.x, pos.y, pos.z));
		return dynamic_cast<ChestBlockEntity*>(be);
	}

	void setChestOpenState(bool opening) {
		if (!mCtx || !mCtx->activeRegion || !mHasVisualPos) return;
		int totalOpen = 0;
		auto updateOne = [&](const BlockCoordKey& key) {
			BlockEntity* be = mCtx->activeRegion->getBlockEntity(BlockPos(key.x, key.y, key.z));
			if (!be) return;
			if (be->getType() == BlockEntityType::Chest || be->getType() == BlockEntityType::EnderChest) {
				auto* chest = static_cast<ChestBlockEntity*>(be);
				if (opening) ++chest->mOpenCount;
				else if (chest->mOpenCount > 0) --chest->mOpenCount;
				totalOpen += chest->mOpenCount;
			}
		};
		updateOne(mVisualPos);
		if (mIsDouble) updateOne(mSecondaryPos);
		if (Block::mTrappedChest) {
			auto updateTrapped = [&](const BlockCoordKey& key) {
				BlockPos bp(key.x, key.y, key.z);
				if (mCtx->activeRegion->getBlockID(bp) == Block::mTrappedChest->mID) {
					static_cast<const ChestBlock*>(Block::mTrappedChest)->updateSignalStrength(*mCtx->activeRegion, bp, totalOpen);
				}
			};
			updateTrapped(mVisualPos);
			if (mIsDouble) updateTrapped(mSecondaryPos);
		}
		mOpenNotified = opening;
	}

	BlockCoordKey mPrimaryPos;
	BlockCoordKey mSecondaryPos;
	BlockCoordKey mVisualPos;
	bool mHasVisualPos = false;
	bool mIsDouble = false;
	bool mIsEnder = false;
	bool mOpenNotified = false;
	Container* mDirectContainer = nullptr;
	std::string mTitleOverride;
};

// ============================================================================
// 3. Redstone Containers (Dispenser, Dropper, Hopper, Hopper Minecart)
// ============================================================================

class RedstoneScreenController1021 : public ContainerScreenController1021 {
public:
	RedstoneScreenController1021(const BlockCoordKey& pos, int slotCount, Container* directContainer)
		: mPos(pos)
		, mSlotCount(slotCount)
		, mDirectContainer(directContainer) {
		registerSlotCollectionBindings("container_items", mSlotCount);
	}

protected:
	Container* resolveContainer() const {
		if (mDirectContainer) return mDirectContainer;
		if (!mCtx || !mCtx->activeRegion) return nullptr;
		BlockEntity* be = mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		return dynamic_cast<Container*>(be);
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "container_items") {
			Container* c = resolveContainer();
			if (c && idx >= 0 && idx < c->getContainerSize()) {
				ItemInstance* it = c->getItem(idx);
				return it ? *it : ItemInstance();
			}
			return ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "container_items") {
			Container* c = resolveContainer();
			if (c && idx >= 0 && idx < c->getContainerSize()) {
				c->setItem(idx, &item);
				if (!mDirectContainer && mCtx && mCtx->activeRegion) {
					markBlockEntityChunkDirty(mCtx->activeRegion, BlockPos(mPos.x, mPos.y, mPos.z));
				}
			}
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "container_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			for (int i = 0; i < mSlotCount; ++i) targets.push_back({ "container_items", i });
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	std::vector<SlotRef> getCoalesceSources() const override {
		auto out = ContainerScreenController1021::getCoalesceSources();
		for (int i = 0; i < mSlotCount; ++i) out.push_back({ "container_items", i });
		return out;
	}

private:
	BlockCoordKey mPos;
	int mSlotCount = 9;
	Container* mDirectContainer = nullptr;
};

// ============================================================================
// 4. Furnace (Classic + Pocket)
// ============================================================================

class FurnaceScreenController1021 : public ContainerScreenController1021 {
public:
	explicit FurnaceScreenController1021(const BlockCoordKey& pos) : mPos(pos) {
		registerSlotCollectionBindings("furnace_ingredient_items", 1);
		registerSlotCollectionBindings("furnace_fuel_items", 1);
		registerSlotCollectionBindings("furnace_output_items", 1);

		bindFloat("#furnace_flame_ratio", [this]() {
			FurnaceBlockEntity* fbe = getFurnace();
			if (!fbe || fbe->mLitTime <= 0) return 1.0f;
			int dur = (fbe->mLitDuration > 0) ? fbe->mLitDuration : FurnaceBlockEntity::BURN_INTERVAL;
			float litFrac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mLitTime) / static_cast<float>(dur)));
			return 1.0f - litFrac;
		});
		bindFloat("#furnace_arrow_ratio", [this]() {
			FurnaceBlockEntity* fbe = getFurnace();
			if (!fbe || fbe->mCookingProgress <= 0) return 1.0f;
			float cookFrac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mCookingProgress) / static_cast<float>(FurnaceBlockEntity::BURN_INTERVAL)));
			return 1.0f - cookFrac;
		});
		bindString("#output_name", [this]() -> std::string {
			ItemInstance preview = getOutputOrPreview();
			return preview.isNull() ? "" : getItemDisplayName(preview);
		});
		bindInt("#output_id", [this]() {
			return encodeItemIdAux(getOutputOrPreview());
		});
	}

protected:
	FurnaceBlockEntity* getFurnace() const {
		if (!mCtx || !mCtx->activeRegion) return nullptr;
		BlockEntity* be = mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		return dynamic_cast<FurnaceBlockEntity*>(be);
	}

	ItemInstance getOutputOrPreview() const {
		FurnaceBlockEntity* fbe = getFurnace();
		if (!fbe) return ItemInstance();
		if (ItemInstance* out = fbe->getItem(FurnaceBlockEntity::SLOT_RESULT); out && !out->isNull()) {
			return *out;
		}
		if (ItemInstance* in = fbe->getItem(FurnaceBlockEntity::SLOT_INPUT); in && !in->isNull()) {
			return FurnaceBlockEntity::getSmeltingResult(*in);
		}
		return ItemInstance();
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "furnace_ingredient_items" || col == "furnace_fuel_items" || col == "furnace_output_items") {
			FurnaceBlockEntity* fbe = getFurnace();
			if (!fbe) return ItemInstance();
			int slot = (col == "furnace_ingredient_items") ? FurnaceBlockEntity::SLOT_INPUT
			         : (col == "furnace_fuel_items" ? FurnaceBlockEntity::SLOT_FUEL : FurnaceBlockEntity::SLOT_RESULT);
			ItemInstance* it = fbe->getItem(slot);
			return it ? *it : ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "furnace_ingredient_items" || col == "furnace_fuel_items" || col == "furnace_output_items") {
			FurnaceBlockEntity* fbe = getFurnace();
			if (!fbe) return;
			int slot = (col == "furnace_ingredient_items") ? FurnaceBlockEntity::SLOT_INPUT
			         : (col == "furnace_fuel_items" ? FurnaceBlockEntity::SLOT_FUEL : FurnaceBlockEntity::SLOT_RESULT);
			fbe->setItem(slot, item);
			if (mCtx && mCtx->activeRegion) {
				markBlockEntityChunkDirty(mCtx->activeRegion, fbe->getPosition());
			}
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& item) const override {
		if (col == "furnace_output_items") return false;
		if (col == "furnace_fuel_items") return isValidFuelItem(item);
		return true;
	}

	bool isOutputSlot(const std::string& col, int /*idx*/) const override {
		return col == "furnace_output_items";
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "furnace_ingredient_items" || src.col == "furnace_fuel_items" || src.col == "furnace_output_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			if (!FurnaceBlockEntity::getSmeltingResult(item).isNull()) {
				targets.push_back({ "furnace_ingredient_items", 0 });
			}
			if (isValidFuelItem(item)) {
				targets.push_back({ "furnace_fuel_items", 0 });
			}
			if (targets.empty()) {
				targets.push_back({ "furnace_ingredient_items", 0 });
			}
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

private:
	BlockCoordKey mPos;
};

// ============================================================================
// 5. Anvil (Classic + Pocket)
// ============================================================================

class AnvilScreenController1021 : public ContainerScreenController1021 {
public:
	explicit AnvilScreenController1021(const BlockCoordKey& pos) : mPos(pos) {
		registerSlotCollectionBindings("anvil_input_items", 1);
		registerSlotCollectionBindings("anvil_material_items", 1);
		registerSlotCollectionBindings("anvil_result_items", 1);

		bindString("#cost_text", [this]() -> std::string {
			if (mTooExpensive) {
				std::string loc = I18n::get("container.repair.expensive");
				return (loc != "container.repair.expensive") ? loc : "Too Expensive!";
			}
			if (mLevelCost <= 0 || mOutput.isNull()) return "";
			std::string fmt = I18n::get("container.repair.cost", { std::to_string(mLevelCost) });
			return (fmt != "container.repair.cost") ? fmt : ("Enchantment Cost: " + std::to_string(mLevelCost));
		});
		bindBool("#cost_text_green", [this]() {
			if (mTooExpensive || mLevelCost <= 0 || mOutput.isNull()) return false;
			return mCtx && (mCtx->isCreative || mCtx->xpLevel >= mLevelCost);
		});
		bindBool("#cost_text_red", [this]() {
			if (mTooExpensive) return true;
			if (mLevelCost <= 0 || mOutput.isNull()) return false;
			return !(mCtx && (mCtx->isCreative || mCtx->xpLevel >= mLevelCost));
		});
		bindBool("#cross_out_icon", [this]() {
			if (mTooExpensive) return true;
			return !mInputA.isNull() && !mInputB.isNull() && mOutput.isNull();
		});
		bindString("#text_box_item_name", [this]() { return mRenameText; });
		bindString("#text_box_name", [this]() { return mRenameText; });
		bindBool("#text_box_enabled", [this]() { return !mInputA.isNull(); });

		auto onRename = [this](UIControl&, const std::string& text, bool /*finished*/) {
			mRenameText = text;
			updateRepairOutput();
		};
		registerTextEditHandler("#text_box_item_name", onRename);
		registerTextEditHandler("#text_box_name", onRename);
		registerTextEditHandler("text_edit_control", onRename);
	}

	void onOpen(GuiContext* ctx) override {
		ContainerScreenController1021::onOpen(ctx);
		mInputA.setNull();
		mInputB.setNull();
		mOutput.setNull();
		mRenameText.clear();
		mLevelCost = 0;
		mMaterialCost = 0;
		mTooExpensive = false;
	}

protected:
	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "anvil_input_items" && idx == 0) return mInputA;
		if (col == "anvil_material_items" && idx == 0) return mInputB;
		if (col == "anvil_result_items" && idx == 0) return mOutput;
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "anvil_input_items" && idx == 0) {
			bool wasNull = mInputA.isNull();
			mInputA = item;
			if (mInputA.isNull()) {
				mRenameText.clear();
			} else if (wasNull) {
				mRenameText = mInputA.hasCustomHoverName() ? mInputA.getCustomName() : getItemDisplayName(mInputA);
			}
			return;
		}
		if (col == "anvil_material_items" && idx == 0) {
			mInputB = item;
			return;
		}
		if (col == "anvil_result_items" && idx == 0) {
			mOutput = item;
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& /*item*/) const override {
		return col != "anvil_result_items";
	}

	bool isOutputSlot(const std::string& col, int /*idx*/) const override {
		return col == "anvil_result_items";
	}

	void onSlotChanged(const std::string& col, int /*idx*/) override {
		if (col == "anvil_input_items" || col == "anvil_material_items") {
			updateRepairOutput();
		}
	}

	bool onOutputTaken(const std::string& col, int /*idx*/, bool shiftClick, int /*button*/) override {
		if (col != "anvil_result_items" || !mCtx) return false;
		if (mOutput.isNull() || mTooExpensive) return false;
		if (!mCtx->isCreative && mCtx->xpLevel < mLevelCost) return false;

		bool took = false;
		if (shiftClick) {
			ItemInstance copy(mOutput);
			if (moveIntoPlayerInventory(copy) && copy.isNull()) {
				took = true;
			}
		} else if (mCursorItem.isNull()) {
			mCursorItem = mOutput;
			took = true;
		} else if (canItemsStackTogether(mCursorItem, mOutput) &&
		           static_cast<int>(mCursorItem.getStackSize()) + static_cast<int>(mOutput.getStackSize()) <= mCursorItem.getMaxStackSize()) {
			mCursorItem.add(static_cast<int>(mOutput.getStackSize()));
			took = true;
		}
		if (!took) return false;

		if (!mCtx->isCreative) {
			mCtx->xpLevel = std::max(0, mCtx->xpLevel - mLevelCost);
			if (mCtx->localPlayer) mCtx->localPlayer->addLevels(-mLevelCost);
		}
		mInputA.setNull();
		if (!mInputB.isNull()) {
			int consume = std::max(1, mMaterialCost);
			mInputB.remove(consume);
			if (mInputB.getStackSize() <= 0) mInputB.setNull();
		}
		mOutput.setNull();
		mRenameText.clear();
		mLevelCost = 0;
		mMaterialCost = 0;
		mTooExpensive = false;

		bool anvilBroken = false;
		if (!mCtx->isCreative && mCtx->activeRegion && Block::mAnvil) {
			BlockPos bp(mPos.x, mPos.y, mPos.z);
			FullBlock fb = mCtx->activeRegion->getBlockAndData(bp);
			if (fb.id == Block::mAnvil->mID && Math::random() < 0.12f) {
				int stage = (fb.data >> 2) + 1;
				if (stage >= 3) {
					mCtx->activeRegion->removeBlock(bp);
					mCtx->playIndividualSound("anvil.break", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
					anvilBroken = true;
				} else {
					DataID newData = static_cast<DataID>((fb.data & 3) | (stage << 2));
					mCtx->activeRegion->setBlockAndData(bp, FullBlock(fb.id, newData), Block::UPDATE_ALL);
				}
			}
		}
		if (!anvilBroken) {
			mCtx->playIndividualSound("anvil.use", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
		} else {
			closeContainer();
		}
		return true;
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "anvil_input_items" || src.col == "anvil_material_items" || src.col == "anvil_result_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			if (mInputA.isNull()) targets.push_back({ "anvil_input_items", 0 });
			else targets.push_back({ "anvil_material_items", 0 });
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	void returnTemporaryItems() override {
		if (mCtx) {
			returnOrDropItem(mCtx, mInputA);
			returnOrDropItem(mCtx, mInputB);
		}
		mOutput.setNull();
		ContainerScreenController1021::returnTemporaryItems();
	}

private:
	void updateRepairOutput() {
		mOutput.setNull();
		mLevelCost = 0;
		mMaterialCost = 0;
		mTooExpensive = false;
		if (mInputA.isNull() || mInputA.getStackSize() <= 0) return;

		ItemInstance res(mInputA);
		int costA = mInputA.getBaseRepairCost();
		int costB = mInputB.isNull() ? 0 : mInputB.getBaseRepairCost();
		int cost = 0;
		bool onlyRename = true;
		bool changed = false;

		if (!mInputB.isNull() && mInputB.getStackSize() > 0) {
			if (mInputA.getStackSize() != 1) return;
			onlyRename = false;
			bool isBook = (Item::mEnchanted_book && mInputB.getItem() == Item::mEnchanted_book && mInputB.isEnchanted());
			if (isBook) {
				int enchCost = 0;
				int applied = mergeItemEnchantsAnvil(res, mInputB, true, enchCost);
				if (applied == 0) return;
				cost += enchCost;
				mMaterialCost = 1;
				changed = true;
			} else if (res.getItem() == mInputB.getItem() && res.getMaxDamage() > 0) {
				int maxD = res.getMaxDamage();
				int remA = std::max(0, maxD - static_cast<int>(res.getAuxValue()));
				int remB = std::max(0, maxD - static_cast<int>(mInputB.getAuxValue()));
				int nextDmg = std::max(0, maxD - (remA + remB + maxD * 12 / 100));
				if (nextDmg < static_cast<int>(res.getAuxValue())) {
					res.setAuxValue(static_cast<short>(nextDmg));
					cost += 2;
					changed = true;
				}
				int enchCost = 0;
				int applied = mergeItemEnchantsAnvil(res, mInputB, false, enchCost);
				if (applied > 0) {
					cost += enchCost;
					changed = true;
				} else if (!changed) {
					return;
				}
				mMaterialCost = 1;
			} else if (res.getMaxDamage() > 0 && res.getAuxValue() > 0 && res.getItem() &&
			           const_cast<Item*>(res.getItem())->isValidRepairItem(res, mInputB)) {
				int step = std::max(1, res.getMaxDamage() / 4);
				int dmg = static_cast<int>(res.getAuxValue());
				int used = 0;
				int maxUse = std::min(4, static_cast<int>(mInputB.getStackSize()));
				while (dmg > 0 && used < maxUse) {
					dmg = std::max(0, dmg - step);
					++used;
				}
				if (used == 0) return;
				res.setAuxValue(static_cast<short>(dmg));
				cost += used;
				mMaterialCost = used;
				changed = true;
			} else {
				return;
			}
		}

		std::string defaultName = mInputA.getItem() ? getItemDisplayName(mInputA) : "";
		std::string curName = mInputA.hasCustomHoverName() ? mInputA.getCustomName() : defaultName;
		if (mRenameText != curName) {
			if (mRenameText.empty() && mInputA.hasCustomHoverName()) {
				res.resetHoverName();
				cost += 1;
				changed = true;
			} else if (!mRenameText.empty() && mRenameText != defaultName) {
				res.setCustomName(mRenameText);
				cost += 1;
				changed = true;
			}
		}

		if (!changed) return;

		int totalCost = costA + costB + cost;
		if (onlyRename && totalCost >= 40) totalCost = 39;
		bool isCreative = mCtx && mCtx->isCreative;
		if (totalCost >= 40 && !isCreative) {
			mTooExpensive = true;
			mLevelCost = totalCost;
			mOutput.setNull();
			return;
		}
		if (!onlyRename) {
			res.setRepairCost(std::max(costA, costB) * 2 + 1);
		}
		mOutput = res;
		mLevelCost = totalCost;
	}

	BlockCoordKey mPos;
	ItemInstance mInputA;
	ItemInstance mInputB;
	ItemInstance mOutput;
	std::string mRenameText;
	int mLevelCost = 0;
	int mMaterialCost = 0;
	bool mTooExpensive = false;
};

// ============================================================================
// 6. Enchanting Table (Classic immediate + Pocket select-then-confirm)
// ============================================================================

class EnchantingScreenController1021 : public ContainerScreenController1021 {
public:
	explicit EnchantingScreenController1021(const BlockCoordKey& pos) : mPos(pos) {
		registerSlotCollectionBindings("enchanting_input_items", 1);
		registerSlotCollectionBindings("enchanting_lapis_items", 1);

		bindBool("#open", [this]() { return !mItemSlot.isNull() && !mItemSlot.isEnchanted(); });

		// #enchant_buttons collection (3 offers)
		bindStringForCollection("#enchant_buttons", "#cost", [this](int idx) -> std::string {
			if (idx < 0 || idx >= 3 || mCosts[idx] <= 0) return "";
			return std::to_string(mCosts[idx]);
		});
		bindStringForCollection("#enchant_buttons", "#runes", [this](int idx) -> std::string {
			if (idx < 0 || idx >= 3 || mOffers[idx] < 0) return "";
			return mOfferRunes[idx];
		});
		bindStringForCollection("#enchant_buttons", "#hover_text", [this](int idx) {
			return formatOfferHint(idx);
		});
		bindBoolForCollection("#enchant_buttons", "#selectable_button_visibility", [this](int idx) {
			return canSelectOffer(idx);
		});
		bindBoolForCollection("#enchant_buttons", "#selectable_dust_is_visible", [this](int idx) {
			return canSelectOffer(idx);
		});
		bindBoolForCollection("#enchant_buttons", "#unselectable_button_visibility", [this](int idx) {
			return idx >= 0 && idx < 3 && mOffers[idx] >= 0 && !canSelectOffer(idx);
		});
		bindBoolForCollection("#enchant_buttons", "#unselectable_dust_is_visible", [this](int idx) {
			return idx >= 0 && idx < 3 && mOffers[idx] >= 0 && !canSelectOffer(idx);
		});
		bindBoolForCollection("#enchant_buttons", "#show_selected_button_highlight", [this](int idx) {
			return idx >= 0 && idx < 3 && idx == mSelectedOffer && mOffers[idx] >= 0;
		});

		// Pocket confirm panel bindings
		bindBool("#active_enchant", [this]() {
			return mSelectedOffer >= 0 && canSelectOffer(mSelectedOffer);
		});
		bindBool("#inactive_enchant", [this]() {
			return !(mSelectedOffer >= 0 && canSelectOffer(mSelectedOffer));
		});
		bindInt("#input_item_id", [this]() {
			return encodeItemIdAux(mItemSlot);
		});
		bindInt("#output_item_id", [this]() {
			if (mSelectedOffer < 0 || mItemSlot.isNull()) return 0;
			if (Item::mBook && mItemSlot.getItem() == Item::mBook && Item::mEnchanted_book) {
				return (Item::mEnchanted_book->getId() << 16);
			}
			return encodeItemIdAux(mItemSlot);
		});
		bindString("#enchant_hint", [this]() -> std::string {
			if (mSelectedOffer >= 0 && mSelectedOffer < 3 && mOffers[mSelectedOffer] >= 0) {
				return formatOfferHint(mSelectedOffer);
			}
			return "";
		});
		bindString("#player_level_info", [this]() -> std::string {
			if (!mCtx) return "";
			if (mCtx->isCreative) return "";
			return std::to_string(mCtx->xpLevel);
		});
		bindJson("#player_level_color", [this]() {
			Json::Value arr(Json::arrayValue);
			bool ok = (mSelectedOffer < 0) || canSelectOffer(mSelectedOffer);
			if (ok) {
				arr.append(0.5); arr.append(1.0); arr.append(0.125); arr.append(1.0);
			} else {
				arr.append(1.0); arr.append(0.35); arr.append(0.35); arr.append(1.0);
			}
			return arr;
		});

		// Offer button handlers: Classic uses button.menu_ok (immediate), Pocket uses button.menu_select/ok (select) + button.enchant (confirm)
		auto onOfferClick = [this](UIControl& ctrl, UIPropertyBag&) {
			if (ctrl.inheritedCollectionName != "#enchant_buttons") return;
			int idx = ctrl.inheritedCollectionIndex;
			if (idx < 0 || idx >= 3 || mOffers[idx] < 0) return;
			if (isPocketLayout()) {
				mSelectedOffer = idx;
				playPop();
			} else {
				if (applyEnchant(idx)) {
					mSelectedOffer = -1;
				}
			}
		};
		registerButtonClickHandler("button.menu_ok", onOfferClick);
		registerButtonClickHandler("button.menu_select", onOfferClick);
		registerButtonClickHandler("button.enchant", [this](UIControl&, UIPropertyBag&) {
			if (mSelectedOffer >= 0 && applyEnchant(mSelectedOffer)) {
				mSelectedOffer = -1;
			}
		});
	}

	void onOpen(GuiContext* ctx) override {
		ContainerScreenController1021::onOpen(ctx);
		mItemSlot.setNull();
		mLapisSlot.setNull();
		mSelectedOffer = -1;
		refreshOffers();
	}

protected:
	bool isPocketLayout() const {
		return mCtx && mCtx->options && mCtx->options->is1021PocketProfile();
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "enchanting_input_items" && idx == 0) return mItemSlot;
		if (col == "enchanting_lapis_items" && idx == 0) return mLapisSlot;
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "enchanting_input_items" && idx == 0) {
			mItemSlot = item;
			return;
		}
		if (col == "enchanting_lapis_items" && idx == 0) {
			mLapisSlot = item;
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& item) const override {
		if (col == "enchanting_lapis_items") return isLapisItem(item);
		return true;
	}

	int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "enchanting_input_items") return 1;
		return ContainerScreenController1021::getSlotMaxStackSize(col, idx, item);
	}

	void onSlotChanged(const std::string& col, int /*idx*/) override {
		if (col == "enchanting_input_items") {
			mSelectedOffer = -1;
			refreshOffers();
		}
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "enchanting_input_items" || src.col == "enchanting_lapis_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			if (isLapisItem(item)) {
				targets.push_back({ "enchanting_lapis_items", 0 });
			} else if (mItemSlot.isNull() && item.getEnchantValue() >= 1 && !item.isEnchanted()) {
				targets.push_back({ "enchanting_input_items", 0 });
			}
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	void updateCustomHover(UIControl* hit) override {
		mCustomHoverText.clear();
		if (hit && hit->inheritedCollectionName == "#enchant_buttons" &&
		    hit->inheritedCollectionIndex >= 0 && hit->inheritedCollectionIndex < 3) {
			mCustomHoverText = formatOfferHint(hit->inheritedCollectionIndex);
		}
	}

	void returnTemporaryItems() override {
		if (mCtx) {
			returnOrDropItem(mCtx, mItemSlot);
			returnOrDropItem(mCtx, mLapisSlot);
		}
		ContainerScreenController1021::returnTemporaryItems();
	}

private:
	int getLapisCount() const {
		return isLapisItem(mLapisSlot) ? static_cast<int>(mLapisSlot.getStackSize()) : 0;
	}

	bool canSelectOffer(int idx) const {
		if (idx < 0 || idx >= 3 || mOffers[idx] < 0 || mOfferEnchants[idx].empty() || !mCtx) return false;
		if (mCtx->isCreative) return true;
		return mCtx->xpLevel >= mCosts[idx] && getLapisCount() >= (idx + 1);
	}

	std::string formatOfferHint(int idx) const {
		if (idx < 0 || idx >= 3 || mOffers[idx] < 0 || mOfferNames[idx].empty()) return "";
		std::string hint = mOfferNames[idx] + " ... ?";
		if (mCtx && !mCtx->isCreative) {
			hint += "\nLapis Lazuli: " + std::to_string(idx + 1) + " | Min Level: " + std::to_string(mCosts[idx]);
		}
		return hint;
	}

	int countBookshelves() const {
		if (!mCtx || !mCtx->activeRegion || !Block::mBookshelf) return 0;
		BlockSource& reg = *mCtx->activeRegion;
		const BlockID shelfId = Block::mBookshelf->mID;
		int count = 0;
		for (int dz = -1; dz <= 1; ++dz) {
			for (int dx = -1; dx <= 1; ++dx) {
				if (dx == 0 && dz == 0) continue;
				if (reg.isEmptyBlock(mPos.x + dx, mPos.y, mPos.z + dz) &&
				    reg.isEmptyBlock(mPos.x + dx, mPos.y + 1, mPos.z + dz)) {
					for (int dy = 0; dy <= 1; ++dy) {
						if (reg.getBlockID(mPos.x + dx * 2, mPos.y + dy, mPos.z + dz * 2) == shelfId) ++count;
						if (dx != 0 && dz != 0) {
							if (reg.getBlockID(mPos.x + dx * 2, mPos.y + dy, mPos.z + dz) == shelfId) ++count;
							if (reg.getBlockID(mPos.x + dx, mPos.y + dy, mPos.z + dz * 2) == shelfId) ++count;
						}
					}
				}
			}
		}
		return std::min(15, count);
	}

	void refreshOffers() {
		for (int i = 0; i < 3; ++i) {
			mCosts[i] = 0;
			mOffers[i] = -1;
			mOfferNames[i].clear();
			mOfferEnchants[i].clear();
			mOfferRunes[i].clear();
		}
		if (mItemSlot.isNull() || mItemSlot.getStackSize() != 1 || mItemSlot.isEnchanted() || mItemSlot.getEnchantValue() < 1) {
			return;
		}

		int shelves = countBookshelves();
		uint32_t seed = mCtx ? mCtx->enchantSeed : 0x1337BEEFu;
		int base = (lcgNextInt(seed, 8) + 1) + (shelves >> 1) + lcgNextInt(seed, shelves + 1);
		mCosts[0] = std::max(base / 3, 1);
		mCosts[1] = (base * 2) / 3 + 1;
		mCosts[2] = std::max(base, shelves * 2);

		int enchVal = mItemSlot.getEnchantValue();
		bool isBook = (Item::mBook && mItemSlot.getItem() == Item::mBook);

		for (int slot = 0; slot < 3; ++slot) {
			uint32_t slotSeed = seed ^ static_cast<uint32_t>((slot + 1) * 0x9e3779b9u);
			mOfferRunes[slot] = generateSgaRunes(slotSeed);
			int modLvl = mCosts[slot] + 1 + lcgNextInt(slotSeed, enchVal / 4 + 1) + lcgNextInt(slotSeed, enchVal / 4 + 1);
			float amp = 1.0f + (lcgNextFloat(slotSeed) + lcgNextFloat(slotSeed) - 1.0f) * 0.15f;
			modLvl = std::max(1, static_cast<int>(std::round(static_cast<float>(modLvl) * amp)));

			auto pickOne = [&](int lvl, const std::vector<std::pair<int, int>>& already) -> std::pair<int, int> {
				std::vector<std::pair<int, int>> filtered;
				int totalW = 0;
				for (const auto& m : kEnchantMetas) {
					if (m.id == 25 || m.id == 26) continue;
					if (!isBook && !canApplyEnchantToItem(m.id, mItemSlot)) continue;
					int chosenLvl = 0;
					for (int l = m.maxLevel; l >= 1; --l) {
						int minC = m.minCostBase + (l - 1) * m.minCostStep;
						int maxC = minC + m.span;
						if (lvl >= minC && lvl <= maxC) { chosenLvl = l; break; }
					}
					if (chosenLvl <= 0) continue;
					bool ok = true;
					for (const auto& ex : already) {
						if (ex.first == m.id || !areEnchantsCompatible(ex.first, m.id)) { ok = false; break; }
					}
					if (ok) {
						filtered.push_back({ m.id, chosenLvl });
						totalW += std::max(1, 12 / m.weight);
					}
				}
				if (filtered.empty() || totalW <= 0) return { -1, 0 };
				int r = lcgNextInt(slotSeed, totalW);
				for (const auto& c : filtered) {
					const EnchantMeta* em = findEnchantMeta(c.first);
					int w = em ? std::max(1, 12 / em->weight) : 1;
					if (r < w) return c;
					r -= w;
				}
				return filtered.front();
			};

			auto first = pickOne(modLvl, {});
			if (first.first < 0) continue;
			mOfferEnchants[slot].push_back(first);
			mOffers[slot] = first.first;
			mOfferNames[slot] = getEnchantDisplayName(first.first);
			if (!(first.first == 16 || first.first == 21 || first.first == 22 || first.first == 8)) {
				mOfferNames[slot] += " " + romanNumeral(first.second);
			}
			while (lcgNextInt(slotSeed, 50) <= modLvl) {
				modLvl /= 2;
				auto extra = pickOne(modLvl, mOfferEnchants[slot]);
				if (extra.first < 0) break;
				mOfferEnchants[slot].push_back(extra);
			}
		}
	}

	bool applyEnchant(int idx) {
		if (!canSelectOffer(idx) || !mCtx) return false;
		if (Item::mBook && mItemSlot.getItem() == Item::mBook && Item::mEnchanted_book) {
			mItemSlot = ItemInstance(Item::mEnchanted_book, 1, 0);
		}
		Unique<CompoundTag> ud = mItemSlot.hasUserData() ? mItemSlot.getUserData()->clone() : make_unique<CompoundTag>("tag");
		auto enchList = make_unique<ListTag>(ItemInstance::TAG_ENCHANTS);
		for (const auto& ep : mOfferEnchants[idx]) {
			auto et = make_unique<CompoundTag>();
			et->putShort("id", static_cast<short>(ep.first));
			et->putShort("lvl", static_cast<short>(ep.second));
			enchList->add(std::move(et));
		}
		ud->put(ItemInstance::TAG_ENCHANTS, std::move(enchList));
		mItemSlot.setUserData(std::move(ud));

		nextLcg(mCtx->enchantSeed);
		if (!mCtx->isCreative) {
			int lvlCost = idx + 1;
			mCtx->xpLevel = std::max(0, mCtx->xpLevel - lvlCost);
			if (mCtx->localPlayer) mCtx->localPlayer->addLevels(-lvlCost);
			mLapisSlot.remove(lvlCost);
			if (mLapisSlot.getStackSize() <= 0) mLapisSlot.setNull();
		}
		refreshOffers();
		mCtx->playIndividualSound("orb", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
		return true;
	}

	BlockCoordKey mPos;
	ItemInstance mItemSlot;
	ItemInstance mLapisSlot;
	int mSelectedOffer = -1;
	int mCosts[3] = { 0, 0, 0 };
	int mOffers[3] = { -1, -1, -1 };
	std::string mOfferNames[3];
	std::string mOfferRunes[3];
	std::vector<std::pair<int, int>> mOfferEnchants[3];
};

// ============================================================================
// 7. Brewing Stand (Classic + Pocket)
// ============================================================================

class BrewingStandScreenController1021 : public ContainerScreenController1021 {
public:
	explicit BrewingStandScreenController1021(const BlockCoordKey& pos) : mPos(pos) {
		registerSlotCollectionBindings("brewing_input_item", 1);
		registerSlotCollectionBindings("brewing_result_items", 3);

		bindBoolForCollection("brewing_result_items", "#empty_bottle_image_visible", [this](int idx) {
			BrewingStandBlockEntity* be = getStand();
			if (!be || idx < 0 || idx >= 3) return true;
			ItemInstance* it = be->getItem(idx + 1);
			return !it || it->isNull();
		});

		bindFloat("#brewing_arrow_ratio", [this]() {
			BrewingStandBlockEntity* be = getStand();
			if (!be) return 1.0f;
			int bt = be->getBrewTime();
			if (bt <= 0) return 1.0f;
			return std::max(0.0f, std::min(1.0f, static_cast<float>(bt) / static_cast<float>(BrewingStandBlockEntity::BREW_TIME)));
		});

		bindFloat("#brewing_bubbles_ratio", [this]() {
			BrewingStandBlockEntity* be = getStand();
			if (!be) return 1.0f;
			int bt = be->getBrewTime();
			if (bt <= 0) return 1.0f;
			static const int kBubbleLengths[7] = { 29, 24, 20, 16, 11, 6, 0 };
			int len = kBubbleLengths[(bt / 2) % 7];
			return std::max(0.0f, std::min(1.0f, 1.0f - static_cast<float>(len) / 29.0f));
		});
	}

protected:
	BrewingStandBlockEntity* getStand() const {
		if (!mCtx || !mCtx->activeRegion) return nullptr;
		BlockEntity* raw = mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		return (raw && raw->isType(BlockEntityType::BrewingStand)) ? static_cast<BrewingStandBlockEntity*>(raw) : nullptr;
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "brewing_input_item" && idx == 0) {
			BrewingStandBlockEntity* be = getStand();
			ItemInstance* it = be ? be->getItem(0) : nullptr;
			return it ? *it : ItemInstance();
		}
		if (col == "brewing_result_items" && idx >= 0 && idx < 3) {
			BrewingStandBlockEntity* be = getStand();
			ItemInstance* it = be ? be->getItem(idx + 1) : nullptr;
			return it ? *it : ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "brewing_input_item" && idx == 0) {
			if (BrewingStandBlockEntity* be = getStand()) {
				be->setItem(0, &item);
				notifyStand(be);
			}
			return;
		}
		if (col == "brewing_result_items" && idx >= 0 && idx < 3) {
			if (BrewingStandBlockEntity* be = getStand()) {
				be->setItem(idx + 1, &item);
				notifyStand(be);
			}
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& item) const override {
		if (col == "brewing_input_item") return PotionBrewing::isIngredient(item);
		if (col == "brewing_result_items") return isValidBrewingBottle(item);
		return true;
	}

	int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "brewing_result_items") return 1;
		return ContainerScreenController1021::getSlotMaxStackSize(col, idx, item);
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "brewing_input_item" || src.col == "brewing_result_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			if (PotionBrewing::isIngredient(item)) {
				targets.push_back({ "brewing_input_item", 0 });
			}
			if (isValidBrewingBottle(item)) {
				for (int i = 0; i < 3; ++i) targets.push_back({ "brewing_result_items", i });
			}
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

private:
	void notifyStand(BrewingStandBlockEntity* be) const {
		if (be && mCtx && mCtx->activeRegion) {
			be->onChanged(*mCtx->activeRegion);
			markBlockEntityChunkDirty(mCtx->activeRegion, be->getPosition());
		}
	}

	BlockCoordKey mPos;
};

// ============================================================================
// 8. Beacon (Classic + Pocket, 9 Named Button Collections)
// ============================================================================

class BeaconScreenController1021 : public ContainerScreenController1021 {
public:
	explicit BeaconScreenController1021(const BlockCoordKey& pos) : mPos(pos) {
		registerSlotCollectionBindings("beacon_payment_items", 1);
		registerBeaconEffectBindings();
	}

	void onOpen(GuiContext* ctx) override {
		ContainerScreenController1021::onOpen(ctx);
		mSelectedPrimary = 0;
		mSelectedSecondary = 0;
		if (BeaconBlockEntity* be = getBeacon()) {
			mSelectedPrimary = be->getPrimaryEffect();
			mSelectedSecondary = be->getSecondaryEffect();
		}
	}

protected:
	BeaconBlockEntity* getBeacon() const {
		if (!mCtx || !mCtx->activeRegion) return nullptr;
		BlockEntity* raw = mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		return (raw && raw->isType(BlockEntityType::Beacon)) ? static_cast<BeaconBlockEntity*>(raw) : nullptr;
	}

	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (col == "beacon_payment_items" && idx == 0) {
			BeaconBlockEntity* be = getBeacon();
			ItemInstance* it = be ? be->getItem(0) : nullptr;
			return it ? *it : ItemInstance();
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (col == "beacon_payment_items" && idx == 0) {
			if (BeaconBlockEntity* be = getBeacon()) {
				be->setItem(0, &item);
				if (mCtx && mCtx->activeRegion) {
					markBlockEntityChunkDirty(mCtx->activeRegion, be->getPosition());
				}
			}
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& item) const override {
		if (col == "beacon_payment_items") return BeaconBlockEntity::isPaymentItem(item);
		return true;
	}

	int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "beacon_payment_items") return 1;
		return ContainerScreenController1021::getSlotMaxStackSize(col, idx, item);
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "beacon_payment_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col) && BeaconBlockEntity::isPaymentItem(item)) {
			targets.push_back({ "beacon_payment_items", 0 });
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	void updateCustomHover(UIControl* hit) override {
		mCustomHoverText.clear();
		if (!hit || hit->inheritedCollectionName.empty()) return;
		const std::string& col = hit->inheritedCollectionName;
		if (col == "speed") mCustomHoverText = "Speed";
		else if (col == "haste") mCustomHoverText = "Haste";
		else if (col == "resist") mCustomHoverText = "Resistance";
		else if (col == "jump") mCustomHoverText = "Jump Boost";
		else if (col == "strength") mCustomHoverText = "Strength";
		else if (col == "regen") mCustomHoverText = "Regeneration";
		else if (col == "extra") mCustomHoverText = "Primary Power II";
		else if (col == "confirm") mCustomHoverText = "Confirm";
		else if (col == "cancel") mCustomHoverText = "Cancel";
	}

	void returnTemporaryItems() override {
		if (BeaconBlockEntity* be = getBeacon()) {
			if (ItemInstance* pay = be->getItem(0); pay && !pay->isNull()) {
				ItemInstance copy(*pay);
				returnOrDropItem(mCtx, copy);
				be->setItem(0, nullptr);
			}
		}
		ContainerScreenController1021::returnTemporaryItems();
	}

private:
	struct BeaconBtnSpec {
		const char* name;
		int tier;
		int effId; // >0 primary/regen, -1 = extra primary II
		const char* label;
	};

	bool canConfirmBeacon() const {
		BeaconBlockEntity* be = getBeacon();
		if (!be) return false;
		ItemInstance* pay = be->getItem(0);
		return be->getLevels() > 0 && mSelectedPrimary > 0 &&
		       pay && !pay->isNull() && BeaconBlockEntity::isPaymentItem(*pay) &&
		       (mSelectedPrimary != be->getPrimaryEffect() || mSelectedSecondary != be->getSecondaryEffect());
	}

	void selectBeaconButton(const std::string& name) {
		BeaconBlockEntity* be = getBeacon();
		int levels = be ? be->getLevels() : 0;
		if (name == "confirm") {
			if (canConfirmBeacon() && be && mCtx && mCtx->activeRegion) {
				be->removeItem(0, 1);
				be->setPrimaryEffect(mSelectedPrimary);
				be->setSecondaryEffect(mSelectedSecondary);
				be->applyImmediate(*mCtx->activeRegion);
				markBlockEntityChunkDirty(mCtx->activeRegion, be->getPosition());
				closeContainer();
			}
			return;
		}
		if (name == "cancel") {
			closeContainer();
			return;
		}

		static const BeaconBtnSpec kSpecs[7] = {
			{ "speed",    1, 1,  "Speed" },
			{ "haste",    1, 3,  "Haste" },
			{ "resist",   2, 11, "Resistance" },
			{ "jump",     2, 8,  "Jump Boost" },
			{ "strength", 3, 5,  "Strength" },
			{ "regen",    4, 10, "Regeneration" },
			{ "extra",    4, -1, "Primary Power II" }
		};
		for (int i = 0; i < 7; ++i) {
			if (name == kSpecs[i].name) {
				if (levels < kSpecs[i].tier) return;
				if (i < 5) {
					if (mSelectedSecondary == mSelectedPrimary) mSelectedSecondary = kSpecs[i].effId;
					mSelectedPrimary = kSpecs[i].effId;
				} else if (i == 5) {
					mSelectedSecondary = (mSelectedSecondary == 10) ? 0 : 10;
				} else if (mSelectedPrimary > 0) {
					mSelectedSecondary = (mSelectedSecondary == mSelectedPrimary) ? 0 : mSelectedPrimary;
				}
				return;
			}
		}
	}

	void registerBeaconEffectBindings() {
		static const BeaconBtnSpec kSpecs[7] = {
			{ "speed",    1, 1,  "Speed" },
			{ "haste",    1, 3,  "Haste" },
			{ "resist",   2, 11, "Resistance" },
			{ "jump",     2, 8,  "Jump Boost" },
			{ "strength", 3, 5,  "Strength" },
			{ "regen",    4, 10, "Regeneration" },
			{ "extra",    4, -1, "Primary Power II" }
		};

		for (int i = 0; i < 7; ++i) {
			std::string cname = kSpecs[i].name;
			int tier = kSpecs[i].tier;
			int effId = kSpecs[i].effId;
			std::string label = kSpecs[i].label;

			auto isUnlocked = [this, tier, effId]() {
				BeaconBlockEntity* be = getBeacon();
				int lv = be ? be->getLevels() : 0;
				if (lv < tier) return false;
				if (effId == -1) return mSelectedPrimary > 0;
				return true;
			};
			auto isSelected = [this, effId]() {
				if (effId == 10) return mSelectedSecondary == 10;
				if (effId == -1) return mSelectedPrimary > 0 && mSelectedSecondary == mSelectedPrimary;
				return mSelectedPrimary == effId;
			};

			bindBoolForCollection(cname, "#active", [isUnlocked, isSelected](int) { return isUnlocked() && !isSelected(); });
			bindBoolForCollection(cname, "#inactive", [isUnlocked](int) { return !isUnlocked(); });
			bindBoolForCollection(cname, "#selected", [isUnlocked, isSelected](int) { return isUnlocked() && isSelected(); });
			bindBoolForCollection(cname, "#button_visible", [effId, this](int) {
				if (effId == -1) return mSelectedPrimary > 0;
				return true;
			});
			bindStringForCollection(cname, "#button_hover", [label](int) { return label; });
			bindBoolForCollection(cname, "#extra_image_selection", [this, effId](int) {
				return effId > 0 && effId != 10 && mSelectedPrimary == effId;
			});

			registerToggleChangeHandler(cname, [this, cname](UIControl&, bool) {
				selectBeaconButton(cname);
			});
		}

		// Confirm & Cancel collections
		bindBoolForCollection("confirm", "#active", [this](int) { return canConfirmBeacon(); });
		bindBoolForCollection("confirm", "#inactive", [this](int) { return !canConfirmBeacon(); });
		bindBoolForCollection("confirm", "#selected", [](int) { return false; });
		bindBoolForCollection("confirm", "#button_visible", [](int) { return true; });
		bindStringForCollection("confirm", "#button_hover", [](int) { return "Confirm"; });

		bindBoolForCollection("cancel", "#active", [](int) { return true; });
		bindBoolForCollection("cancel", "#inactive", [](int) { return false; });
		bindBoolForCollection("cancel", "#selected", [](int) { return false; });
		bindBoolForCollection("cancel", "#button_visible", [](int) { return true; });
		bindStringForCollection("cancel", "#button_hover", [](int) { return "Cancel"; });

		registerButtonClickHandler("button.menu_ok", [this](UIControl& ctrl, UIPropertyBag&) {
			if (!ctrl.inheritedCollectionName.empty()) {
				selectBeaconButton(ctrl.inheritedCollectionName);
			}
		});
	}

	BlockCoordKey mPos;
	int mSelectedPrimary = 0;
	int mSelectedSecondary = 0;
};

// ============================================================================
// 9. Horse / Donkey / Mule Inventory (Classic + Pocket)
// ============================================================================

class HorseScreenController1021 : public ContainerScreenController1021 {
public:
	HorseScreenController1021(int mobId, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos)
		: mMobId(mobId)
		, mStoragePos(storagePos)
		, mVisualPos(visualPos) {
		registerSlotCollectionBindings("horse_equip_items", 1);
		registerSlotCollectionBindings("container_items", 15);

		bindInt("#entity_id", [this]() { return mMobId; });
		bindString("#horse_name_loc", []() {
			std::string loc = I18n::get("entity.donkey.name");
			return (loc != "entity.donkey.name") ? loc : "Donkey";
		});
		bindJson("#equip_grid_dimensions", []() {
			Json::Value a(Json::arrayValue);
			a.append(1); a.append(1);
			return a;
		});
		bindJson("#inv_grid_dimensions", []() {
			Json::Value a(Json::arrayValue);
			a.append(5); a.append(3);
			return a;
		});
		bindBool("#has_armor_slot", []() { return false; });
		bindBool("#is_chested", []() { return true; });
		bindBool("#sadle_slot_centered", []() { return true; }); // Intentional Mojang typo in horse_screen_pocket.json

		registerButtonClickHandler("button.equip_tab", [this](UIControl&, UIPropertyBag&) {
			mShowChestTab = false;
			syncPocketHorseTabs();
		});
		registerButtonClickHandler("button.chest_tab", [this](UIControl&, UIPropertyBag&) {
			mShowChestTab = true;
			syncPocketHorseTabs();
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		ContainerScreenController1021::onTreeBuilt(tree);
		mTreePtr = &tree;
		mShowChestTab = true; // Start on chest tab so horse chest contents are immediately accessible
		syncPocketHorseTabs();
	}

protected:
	ItemInstance getSlotItem(const std::string& col, int idx) const override {
		if (!mCtx) return ItemInstance();
		if (col == "container_items" && idx >= 0 && idx < 15) {
			return mCtx->chests[mStoragePos].slots[static_cast<size_t>(idx)];
		}
		if (col == "horse_equip_items" && idx == 0) {
			return mSaddleSlot;
		}
		return ContainerScreenController1021::getSlotItem(col, idx);
	}

	void setSlotItem(const std::string& col, int idx, const ItemInstance& item) override {
		if (!mCtx) return;
		if (col == "container_items" && idx >= 0 && idx < 15) {
			mCtx->chests[mStoragePos].slots[static_cast<size_t>(idx)] = item;
			return;
		}
		if (col == "horse_equip_items" && idx == 0) {
			mSaddleSlot = item;
			return;
		}
		ContainerScreenController1021::setSlotItem(col, idx, item);
	}

	bool canPlaceInSlot(const std::string& col, int /*idx*/, const ItemInstance& item) const override {
		if (col == "horse_equip_items") {
			return Item::mSaddle && item.getItem() == Item::mSaddle;
		}
		return true;
	}

	int getSlotMaxStackSize(const std::string& col, int idx, const ItemInstance& item) const override {
		if (col == "horse_equip_items") return 1;
		return ContainerScreenController1021::getSlotMaxStackSize(col, idx, item);
	}

	std::vector<SlotRef> getAutoPlaceTargets(const SlotRef& src, const ItemInstance& item) const override {
		std::vector<SlotRef> targets;
		if (src.col == "container_items" || src.col == "horse_equip_items") {
			for (int i = 0; i < 9; ++i) targets.push_back({ "hotbar_items", i });
			for (int i = 0; i < 27; ++i) targets.push_back({ "inventory_items", i });
			return targets;
		}
		if (isPlayerCollection(src.col)) {
			for (int i = 0; i < 15; ++i) targets.push_back({ "container_items", i });
			return targets;
		}
		return ContainerScreenController1021::getAutoPlaceTargets(src, item);
	}

	std::vector<SlotRef> getCoalesceSources() const override {
		auto out = ContainerScreenController1021::getCoalesceSources();
		for (int i = 0; i < 15; ++i) out.push_back({ "container_items", i });
		return out;
	}

	void onClosingSound() override {
		if (mCtx) {
			mCtx->playIndividualSound("chest.closed", mVisualPos.x + 0.5f, mVisualPos.y + 0.5f, mVisualPos.z + 0.5f);
		}
	}

private:
	void syncPocketHorseTabs() {
		if (!mTreePtr) return;
		if (UIControl* rt = mTreePtr->findControl("renderer_tab")) {
			rt->visible = !mShowChestTab;
		}
		if (UIControl* ct = mTreePtr->findControl("chest_tab")) {
			ct->visible = mShowChestTab;
		}
	}

	int mMobId = 0;
	BlockCoordKey mStoragePos;
	BlockCoordKey mVisualPos;
	ItemInstance mSaddleSlot;
	VisualTree* mTreePtr = nullptr;
	bool mShowChestTab = true;
};

} // namespace

// ============================================================================
// Factory Functions (Wired by ScreenFactory.cpp)
// ============================================================================

Screen* createInventoryScene1021(bool isCreative) {
	if (isCreative) {
		auto ctrl = std::make_shared<CraftingScreenController1021>(CraftingScreenController1021::Mode::CreativeInventory);
		return new UIScene("crafting.creative_inventory_screen", ctrl, false);
	}
	auto ctrl = std::make_shared<CraftingScreenController1021>(CraftingScreenController1021::Mode::SurvivalInventory);
	return new UIScene("crafting.survival_inventory_screen", ctrl, false);
}

Screen* createWorkbenchScene1021(bool is2x2, const BlockCoordKey& /*pos*/) {
	if (is2x2) {
		auto ctrl = std::make_shared<CraftingScreenController1021>(CraftingScreenController1021::Mode::SurvivalInventory);
		return new UIScene("crafting.survival_inventory_screen", ctrl, false);
	}
	auto ctrl = std::make_shared<CraftingScreenController1021>(CraftingScreenController1021::Mode::Workbench3x3);
	return new UIScene("crafting.crafting_screen", ctrl, false);
}

Screen* createChestScene1021(const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos) {
	auto ctrl = std::make_shared<ChestScreenController1021>(primaryPos, isDouble, secondaryPos, primaryPos, true, false);
	return new UIScene(isDouble ? "chest.large_chest_screen" : "chest.small_chest_screen", ctrl, false);
}

Screen* createEnderChestScene1021(const BlockCoordKey& storagePos, const BlockCoordKey& visualPos) {
	auto ctrl = std::make_shared<ChestScreenController1021>(storagePos, false, BlockCoordKey{}, visualPos, true, true);
	return new UIScene("chest.ender_chest_screen", ctrl, false);
}

Screen* createHorseScene1021(int mobId, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos) {
	auto ctrl = std::make_shared<HorseScreenController1021>(mobId, storagePos, visualPos);
	return new UIScene("horse.horse_screen", ctrl, false);
}

Screen* createFurnaceScene1021(const BlockCoordKey& pos) {
	auto ctrl = std::make_shared<FurnaceScreenController1021>(pos);
	return new UIScene("furnace.furnace_screen", ctrl, false);
}

Screen* createAnvilScene1021(const BlockCoordKey& pos) {
	auto ctrl = std::make_shared<AnvilScreenController1021>(pos);
	return new UIScene("anvil.anvil_screen", ctrl, false);
}

Screen* createEnchantingScene1021(const BlockCoordKey& pos) {
	auto ctrl = std::make_shared<EnchantingScreenController1021>(pos);
	return new UIScene("enchanting.enchanting_screen", ctrl, false);
}

Screen* createBrewingStandScene1021(const BlockCoordKey& pos) {
	auto ctrl = std::make_shared<BrewingStandScreenController1021>(pos);
	return new UIScene("brewing_stand.brewing_stand_screen", ctrl, false);
}

Screen* createBeaconScene1021(const BlockCoordKey& pos) {
	auto ctrl = std::make_shared<BeaconScreenController1021>(pos);
	return new UIScene("beacon.beacon_screen", ctrl, false);
}

Screen* createRedstoneContainerScene1021(const BlockCoordKey& pos, const std::string& title, int cols, int rows, Container* directContainer) {
	// Chest Minecart uses a 9x3 direct container -> route to chest.small_chest_screen
	if (directContainer && cols == 9 && rows == 3) {
		auto ctrl = std::make_shared<ChestScreenController1021>(pos, false, BlockCoordKey{}, pos, false, false, directContainer, title);
		return new UIScene("chest.small_chest_screen", ctrl, false);
	}
	int slots = std::max(1, cols * rows);
	auto ctrl = std::make_shared<RedstoneScreenController1021>(pos, slots, directContainer);
	if (cols == 5 && rows == 1) {
		return new UIScene("redstone.hopper_screen", ctrl, false);
	}
	std::string low = toLowerCopy(title);
	if (low.find("dropper") != std::string::npos) {
		return new UIScene("redstone.dropper_screen", ctrl, false);
	}
	return new UIScene("redstone.dispenser_screen", ctrl, false);
}

} // namespace ui1021
