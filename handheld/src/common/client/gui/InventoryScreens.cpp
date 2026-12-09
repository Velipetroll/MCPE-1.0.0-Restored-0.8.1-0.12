#include "InventoryScreens.h"
#include "TouchControls.h"
#include "NinePatchLayer.h"
#include "GuiContext.h"
#include "Options.h"
#include "Font.h"
#include "world/item/Item.h"
#include "world/item/ArmorItem.h"
#include "world/item/ItemEnums.h"
#include "world/item/alchemy/Potion.h"
#include "world/item/alchemy/PotionBrewing.h"
#include "world/Container.h"
#include "world/effect/MobEffect.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/entity/player/Player.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/AnvilBlock.h"
#include "world/level/block/ChestBlock.h"
#include "world/level/block/entity/SignBlockEntity.h"
#include "world/level/block/entity/BrewingStandBlockEntity.h"
#include "world/level/block/entity/BeaconBlockEntity.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/entity/ChalkboardBlockEntity.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/material/Material.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Math.h"
#include <glad/glad.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace {
	bool isTouchUI(GuiContext* ctx) {
		return ctx && ctx->options && ctx->options->useTouchUI;
	}

	Button* makeInvBtn(GuiContext* ctx, int id, const std::string& msg) {
		return isTouchUI(ctx) ? static_cast<Button*>(new Touch::TButton(id, msg)) : new Button(id, msg);
	}

	void drawSlotGrid(const Screen* s, int x, int y, int cols, int rows, int slotSize = 18) {
		for (int r = 0; r < rows; ++r) {
			for (int c = 0; c < cols; ++c) {
				int sx = x + c * slotSize;
				int sy = y + r * slotSize;
				s->fill(sx, sy, sx + slotSize - 1, sy + slotSize - 1, 0xFF8B8B8B);
				s->drawRect(sx, sy, sx + slotSize - 1, sy + slotSize - 1, 0xFF373737);
			}
		}
	}

	void drawPanel(const Screen* s, int x, int y, int w, int h) {
		s->fill(x, y, x + w, y + h, 0xFFC6C6C6);
		s->drawRect(x, y, x + w, y + h, 0xFF555555);
	}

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

	class PcCloseButton : public Button {
	public:
		bool mCompact = false;
		PcCloseButton(int id, bool compact = false) : Button(id, ""), mCompact(compact) {
			width = 21;
			height = compact ? 13 : 21;
		}
		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			bool isHov = (mouseX >= posX && mouseX < posX + width && mouseY >= posY && mouseY < posY + height);
			const char* tex = pressed ? "textures/gui/newgui/XPress.png"
			                          : (isHov ? "textures/gui/newgui/XHover.png" : "textures/gui/newgui/X.png");
			if (bindTexture(tex)) {
				if (mCompact) {
					blitScaled(posX + 3, posY + 3, 15, 7, 0, 4, 15, 7, 16, 16);
				} else {
					blitScaled(posX + 3, posY + 3, 15, 15, 0, 0, 15, 15, 16, 16);
				}
			}
			(void)ctx;
		}
	};

	class PocketCloseButton : public Button {
	public:
		explicit PocketCloseButton(int id) : Button(id, "") {
			width = 18;
			height = 18;
		}
		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			bool isHov = (mouseX >= posX && mouseX < posX + width && mouseY >= posY && mouseY < posY + height);
			bool isDown = pressed && isHov;
			if (bindTexture("textures/gui/spritesheet.png")) {
				blitScaled(posX, posY, 18, 18, isDown ? 78 : 60, 0, 18, 18, 256, 256);
			}
			(void)ctx;
		}
	};

	void drawPocketTopBar(const Screen* s, Font* font, int x, int y, int w, int h, const std::string& title) {
		(void)s;
		static NinePatchLayer topBar("textures/gui/newgui/TopBar.png", IntRectangle{ 0, 0, 5, 8 }, 3, 3, 3, 6, 8, 8);
		topBar.draw(x, y, w, h);
		if (font && !title.empty()) {
			int tw = font->width(title);
			font->drawShadow(title, x + (w - tw) / 2, y + (h - 8) / 2, 0xFFFFFFFF);
		}
	}

	void drawPcBevelPanel(const Screen* s, int x, int y, int w, int h) {
		(void)s;
		static NinePatchLayer panelBg("textures/gui/newgui/dialog-background-atlas.png", IntRectangle{ 0, 106, 16, 16 }, 4, 4, 4, 4, 128, 128);
		panelBg.draw(x, y, w, h);
	}

	void drawPcSlotBox(const Screen* s, int sx, int sy) {
		(void)s;
		static NinePatchLayer indentBg("textures/gui/newgui/Indent.png", IntRectangle{ 0, 0, 5, 5 }, 1, 1, 1, 1, 8, 8);
		indentBg.draw(sx, sy, 18, 18);
	}

	void drawPcLargeSlotBox(const Screen* s, int rx, int ry) {
		(void)s;
		static NinePatchLayer indentBg("textures/gui/newgui/Indent.png", IntRectangle{ 0, 0, 5, 5 }, 1, 1, 1, 1, 8, 8);
		indentBg.draw(rx, ry, 26, 26);
	}

	void drawPcItemStack(const GuiComponent* s, Font* font, const ItemInstance& item, int ix, int iy) {
		if (s) s->drawItemInSlot(font, item, ix, iy, true);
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

	struct TooltipLine {
		std::string text;
		uint32_t color = 0xFFFFFFFF;
	};

	std::vector<TooltipLine> buildItemTooltipLines(const ItemInstance& item) {
		std::vector<TooltipLine> lines;
		if (item.isNull()) return lines;
		std::string name = item.hasCustomHoverName() ? item.getCustomName() : getItemDisplayName(item);
		uint32_t titleColor = item.isEnchanted() ? 0xFF55FFFF : 0xFFFFFFFF;
		lines.push_back({ name, titleColor });

		if (const auto& ud = item.getUserData()) {
			if (const ListTag* enchList = ud->getList(ItemInstance::TAG_ENCHANTS)) {
				for (int i = 0; i < enchList->size(); ++i) {
					const CompoundTag* et = static_cast<const CompoundTag*>(enchList->get(i));
					if (!et || et->getId() != Tag::Type::Compound) continue;
					int eid = et->getShort("id");
					int elvl = et->getShort("lvl");
					std::string line = getEnchantDisplayName(eid);
					if (!(eid == 16 || eid == 21 || eid == 22 || eid == 8 || eid == 26)) {
						line += " " + romanNumeral(elvl);
					}
					lines.push_back({ line, 0xFFAAAAAA });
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
						if (!seg.empty()) lines.push_back({ seg, 0xFFAAAAAA });
					}
				}
			}
		}
		return lines;
	}

	void drawPcTooltipLines(const Screen* s, Font* font, const std::vector<TooltipLine>& lines, int mouseX, int mouseY, int screenW, int screenH) {
		if (!font || lines.empty()) return;
		int maxW = 0;
		for (const auto& l : lines) {
			maxW = std::max(maxW, font->width(l.text));
		}
		int totalH = static_cast<int>(lines.size()) * 10 - 2;
		int tx = mouseX + 10;
		int ty = mouseY - 12;
		if (tx + maxW + 8 > screenW) tx = mouseX - maxW - 12;
		if (tx < 4) tx = 4;
		if (ty < 4) ty = mouseY + 12;
		if (ty + totalH + 6 > screenH) ty = screenH - totalH - 8;

		s->fill(tx - 3, ty - 3, tx + maxW + 3, ty + totalH + 3, 0xF0100010);
		s->drawRect(tx - 2, ty - 2, tx + maxW + 2, ty + totalH + 2, 0xFF5000FF);
		for (size_t i = 0; i < lines.size(); ++i) {
			font->drawShadow(lines[i].text, tx, ty + static_cast<int>(i) * 10, lines[i].color);
		}
	}

	void drawPcTooltip(const Screen* s, Font* font, const std::string& text, int mouseX, int mouseY, int screenW, int screenH) {
		if (text.empty()) return;
		drawPcTooltipLines(s, font, { { text, 0xFFFFFFFF } }, mouseX, mouseY, screenW, screenH);
	}

	bool pointInSlot(int x, int y, int sx, int sy) {
		return x >= sx && x < sx + 18 && y >= sy && y < sy + 18;
	}

	void renderPcSlotWithItem(const Screen* s, Font* font, int sx, int sy, const ItemInstance& item, int mouseX, int mouseY, const char* emptyIcon, std::vector<TooltipLine>& outHoverLines) {
		drawPcSlotBox(s, sx, sy);
		if (item.isNull()) {
			if (emptyIcon && s->bindTexture(emptyIcon)) {
				s->blitScaled(sx + 1, sy + 1, 16, 16, 0, 0, 16, 16, 16, 16);
			}
		} else {
			drawPcItemStack(s, font, item, sx + 1, sy + 1);
		}
		if (pointInSlot(mouseX, mouseY, sx, sy)) {
			s->fill(sx + 1, sy + 1, sx + 17, sy + 17, 0x80FFFFFF);
			if (!item.isNull()) {
				outHoverLines = buildItemTooltipLines(item);
			}
		}
	}

	void renderPcSlotWithItem(const Screen* s, Font* font, int sx, int sy, const ItemInstance& item, int mouseX, int mouseY, const char* emptyIcon, std::string& outHoverText) {
		std::vector<TooltipLine> tmp;
		renderPcSlotWithItem(s, font, sx, sy, item, mouseX, mouseY, emptyIcon, tmp);
		if (!tmp.empty()) outHoverText = tmp[0].text;
	}

	void renderPcPlayerInventorySlots(const Screen* s, Font* font, GuiContext* ctx, int px, int py, int mouseX, int mouseY, std::vector<TooltipLine>& outHoverLines) {
		if (!ctx) return;
		// Main inventory 9x3 (slots 9..35)
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 9; ++c) {
				int idx = 9 + r * 9 + c;
				renderPcSlotWithItem(s, font, px + 8 + c * 18, py + 84 + r * 18, ctx->inventorySlots[static_cast<size_t>(idx)], mouseX, mouseY, nullptr, outHoverLines);
			}
		}
		// Hotbar 9x1 (slots 0..8)
		for (int c = 0; c < 9; ++c) {
			renderPcSlotWithItem(s, font, px + 8 + c * 18, py + 142, ctx->inventorySlots[static_cast<size_t>(c)], mouseX, mouseY, nullptr, outHoverLines);
		}
	}

	void renderPcPlayerInventorySlots(const Screen* s, Font* font, GuiContext* ctx, int px, int py, int mouseX, int mouseY, std::string& outHoverText) {
		std::vector<TooltipLine> tmp;
		renderPcPlayerInventorySlots(s, font, ctx, px, py, mouseX, mouseY, tmp);
		if (!tmp.empty()) outHoverText = tmp[0].text;
	}

	bool quickMoveToPlayerInventory(GuiContext* ctx, ItemInstance& src) {
		if (!ctx || src.isNull() || src.getStackSize() <= 0) return false;
		bool moved = false;
		// First merge into existing stacks (hotbar 0..8 then main 9..35)
		for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
			for (int i = 0; i < 36 && !src.isNull() && src.getStackSize() > 0; ++i) {
				ItemInstance& dst = ctx->inventorySlots[static_cast<size_t>(i)];
				if (pass == 0) {
					if (!dst.isNull() && dst.sameItemAndAux(&src) && dst.hasSameUserData(src)) {
						int maxS = std::max(1, static_cast<int>(dst.getMaxStackSize()));
						int space = maxS - static_cast<int>(dst.getStackSize());
						if (space > 0) {
							int mv = std::min(space, static_cast<int>(src.getStackSize()));
							dst.add(mv);
							src.remove(mv);
							if (src.getStackSize() <= 0) src.setNull();
							moved = true;
						}
					}
				} else {
					if (dst.isNull()) {
						dst = src;
						src.setNull();
						moved = true;
					}
				}
			}
		}
		return moved;
	}

	bool quickMoveSlotIntoSingle(ItemInstance& src, ItemInstance& dst, int maxAllowed = 64) {
		if (src.isNull() || src.getStackSize() <= 0) return false;
		int maxS = std::min(maxAllowed, std::max(1, static_cast<int>(src.getMaxStackSize())));
		if (dst.isNull()) {
			int mv = std::min(maxS, static_cast<int>(src.getStackSize()));
			dst = src;
			dst.set(mv);
			src.remove(mv);
			if (src.getStackSize() <= 0) src.setNull();
			return true;
		}
		if (dst.sameItemAndAux(&src) && dst.hasSameUserData(src)) {
			int space = maxS - static_cast<int>(dst.getStackSize());
			if (space > 0) {
				int mv = std::min(space, static_cast<int>(src.getStackSize()));
				dst.add(mv);
				src.remove(mv);
				if (src.getStackSize() <= 0) src.setNull();
				return true;
			}
		}
		return false;
	}

	bool handlePcNormalSlotClick(ItemInstance& slot, ItemInstance& carried, int button) {
		if (button != 0 && button != 1) return false;
		if (slot.isNull() && carried.isNull()) return false;

		if (button == 0) {
			if (slot.isNull()) {
				slot = carried;
				carried.setNull();
			} else if (carried.isNull()) {
				carried = slot;
				slot.setNull();
			} else if (slot.sameItemAndAux(&carried) && slot.hasSameUserData(carried)) {
				int maxStack = std::max(1, static_cast<int>(slot.getMaxStackSize()));
				int space = maxStack - static_cast<int>(slot.getStackSize());
				if (space > 0) {
					int move = std::min(space, static_cast<int>(carried.getStackSize()));
					slot.add(move);
					carried.remove(move);
					if (carried.getStackSize() <= 0) carried.setNull();
				}
			} else {
				std::swap(slot, carried);
			}
			return true;
		}

		// Right click (button == 1)
		if (slot.isNull()) {
			if (!carried.isNull()) {
				slot = carried;
				slot.set(1);
				carried.remove(1);
				if (carried.getStackSize() <= 0) carried.setNull();
			}
		} else if (carried.isNull()) {
			int total = static_cast<int>(slot.getStackSize());
			int take = (total + 1) / 2;
			carried = slot;
			carried.set(take);
			slot.remove(take);
			if (slot.getStackSize() <= 0) slot.setNull();
		} else if (slot.sameItemAndAux(&carried) && slot.hasSameUserData(carried)) {
			int maxStack = std::max(1, static_cast<int>(slot.getMaxStackSize()));
			if (slot.getStackSize() < maxStack) {
				slot.add(1);
				carried.remove(1);
				if (carried.getStackSize() <= 0) carried.setNull();
			}
		} else {
			std::swap(slot, carried);
		}
		return true;
	}

	bool handlePcPlayerInventoryClick(GuiContext* ctx, ItemInstance& carried, int px, int py, int x, int y, int button) {
		if (!ctx) return false;
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
					if (handlePcNormalSlotClick(ctx->inventorySlots[static_cast<size_t>(9 + r * 9 + c)], carried, button)) {
						ctx->playUISound("random.pop2", 1.0f, 0.3f);
					}
					return true;
				}
			}
		}
		for (int c = 0; c < 9; ++c) {
			if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
				if (handlePcNormalSlotClick(ctx->inventorySlots[static_cast<size_t>(c)], carried, button)) {
					ctx->playUISound("random.pop2", 1.0f, 0.3f);
				}
				return true;
			}
		}
		return false;
	}

	bool handlePcOutsideDrop(GuiContext* ctx, ItemInstance& carried, int px, int py, int pw, int ph, int x, int y, int button) {
		if (!ctx || carried.isNull()) return false;
		if (x >= px && x < px + pw && y >= py && y < py + ph) return false;
		if (button == 0) {
			ctx->pendingWorldDrops.push_back(carried);
			carried.setNull();
			return true;
		}
		if (button == 1) {
			ItemInstance one(carried);
			one.set(1);
			ctx->pendingWorldDrops.push_back(one);
			carried.remove(1);
			if (carried.getStackSize() <= 0) carried.setNull();
			return true;
		}
		return false;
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

	bool handlePcResultSlotClick(ItemInstance& result, ItemInstance& carried, CraftingContainer& grid, GuiContext* ctx = nullptr) {
		if (result.isNull()) return false;
		int maxStack = std::max(1, static_cast<int>(result.getMaxStackSize()));
		if (carried.isNull()) {
			carried = result;
		} else if (carried.sameItemAndAux(&result) && carried.hasSameUserData(result) &&
		           static_cast<int>(carried.getStackSize()) + static_cast<int>(result.getStackSize()) <= maxStack) {
			carried.add(static_cast<int>(result.getStackSize()));
		} else {
			return false;
		}

		consumeCraftingIngredients(grid, ctx);
		return true;
	}

	void returnCraftingItemsToContext(GuiContext* ctx, ItemInstance& carried, CraftingContainer& grid) {
		if (!ctx) return;
		returnOrDropItem(ctx, carried);
		for (int i = 0; i < grid.getContainerSize(); ++i) {
			returnOrDropItem(ctx, grid.at(i));
		}
	}

	void drawWordWrap(Font* font, const std::string& text, int x, int y, int maxWidth, uint32_t color) {
		if (!font || text.empty() || maxWidth <= 0) return;
		std::istringstream iss(text);
		std::string word;
		std::string line;
		int curY = y;
		while (iss >> word) {
			std::string candidate = line.empty() ? word : (line + " " + word);
			if (!line.empty() && font->width(candidate) > maxWidth) {
				font->drawShadow(line, x, curY, color);
				curY += font->height() + 2;
				line = word;
			} else {
				line = candidate;
			}
		}
		if (!line.empty()) {
			font->drawShadow(line, x, curY, color);
		}
	}

	std::string getArmorModelTexturePath(const ItemInstance& item, bool layer2) {
		if (item.isNull()) return "";
		int id = item.getId();
		auto eq = [&](const Item* it) { return it && id == it->getId(); };
		if (eq(Item::mHelmet_cloth) || eq(Item::mChestplate_cloth) || eq(Item::mLeggings_cloth) || eq(Item::mBoots_cloth)) {
			return layer2 ? "textures/models/armor/cloth_2.png" : "textures/models/armor/cloth_1.png";
		}
		if (eq(Item::mHelmet_chain) || eq(Item::mChestplate_chain) || eq(Item::mLeggings_chain) || eq(Item::mBoots_chain)) {
			return layer2 ? "textures/models/armor/chain_2.png" : "textures/models/armor/chain_1.png";
		}
		if (eq(Item::mHelmet_iron) || eq(Item::mChestplate_iron) || eq(Item::mLeggings_iron) || eq(Item::mBoots_iron)) {
			return layer2 ? "textures/models/armor/iron_2.png" : "textures/models/armor/iron_1.png";
		}
		if (eq(Item::mHelmet_gold) || eq(Item::mChestplate_gold) || eq(Item::mLeggings_gold) || eq(Item::mBoots_gold)) {
			return layer2 ? "textures/models/armor/gold_2.png" : "textures/models/armor/gold_1.png";
		}
		if (eq(Item::mHelmet_diamond) || eq(Item::mChestplate_diamond) || eq(Item::mLeggings_diamond) || eq(Item::mBoots_diamond)) {
			return layer2 ? "textures/models/armor/diamond_2.png" : "textures/models/armor/diamond_1.png";
		}
		return "";
	}

	void drawTexturedBox3DUV(float x0, float y0, float z0,
	                         float w, float h, float d,
	                         int u, int v, int iw, int ih, int id,
	                         float texW = 64.0f, float texH = 64.0f) {
		float x1 = x0 + w;
		float y1 = y0 + h;
		float z1 = z0 + d;

		auto quad = [&](float ax, float ay, float az,
		                float bx, float by, float bz,
		                float cx, float cy, float cz,
		                float dx, float dy, float dz,
		                int su, int sv, int sw, int sh) {
			float u0 = static_cast<float>(su) / texW;
			float v0 = static_cast<float>(sv) / texH;
			float u1 = static_cast<float>(su + sw) / texW;
			float v1 = static_cast<float>(sv + sh) / texH;
			glTexCoord2f(u0, v1); glVertex3f(ax, ay, az);
			glTexCoord2f(u1, v1); glVertex3f(bx, by, bz);
			glTexCoord2f(u1, v0); glVertex3f(cx, cy, cz);
			glTexCoord2f(u0, v0); glVertex3f(dx, dy, dz);
		};

		glBegin(GL_QUADS);
		// Front (+Z)
		quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, u + id, v + id, iw, ih);
		// Back (-Z)
		quad(x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0, u + id + iw + id, v + id, iw, ih);
		// Right (-X)
		quad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, u, v + id, id, ih);
		// Left (+X)
		quad(x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1, u + id + iw, v + id, id, ih);
		// Top (+Y)
		quad(x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0, u + id, v, iw, id);
		// Bottom (-Y)
		quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, u + id + iw, v, iw, id);
		glEnd();
	}

	void drawTexturedBox3D(float x0, float y0, float z0, float w, float h, float d, int u, int v, float texW = 64.0f, float texH = 64.0f) {
		drawTexturedBox3DUV(x0, y0, z0, w, h, d, u, v, static_cast<int>(w), static_cast<int>(h), static_cast<int>(d), texW, texH);
	}

	void renderSteve3D(const Screen* s, int boxX, int boxY, int boxW, int boxH, int mouseX, int mouseY, bool followMouse) {
		GuiTextureInfo skinTex{};
		if (s && s->context && s->context->options && !s->context->options->selectedSkinTexture.empty()) {
			skinTex = GuiComponent::loadTexture(s->context->options->selectedSkinTexture);
		}
		if (skinTex.id == 0) {
			skinTex = GuiComponent::loadTexture("textures/entity/steve.png");
		}
		if (skinTex.id == 0) return;

		const bool modern64 = (skinTex.height >= 64);
		const bool useSlim = modern64 && s && s->context && s->context->options && s->context->options->selectedSkinSlim;
		const float texH = modern64 ? 64.0f : 32.0f;
		const int armIW = useSlim ? 3 : 4;
		const float armW = static_cast<float>(armIW);
		const float armHalf = armW * 0.5f;
		const float armPivotX = 4.0f + armHalf;

		float centerX = static_cast<float>(boxX) + static_cast<float>(boxW) * 0.5f;
		float bottomY = static_cast<float>(boxY + boxH) - static_cast<float>(boxH) * 0.08f;
		float scale = std::min(static_cast<float>(boxW) / 24.0f, static_cast<float>(boxH) / 38.0f);

		using clock = std::chrono::steady_clock;
		static const auto startTime = clock::now();
		float t = std::chrono::duration<float>(clock::now() - startTime).count();
		const float bob = t * 20.0f;
		const float armSplayZ = (std::cos(bob * 0.09f) * 0.05f + 0.05f) * 57.2957795f;
		const float armBreathX = std::sin(bob * 0.067f) * 0.05f * 57.2957795f;

		float bodyYaw = 0.0f;
		float bodyPitch = 0.0f;
		float headYaw = 0.0f;
		float headPitch = 0.0f;
		float limbSwing = 0.0f;

		if (followMouse) {
			float dx = centerX - static_cast<float>(mouseX);
			float dy = (static_cast<float>(boxY) + static_cast<float>(boxH) * 0.25f) - static_cast<float>(mouseY);
			float lookYaw = std::atan(dx / 40.0f);
			float lookPitch = std::atan(dy / 40.0f);
			bodyYaw = lookYaw * 20.0f;
			headYaw = lookYaw * 40.0f - bodyYaw;
			headPitch = lookPitch * 20.0f;
			bodyPitch = -10.0f + lookPitch * 5.0f;
		} else {
			float v17 = std::sin(t) * 10.0f;
			float v18 = std::cos(t * 0.05f) * 10.0f;
			bodyYaw = std::atan(v17 / 40.0f) * 20.0f;
			headYaw = bodyYaw;
			headPitch = std::atan(v18 / 40.0f) * -20.0f;
			bodyPitch = headPitch;
			limbSwing = std::cos(t * 0.25f * 20.0f) * 0.25f * 57.29578f;
		}

		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glClear(GL_DEPTH_BUFFER_BIT);
		glDisable(GL_CULL_FACE);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, skinTex.id);
		glEnable(GL_ALPHA_TEST);
		glAlphaFunc(GL_GREATER, 0.1f);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

		glPushMatrix();
		glTranslatef(centerX, bottomY, 50.0f);
		glScalef(scale, -scale, scale);
		glRotatef(bodyPitch, 1.0f, 0.0f, 0.0f);
		glRotatef(-bodyYaw, 0.0f, 1.0f, 0.0f);

		// Right Leg (pivot at hip y = 12)
		glPushMatrix();
		glTranslatef(-2.0f, 12.0f, 0.0f);
		glRotatef(-limbSwing, 1.0f, 0.0f, 0.0f);
		drawTexturedBox3D(-2.0f, -12.0f, -2.0f, 4.0f, 12.0f, 4.0f, 0, 16, 64.0f, texH);
		if (modern64) {
			drawTexturedBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 32, 4, 12, 4, 64.0f, 64.0f);
		}
		glPopMatrix();

		// Left Leg (pivot at hip y = 12)
		glPushMatrix();
		glTranslatef(2.0f, 12.0f, 0.0f);
		glRotatef(limbSwing, 1.0f, 0.0f, 0.0f);
		drawTexturedBox3D(-2.0f, -12.0f, -2.0f, 4.0f, 12.0f, 4.0f, modern64 ? 16 : 0, modern64 ? 48 : 16, 64.0f, texH);
		if (modern64) {
			drawTexturedBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 48, 4, 12, 4, 64.0f, 64.0f);
		}
		glPopMatrix();

		// Torso (x: -4..4, y: 12..24, z: -2..2)
		drawTexturedBox3D(-4.0f, 12.0f, -2.0f, 8.0f, 12.0f, 4.0f, 16, 16, 64.0f, texH);
		if (modern64) {
			drawTexturedBox3DUV(-4.25f, 11.75f, -2.25f, 8.5f, 12.5f, 4.5f, 16, 32, 8, 12, 4, 64.0f, 64.0f);
		}

		// Right Arm (pivot at shoulder y = 22)
		glPushMatrix();
		glTranslatef(-armPivotX, 22.0f, 0.0f);
		glRotatef(limbSwing + armBreathX, 1.0f, 0.0f, 0.0f);
		glRotatef(-armSplayZ, 0.0f, 0.0f, 1.0f);
		drawTexturedBox3DUV(-armHalf, -10.0f, -2.0f, armW, 12.0f, 4.0f, 40, 16, armIW, 12, 4, 64.0f, texH);
		if (modern64) {
			drawTexturedBox3DUV(-armHalf - 0.25f, -10.25f, -2.25f, armW + 0.5f, 12.5f, 4.5f, 40, 32, armIW, 12, 4, 64.0f, 64.0f);
		}
		glPopMatrix();

		// Left Arm (pivot at shoulder y = 22)
		glPushMatrix();
		glTranslatef(armPivotX, 22.0f, 0.0f);
		glRotatef(-limbSwing - armBreathX, 1.0f, 0.0f, 0.0f);
		glRotatef(armSplayZ, 0.0f, 0.0f, 1.0f);
		drawTexturedBox3DUV(-armHalf, -10.0f, -2.0f, armW, 12.0f, 4.0f, modern64 ? 32 : 40, modern64 ? 48 : 16, armIW, 12, 4, 64.0f, texH);
		if (modern64) {
			drawTexturedBox3DUV(-armHalf - 0.25f, -10.25f, -2.25f, armW + 0.5f, 12.5f, 4.5f, 48, 48, armIW, 12, 4, 64.0f, 64.0f);
		}
		glPopMatrix();

		// Head (x: -4..4, y: 24..32, z: -4..4)
		glPushMatrix();
		glTranslatef(0.0f, 24.0f, 0.0f);
		glRotatef(-headYaw, 0.0f, 1.0f, 0.0f);
		glRotatef(-headPitch, 1.0f, 0.0f, 0.0f);
		drawTexturedBox3D(-4.0f, 0.0f, -4.0f, 8.0f, 8.0f, 8.0f, 0, 0, 64.0f, texH);
		drawTexturedBox3DUV(-4.3f, -0.3f, -4.3f, 8.6f, 8.6f, 8.6f, 32, 0, 8, 8, 8, 64.0f, texH);

		if (s && s->context) {
			std::string helmTex = getArmorModelTexturePath(s->context->armorSlots[0], false);
			if (!helmTex.empty() && s->bindTexture(helmTex)) {
				drawTexturedBox3DUV(-4.5f, -0.5f, -4.5f, 9.0f, 9.0f, 9.0f, 0, 0, 8, 8, 8, 64.0f, 32.0f);
			}
		}
		glPopMatrix();

		if (s && s->context) {
			// Armor slot 1: Chestplate (torso + sleeves)
			std::string chestTex = getArmorModelTexturePath(s->context->armorSlots[1], false);
			if (!chestTex.empty() && s->bindTexture(chestTex)) {
				drawTexturedBox3DUV(-4.5f, 11.5f, -2.5f, 9.0f, 13.0f, 5.0f, 16, 16, 8, 12, 4, 64.0f, 32.0f);

				glPushMatrix();
				glTranslatef(-6.0f, 22.0f, 0.0f);
				glRotatef(limbSwing + armBreathX, 1.0f, 0.0f, 0.0f);
				glRotatef(-armSplayZ, 0.0f, 0.0f, 1.0f);
				drawTexturedBox3DUV(-2.5f, -10.5f, -2.5f, 5.0f, 13.0f, 5.0f, 40, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();

				glPushMatrix();
				glTranslatef(6.0f, 22.0f, 0.0f);
				glRotatef(-limbSwing - armBreathX, 1.0f, 0.0f, 0.0f);
				glRotatef(armSplayZ, 0.0f, 0.0f, 1.0f);
				drawTexturedBox3DUV(-2.5f, -10.5f, -2.5f, 5.0f, 13.0f, 5.0f, 40, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();
			}

			// Armor slot 2: Leggings (waist + legs, layer 2)
			std::string legsTex = getArmorModelTexturePath(s->context->armorSlots[2], true);
			if (!legsTex.empty() && s->bindTexture(legsTex)) {
				drawTexturedBox3DUV(-4.25f, 11.75f, -2.25f, 8.5f, 12.5f, 4.5f, 16, 16, 8, 12, 4, 64.0f, 32.0f);

				glPushMatrix();
				glTranslatef(-2.0f, 12.0f, 0.0f);
				glRotatef(-limbSwing, 1.0f, 0.0f, 0.0f);
				drawTexturedBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();

				glPushMatrix();
				glTranslatef(2.0f, 12.0f, 0.0f);
				glRotatef(limbSwing, 1.0f, 0.0f, 0.0f);
				drawTexturedBox3DUV(-2.25f, -12.25f, -2.25f, 4.5f, 12.5f, 4.5f, 0, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();
			}

			// Armor slot 3: Boots
			std::string bootsTex = getArmorModelTexturePath(s->context->armorSlots[3], false);
			if (!bootsTex.empty() && s->bindTexture(bootsTex)) {
				glPushMatrix();
				glTranslatef(-2.0f, 12.0f, 0.0f);
				glRotatef(-limbSwing, 1.0f, 0.0f, 0.0f);
				drawTexturedBox3DUV(-2.5f, -12.4f, -2.5f, 5.0f, 12.8f, 5.0f, 0, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();

				glPushMatrix();
				glTranslatef(2.0f, 12.0f, 0.0f);
				glRotatef(limbSwing, 1.0f, 0.0f, 0.0f);
				drawTexturedBox3DUV(-2.5f, -12.4f, -2.5f, 5.0f, 12.8f, 5.0f, 0, 16, 4, 12, 4, 64.0f, 32.0f);
				glPopMatrix();
			}
		}

		glPopMatrix();

		glDisable(GL_ALPHA_TEST);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}

	void drawHotbarOverlay(const Screen* s, Font* font, GuiContext* ctx, int width, int height) {
		int barW = 182;
		int barH = 22;
		int x = width / 2 - barW / 2;
		int y = height - barH;
		int selectedSlot = ctx ? ctx->selectedHotbarSlot : 0;
		if (s->bindTexture("textures/gui/gui.png")) {
			s->blit(x, y, 0, 0, barW, barH, 256, 256);
			s->blit(x - 1 + selectedSlot * 20, y - 1, 0, 22, 24, 24, 256, 256);
		} else {
			s->fill(x, y, x + barW, y + barH, 0xAA222222);
			s->drawRect(x + selectedSlot * 20, y, x + (selectedSlot + 1) * 20, y + barH, 0xFFFFFFFF);
		}
		if (ctx) {
			for (int i = 0; i < 9; ++i) {
				const ItemInstance& item = ctx->inventorySlots[static_cast<size_t>(i)];
				if (!item.isNull()) {
					drawPcItemStack(s, font, item, x + 3 + i * 20, y + 3);
				}
			}
		}
	}

	class CategoryTabButton : public Button {
	public:
		CategoryTabButton(int id, int iconIndex, const int* selectedCategory, int catIndex)
			: Button(id, "")
			, mIconIndex(iconIndex)
			, mSelectedCategory(selectedCategory)
			, mCatIndex(catIndex)
			, mSelBg("textures/gui/spritesheet.png", IntRectangle{ 0, 32, 8, 8 }, 2, 2, 2, 2, 256, 256)
			, mUnselBg("textures/gui/spritesheet.png", IntRectangle{ 8, 32, 8, 8 }, 2, 2, 2, 2, 256, 256) {
		}

		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			bool selected = mSelectedCategory && (*mSelectedCategory == mCatIndex);
			(selected ? mSelBg : mUnselBg).draw(posX, posY, width, height);
			if (bindTexture("textures/gui/spritesheet.png")) {
				int u = 32 * (mIconIndex / 2);
				int v = 32 * ((mIconIndex & 1) + 2);
				blitScaled(posX, posY, width, height, u, v, 32, 32, 256, 256);
			}
		}

	private:
		int mIconIndex;
		const int* mSelectedCategory;
		int mCatIndex;
		NinePatchLayer mSelBg;
		NinePatchLayer mUnselBg;
	};

	class CraftButton : public Button {
	public:
		CraftButton(int id)
			: Button(id, "")
			, mNormalBg("textures/gui/spritesheet.png", IntRectangle{ 112, 0, 8, 67 }, 2, 2, 2, 2, 256, 256)
			, mPressedBg("textures/gui/spritesheet.png", IntRectangle{ 120, 0, 8, 67 }, 2, 2, 2, 2, 256, 256) {
		}

		void setRecipe(const TouchRecipeEntry* recipe) {
			mRecipe = recipe;
		}

		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			hovered = active && pointInside(mouseX, mouseY);
			bool isPressed = active && pressed && hovered;
			(isPressed ? mPressedBg : mNormalBg).draw(posX, posY, width, height);

			if (!mRecipe) return;
			float v9 = static_cast<float>(width) * 0.5f;
			float v10 = static_cast<float>(height) * 0.5f;
			float v11 = static_cast<float>(posX) + v9 * 0.5f - 8.0f;
			float v12 = static_cast<float>(posY) + v10 * 0.5f - 9.0f;

			size_t count = std::min<size_t>(4, mRecipe->reqs.size());
			for (size_t i = 0; i < count; ++i) {
				int ix = static_cast<int>(v11 + v9 * static_cast<float>(i & 1));
				int iy = static_cast<int>(v12 + v10 * static_cast<float>(i >> 1));
				drawItemInSlot(nullptr, mRecipe->reqs[i].item, ix, iy, false);
			}

			if (ctx && ctx->font) {
				glPushMatrix();
				glScalef(0.66667f, 0.66667f, 1.0f);
				for (size_t i = 0; i < count; ++i) {
					const TouchRecipeReq& req = mRecipe->reqs[i];
					float ix = v11 + v9 * static_cast<float>(i & 1);
					float iy = v12 + v10 * static_cast<float>(i >> 1);
					int tx = static_cast<int>(ix * 1.5f + 4.0f);
					int ty = static_cast<int>(iy * 1.5f + 23.0f);
					std::string label = std::to_string(req.have) + "/" + std::to_string(req.need);
					if (req.have < req.need) {
						ctx->font->drawShadow(label, tx, ty, 0xFFFF5555);
					} else {
						ctx->font->drawShadow(label, tx, ty, 0xFFF0F0F0);
					}
				}
				glPopMatrix();
			}
		}

	private:
		const TouchRecipeEntry* mRecipe = nullptr;
		NinePatchLayer mNormalBg;
		NinePatchLayer mPressedBg;
	};

	class ArmorSlotButton : public Button {
	public:
		ArmorSlotButton(int id, int slotIndex)
			: Button(id, "")
			, mSlotIndex(slotIndex)
			, mBg("textures/gui/spritesheet.png", IntRectangle{ 0, 32, 8, 8 }, 3, 3, 3, 3, 256, 256) {
		}

		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			mBg.draw(posX, posY, width, height);
			if (ctx && mSlotIndex >= 0 && mSlotIndex < 4 && !ctx->armorSlots[static_cast<size_t>(mSlotIndex)].isNull()) {
				drawPcItemStack(this, ctx->font, ctx->armorSlots[static_cast<size_t>(mSlotIndex)], posX + 2, posY + 2);
				return;
			}
			static const char* emptyIcons[4] = {
				"textures/items/empty_armor_slot_helmet.png",
				"textures/items/empty_armor_slot_chestplate.png",
				"textures/items/empty_armor_slot_leggings.png",
				"textures/items/empty_armor_slot_boots.png"
			};
			if (mSlotIndex >= 0 && mSlotIndex < 4 && bindTexture(emptyIcons[mSlotIndex])) {
				blitScaled(posX + 2, posY + 2, 16, 16, 0, 0, 16, 16, 16, 16);
			}
		}

	private:
		int mSlotIndex;
		NinePatchLayer mBg;
	};

	void drawPcClassicCrafting(const Screen* s, Font* font, int px, int py, int gridSize, const char* title) {
		if (font && title) s->drawString(font, title, px + 8, py + 6, 0xFF404040, false);
		if (gridSize == 3) {
			drawSlotGrid(s, px + 38, py + 18, 3, 3, 18);
		}
	}
}

// --- InventoryScreen ---
bool InventoryScreen::renderGameBehind() const {
	return !isTouchUI(context);
}

void InventoryScreen::updateCraftingResult() {
	Recipes::getInstance()->init();
	mResultSlot = Recipes::getInstance()->findMatchingRecipe(mCraftGrid);
}

void InventoryScreen::returnItemsAndClose() {
	returnCraftingItemsToContext(context, mCarriedItem, mCraftGrid);
	mResultSlot.setNull();
	if (context) context->startGame();
}

void InventoryScreen::init() {
	mCloseButton = nullptr;
	mHeader = mBackButton = mCraftButton = mArmorButton = nullptr;
	if (context) context->ensureInventoryInitialized();
	mCraftGrid.clear();
	mResultSlot.setNull();
	mCarriedItem.setNull();

	if (isTouchUI(context)) {
		mHeader = new Touch::THeader(0, "Select blocks");
		mBackButton = new Touch::TButton(1, "Back");
		mCraftButton = new Touch::TButton(2, "Craft");
		mArmorButton = new Touch::TButton(3, "Armor");
		buttons.push_back(mHeader);
		buttons.push_back(mBackButton);
		buttons.push_back(mCraftButton);
		buttons.push_back(mArmorButton);
	} else {
		mCloseButton = new PcCloseButton(1);
		buttons.push_back(mCloseButton);
	}
}

void InventoryScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mHeader) { mHeader->posX = 0; mHeader->posY = 0; mHeader->width = width; mHeader->height = 30; }
		if (mBackButton) { mBackButton->posX = 4; mBackButton->posY = 5; mBackButton->width = 38; mBackButton->height = 20; }
		if (mArmorButton) { mArmorButton->posX = width - 42; mArmorButton->posY = 5; mArmorButton->width = 38; mArmorButton->height = 20; }
		if (mCraftButton) { mCraftButton->posX = width - 84; mCraftButton->posY = 5; mCraftButton->width = 38; mCraftButton->height = 20; }
		mPaneCols = std::max(1, (width - 20) / 32);
		mPaneW = 32 * mPaneCols;
		mPaneX = (width - mPaneW) / 2;
		mPaneY = 30;
		mPaneH = std::max(32, height - 56);
		return;
	}

	int pw = 176, ph = 166;
	int px = mEmbedded ? mCustomX : (width - pw) / 2;
	int py = mEmbedded ? mCustomY : (height - ph) / 2;
	if (mCloseButton) { mCloseButton->visible = true; mCloseButton->posX = px + pw - 20; mCloseButton->posY = py - 22; mCloseButton->width = 20; mCloseButton->height = 20; }
}

void InventoryScreen::render(int mouseX, int mouseY, float partialTicks) {
	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);

		bgLayer.draw(0, 0, width, height);
		Screen::render(mouseX, mouseY, partialTicks);

		const int totalSlots = 27;
		int totalRows = (totalSlots + mPaneCols - 1) / mPaneCols;
		int maxScroll = std::max(0, totalRows * 32 - mPaneH);
		if (mDragging) {
			int dy = mLastDragY - mouseY;
			if (std::abs(mouseY - mPressStartY) > 4) mDidDrag = true;
			mLastDragY = mouseY;
			mScrollY = std::max(0, std::min(maxScroll, mScrollY + dy));
		}

		fill(mPaneX, mPaneY, mPaneX + mPaneW, mPaneY + mPaneH, 0xFF333333);

		int scale = context ? context->guiScale : 2;
		int winH = context ? context->windowHeight : (height * scale);
		glEnable(GL_SCISSOR_TEST);
		glScissor(mPaneX * scale, winH - (mPaneY + mPaneH) * scale, mPaneW * scale, mPaneH * scale);

		bool hasSlotTex = bindTexture("textures/gui/gui.png");
		for (int i = 0; i < totalSlots; ++i) {
			int invIdx = 9 + i;
			int col = i % mPaneCols;
			int row = i / mPaneCols;
			int sx = mPaneX + col * 32;
			int sy = mPaneY + row * 32 - mScrollY;
			bool sel = (invIdx == mSelectedItem);
			if (hasSlotTex) {
				blitScaled(sx, sy, 32, 32, 200, 46, 16, 16, 256, 256);
			} else {
				fill(sx + 2, sy + 2, sx + 30, sy + 30, 0xFF2B2B2B);
				drawRect(sx + 2, sy + 2, sx + 30, sy + 30, 0xFF555555);
			}
			if (sel) {
				drawRect(sx + 1, sy + 1, sx + 31, sy + 31, 0xFFFFFFFF);
			}
			if (context && !context->inventorySlots[static_cast<size_t>(invIdx)].isNull()) {
				drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(invIdx)], sx + 8, sy + 8);
				hasSlotTex = bindTexture("textures/gui/gui.png");
			}
		}
		glDisable(GL_SCISSOR_TEST);

		paneFrame.draw(mPaneX - 1, mPaneY - 1, mPaneW + 2, mPaneH + 2);

		drawHotbarOverlay(this, font, context, width, height);
		return;
	}

	if (!mEmbedded) fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 176, ph = 166;
	int px = mEmbedded ? mCustomX : (width - pw) / 2;
	int py = mEmbedded ? mCustomY : (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);

	std::vector<TooltipLine> hoverLines;

	// Armor slots (1x4) at (px + 8, py + 8 + i * 18)
	static const char* armorEmptyTex[4] = {
		"textures/gui/newgui/empty_armor_slot_helmet.png",
		"textures/gui/newgui/empty_armor_slot_chestplate.png",
		"textures/gui/newgui/empty_armor_slot_leggings.png",
		"textures/gui/newgui/empty_armor_slot_boots.png"
	};
	for (int i = 0; i < 4; ++i) {
		ItemInstance armorItem = context ? context->armorSlots[static_cast<size_t>(i)] : ItemInstance();
		renderPcSlotWithItem(this, font, px + 8, py + 8 + i * 18, armorItem, mouseX, mouseY, armorEmptyTex[i], hoverLines);
	}

	// Player 3D box (52x70) from (px + 26, py + 8) to (px + 78, py + 78)
	fill(px + 26, py + 8, px + 78, py + 78, 0xFF000000);
	drawRect(px + 26, py + 8, px + 78, py + 78, 0xFF373737);
	renderSteve3D(this, px + 26, py + 8, 52, 70, mouseX, mouseY, true);

	// Crafting 2x2
	if (font) drawString(font, "Crafting", px + 97, py + 8, 0xFF404040, false);
	for (int r = 0; r < 2; ++r) {
		for (int c = 0; c < 2; ++c) {
			renderPcSlotWithItem(this, font, px + 98 + c * 18, py + 18 + r * 18, mCraftGrid.at(r * 2 + c), mouseX, mouseY, nullptr, hoverLines);
		}
	}

	// Arrow
	if (bindTexture("textures/gui/newgui/arrow_large.png")) {
		blitScaled(px + 134, py + 28, 18, 15, 0, 0, 22, 15, 22, 15);
	} else if (font) {
		drawString(font, "->", px + 136, py + 32, 0xFF404040, false);
	}

	// Result slot at (px + 154, py + 28)
	renderPcSlotWithItem(this, font, px + 154, py + 28, mResultSlot, mouseX, mouseY, nullptr, hoverLines);

	// Player inventory 9x3 + hotbar 9x1
	renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);

	Screen::render(mouseX, mouseY, partialTicks);

	ItemInstance& carried = mExternalCarried ? *mExternalCarried : mCarriedItem;
	if (carried.isNull() && !hoverLines.empty()) {
		drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	}
	if (!mExternalCarried && !carried.isNull()) {
		drawPcItemStack(this, font, carried, mouseX - 8, mouseY - 8);
	}
}

void InventoryScreen::mouseClicked(int x, int y, int button) {
	if (isTouchUI(context)) {
		if (button == 0) {
			if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
				mDragging = true;
				mDidDrag = false;
				mLastDragY = y;
				mPressStartY = y;
				return;
			}

			int barX = width / 2 - 91;
			int barY = height - 22;
			if (x >= barX && x < barX + 180 && y >= barY && y < height && context) {
				context->selectedHotbarSlot = std::max(0, std::min(8, (x - barX) / 20));
				return;
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		ItemInstance& carried = mExternalCarried ? *mExternalCarried : mCarriedItem;
		int pw = 176, ph = 166;
		int px = mEmbedded ? mCustomX : (width - pw) / 2;
		int py = mEmbedded ? mCustomY : (height - ph) / 2;

		for (int i = 0; i < 4; ++i) {
			if (pointInSlot(x, y, px + 8, py + 8 + i * 18)) {
				if (carried.isNull() || getArmorSlotForItem(carried) == i) {
					if (handlePcNormalSlotClick(context->armorSlots[static_cast<size_t>(i)], carried, button)) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
				}
				return;
			}
		}

		for (int r = 0; r < 2; ++r) {
			for (int c = 0; c < 2; ++c) {
				if (pointInSlot(x, y, px + 98 + c * 18, py + 18 + r * 18)) {
					if (handlePcNormalSlotClick(mCraftGrid.at(r * 2 + c), carried, button)) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
						updateCraftingResult();
					}
					return;
				}
			}
		}

		if (pointInSlot(x, y, px + 154, py + 28)) {
			if (handlePcResultSlotClick(mResultSlot, carried, mCraftGrid)) {
				context->playUISound("random.pop2", 1.0f, 0.3f);
				updateCraftingResult();
			}
			return;
		}

		if (handlePcPlayerInventoryClick(context, carried, px, py, x, y, button)) {
			return;
		}
		if (handlePcOutsideDrop(context, carried, px, py, pw, ph, x, y, button)) {
			return;
		}
	}

	Screen::mouseClicked(x, y, button);
}

void InventoryScreen::mouseReleased(int x, int y, int button) {
	if (mDragging && !mDidDrag && isTouchUI(context) && context && button == 0) {
		if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
			int col = (x - mPaneX) / 32;
			int row = (y - mPaneY + mScrollY) / 32;
			int idx = row * mPaneCols + col;
			if (idx >= 0 && idx < 27) {
				int invIdx = 9 + idx;
				mSelectedItem = invIdx;
				int hbSlot = std::max(0, std::min(8, context->selectedHotbarSlot));
				std::swap(context->inventorySlots[static_cast<size_t>(hbSlot)], context->inventorySlots[static_cast<size_t>(invIdx)]);
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
		}
	}
	mDragging = false;
	mDidDrag = false;
	Screen::mouseReleased(x, y, button);
}

void InventoryScreen::buttonClicked(Button* button) {
	if (!context || !button) return;
	if (isTouchUI(context)) {
		if (button->id == 1) context->startGame();
		else if (button->id == 2) context->setScreen(new WorkbenchScreen(true));
		else if (button->id == 3) context->setScreen(new ArmorScreen());
		return;
	}

	if (button->id == 1) {
		returnItemsAndClose();
	}
}

void InventoryScreen::keyPressed(int key) {
	if (key == 69 /* GLFW_KEY_E */ || key == 256 /* GLFW_KEY_ESCAPE */) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool InventoryScreen::handleBackEvent(bool /*isDown*/) {
	if (isTouchUI(context)) {
		if (context) context->startGame();
	} else {
		returnItemsAndClose();
	}
	return true;
}

// --- ArmorScreen ---
bool ArmorScreen::renderGameBehind() const {
	return !isTouchUI(context);
}

void ArmorScreen::rebuildArmorList() {
	mArmorInvIndices.clear();
	if (!context) return;
	for (int i = 0; i < 36; ++i) {
		const ItemInstance& item = context->inventorySlots[static_cast<size_t>(i)];
		if (!item.isNull() && getArmorSlotForItem(item) >= 0) {
			mArmorInvIndices.push_back(i);
		}
	}
}

void ArmorScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mHeader = new Touch::THeader(0, "Armor");
	mBackButton = new Touch::TButton(1, "Back");
	buttons.push_back(mHeader);
	buttons.push_back(mBackButton);
	for (int i = 0; i < 4; ++i) {
		mArmorSlots[i] = new ArmorSlotButton(10 + i, i);
		buttons.push_back(mArmorSlots[i]);
	}
	rebuildArmorList();
}

void ArmorScreen::setupPositions() {
	if (mHeader) { mHeader->posX = 0; mHeader->posY = 0; mHeader->width = width; mHeader->height = 30; }
	if (mBackButton) { mBackButton->posX = 4; mBackButton->posY = 5; mBackButton->width = 38; mBackButton->height = 20; }

	int wBase = static_cast<int>(static_cast<float>(width) / 1.8f) - 20;
	mPaneX = 10;
	mPaneY = 32;
	mPaneW = std::max(32, wBase & ~31);
	mPaneH = std::max(32, height - 40);

	int slotX = mPaneW + 20;
	for (int i = 0; i < 4; ++i) {
		if (mArmorSlots[i]) {
			mArmorSlots[i]->posX = slotX;
			mArmorSlots[i]->posY = 32 + 24 * i;
			mArmorSlots[i]->width = 20;
			mArmorSlots[i]->height = 20;
		}
	}

	int rightStart = slotX + 20;
	int remW = std::max(20, width - rightStart);
	mBoxX = rightStart + remW / 10;
	mBoxY = 32;
	mBoxW = std::max(20, remW - 2 * (remW / 10));
	mBoxH = mPaneH;
}

void ArmorScreen::render(int mouseX, int mouseY, float partialTicks) {
	static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
	static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
	static NinePatchLayer playerBox("textures/gui/spritesheet.png", IntRectangle{ 0, 20, 8, 8 }, 3, 3, 3, 3, 256, 256);
	paneFrame.setExcluded(16);

	bgLayer.draw(0, 0, width, height);
	Screen::render(mouseX, mouseY, partialTicks);

	// Left armor inventory pane
	const int totalArmorItems = static_cast<int>(mArmorInvIndices.size());
	int cols = std::max(1, mPaneW / 32);
	int rows = (totalArmorItems + cols - 1) / cols;
	int maxScroll = std::max(0, rows * 32 - mPaneH);
	if (mDragging) {
		int dy = mLastDragY - mouseY;
		if (std::abs(mouseY - mPressStartY) > 4) mDidDrag = true;
		mLastDragY = mouseY;
		mScrollY = std::max(0, std::min(maxScroll, mScrollY + dy));
	}

	fill(mPaneX, mPaneY, mPaneX + mPaneW, mPaneY + mPaneH, 0xFF333333);

	int scale = context ? context->guiScale : 2;
	int winH = context ? context->windowHeight : (height * scale);
	glEnable(GL_SCISSOR_TEST);
	glScissor(mPaneX * scale, winH - (mPaneY + mPaneH) * scale, mPaneW * scale, mPaneH * scale);
	int drawSlots = std::max(totalArmorItems, cols * std::max(1, (mPaneH + 31) / 32));
	bool hasSlotTex = bindTexture("textures/gui/gui.png");
	for (int i = 0; i < drawSlots; ++i) {
		int c = i % cols;
		int r = i / cols;
		int sx = mPaneX + c * 32;
		int sy = mPaneY + r * 32 - mScrollY;
		if (hasSlotTex) {
			blitScaled(sx, sy, 32, 32, 200, 46, 16, 16, 256, 256);
		} else {
			fill(sx + 2, sy + 2, sx + 30, sy + 30, 0x80303030);
			drawRect(sx + 2, sy + 2, sx + 30, sy + 30, 0xFF555555);
		}
		if (context && i < totalArmorItems) {
			const ItemInstance& armorItem = context->inventorySlots[static_cast<size_t>(mArmorInvIndices[static_cast<size_t>(i)])];
			drawPcItemStack(this, font, armorItem, sx + 8, sy + 8);
			hasSlotTex = bindTexture("textures/gui/gui.png");
		}
	}
	glDisable(GL_SCISSOR_TEST);
	paneFrame.draw(mPaneX - 1, mPaneY - 1, mPaneW + 2, mPaneH + 2);

	// Right player 3D preview box
	playerBox.draw(mBoxX, mBoxY, mBoxW, mBoxH);
	renderSteve3D(this, mBoxX, mBoxY, mBoxW, mBoxH, mouseX, mouseY, false);
}

void ArmorScreen::mouseClicked(int x, int y, int button) {
	if (button == 0 && x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
		mDragging = true;
		mDidDrag = false;
		mLastDragY = y;
		mPressStartY = y;
		return;
	}
	Screen::mouseClicked(x, y, button);
}

void ArmorScreen::mouseReleased(int x, int y, int button) {
	if (mDragging && !mDidDrag && context && button == 0) {
		if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
			int cols = std::max(1, mPaneW / 32);
			int c = (x - mPaneX) / 32;
			int r = (y - mPaneY + mScrollY) / 32;
			int idx = r * cols + c;
			if (idx >= 0 && idx < static_cast<int>(mArmorInvIndices.size())) {
				int invIdx = mArmorInvIndices[static_cast<size_t>(idx)];
				ItemInstance& src = context->inventorySlots[static_cast<size_t>(invIdx)];
				int targetSlot = getArmorSlotForItem(src);
				if (targetSlot >= 0 && targetSlot < 4) {
					std::swap(context->armorSlots[static_cast<size_t>(targetSlot)], src);
					rebuildArmorList();
				}
			}
		}
	}
	mDragging = false;
	mDidDrag = false;
	Screen::mouseReleased(x, y, button);
}

void ArmorScreen::buttonClicked(Button* button) {
	if (!context || !button) return;
	if (button->id == 1) {
		context->setScreen(new InventoryScreen());
	} else if (button->id >= 10 && button->id <= 13) {
		int slotIdx = button->id - 10;
		ItemInstance& equipped = context->armorSlots[static_cast<size_t>(slotIdx)];
		if (!equipped.isNull()) {
			if (context->addItemToInventory(equipped)) {
				equipped.setNull();
				rebuildArmorList();
			}
		}
	}
}

void ArmorScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */ || key == 69 /* E */) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool ArmorScreen::handleBackEvent(bool /*isDown*/) {
	if (context) context->setScreen(new InventoryScreen());
	return true;
}

// --- CreativeInventoryScreen ---
namespace {
	ItemInstance getCreativeTabIcon(int cat) {
		switch (cat) {
			case 0: return Block::mBrick ? ItemInstance(Block::mBrick, 1, 0) : ItemInstance();
			case 1: return Block::mBookshelf ? ItemInstance(Block::mBookshelf, 1, 0) : ItemInstance();
			case 2: return Item::mSword_iron ? ItemInstance(Item::mSword_iron, 1, 0) : ItemInstance();
			case 3: return Item::mSeeds_wheat ? ItemInstance(Item::mSeeds_wheat, 1, 0) : ItemInstance();
			default: return ItemInstance();
		}
	}

	class CreativeTouchTabButton : public Button {
	public:
		CreativeTouchTabButton(int id, int cat, const int* selectedCat)
			: Button(id, "")
			, mCat(cat)
			, mSelectedCat(selectedCat)
			, mBg("textures/gui/spritesheet.png", IntRectangle{ 49, 43, 14, 14 }, 3, 3, 3, 3, 256, 256) {}

		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			bool isSelected = (mSelectedCat && *mSelectedCat == mCat);
			mBg.draw(posX, posY, width, height);
			if (!isSelected) {
				fill(posX + 1, posY + 1, posX + width - 1, posY + height - 1, 0x45000000);
			}
			ItemInstance icon = getCreativeTabIcon(mCat);
			if (!icon.isNull()) {
				int ix = posX + (width - 16) / 2;
				int iy = posY + (height - 16) / 2 + (pressed ? 1 : 0);
				drawItemInSlot(ctx ? ctx->font : nullptr, icon, ix, iy, false);
			}
		}

	private:
		int mCat;
		const int* mSelectedCat;
		NinePatchLayer mBg;
	};

	class CreativeTouchCloseButton : public Button {
	public:
		explicit CreativeTouchCloseButton(int id)
			: Button(id, "")
			, mBg("textures/gui/spritesheet.png", IntRectangle{ 49, 43, 14, 14 }, 3, 3, 3, 3, 256, 256) {}

		void render(GuiContext* ctx, int mouseX, int mouseY) override {
			if (!visible) return;
			mBg.draw(posX, posY, width, height);
			if (bindTexture("textures/gui/spritesheet.png")) {
				int ix = posX + (width - 14) / 2;
				int iy = posY + (height - 14) / 2 + (pressed ? 1 : 0);
				blitScaled(ix, iy, 14, 14, 60, 0, 18, 18, 256, 256);
			} else if (ctx && ctx->font) {
				drawCenteredString(ctx->font, "X", posX + width / 2, posY + (height - 8) / 2, 0xFFFFFFFF);
			}
		}

	private:
		NinePatchLayer mBg;
	};
} // namespace

CreativeInventoryScreen::~CreativeInventoryScreen() {
	delete mSideInventory;
	mSideInventory = nullptr;
}

bool CreativeInventoryScreen::renderGameBehind() const {
	return !isTouchUI(context);
}

void CreativeInventoryScreen::ensureCreativeItems() {
	if (!mFilteredItems[0].empty()) return;
	Recipes::getInstance()->init();
	if (Item::mCreativeList.empty()) {
		Item::initCreativeItems();
	}

	auto& build = mFilteredItems[0];
	auto& decor = mFilteredItems[1];
	auto& tools = mFilteredItems[2];
	auto& misc = mFilteredItems[3];

	for (const ItemInstance& inst : Item::mCreativeList) {
		if (inst.isNull()) continue;
		const Item* it = inst.getItem();
		if (!it) continue;
		CreativeItemCategory cat = it->getCreativeCategory();
		if (cat == CreativeItemCategory::None) continue;
		switch (cat) {
			case CreativeItemCategory::BuildingBlocks:
				build.push_back(inst);
				break;
			case CreativeItemCategory::Decorations:
				decor.push_back(inst);
				break;
			case CreativeItemCategory::Tools:
				tools.push_back(inst);
				break;
			case CreativeItemCategory::Miscellaneous:
			case CreativeItemCategory::All:
			default:
				misc.push_back(inst);
				break;
		}
	}
}

int CreativeInventoryScreen::getMaxScroll() const {
	int cat = std::max(0, std::min(3, mCategory));
	int total = static_cast<int>(mFilteredItems[cat].size());
	int cols = std::max(1, mPaneCols);
	int rows = (total + cols - 1) / cols;
	return std::max(0, rows * mCellSize - mPaneH);
}

void CreativeInventoryScreen::init() {
	if (context) context->ensureInventoryInitialized();
	ensureCreativeItems();
	mCatButtons.clear();
	mCloseButton = nullptr;
	mInventoryButton = nullptr;
	delete mSideInventory;
	mSideInventory = nullptr;
	mShowSurvivalInv = false;
	mCarriedItem.setNull();
	mDragging = false;
	mDidDrag = false;
	mScrollY = 0;

	if (isTouchUI(context)) {
		for (int i = 0; i < 4; ++i) {
			Button* b = new CreativeTouchTabButton(10 + i, i, &mCategory);
			mCatButtons.push_back(b);
			buttons.push_back(b);
		}
		mCloseButton = new CreativeTouchCloseButton(1);
		buttons.push_back(mCloseButton);
		mInventoryButton = new Button(2, "Inv");
		buttons.push_back(mInventoryButton);
	} else {
		static const char* cats[4] = { "Building", "Decor", "Tools", "Misc" };
		for (int i = 0; i < 4; ++i) {
			Button* b = new Button(10 + i, cats[i]);
			mCatButtons.push_back(b);
			buttons.push_back(b);
		}
		mCloseButton = new Button(1, "X");
		buttons.push_back(mCloseButton);
		mInventoryButton = new Button(2, "Inv");
		buttons.push_back(mInventoryButton);
	}
}

void CreativeInventoryScreen::setupPositions() {
	if (isTouchUI(context)) {
		int tabSize = std::min(30, std::max(20, (height - 25) / 5 - 2));
		mTabSize = tabSize;
		mFrameX = tabSize + 2;
		mFrameY = 2;
		mFrameW = std::max(64, width - 4 - tabSize);
		mFrameH = std::max(48, height - 25);

		if (mCloseButton) {
			mCloseButton->posX = mFrameX - tabSize + 3;
			mCloseButton->posY = mFrameY;
			mCloseButton->width = tabSize;
			mCloseButton->height = tabSize - 1;
		}
		int tabY = mFrameY + mFrameH - tabSize;
		for (size_t i = 0; i < mCatButtons.size(); ++i) {
			mCatButtons[i]->posX = mFrameX - tabSize + 3;
			mCatButtons[i]->posY = tabY;
			mCatButtons[i]->width = tabSize;
			mCatButtons[i]->height = tabSize;
			mCatButtons[i]->active = true;
			tabY -= (tabSize + 2);
		}
		if (mInventoryButton) {
			mInventoryButton->posX = mFrameX - tabSize + 3;
			mInventoryButton->posY = tabY;
			mInventoryButton->width = tabSize;
			mInventoryButton->height = tabSize;
		}

		mCellSize = 26;
		int availW = std::max(mCellSize, mFrameW - 14);
		mPaneCols = std::max(1, availW / mCellSize);
		mPaneW = mPaneCols * mCellSize;
		mPaneX = mFrameX + (availW - mPaneW) / 2 + 7;
		mPaneY = mFrameY + 8;
		mPaneH = std::max(mCellSize, mFrameH - 16);
		mScrollY = std::max(0, std::min(getMaxScroll(), mScrollY));
		return;
	}

	int pw = 196, ph = 136;
	int invW = 176, invH = 166, gap = 8;
	int px = mShowSurvivalInv ? (width - (pw + gap + invW)) / 2 : (width - pw) / 2;
	int py = (height - ph) / 2;
	for (size_t i = 0; i < mCatButtons.size(); ++i) {
		mCatButtons[i]->posX = px + static_cast<int>(i) * 44;
		mCatButtons[i]->posY = py - 21;
		mCatButtons[i]->width = 42;
		mCatButtons[i]->height = 19;
		mCatButtons[i]->active = (static_cast<int>(i) != mCategory);
	}
	if (mCloseButton) {
		mCloseButton->posX = px + pw - 20;
		mCloseButton->posY = py - 21;
		mCloseButton->width = 20;
		mCloseButton->height = 19;
	}
	if (mInventoryButton) {
		mInventoryButton->visible = !mShowSurvivalInv;
		mInventoryButton->posX = px + pw + 4;
		mInventoryButton->posY = py + 18;
		mInventoryButton->width = 34;
		mInventoryButton->height = 20;
	}
	if (mShowSurvivalInv && mSideInventory) {
		mSideInventory->width = width;
		mSideInventory->height = height;
		mSideInventory->font = font;
		mSideInventory->setEmbeddedPos(px + pw + gap, (height - invH) / 2);
		mSideInventory->setupPositions();
	}
	mCellSize = 18;
	mPaneCols = 9;
	mPaneX = px + 8;
	mPaneY = py + 18;
	mPaneW = 9 * 18;
	mPaneH = 5 * 18;
	mScrollY = std::max(0, std::min(getMaxScroll(), mScrollY));
}

void CreativeInventoryScreen::render(int mouseX, int mouseY, float partialTicks) {
	int cat = std::max(0, std::min(3, mCategory));
	const auto& list = mFilteredItems[cat];
	int maxScroll = getMaxScroll();

	if (mDragging) {
		int dy = mLastDragY - mouseY;
		if (std::abs(mouseY - mPressStartY) > 4) mDidDrag = true;
		mLastDragY = mouseY;
		mScrollY = std::max(0, std::min(maxScroll, mScrollY + dy));
	}

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer frameLayer("textures/gui/spritesheet.png", IntRectangle{ 34, 43, 14, 14 }, 3, 3, 3, 3, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);

		bgLayer.draw(0, 0, width, height);

		// Render inactive tabs behind main frame (MCPE 0.8.1 CreativeInventoryScreen::render)
		for (size_t i = 0; i < mCatButtons.size(); ++i) {
			if (static_cast<int>(i) != mCategory) {
				mCatButtons[i]->render(context, mouseX, mouseY);
			}
		}
		if (mCloseButton) mCloseButton->render(context, mouseX, mouseY);
		if (mInventoryButton) mInventoryButton->render(context, mouseX, mouseY);

		frameLayer.draw(mFrameX, mFrameY, mFrameW, mFrameH);

		fill(mPaneX, mPaneY, mPaneX + mPaneW, mPaneY + mPaneH, 0xFF333333);

		int scale = context ? context->guiScale : 2;
		int winH = context ? context->windowHeight : (height * scale);
		glEnable(GL_SCISSOR_TEST);
		glScissor(mPaneX * scale, winH - (mPaneY + mPaneH) * scale, mPaneW * scale, mPaneH * scale);

		bool hasSlotTex = bindTexture("textures/gui/gui.png");
		int minRows = std::max(1, (mPaneH + mCellSize - 1) / mCellSize);
		int totalCells = std::max(static_cast<int>(list.size()), minRows * mPaneCols);
		for (int i = 0; i < totalCells; ++i) {
			int col = i % mPaneCols;
			int row = i / mPaneCols;
			int sx = mPaneX + col * mCellSize;
			int sy = mPaneY + row * mCellSize - mScrollY;
			if (sy + mCellSize < mPaneY || sy > mPaneY + mPaneH) continue;

			if (hasSlotTex) {
				blitScaled(sx, sy, mCellSize, mCellSize, 200, 46, 16, 16, 256, 256);
			} else {
				fill(sx + 1, sy + 1, sx + mCellSize - 1, sy + mCellSize - 1, 0xFF2B2B2B);
				drawRect(sx + 1, sy + 1, sx + mCellSize - 1, sy + mCellSize - 1, 0xFF555555);
			}
			if (i == mSelectedCreativeIdx) {
				drawRect(sx + 1, sy + 1, sx + mCellSize - 1, sy + mCellSize - 1, 0xFFFFFFFF);
			}
			if (i < static_cast<int>(list.size())) {
				drawPcItemStack(this, font, list[static_cast<size_t>(i)], sx + (mCellSize - 16) / 2, sy + (mCellSize - 16) / 2);
				hasSlotTex = bindTexture("textures/gui/gui.png");
			}
		}
		glDisable(GL_SCISSOR_TEST);
		paneFrame.draw(mPaneX - 1, mPaneY - 1, mPaneW + 2, mPaneH + 2);

		// Render active tab overlapping the frame edge
		if (mCategory >= 0 && mCategory < static_cast<int>(mCatButtons.size())) {
			mCatButtons[static_cast<size_t>(mCategory)]->render(context, mouseX, mouseY);
		}

		drawHotbarOverlay(this, font, context, width, height);
		return;
	}

	// PC Mode
	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 196, ph = 136;
	int px = mShowSurvivalInv ? (width - (pw + 8 + 176)) / 2 : (width - pw) / 2;
	int py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);

	static const char* catTitles[4] = { "Building Blocks", "Decorations", "Tools & Armor", "Miscellaneous" };
	if (font) drawString(font, catTitles[cat], px + 8, py + 6, 0xFF404040, false);

	std::vector<TooltipLine> hoverLines;

	// Creative 9x5 scrollable grid
	int scale = context ? context->guiScale : 2;
	int winH = context ? context->windowHeight : (height * scale);
	glEnable(GL_SCISSOR_TEST);
	glScissor(mPaneX * scale, winH - (mPaneY + mPaneH) * scale, mPaneW * scale, mPaneH * scale);
	int totalRows = std::max(5, (static_cast<int>(list.size()) + 8) / 9);
	for (int r = 0; r < totalRows; ++r) {
		int sy = mPaneY + r * 18 - mScrollY;
		if (sy + 18 <= mPaneY || sy >= mPaneY + mPaneH) continue;
		for (int c = 0; c < 9; ++c) {
			int idx = r * 9 + c;
			int sx = mPaneX + c * 18;
			ItemInstance cellItem = (idx < static_cast<int>(list.size())) ? list[static_cast<size_t>(idx)] : ItemInstance();
			int effMouseY = (mouseY >= mPaneY && mouseY < mPaneY + mPaneH) ? mouseY : -9999;
			renderPcSlotWithItem(this, font, sx, sy, cellItem, mouseX, effMouseY, nullptr, hoverLines);
		}
	}
	glDisable(GL_SCISSOR_TEST);

	// Scrollbar track on right
	int sbX = px + pw - 16;
	int sbY = mPaneY;
	int sbW = 10;
	int sbH = mPaneH;
	fill(sbX, sbY, sbX + sbW, sbY + sbH, 0xFF555555);
	drawRect(sbX, sbY, sbX + sbW, sbY + sbH, 0xFF222222);
	int thumbH = (maxScroll > 0) ? std::max(14, sbH * mPaneH / (totalRows * 18)) : sbH - 2;
	int thumbY = sbY + 1 + ((maxScroll > 0) ? (mScrollY * (sbH - 2 - thumbH) / maxScroll) : 0);
	fill(sbX + 1, thumbY, sbX + sbW - 1, thumbY + thumbH, 0xFFC6C6C6);
	drawRect(sbX + 1, thumbY, sbX + sbW - 1, thumbY + thumbH, 0xFF888888);

	// Hotbar 9x1 (slots 0..8)
	for (int c = 0; c < 9; ++c) {
		ItemInstance hbItem = context ? context->inventorySlots[static_cast<size_t>(c)] : ItemInstance();
		int sx = px + 8 + c * 18;
		int sy = py + 112;
		renderPcSlotWithItem(this, font, sx, sy, hbItem, mouseX, mouseY, nullptr, hoverLines);
		if (context && context->selectedHotbarSlot == c) {
			drawRect(sx, sy, sx + 18, sy + 18, 0xFFFFFFFF);
		}
	}

	Screen::render(mouseX, mouseY, partialTicks);
	if (mShowSurvivalInv && mSideInventory) {
		mSideInventory->render(mouseX, mouseY, partialTicks);
	}

	if (mCarriedItem.isNull() && !hoverLines.empty()) {
		drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	}
	if (!mCarriedItem.isNull()) {
		drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void CreativeInventoryScreen::mouseClicked(int x, int y, int button) {
	if (isTouchUI(context)) {
		if (button == 0) {
			if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
				mDragging = true;
				mDidDrag = false;
				mLastDragY = y;
				mPressStartY = y;
				return;
			}
			int barX = width / 2 - 91;
			int barY = height - 22;
			if (x >= barX && x < barX + 180 && y >= barY && y < height && context) {
				context->selectedHotbarSlot = std::max(0, std::min(8, (x - barX) / 20));
				return;
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		int cat = std::max(0, std::min(3, mCategory));
		const auto& list = mFilteredItems[cat];
		int pw = 196, ph = 136;
		int px = mShowSurvivalInv ? (width - (pw + 8 + 176)) / 2 : (width - pw) / 2;
		int py = (height - ph) / 2;
		if (mShowSurvivalInv && mSideInventory) {
			Button* sideClose = mSideInventory->getCloseButton();
			if (button == 0 && sideClose && sideClose->pointInside(x, y)) {
				mShowSurvivalInv = false;
				setupPositions();
				return;
			}
			int invX = px + pw + 8;
			int invY = (height - 166) / 2;
			if (x >= invX && x < invX + 176 && y >= invY && y < invY + 166) {
				mSideInventory->mouseClicked(x, y, button);
				return;
			}
		}

		// Click inside creative grid
		if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
			int col = (x - mPaneX) / 18;
			int row = (y - mPaneY + mScrollY) / 18;
			int idx = row * 9 + col;
			if (idx >= 0 && idx < static_cast<int>(list.size())) {
				const ItemInstance& chosen = list[static_cast<size_t>(idx)];
				int maxStack = std::max(1, static_cast<int>(chosen.getMaxStackSize()));
				if (button == 1) {
					// Quick equip into selected hotbar slot
					int hbSlot = std::max(0, std::min(8, context->selectedHotbarSlot));
					ItemInstance equip(chosen);
					equip.set(maxStack);
					context->inventorySlots[static_cast<size_t>(hbSlot)] = equip;
				} else {
					if (mCarriedItem.isNull()) {
						mCarriedItem = chosen;
						mCarriedItem.set(maxStack);
					} else if (mCarriedItem.sameItemAndAux(&chosen) && mCarriedItem.hasSameUserData(chosen)) {
						mCarriedItem.set(maxStack);
					} else {
						mCarriedItem.setNull();
					}
				}
			} else if (button == 0 && !mCarriedItem.isNull()) {
				mCarriedItem.setNull();
			}
			return;
		}

		// Click on scrollbar
		int sbX = px + pw - 16;
		if (button == 0 && x >= sbX && x < sbX + 10 && y >= mPaneY && y < mPaneY + mPaneH) {
			int maxScroll = getMaxScroll();
			if (maxScroll > 0) {
				float frac = static_cast<float>(y - mPaneY) / static_cast<float>(std::max(1, mPaneH - 1));
				mScrollY = static_cast<int>(std::max(0.0f, std::min(1.0f, frac)) * static_cast<float>(maxScroll));
			}
			return;
		}

		// Click on hotbar slots (0..8)
		for (int c = 0; c < 9; ++c) {
			if (pointInSlot(x, y, px + 8 + c * 18, py + 112)) {
				ItemInstance& slot = context->inventorySlots[static_cast<size_t>(c)];
				if (button == 1 && mCarriedItem.isNull()) {
					if (!slot.isNull()) {
						slot.setNull();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
				} else if (handlePcNormalSlotClick(slot, mCarriedItem, button)) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
				context->selectedHotbarSlot = c;
				return;
			}
		}

		// Click outside deletes carried item in creative
		if ((x < px || x >= px + pw || y < py || y >= py + ph) && !mCarriedItem.isNull()) {
			mCarriedItem.setNull();
			return;
		}
	}

	Screen::mouseClicked(x, y, button);
}

void CreativeInventoryScreen::mouseReleased(int x, int y, int button) {
	if (mDragging && !mDidDrag && isTouchUI(context) && context && button == 0) {
		if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
			int cat = std::max(0, std::min(3, mCategory));
			const auto& list = mFilteredItems[cat];
			int col = (x - mPaneX) / mCellSize;
			int row = (y - mPaneY + mScrollY) / mCellSize;
			int idx = row * mPaneCols + col;
			if (idx >= 0 && idx < static_cast<int>(list.size())) {
				mSelectedCreativeIdx = idx;
				const ItemInstance& chosen = list[static_cast<size_t>(idx)];
				// Match MCPE 0.8.1 CreativeInventoryScreen::addItem(): select if already in hotbar, else put in selected slot
				int foundSlot = -1;
				for (int i = 0; i < 9; ++i) {
					const ItemInstance& cur = context->inventorySlots[static_cast<size_t>(i)];
					if (!cur.isNull() && cur.sameItemAndAux(&chosen)) {
						foundSlot = i;
						break;
					}
				}
				if (foundSlot >= 0) {
					context->selectedHotbarSlot = foundSlot;
					context->playUISound("random.pop2", 1.0f, 0.3f);
				} else {
					int hbSlot = std::max(0, std::min(8, context->selectedHotbarSlot));
					ItemInstance equip(chosen);
					equip.set(1);
					context->inventorySlots[static_cast<size_t>(hbSlot)] = equip;
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
			}
		}
	}
	mDragging = false;
	mDidDrag = false;
	Screen::mouseReleased(x, y, button);
}

void CreativeInventoryScreen::mouseScrolled(double yoffset) {
	if (yoffset == 0.0) return;
	int step = isTouchUI(context) ? 26 : 18;
	int maxScroll = getMaxScroll();
	mScrollY = std::max(0, std::min(maxScroll, mScrollY - static_cast<int>(yoffset) * step));
}

void CreativeInventoryScreen::buttonClicked(Button* button) {
	if (!context || !button) return;
	if (button->id == 1) {
		mCarriedItem.setNull();
		context->startGame();
	} else if (button->id == 2) {
		if (isTouchUI(context)) {
			mCarriedItem.setNull();
			context->setScreen(new InventoryScreen());
		} else {
			mShowSurvivalInv = !mShowSurvivalInv;
			if (mShowSurvivalInv && !mSideInventory) {
				mSideInventory = new InventoryScreen();
				mSideInventory->context = context;
				mSideInventory->font = font;
				mSideInventory->width = width;
				mSideInventory->height = height;
				mSideInventory->setExternalCarried(&mCarriedItem);
				mSideInventory->init();
			}
			setupPositions();
		}
	} else if (button->id >= 10 && button->id <= 13) {
		mCategory = button->id - 10;
		mScrollY = 0;
		mSelectedCreativeIdx = -1;
		setupPositions();
	}
}

void CreativeInventoryScreen::keyPressed(int key) {
	if (key == 69 || key == 256) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool CreativeInventoryScreen::handleBackEvent(bool /*isDown*/) {
	mCarriedItem.setNull();
	if (context) context->startGame();
	return true;
}

// --- PaneCraftingScreen ---
PaneCraftingScreen::PaneCraftingScreen(int numCategories, int singleIconIndex, bool is2x2, const std::string& pcTitle)
	: mNumCategories(numCategories)
	, mSingleIconIndex(singleIconIndex)
	, mIs2x2(is2x2)
	, mPcTitle(pcTitle) {
}

bool PaneCraftingScreen::renderGameBehind() const {
	return !isTouchUI(context);
}

void PaneCraftingScreen::updateCraftingResult() {
	Recipes::getInstance()->init();
	mResultSlot = Recipes::getInstance()->findMatchingRecipe(mCraftGrid, mNumCategories == 1);
}

void PaneCraftingScreen::closeScreen() {
	if (!context) return;
	if (!isTouchUI(context)) {
		returnCraftingItemsToContext(context, mCarriedItem, mCraftGrid);
		mResultSlot.setNull();
	}
	if (isTouchUI(context) && mIs2x2) {
		context->setScreen(new InventoryScreen());
	} else {
		context->startGame();
	}
}

void PaneCraftingScreen::recheckRecipes() {
	mTouchRecipes.clear();
	if (!context) return;
	Recipes::getInstance()->init();

	bool isStonecutter = (mNumCategories == 1 && mSingleIconIndex == 5);
	int catMask = 1 << mCategory;
	int maxGridSize = mIs2x2 ? 2 : 3;

	auto countInInventory = [&](int id, int aux) -> int {
		int total = 0;
		for (const ItemInstance& slot : context->inventorySlots) {
			if (!slot.isNull() && slot.getId() == id && (aux == -1 || slot.getAuxValue() == aux)) {
				total += static_cast<int>(slot.getStackSize());
			}
		}
		return total;
	};

	const CraftingRecipe* prevSelected = (mSelectedRecipe >= 0 && mSelectedRecipe < static_cast<int>(mTouchRecipes.size()))
		? mTouchRecipes[static_cast<size_t>(mSelectedRecipe)].recipe
		: nullptr;

	for (const auto& uptr : Recipes::getInstance()->getRecipes()) {
		const CraftingRecipe* rec = uptr.get();
		if (!rec) continue;
		if (isStonecutter) {
			if (!rec->isStonecutter()) continue;
		} else {
			if (rec->getCraftingSize() > maxGridSize) continue;
			if ((static_cast<int>(rec->getCategory()) & catMask) == 0) continue;
		}

		TouchRecipeEntry entry;
		entry.recipe = rec;
		entry.result = rec->getResultItem();
		entry.name = getItemDisplayName(entry.result);
		entry.desc = getItemDescription(entry.result);
		entry.inventoryCount = countInInventory(entry.result.getId(), entry.result.getAuxValue());

		bool allMet = true;
		for (const ItemInstance& ing : rec->getCompactIngredients()) {
			TouchRecipeReq req;
			req.item = ing;
			req.need = static_cast<int>(ing.getStackSize());
			req.have = countInInventory(ing.getId(), ing.getAuxValue());
			if (req.have < req.need) allMet = false;
			entry.reqs.push_back(req);
		}
		entry.canBeCrafted = allMet;
		mTouchRecipes.push_back(std::move(entry));
	}

	sortRecipes();

	if (prevSelected) {
		for (size_t i = 0; i < mTouchRecipes.size(); ++i) {
			if (mTouchRecipes[i].recipe == prevSelected) {
				mSelectedRecipe = static_cast<int>(i);
				break;
			}
		}
	}
	if (mSelectedRecipe < 0 || mSelectedRecipe >= static_cast<int>(mTouchRecipes.size())) {
		mSelectedRecipe = 0;
	}
}

void PaneCraftingScreen::sortRecipes() {
	std::stable_sort(mTouchRecipes.begin(), mTouchRecipes.end(), [](const TouchRecipeEntry& a, const TouchRecipeEntry& b) {
		if (a.canBeCrafted != b.canBeCrafted) return a.canBeCrafted > b.canBeCrafted;
		return a.name < b.name;
	});
}

void PaneCraftingScreen::init() {
	mCatButtons.clear();
	mCraftButton = nullptr;
	mCloseButton = nullptr;
	if (context) context->ensureInventoryInitialized();
	mCraftGrid.clear();
	mResultSlot.setNull();
	mCarriedItem.setNull();

	if (isTouchUI(context)) {
		for (int i = 0; i < mNumCategories; ++i) {
			int iconIdx = (mNumCategories == 1) ? mSingleIconIndex : i;
			Button* tabBtn = new CategoryTabButton(100 + i, iconIdx, &mCategory, i);
			mCatButtons.push_back(tabBtn);
			buttons.push_back(tabBtn);
		}
		mCraftButton = new CraftButton(2);
		mCloseButton = new ImageButton(1, "textures/gui/spritesheet.png", 60, 0, 18, 18, false);
		buttons.push_back(mCraftButton);
		buttons.push_back(mCloseButton);
		recheckRecipes();
	} else {
		mCloseButton = new PcCloseButton(1);
		buttons.push_back(mCloseButton);
	}
}

void PaneCraftingScreen::setupPositions() {
	if (isTouchUI(context)) {
		int v2 = std::max(4, mNumCategories);
		int tabSize = std::max(16, (height - 16) / v2);
		for (size_t i = 0; i < mCatButtons.size(); ++i) {
			mCatButtons[i]->posX = 6;
			mCatButtons[i]->posY = 6 + static_cast<int>(i) * (tabSize + 1);
			mCatButtons[i]->width = tabSize;
			mCatButtons[i]->height = tabSize;
		}

		mListX = tabSize + 12;
		mListY = 8;
		mListW = std::max(40, width - mListX - 100);
		mListH = std::max(24, height - 16);

		if (mCraftButton) {
			mCraftButton->posX = width - 95;
			mCraftButton->posY = 20;
			mCraftButton->width = 88;
			mCraftButton->height = 62;
		}
		if (mCloseButton) {
			mCloseButton->posX = width - 19;
			mCloseButton->posY = 0;
			mCloseButton->width = 19;
			mCloseButton->height = 19;
		}
		return;
	}

	int pw = 176, ph = 166;
	int px = (width - pw) / 2;
	int py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

void PaneCraftingScreen::render(int mouseX, int mouseY, float partialTicks) {
	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer frameLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 20, 8, 8 }, 1, 2, 1, 2, 256, 256);
		static NinePatchLayer rowSel("textures/gui/spritesheet.png", IntRectangle{ 20, 32, 8, 8 }, 2, 2, 2, 2, 256, 256);
		static NinePatchLayer rowUnsel("textures/gui/spritesheet.png", IntRectangle{ 28, 32, 8, 8 }, 2, 2, 2, 2, 256, 256);
		frameLayer.setExcluded(16);

		if (mSelectedRecipe < 0 || mSelectedRecipe >= static_cast<int>(mTouchRecipes.size())) {
			mSelectedRecipe = 0;
		}
		const TouchRecipeEntry* activeRecipe = mTouchRecipes.empty() ? nullptr : &mTouchRecipes[static_cast<size_t>(mSelectedRecipe)];
		if (mCraftButton) {
			static_cast<CraftButton*>(mCraftButton)->setRecipe(activeRecipe);
		}

		bgLayer.draw(0, 0, width, height);
		Screen::render(mouseX, mouseY, partialTicks);

		const int rowH = 22;
		int maxScroll = std::max(0, static_cast<int>(mTouchRecipes.size()) * rowH - mListH);
		if (mDragging) {
			int dy = mLastDragY - mouseY;
			mLastDragY = mouseY;
			mScrollY = std::max(0, std::min(maxScroll, mScrollY + dy));
		}

		int scale = context ? context->guiScale : 2;
		int winH = context ? context->windowHeight : (height * scale);
		glEnable(GL_SCISSOR_TEST);
		glScissor(mListX * scale, winH - (mListY + mListH) * scale, mListW * scale, mListH * scale);
		for (size_t i = 0; i < mTouchRecipes.size(); ++i) {
			const TouchRecipeEntry& rec = mTouchRecipes[i];
			int ry = mListY + static_cast<int>(i) * rowH - mScrollY;
			bool sel = (static_cast<int>(i) == mSelectedRecipe);
			(sel ? rowSel : rowUnsel).draw(mListX, ry, mListW, rowH);

			// Result icon (16x16) on the right side of the row
			drawPcItemStack(this, nullptr, rec.result, mListX + mListW - 18, ry + 3);

			if (font) {
				if (rec.canBeCrafted) {
					font->drawShadow(rec.name, mListX + 5, ry + 6, sel ? 0xFFFFFFA0 : 0xFFF0F0F0);
				} else {
					font->draw(rec.name, mListX + 6, ry + 8, 0xC0AAAAAA);
					font->draw(rec.name, mListX + 5, ry + 7, 0xC0635558);
				}

				if (rec.inventoryCount > 0) {
					std::string cnt = std::to_string(rec.inventoryCount);
					glPushMatrix();
					glScalef(0.66667f, 0.66667f, 1.0f);
					int tx = static_cast<int>(static_cast<float>(mListX + mListW - 4 * static_cast<int>(cnt.size()) - 2) * 1.5f);
					int ty = static_cast<int>(static_cast<float>(ry + rowH - 8) * 1.5f);
					font->drawShadow(cnt, tx, ty, rec.canBeCrafted ? 0xFFF0F0F0 : 0xC0635558);
					glPopMatrix();
				}
			}
		}
		fillGradient(mListX, mListY, mListX + mListW, mListY + 6, 0x44000000, 0x00000000);
		fillGradient(mListX, mListY + mListH - 6, mListX + mListW, mListY + mListH, 0x00000000, 0x44000000);
		glDisable(GL_SCISSOR_TEST);

		frameLayer.draw(mListX - 1, mListY - 2, mListW + 2, mListH + 4);

		if (activeRecipe && font && mCraftButton) {
			drawWordWrap(font, activeRecipe->desc, mCraftButton->posX, mCraftButton->posY + mCraftButton->height + 6, mCraftButton->width, 0xFFF0F0F0);
		}
		return;
	}

	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 176, ph = 166;
	int px = (width - pw) / 2;
	int py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);

	std::vector<TooltipLine> hoverLines;
	if (font) drawString(font, (mNumCategories == 1) ? "Stonecutter" : "Crafting", px + 28, py + 6, 0xFF404040, false);

	// 3x3 crafting grid at (px + 29, py + 16)
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			renderPcSlotWithItem(this, font, px + 29 + c * 18, py + 16 + r * 18, mCraftGrid.at(r * 3 + c), mouseX, mouseY, nullptr, hoverLines);
		}
	}

	// Arrow at (px + 90, py + 35)
	if (bindTexture("textures/gui/newgui/arrow_large.png")) {
		blitScaled(px + 90, py + 35, 22, 15, 0, 0, 22, 15, 22, 15);
	} else if (font) {
		drawString(font, "->", px + 94, py + 39, 0xFF404040, false);
	}

	// Large result slot (26x26) at (px + 123, py + 34), hit-box (18x18) at (px + 127, py + 38)
	drawPcLargeSlotBox(this, px + 123, py + 34);
	if (!mResultSlot.isNull()) {
		drawPcItemStack(this, font, mResultSlot, px + 128, py + 39);
	}
	if (pointInSlot(mouseX, mouseY, px + 127, py + 38)) {
		fill(px + 128, py + 39, px + 144, py + 55, 0x80FFFFFF);
		if (!mResultSlot.isNull()) {
			hoverLines = buildItemTooltipLines(mResultSlot);
		}
	}

	if (font) drawString(font, "Inventory", px + 8, py + 72, 0xFF404040, false);
	renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);

	Screen::render(mouseX, mouseY, partialTicks);

	if (mCarriedItem.isNull() && !hoverLines.empty()) {
		drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	}
	if (!mCarriedItem.isNull()) {
		drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void PaneCraftingScreen::mouseClicked(int x, int y, int button) {
	if (isTouchUI(context)) {
		if (button == 0 && x >= mListX && x < mListX + mListW && y >= mListY && y < mListY + mListH) {
			mDragging = true;
			mLastDragY = y;
			int idx = (y - mListY + mScrollY) / 22;
			if (idx >= 0 && idx < static_cast<int>(mTouchRecipes.size())) {
				mSelectedRecipe = idx;
			}
			return;
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		int pw = 176, ph = 166;
		int px = (width - pw) / 2;
		int py = (height - ph) / 2;

		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				if (pointInSlot(x, y, px + 29 + c * 18, py + 16 + r * 18)) {
					ItemInstance& cell = mCraftGrid.at(r * 3 + c);
					bool changed = context->shiftDown
						? quickMoveToPlayerInventory(context, cell)
						: handlePcNormalSlotClick(cell, mCarriedItem, button);
					if (changed) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
						updateCraftingResult();
					}
					return;
				}
			}
		}

		if (pointInSlot(x, y, px + 127, py + 38)) {
			if (context->shiftDown) {
				int crafted = 0;
				while (!mResultSlot.isNull() && crafted < 64) {
					int resNeed = static_cast<int>(mResultSlot.getStackSize());
					int resMax = std::max(1, static_cast<int>(mResultSlot.getMaxStackSize()));
					int avail = 0;
					for (const ItemInstance& slot : context->inventorySlots) {
						if (slot.isNull()) { avail += resMax; break; }
						if (slot.sameItemAndAux(&mResultSlot) && slot.hasSameUserData(mResultSlot)) {
							avail += std::max(0, resMax - static_cast<int>(slot.getStackSize()));
						}
					}
					if (avail < resNeed) break;
					ItemInstance copy(mResultSlot);
					quickMoveToPlayerInventory(context, copy);
					consumeCraftingIngredients(mCraftGrid, context);
					updateCraftingResult();
					++crafted;
				}
				if (crafted > 0) context->playUISound("random.pop2", 1.0f, 0.3f);
			} else if (handlePcResultSlotClick(mResultSlot, mCarriedItem, mCraftGrid, context)) {
				context->playUISound("random.pop2", 1.0f, 0.3f);
				updateCraftingResult();
			}
			return;
		}

		if (context->shiftDown) {
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
						ItemInstance& src = context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)];
						for (int gi = 0; gi < 9 && !src.isNull(); ++gi) {
							if (quickMoveSlotIntoSingle(src, mCraftGrid.at(gi))) {
								context->playUISound("random.pop2", 1.0f, 0.3f);
								updateCraftingResult();
								return;
							}
						}
						return;
					}
				}
			}
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(c)];
					for (int gi = 0; gi < 9 && !src.isNull(); ++gi) {
						if (quickMoveSlotIntoSingle(src, mCraftGrid.at(gi))) {
							context->playUISound("random.pop2", 1.0f, 0.3f);
							updateCraftingResult();
							return;
						}
					}
					return;
				}
			}
		}

		if (handlePcPlayerInventoryClick(context, mCarriedItem, px, py, x, y, button)) {
			return;
		}
		if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) {
			return;
		}
	}

	Screen::mouseClicked(x, y, button);
}

void PaneCraftingScreen::mouseReleased(int x, int y, int button) {
	mDragging = false;
	Screen::mouseReleased(x, y, button);
}

void PaneCraftingScreen::buttonClicked(Button* button) {
	if (!context || !button) return;
	if (button->id == 1) {
		closeScreen();
	} else if (button->id == 2 && isTouchUI(context)) {
		if (mSelectedRecipe >= 0 && mSelectedRecipe < static_cast<int>(mTouchRecipes.size())) {
			const TouchRecipeEntry& active = mTouchRecipes[static_cast<size_t>(mSelectedRecipe)];
			if (active.canBeCrafted) {
				// Check inventory has room for result before consuming ingredients
				bool hasSpace = false;
				int resMax = std::max(1, static_cast<int>(active.result.getMaxStackSize()));
				int needSpace = static_cast<int>(active.result.getStackSize());
				for (const ItemInstance& slot : context->inventorySlots) {
					if (slot.isNull()) { hasSpace = true; break; }
					if (slot.sameItemAndAux(&active.result) && slot.hasSameUserData(active.result)) {
						int rem = resMax - static_cast<int>(slot.getStackSize());
						if (rem >= needSpace) { hasSpace = true; break; }
					}
				}
				if (!hasSpace) return;
				for (const TouchRecipeReq& req : active.reqs) {
					int remaining = req.need;
					int reqId = req.item.getId();
					int reqAux = req.item.getAuxValue();
					for (ItemInstance& slot : context->inventorySlots) {
						if (remaining <= 0) break;
						if (!slot.isNull() && slot.getId() == reqId && (reqAux == -1 || slot.getAuxValue() == reqAux)) {
							int take = std::min(remaining, static_cast<int>(slot.getStackSize()));
							slot.remove(take);
							if (slot.getStackSize() <= 0) slot.setNull();
							remaining -= take;
						}
					}
				}
				context->addItemToInventory(active.result);
				if (Item::mCake && active.result.getId() == Item::mCake->getId() && Item::mBucket) {
					context->addItemToInventory(ItemInstance(Item::mBucket, 3, 0));
				}
				context->playUISound("random.pop2", 1.0f, 0.3f);
				recheckRecipes();
			}
		}
	} else if (button->id >= 100 && button->id < 100 + mNumCategories) {
		mCategory = button->id - 100;
		mSelectedRecipe = 0;
		mScrollY = 0;
		recheckRecipes();
	}
}

void PaneCraftingScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */ || key == 69 /* E */) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool PaneCraftingScreen::handleBackEvent(bool /*isDown*/) {
	closeScreen();
	return true;
}

// --- WorkbenchScreen ---
WorkbenchScreen::WorkbenchScreen(bool is2x2)
	: PaneCraftingScreen(4, 0, is2x2, "Crafting Table") {
}

// --- StonecutterScreen ---
StonecutterScreen::StonecutterScreen()
	: PaneCraftingScreen(1, 5, false, "Stonecutter") {
}

// --- Smelting helpers & Furnace tick ---
namespace {

ItemInstance getSmeltingResult(const ItemInstance& input) {
	if (input.isNull() || input.getStackSize() <= 0) return ItemInstance();
	Recipes::getInstance()->init();
	int id = input.getId();
	if (Block::mCobblestone && id == Block::mCobblestone->mID && Block::mStone) {
		return ItemInstance(Block::mStone, 1, 0);
	}
	if (Block::mSand && id == Block::mSand->mID && Block::mGlass) {
		return ItemInstance(Block::mGlass, 1, 0);
	}
	if (Block::mIronOre && id == Block::mIronOre->mID && Item::mIronIngot) {
		return ItemInstance(Item::mIronIngot, 1, 0);
	}
	if (Block::mGoldOre && id == Block::mGoldOre->mID && Item::mGoldIngot) {
		return ItemInstance(Item::mGoldIngot, 1, 0);
	}
	if (Block::mCoalOre && id == Block::mCoalOre->mID && Item::mCoal) {
		return ItemInstance(Item::mCoal, 1, 0);
	}
	if (Block::mDiamondOre && id == Block::mDiamondOre->mID && Item::mDiamond) {
		return ItemInstance(Item::mDiamond, 1, 0);
	}
	if (Block::mClay && id == Block::mClay->mID && Block::mHardenedClay) {
		return ItemInstance(Block::mHardenedClay, 1, 0);
	}
	if (Item::mClay && id == Item::mClay->getId() && Item::mBrick) {
		return ItemInstance(Item::mBrick, 1, 0);
	}
	if (Block::mNetherrack && id == Block::mNetherrack->mID && Item::mNetherbrick) {
		return ItemInstance(Item::mNetherbrick, 1, 0);
	}
	if (((Block::mLog && id == Block::mLog->mID) || (Block::mLog2 && id == Block::mLog2->mID)) && Item::mCoal) {
		return ItemInstance(Item::mCoal, 1, 1); // Charcoal
	}
	if (Item::mPorkChop_raw && id == Item::mPorkChop_raw->getId() && Item::mPorkChop_cooked) {
		return ItemInstance(Item::mPorkChop_cooked, 1, 0);
	}
	if (Item::mBeef_raw && id == Item::mBeef_raw->getId() && Item::mBeef_cooked) {
		return ItemInstance(Item::mBeef_cooked, 1, 0);
	}
	if (Item::mChicken_raw && id == Item::mChicken_raw->getId() && Item::mChicken_cooked) {
		return ItemInstance(Item::mChicken_cooked, 1, 0);
	}
	if (Item::mMutton_raw && id == Item::mMutton_raw->getId() && Item::mMutton_cooked) {
		return ItemInstance(Item::mMutton_cooked, 1, 0);
	}
	if (Item::mRabbitRaw && id == Item::mRabbitRaw->getId() && Item::mRabbitCooked) {
		return ItemInstance(Item::mRabbitCooked, 1, 0);
	}
	if (Item::mPotato && id == Item::mPotato->getId() && Item::mPotatoBaked) {
		return ItemInstance(Item::mPotatoBaked, 1, 0);
	}
	if (Item::mFish_raw_cod && id == Item::mFish_raw_cod->getId() && Item::mFish_cooked_cod) {
		return ItemInstance(Item::mFish_cooked_cod, 1, 0);
	}
	if (Item::mFish_raw_salmon && id == Item::mFish_raw_salmon->getId() && Item::mFish_cooked_salmon) {
		return ItemInstance(Item::mFish_cooked_salmon, 1, 0);
	}
	if (Block::mCactus && id == Block::mCactus->mID && Item::mDye_powder) {
		return ItemInstance(Item::mDye_powder, 1, 2); // Green dye
	}
	if (Block::mRedMushroom && id == Block::mRedMushroom->mID && Item::mDye_powder) {
		return ItemInstance(Item::mDye_powder, 1, 1); // Red dye
	}
	return ItemInstance();
}

float getFuelBurnSeconds(const ItemInstance& fuel) {
	if (fuel.isNull() || fuel.getStackSize() <= 0) return 0.0f;
	Recipes::getInstance()->init();
	int id = fuel.getId();
	if (id > 0 && id <= 255 && Block::mBlocks[id] && Block::mBlocks[id]->getMaterial().isType(MaterialType::Wood)) {
		return 15.0f; // 300 ticks (1:1 0.8.1)
	}
	if (Item::mCoal && id == Item::mCoal->getId()) return 80.0f;
	if (Block::mCoalBlock && id == Block::mCoalBlock->mID) return 800.0f;
	if (Item::mBucket && id == Item::mBucket->getId() &&
	    ((Block::mFlowingLava && fuel.getAuxValue() == Block::mFlowingLava->mID) ||
	     (Block::mStillLava && fuel.getAuxValue() == Block::mStillLava->mID))) {
		return 1000.0f; // 20000 ticks
	}
	if (Block::mWoodenSlab && id == Block::mWoodenSlab->mID) return 15.0f; // 300 ticks in 0.8.1
	if ((Item::mPickAxe_wood && id == Item::mPickAxe_wood->getId()) ||
	    (Item::mHatchet_wood && id == Item::mHatchet_wood->getId()) ||
	    (Item::mShovel_wood && id == Item::mShovel_wood->getId()) ||
	    (Item::mHoe_wood && id == Item::mHoe_wood->getId()) ||
	    (Item::mSword_wood && id == Item::mSword_wood->getId()) ||
	    (Item::mBow && id == Item::mBow->getId()) ||
	    (Item::mBowl && id == Item::mBowl->getId())) return 10.0f; // 200 ticks
	if (Item::mStick && id == Item::mStick->getId()) return 5.0f;
	if (Block::mSapling && id == Block::mSapling->mID) return 5.0f;
	return 0.0f;
}

bool handleTakeOnlySlotClick(ItemInstance& slot, ItemInstance& carried) {
	if (slot.isNull()) return false;
	int maxStack = std::max(1, static_cast<int>(slot.getMaxStackSize()));
	if (carried.isNull()) {
		carried = slot;
		slot.setNull();
		return true;
	}
	if (carried.sameItemAndAux(&slot) && carried.hasSameUserData(slot)) {
		int space = maxStack - static_cast<int>(carried.getStackSize());
		if (space > 0) {
			int move = std::min(space, static_cast<int>(slot.getStackSize()));
			carried.add(move);
			slot.remove(move);
			if (slot.getStackSize() <= 0) slot.setNull();
			return true;
		}
	}
	return false;
}

float furnaceXpRewardMultiplier(const ItemInstance& item) {
	if (item.isNull()) return 0.0f;
	auto isBlk = [&](const Block* blk) {
		return blk && (item.isInstance(blk) || item.getId() == blk->mID);
	};
	if (item.isInstance(Item::mDiamond) || item.isInstance(Item::mEmerald) || item.isInstance(Item::mGoldIngot)) {
		return 1.0f;
	}
	if (item.isInstance(Item::mIronIngot) || item.isInstance(Item::mRedStone)) {
		return 0.7f;
	}
	if (isBlk(Block::mHardenedClay) ||
	    item.isInstance(Item::mPotatoBaked) ||
	    item.isInstance(Item::mBeef_cooked) ||
	    item.isInstance(Item::mChicken_cooked) ||
	    item.isInstance(Item::mMutton_cooked) ||
	    item.isInstance(Item::mRabbitCooked) ||
	    item.isInstance(Item::mFish_cooked_cod) ||
	    item.isInstance(Item::mFish_cooked_salmon)) {
		return 0.35f;
	}
	if (item.isInstance(Item::mBrick)) {
		return 0.3f;
	}
	if (item.isInstance(Item::mDye_powder) || item.isInstance(Item::mNetherQuartz)) {
		return 0.2f;
	}
	if (isBlk(Block::mSponge)) {
		return 0.15f;
	}
	if (item.isInstance(Item::mCoal)) {
		return (item.getAuxValue() == 1) ? 0.15f : 0.1f;
	}
	if (isBlk(Block::mStoneBrick) ||
	    item.isInstance(Item::mNetherbrick) ||
	    isBlk(Block::mStone) || item.getId() == 1 ||
	    isBlk(Block::mGlass)) {
		return 0.1f;
	}
	return 0.0f;
}

void grantFurnaceSmeltXp(GuiContext* context, const ItemInstance& takenItem, int takenCount) {
	if (!context || !context->localPlayer || takenCount <= 0) return;
	float mult = furnaceXpRewardMultiplier(takenItem);
	if (mult > 0.0f) {
		float total = mult * static_cast<float>(takenCount);
		int floored = static_cast<int>(total);
		int ceiled = (static_cast<float>(floored) != total) ? (floored + 1) : floored;
		int xp = floored;
		if (total != static_cast<float>(ceiled)) {
			float frac = static_cast<float>(ceiled) - total;
			if (Math::random() >= frac) {
				xp += 1;
			}
		}
		if (xp > 0) {
			ExperienceOrb::spawnOrbs(context->localPlayer->getRegion(), context->localPlayer->getPos(), xp, context->localPlayer);
		}
	}
}

} // namespace

void syncChestDataToBlockEntity(GuiContext* ctx, const BlockCoordKey& pos, const ChestData& data) {
	if (!ctx || !ctx->activeRegion || pos.x == INT_MIN) return;
	BlockPos bp(pos.x, pos.y, pos.z);
	if (!ctx->activeRegion->hasBlock(bp)) return;
	if (BlockEntity* be = ctx->activeRegion->getBlockEntity(bp)) {
		if (auto* chest = dynamic_cast<ChestBlockEntity*>(be)) {
			for (int i = 0; i < ChestBlockEntity::CONTAINER_SIZE; ++i) {
				chest->setItem(i, data.slots[static_cast<size_t>(i)]);
			}
		}
	}
}

void syncFurnaceDataToBlockEntity(GuiContext* ctx, const BlockCoordKey& pos, const FurnaceData& fd) {
	if (!ctx || !ctx->activeRegion || pos.x == INT_MIN) return;
	BlockPos bp(pos.x, pos.y, pos.z);
	if (!ctx->activeRegion->hasBlock(bp)) return;
	if (BlockEntity* be = ctx->activeRegion->getBlockEntity(bp)) {
		if (auto* furnace = dynamic_cast<FurnaceBlockEntity*>(be)) {
			furnace->setItem(FurnaceBlockEntity::SLOT_INPUT, fd.input);
			furnace->setItem(FurnaceBlockEntity::SLOT_FUEL, fd.fuel);
			furnace->setItem(FurnaceBlockEntity::SLOT_RESULT, fd.output);
		}
	}
}

void tickFurnaces(GuiContext& ctx, float dt) {
	if (dt <= 0.0f) return;
	for (auto& kv : ctx.furnaces) {
		FurnaceData& fd = kv.second;
		if (fd.burnTime > 0.0f) {
			fd.burnTime = std::max(0.0f, fd.burnTime - dt);
		}
		ItemInstance result = getSmeltingResult(fd.input);
		bool canSmelt = !result.isNull() &&
			(fd.output.isNull() ||
			 (fd.output.sameItemAndAux(&result) && fd.output.hasSameUserData(result) &&
			  static_cast<int>(fd.output.getStackSize()) + static_cast<int>(result.getStackSize()) <= static_cast<int>(fd.output.getMaxStackSize())));

		if (canSmelt) {
			if (fd.burnTime <= 0.0f) {
				float fuelSecs = getFuelBurnSeconds(fd.fuel);
				if (fuelSecs > 0.0f) {
					fd.burnTime = fuelSecs;
					fd.burnDuration = fuelSecs;
					fd.fuel.remove(1);
					if (fd.fuel.getStackSize() <= 0) fd.fuel.setNull();
				}
			}
			if (fd.burnTime > 0.0f) {
				fd.cookTime += dt;
				if (fd.cookTime >= 10.0f) {
					fd.cookTime = 0.0f;
					fd.input.remove(1);
					if (fd.input.getStackSize() <= 0) fd.input.setNull();
					if (fd.output.isNull()) {
						fd.output = result;
					} else {
						fd.output.add(static_cast<int>(result.getStackSize()));
					}
				}
			} else {
				fd.cookTime = 0.0f;
			}
		} else {
			fd.cookTime = 0.0f;
		}
	}
}

// --- FurnaceScreen ---
FurnaceScreen::FurnaceScreen(const BlockCoordKey& pos) : mPos(pos) {}

bool FurnaceScreen::renderGameBehind() const {
	return !isTouchUI(context);
}

void FurnaceScreen::closeScreen() {
	if (context && !mCarriedItem.isNull()) {
		returnOrDropItem(context, mCarriedItem);
	}
	if (context) context->startGame();
}

void FurnaceScreen::getTouchSlotRects(int& inX, int& inY, int& fuelX, int& fuelY, int& outX, int& outY) const {
	int rightBase = mPaneX + mPaneW + 14;
	inX = rightBase;
	inY = 44;
	fuelX = rightBase;
	fuelY = 104;
	outX = rightBase + 66;
	outY = 74;
}

void FurnaceScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mCarriedItem.setNull();
	mHeader = nullptr;
	mBackButton = nullptr;
	mCloseButton = nullptr;
	mSelectedSlot = 0;
	mScrollY = 0;
	mDragging = false;
	mDidDrag = false;

	if (isTouchUI(context)) {
		mHeader = nullptr;
		mBackButton = new PocketCloseButton(1);
		buttons.push_back(mBackButton);
	} else {
		mCloseButton = new PcCloseButton(1);
		buttons.push_back(mCloseButton);
	}
}

void FurnaceScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mBackButton) { mBackButton->posX = width - 20; mBackButton->posY = 4; mBackButton->width = 18; mBackButton->height = 18; }
		int availW = std::max(64, width - 130);
		mPaneCols = std::max(1, availW / 32);
		mPaneW = mPaneCols * 32;
		mPaneX = 10;
		mPaneY = 30;
		mPaneH = std::max(32, height - 38);
		return;
	}

	int pw = 176, ph = 166;
	int px = (width - pw) / 2;
	int py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

namespace {
	FurnaceBlockEntity* getFurnaceBE(GuiContext* ctx, const BlockCoordKey& pos) {
		if (!ctx || !ctx->activeRegion) return nullptr;
		BlockEntity* be = ctx->activeRegion->getBlockEntity(BlockPos(pos.x, pos.y, pos.z));
		return dynamic_cast<FurnaceBlockEntity*>(be);
	}

	bool isValidFurnaceFuelOrBucket(const ItemInstance& item) {
		if (item.isNull()) return false;
		if (FurnaceBlockEntity::isFuel(item)) return true;
		return Item::mBucket && item.getId() == Item::mBucket->getId() && item.getAuxValue() == 0;
	}

	void drawFurnaceFlame(const Screen* s, int fx, int fy, const FurnaceBlockEntity* fbe) {
		if (s->bindTexture("textures/gui/spritesheet.png")) {
			s->blitScaled(fx, fy, 13, 13, 41, 21, 13, 13, 256, 256);
			if (fbe && fbe->mLitTime > 0 && fbe->mLitDuration > 0) {
				float frac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mLitTime) / static_cast<float>(fbe->mLitDuration)));
				int h = std::max(1, std::min(13, static_cast<int>(std::ceil(13.0f * frac))));
				s->blitScaled(fx, fy + (13 - h), 13, h, 57, 21 + (13 - h), 13, h, 256, 256);
			}
		} else {
			s->fill(fx + 2, fy + 1, fx + 12, fy + 13, 0xFF555555);
			if (fbe && fbe->mLitTime > 0 && fbe->mLitDuration > 0) {
				float frac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mLitTime) / static_cast<float>(fbe->mLitDuration)));
				int h = std::max(1, std::min(12, static_cast<int>(std::ceil(12.0f * frac))));
				s->fill(fx + 2, fy + 13 - h, fx + 12, fy + 13, 0xFFFF6600);
			}
		}
	}

	void drawFurnaceArrow(const Screen* s, GuiContext* ctx, int ax, int ay, const FurnaceBlockEntity* fbe) {
		if (s->bindTexture("textures/gui/spritesheet.png")) {
			s->blitScaled(ax, ay, 22, 15, 73, 20, 22, 15, 256, 256);
			if (fbe && fbe->mCookingProgress > 0) {
				float frac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mCookingProgress) / static_cast<float>(FurnaceBlockEntity::BURN_INTERVAL)));
				int w = std::max(1, std::min(22, static_cast<int>(std::round(22.0f * frac))));
				s->blitScaled(ax, ay, w, 15, 73, 36, w, 15, 256, 256);
			}
		} else {
			s->fill(ax, ay + 5, ax + 15, ay + 10, 0xFF555555);
			if (fbe && fbe->mCookingProgress > 0) {
				float frac = std::max(0.0f, std::min(1.0f, static_cast<float>(fbe->mCookingProgress) / static_cast<float>(FurnaceBlockEntity::BURN_INTERVAL)));
				int w = std::max(1, std::min(22, static_cast<int>(std::round(22.0f * frac))));
				s->fill(ax, ay + 5, ax + std::min(w, 15), ay + 10, 0xFFFFFFFF);
			}
		}
		(void)ctx;
	}

	void transferItemStackOrMerge(ItemInstance& src, ItemInstance& dst) {
		if (src.isNull() || src.getStackSize() <= 0) return;
		int maxStack = std::max(1, static_cast<int>(src.getMaxStackSize()));
		if (dst.isNull()) {
			dst = src;
			src.setNull();
			return;
		}
		if (dst.sameItemAndAux(&src) && dst.hasSameUserData(src)) {
			int space = maxStack - static_cast<int>(dst.getStackSize());
			if (space > 0) {
				int move = std::min(space, static_cast<int>(src.getStackSize()));
				dst.add(move);
				src.remove(move);
				if (src.getStackSize() <= 0) src.setNull();
			}
		}
	}
}

void FurnaceScreen::render(int mouseX, int mouseY, float partialTicks) {
	FurnaceBlockEntity* fbe = getFurnaceBE(context, mPos);
	ItemInstance input = (fbe && fbe->getItem(FurnaceBlockEntity::SLOT_INPUT)) ? *fbe->getItem(FurnaceBlockEntity::SLOT_INPUT) : ItemInstance();
	ItemInstance fuel = (fbe && fbe->getItem(FurnaceBlockEntity::SLOT_FUEL)) ? *fbe->getItem(FurnaceBlockEntity::SLOT_FUEL) : ItemInstance();
	ItemInstance output = (fbe && fbe->getItem(FurnaceBlockEntity::SLOT_RESULT)) ? *fbe->getItem(FurnaceBlockEntity::SLOT_RESULT) : ItemInstance();

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);

		bgLayer.draw(0, 0, width, height);
		std::string title = (fbe && fbe->hasCustomName()) ? fbe->getName() : "Furnace";
		drawPocketTopBar(this, font, 0, 0, width, 27, title);
		Screen::render(mouseX, mouseY, partialTicks);

		// Left scrollable 36-slot inventory pane
		const int totalSlots = 36;
		int totalRows = (totalSlots + mPaneCols - 1) / mPaneCols;
		int maxScroll = std::max(0, totalRows * 32 - mPaneH);
		if (mDragging) {
			int dy = mLastDragY - mouseY;
			if (std::abs(mouseY - mPressStartY) > 4) mDidDrag = true;
			mLastDragY = mouseY;
			mScrollY = std::max(0, std::min(maxScroll, mScrollY + dy));
		}

		fill(mPaneX, mPaneY, mPaneX + mPaneW, mPaneY + mPaneH, 0xFF333333);
		int scale = context ? context->guiScale : 2;
		int winH = context ? context->windowHeight : (height * scale);
		glEnable(GL_SCISSOR_TEST);
		glScissor(mPaneX * scale, winH - (mPaneY + mPaneH) * scale, mPaneW * scale, mPaneH * scale);
		bool hasSlotTex = bindTexture("textures/gui/gui.png");
		for (int i = 0; i < totalSlots; ++i) {
			int col = i % mPaneCols;
			int row = i / mPaneCols;
			int sx = mPaneX + col * 32;
			int sy = mPaneY + row * 32 - mScrollY;
			if (hasSlotTex) {
				blitScaled(sx, sy, 32, 32, 200, 46, 16, 16, 256, 256);
			} else {
				fill(sx + 2, sy + 2, sx + 30, sy + 30, 0xFF2B2B2B);
				drawRect(sx + 2, sy + 2, sx + 30, sy + 30, 0xFF555555);
			}
			if (context && !context->inventorySlots[static_cast<size_t>(i)].isNull()) {
				drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 8, sy + 8);
				hasSlotTex = bindTexture("textures/gui/gui.png");
			}
		}
		glDisable(GL_SCISSOR_TEST);
		paneFrame.draw(mPaneX - 1, mPaneY - 1, mPaneW + 2, mPaneH + 2);

		// Right side Touch Furnace slots (Ingredient, Fuel, Result)
		int inX, inY, fuelX, fuelY, outX, outY;
		getTouchSlotRects(inX, inY, fuelX, fuelY, outX, outY);

		auto drawTouchSlot = [&](int sx, int sy, const ItemInstance& item, const char* label, bool selected) {
			if (font && label) {
				drawCenteredString(font, label, sx + 16, sy - 10, 0xFFF0F0F0);
			}
			if (bindTexture("textures/gui/gui.png")) {
				blitScaled(sx, sy, 32, 32, 200, 46, 16, 16, 256, 256);
			} else {
				fill(sx, sy, sx + 32, sy + 32, 0xFF2B2B2B);
				drawRect(sx, sy, sx + 32, sy + 32, 0xFF808080);
			}
			if (selected) {
				drawRect(sx, sy, sx + 32, sy + 32, 0xFFFFFFFF);
			}
			if (!item.isNull()) {
				drawPcItemStack(this, font, item, sx + 8, sy + 8);
			}
		};

		drawTouchSlot(inX, inY, input, "Ingredient", mSelectedSlot == 0);
		drawTouchSlot(fuelX, fuelY, fuel, "Fuel", mSelectedSlot == 1);
		drawTouchSlot(outX, outY, output, "Result", false);

		drawFurnaceFlame(this, inX + 9, inY + 37, fbe);
		drawFurnaceArrow(this, context, inX + 38, outY + 8, fbe);
		return;
	}

	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 176, ph = 166;
	int px = (width - pw) / 2;
	int py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);
	std::string title = (fbe && fbe->hasCustomName()) ? fbe->getName() : "Furnace";
	if (font) drawString(font, title, px + (pw - font->width(title)) / 2, py + 4, 0xFF404040, false);

	std::vector<TooltipLine> hoverLines;
	renderPcSlotWithItem(this, font, px + 50, py + 15, input, mouseX, mouseY, nullptr, hoverLines);
	renderPcSlotWithItem(this, font, px + 50, py + 53, fuel, mouseX, mouseY, nullptr, hoverLines);

	drawPcLargeSlotBox(this, px + 108, py + 30);
	if (!output.isNull()) {
		drawPcItemStack(this, font, output, px + 113, py + 35);
	}
	if (pointInSlot(mouseX, mouseY, px + 112, py + 34)) {
		fill(px + 113, py + 35, px + 129, py + 51, 0x80FFFFFF);
		if (!output.isNull()) {
			hoverLines = buildItemTooltipLines(output);
		}
	}

	drawFurnaceFlame(this, px + 52, py + 36, fbe);
	drawFurnaceArrow(this, context, px + 77, py + 35, fbe);

	if (font) drawString(font, "Inventory", px + 8, py + 72, 0xFF404040, false);
	renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);

	Screen::render(mouseX, mouseY, partialTicks);

	if (mCarriedItem.isNull() && !hoverLines.empty()) {
		drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	}
	if (!mCarriedItem.isNull()) {
		drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void FurnaceScreen::mouseClicked(int x, int y, int button) {
	FurnaceBlockEntity* fbe = getFurnaceBE(context, mPos);
	auto syncSlot = [&](int slotIdx, const ItemInstance& item) {
		if (fbe) {
			fbe->setItem(slotIdx, item);
			markBlockEntityChunkDirty(context ? context->activeRegion : nullptr, fbe->getPosition());
		}
	};

	if (isTouchUI(context)) {
		if (button == 0 && context && fbe) {
			if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
				mDragging = true;
				mDidDrag = false;
				mLastDragY = y;
				mPressStartY = y;
				return;
			}

			int inX, inY, fuelX, fuelY, outX, outY;
			getTouchSlotRects(inX, inY, fuelX, fuelY, outX, outY);

			if (x >= inX && x < inX + 32 && y >= inY && y < inY + 32) {
				ItemInstance* cur = fbe->getItem(FurnaceBlockEntity::SLOT_INPUT);
				if (mSelectedSlot == 0 && cur && !cur->isNull()) {
					int prevCnt = static_cast<int>(cur->getStackSize());
					ItemInstance rem = context->addItemToInventoryRemainder(*cur);
					int newCnt = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
					if (newCnt < prevCnt) context->playUISound("random.pop2", 1.0f, 0.3f);
					syncSlot(FurnaceBlockEntity::SLOT_INPUT, rem);
				}
				mSelectedSlot = 0;
				return;
			}
			if (x >= fuelX && x < fuelX + 32 && y >= fuelY && y < fuelY + 32) {
				ItemInstance* cur = fbe->getItem(FurnaceBlockEntity::SLOT_FUEL);
				if (mSelectedSlot == 1 && cur && !cur->isNull()) {
					int prevCnt = static_cast<int>(cur->getStackSize());
					ItemInstance rem = context->addItemToInventoryRemainder(*cur);
					int newCnt = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
					if (newCnt < prevCnt) context->playUISound("random.pop2", 1.0f, 0.3f);
					syncSlot(FurnaceBlockEntity::SLOT_FUEL, rem);
				}
				mSelectedSlot = 1;
				return;
			}
			if (x >= outX && x < outX + 32 && y >= outY && y < outY + 32) {
				ItemInstance* cur = fbe->getItem(FurnaceBlockEntity::SLOT_RESULT);
				if (cur && !cur->isNull()) {
					ItemInstance takenSample(*cur);
					int beforeCount = static_cast<int>(cur->getStackSize());
					ItemInstance rem = context->addItemToInventoryRemainder(*cur);
					int afterCount = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
					int taken = beforeCount - afterCount;
					if (taken > 0) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
						grantFurnaceSmeltXp(context, takenSample, taken);
					}
					syncSlot(FurnaceBlockEntity::SLOT_RESULT, rem);
				}
				return;
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context && fbe) {
		int pw = 176, ph = 166;
		int px = (width - pw) / 2;
		int py = (height - ph) / 2;
		ItemInstance input = fbe->getItem(FurnaceBlockEntity::SLOT_INPUT) ? *fbe->getItem(FurnaceBlockEntity::SLOT_INPUT) : ItemInstance();
		ItemInstance fuel = fbe->getItem(FurnaceBlockEntity::SLOT_FUEL) ? *fbe->getItem(FurnaceBlockEntity::SLOT_FUEL) : ItemInstance();
		ItemInstance output = fbe->getItem(FurnaceBlockEntity::SLOT_RESULT) ? *fbe->getItem(FurnaceBlockEntity::SLOT_RESULT) : ItemInstance();

		if (pointInSlot(x, y, px + 50, py + 15)) {
			bool changed = context->shiftDown
				? quickMoveToPlayerInventory(context, input)
				: handlePcNormalSlotClick(input, mCarriedItem, button);
			if (changed) {
				context->playUISound("random.pop2", 1.0f, 0.3f);
				syncSlot(FurnaceBlockEntity::SLOT_INPUT, input);
			}
			return;
		}
		if (pointInSlot(x, y, px + 50, py + 53)) {
			if (context->shiftDown) {
				if (quickMoveToPlayerInventory(context, fuel)) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
					syncSlot(FurnaceBlockEntity::SLOT_FUEL, fuel);
				}
			} else if (mCarriedItem.isNull() || isValidFurnaceFuelOrBucket(mCarriedItem)) {
				if (handlePcNormalSlotClick(fuel, mCarriedItem, button)) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
					syncSlot(FurnaceBlockEntity::SLOT_FUEL, fuel);
				}
			}
			return;
		}
		if (pointInSlot(x, y, px + 112, py + 34)) {
			if (!output.isNull()) {
				ItemInstance takenSample(output);
				int beforeCount = static_cast<int>(output.getStackSize());
				bool changed = context->shiftDown
					? quickMoveToPlayerInventory(context, output)
					: handleTakeOnlySlotClick(output, mCarriedItem);
				if (changed) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
					syncSlot(FurnaceBlockEntity::SLOT_RESULT, output);
					int afterCount = output.isNull() ? 0 : static_cast<int>(output.getStackSize());
					int taken = beforeCount - afterCount;
					if (taken > 0) {
						grantFurnaceSmeltXp(context, takenSample, taken);
					}
				}
			}
			return;
		}
		if (context->shiftDown) {
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
						ItemInstance& src = context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)];
						if (!FurnaceBlockEntity::getSmeltingResult(src).isNull()) {
							if (quickMoveSlotIntoSingle(src, input)) {
								context->playUISound("random.pop2", 1.0f, 0.3f);
								syncSlot(FurnaceBlockEntity::SLOT_INPUT, input);
							}
						} else if (isValidFurnaceFuelOrBucket(src)) {
							if (quickMoveSlotIntoSingle(src, fuel)) {
								context->playUISound("random.pop2", 1.0f, 0.3f);
								syncSlot(FurnaceBlockEntity::SLOT_FUEL, fuel);
							}
						}
						return;
					}
				}
			}
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(c)];
					if (!FurnaceBlockEntity::getSmeltingResult(src).isNull()) {
						if (quickMoveSlotIntoSingle(src, input)) {
							context->playUISound("random.pop2", 1.0f, 0.3f);
							syncSlot(FurnaceBlockEntity::SLOT_INPUT, input);
						}
					} else if (isValidFurnaceFuelOrBucket(src)) {
						if (quickMoveSlotIntoSingle(src, fuel)) {
							context->playUISound("random.pop2", 1.0f, 0.3f);
							syncSlot(FurnaceBlockEntity::SLOT_FUEL, fuel);
						}
					}
					return;
				}
			}
		}
		if (handlePcPlayerInventoryClick(context, mCarriedItem, px, py, x, y, button)) {
			return;
		}
		if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) {
			return;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void FurnaceScreen::mouseReleased(int x, int y, int button) {
	FurnaceBlockEntity* fbe = getFurnaceBE(context, mPos);
	if (mDragging && !mDidDrag && isTouchUI(context) && context && fbe && button == 0) {
		if (x >= mPaneX && x < mPaneX + mPaneW && y >= mPaneY && y < mPaneY + mPaneH) {
			int col = (x - mPaneX) / 32;
			int row = (y - mPaneY + mScrollY) / 32;
			int idx = row * mPaneCols + col;
			if (idx >= 0 && idx < 36) {
				ItemInstance& src = context->inventorySlots[static_cast<size_t>(idx)];
				if (!src.isNull() && src.getStackSize() > 0) {
					ItemInstance input = fbe->getItem(FurnaceBlockEntity::SLOT_INPUT) ? *fbe->getItem(FurnaceBlockEntity::SLOT_INPUT) : ItemInstance();
					ItemInstance fuel = fbe->getItem(FurnaceBlockEntity::SLOT_FUEL) ? *fbe->getItem(FurnaceBlockEntity::SLOT_FUEL) : ItemInstance();
					bool isSmeltable = !FurnaceBlockEntity::getSmeltingResult(src).isNull();
					bool isFuel = isValidFurnaceFuelOrBucket(src);
					int prevSrc = static_cast<int>(src.getStackSize());
					if (mSelectedSlot == 1 && isFuel) {
						transferItemStackOrMerge(src, fuel);
						fbe->setItem(FurnaceBlockEntity::SLOT_FUEL, fuel);
					} else if (mSelectedSlot == 0 && isSmeltable) {
						transferItemStackOrMerge(src, input);
						fbe->setItem(FurnaceBlockEntity::SLOT_INPUT, input);
					} else if (isSmeltable) {
						mSelectedSlot = 0;
						transferItemStackOrMerge(src, input);
						fbe->setItem(FurnaceBlockEntity::SLOT_INPUT, input);
					} else if (isFuel) {
						mSelectedSlot = 1;
						transferItemStackOrMerge(src, fuel);
						fbe->setItem(FurnaceBlockEntity::SLOT_FUEL, fuel);
					}
					int afterSrc = src.isNull() ? 0 : static_cast<int>(src.getStackSize());
					if (afterSrc < prevSrc) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
						markBlockEntityChunkDirty(context->activeRegion, fbe->getPosition());
					}
				}
			}
		}
	}
	mDragging = false;
	mDidDrag = false;
	Screen::mouseReleased(x, y, button);
}

void FurnaceScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void FurnaceScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */ || key == 69 /* E */) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool FurnaceScreen::handleBackEvent(bool /*isDown*/) {
	closeScreen();
	return true;
}

// --- ChestScreen ---
ChestScreen::ChestScreen(bool isDouble) : mIsDouble(isDouble) {}

ChestScreen::ChestScreen(const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos)
	: mPrimaryPos(primaryPos)
	, mSecondaryPos(secondaryPos)
	, mVisualPos(primaryPos)
	, mHasVisualPos(true)
	, mIsDouble(isDouble) {}

ChestScreen::ChestScreen(const BlockCoordKey& storagePos, const BlockCoordKey& visualPos)
	: mPrimaryPos(storagePos)
	, mVisualPos(visualPos)
	, mHasVisualPos(true)
	, mIsDouble(false) {}

ChestScreen::~ChestScreen() {
	if (mOpenNotified) {
		setChestOpenState(false);
	}
}

namespace {
	ChestBlockEntity* getChestBE(GuiContext* ctx, const BlockCoordKey& pos) {
		if (!ctx || !ctx->activeRegion || pos.x == INT_MIN) return nullptr;
		BlockEntity* be = ctx->activeRegion->getBlockEntity(BlockPos(pos.x, pos.y, pos.z));
		return dynamic_cast<ChestBlockEntity*>(be);
	}

	std::string resolveChestTitle(GuiContext* ctx, const BlockCoordKey& primaryPos, bool isDouble) {
		if (primaryPos.x == INT_MIN) return "Ender Chest";
		if (ChestBlockEntity* pbe = getChestBE(ctx, primaryPos)) {
			if (pbe->hasCustomName()) return pbe->getName();
		}
		return isDouble ? "Large Chest" : "Chest";
	}

	ItemInstance getChestSlotItem(GuiContext* ctx, const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos, int idx) {
		if (!ctx) return ItemInstance();
		if (primaryPos.x == INT_MIN) {
			if (idx >= 0 && idx < 27) return ctx->chests[primaryPos].slots[static_cast<size_t>(idx)];
			return ItemInstance();
		}
		if (idx < 27) {
			ChestBlockEntity* pbe = getChestBE(ctx, primaryPos);
			if (pbe && pbe->getItem(idx)) return *pbe->getItem(idx);
		} else if (isDouble && idx < 54) {
			ChestBlockEntity* sbe = getChestBE(ctx, secondaryPos);
			if (sbe && sbe->getItem(idx - 27)) return *sbe->getItem(idx - 27);
		}
		return ItemInstance();
	}

	void setChestSlotItem(GuiContext* ctx, const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos, int idx, const ItemInstance& item) {
		if (!ctx) return;
		if (primaryPos.x == INT_MIN) {
			if (idx >= 0 && idx < 27) ctx->chests[primaryPos].slots[static_cast<size_t>(idx)] = item;
			return;
		}
		if (idx < 27) {
			if (ChestBlockEntity* pbe = getChestBE(ctx, primaryPos)) {
				pbe->setItem(idx, item);
				markBlockEntityChunkDirty(ctx->activeRegion, pbe->getPosition());
			}
		} else if (isDouble && idx < 54) {
			if (ChestBlockEntity* sbe = getChestBE(ctx, secondaryPos)) {
				sbe->setItem(idx - 27, item);
				markBlockEntityChunkDirty(ctx->activeRegion, sbe->getPosition());
			}
		}
	}
}

void ChestScreen::setChestOpenState(bool opening) {
	if (!context || !context->activeRegion || !mHasVisualPos) return;
	int totalOpen = 0;
	auto updateOne = [&](const BlockCoordKey& key) {
		BlockEntity* be = context->activeRegion->getBlockEntity(BlockPos(key.x, key.y, key.z));
		if (!be) return;
		if (be->getType() == BlockEntityType::Chest || be->getType() == BlockEntityType::EnderChest) {
			auto* chest = static_cast<ChestBlockEntity*>(be);
			if (opening) {
				++chest->mOpenCount;
			} else if (chest->mOpenCount > 0) {
				--chest->mOpenCount;
			}
			totalOpen += chest->mOpenCount;
		}
	};
	updateOne(mVisualPos);
	if (mIsDouble) {
		updateOne(mSecondaryPos);
	}
	if (Block::mTrappedChest) {
		auto updateTrapped = [&](const BlockCoordKey& key) {
			BlockPos bp(key.x, key.y, key.z);
			if (context->activeRegion->getBlockID(bp) == Block::mTrappedChest->mID) {
				static_cast<const ChestBlock*>(Block::mTrappedChest)->updateSignalStrength(*context->activeRegion, bp, totalOpen);
			}
		};
		updateTrapped(mVisualPos);
		if (mIsDouble) updateTrapped(mSecondaryPos);
	}
	mOpenNotified = opening;
}

void ChestScreen::closeScreen() {
	if (context) {
		if (mOpenNotified) {
			setChestOpenState(false);
		}
		const BlockCoordKey& soundPos = mHasVisualPos ? mVisualPos : mPrimaryPos;
		context->playIndividualSound("chest.closed", soundPos.x + 0.5f, soundPos.y + 0.5f, soundPos.z + 0.5f);
		if (!mCarriedItem.isNull()) {
			returnOrDropItem(context, mCarriedItem);
		}
		context->startGame();
	}
}

void ChestScreen::init() {
	if (context) context->ensureInventoryInitialized();
	if (!mOpenNotified) {
		setChestOpenState(true);
	}
	mCarriedItem.setNull();
	mInvScrollY = 0;
	mChestScrollY = 0;
	mDragPane = 0;
	mDidDrag = false;
	if (isTouchUI(context)) {
		mCloseButton = new PocketCloseButton(1);
	} else {
		mCloseButton = new PcCloseButton(1);
	}
	buttons.push_back(mCloseButton);
}

void ChestScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) {
			mCloseButton->posX = width - 20;
			mCloseButton->posY = 4;
			mCloseButton->width = 18;
			mCloseButton->height = 18;
		}
		return;
	}
	int pw = 176;
	int ph = mIsDouble ? 220 : 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

void ChestScreen::render(int mouseX, int mouseY, float partialTicks) {
	mLastMouseX = mouseX;
	std::string chestTitle = resolveChestTitle(context, mPrimaryPos, mIsDouble);

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);

		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, chestTitle);

		int margin = 8;
		int paneGap = 10;
		int paneW = (width - margin * 2 - paneGap) / 2;
		int paneY = 30;
		int paneH = std::max(24, height - paneY - 8);
		int rightX = margin + paneW + paneGap;
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		int totalChest = mIsDouble ? 54 : 27;

		int invRows = (36 + cols - 1) / cols;
		int chestRows = (totalChest + cols - 1) / cols;
		int maxInvScroll = std::max(0, invRows * slotSize + 8 - paneH);
		int maxChestScroll = std::max(0, chestRows * slotSize + 8 - paneH);

		if (mDragPane != 0) {
			int dy = mLastDragY - mouseY;
			if (std::abs(mouseY - mPressStartY) > 4) mDidDrag = true;
			mLastDragY = mouseY;
			if (mDragPane == 1) {
				mInvScrollY = std::max(0, std::min(maxInvScroll, mInvScrollY + dy));
			} else if (mDragPane == 2) {
				mChestScrollY = std::max(0, std::min(maxChestScroll, mChestScrollY + dy));
			}
		}

		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		fill(rightX, paneY, rightX + paneW, paneY + paneH, 0xFF333333);

		int scale = context ? context->guiScale : 2;
		int winH = context ? context->windowHeight : (height * scale);

		if (context) {
			glEnable(GL_SCISSOR_TEST);
			glScissor(margin * scale, winH - (paneY + paneH) * scale, paneW * scale, paneH * scale);
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize - mInvScrollY;
				if (sy + slotSize < paneY || sy > paneY + paneH) continue;
				if (bindTexture("textures/gui/gui.png")) {
					blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				} else {
					fill(sx, sy, sx + slotSize - 2, sy + slotSize - 2, 0xFF8B8B8B);
					drawRect(sx, sy, sx + slotSize - 2, sy + slotSize - 2, 0xFF373737);
				}
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) {
					drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
				}
			}
			glDisable(GL_SCISSOR_TEST);

			glEnable(GL_SCISSOR_TEST);
			glScissor(rightX * scale, winH - (paneY + paneH) * scale, paneW * scale, paneH * scale);
			for (int i = 0; i < totalChest; ++i) {
				int sx = rightX + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize - mChestScrollY;
				if (sy + slotSize < paneY || sy > paneY + paneH) continue;
				if (bindTexture("textures/gui/gui.png")) {
					blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				} else {
					fill(sx, sy, sx + slotSize - 2, sy + slotSize - 2, 0xFF8B8B8B);
					drawRect(sx, sy, sx + slotSize - 2, sy + slotSize - 2, 0xFF373737);
				}
				ItemInstance item = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i);
				if (!item.isNull()) {
					drawPcItemStack(this, font, item, sx + 4, sy + 4);
				}
			}
			glDisable(GL_SCISSOR_TEST);
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);
		paneFrame.draw(rightX - 1, paneY - 1, paneW + 2, paneH + 2);
		Screen::render(mouseX, mouseY, partialTicks);
		return;
	}

	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int rows = mIsDouble ? 6 : 3;
	int pw = 176;
	int ph = mIsDouble ? 220 : 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);
	if (font) drawString(font, chestTitle, px + 7, py + 10, 0xFF404040, false);

	std::vector<TooltipLine> hoverLines;
	for (int r = 0; r < rows; ++r) {
		for (int c = 0; c < 9; ++c) {
			ItemInstance slotItem = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, r * 9 + c);
			renderPcSlotWithItem(this, font, px + 7 + c * 18, py + 21 + r * 18, slotItem, mouseX, mouseY, nullptr, hoverLines);
		}
	}

	int invAnchorY = py + ph - 166;
	if (font) drawString(font, "Inventory", px + 7, invAnchorY + 74, 0xFF404040, false);
	renderPcPlayerInventorySlots(this, font, context, px, invAnchorY, mouseX, mouseY, hoverLines);

	Screen::render(mouseX, mouseY, partialTicks);

	if (mCarriedItem.isNull() && !hoverLines.empty()) {
		drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	}
	if (!mCarriedItem.isNull()) {
		drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void ChestScreen::mouseScrolled(double yoffset) {
	if (!isTouchUI(context)) return;
	int margin = 8;
	int paneGap = 10;
	int paneW = (width - margin * 2 - paneGap) / 2;
	int paneY = 30;
	int paneH = std::max(24, height - paneY - 8);
	int rightX = margin + paneW + paneGap;
	int slotSize = 24;
	int cols = std::max(1, (paneW - 8) / slotSize);
	int totalChest = mIsDouble ? 54 : 27;
	int invRows = (36 + cols - 1) / cols;
	int chestRows = (totalChest + cols - 1) / cols;
	int maxInvScroll = std::max(0, invRows * slotSize + 8 - paneH);
	int maxChestScroll = std::max(0, chestRows * slotSize + 8 - paneH);
	int delta = static_cast<int>(-yoffset * 24.0);
	if (mLastMouseX >= rightX) {
		mChestScrollY = std::max(0, std::min(maxChestScroll, mChestScrollY + delta));
	} else {
		mInvScrollY = std::max(0, std::min(maxInvScroll, mInvScrollY + delta));
	}
}

void ChestScreen::mouseClicked(int x, int y, int button) {
	int totalChest = mIsDouble ? 54 : 27;
	auto moveIntoChest = [&](ItemInstance& src) -> bool {
		if (src.isNull() || src.getStackSize() <= 0) return false;
		bool anyMoved = false;
		for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
			for (int i = 0; i < totalChest && !src.isNull() && src.getStackSize() > 0; ++i) {
				ItemInstance dst = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i);
				if (pass == 0) {
					if (!dst.isNull() && dst.sameItemAndAux(&src) && dst.hasSameUserData(src)) {
						int maxS = std::max(1, static_cast<int>(dst.getMaxStackSize()));
						int space = maxS - static_cast<int>(dst.getStackSize());
						if (space > 0) {
							int move = std::min(space, static_cast<int>(src.getStackSize()));
							dst.add(move);
							setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i, dst);
							src.remove(move);
							if (src.getStackSize() <= 0) src.setNull();
							anyMoved = true;
						}
					}
				} else if (dst.isNull()) {
					setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i, src);
					src.setNull();
					anyMoved = true;
				}
			}
		}
		return anyMoved;
	};

	if (isTouchUI(context)) {
		if (button == 0 && context) {
			int margin = 8;
			int paneGap = 10;
			int paneW = (width - margin * 2 - paneGap) / 2;
			int paneY = 30;
			int paneH = std::max(24, height - paneY - 8);
			int rightX = margin + paneW + paneGap;
			if (x >= margin && x < margin + paneW && y >= paneY && y < paneY + paneH) {
				mDragPane = 1;
				mDidDrag = false;
				mLastDragY = y;
				mPressStartY = y;
				return;
			}
			if (x >= rightX && x < rightX + paneW && y >= paneY && y < paneY + paneH) {
				mDragPane = 2;
				mDidDrag = false;
				mLastDragY = y;
				mPressStartY = y;
				return;
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		int rows = mIsDouble ? 6 : 3;
		int pw = 176;
		int ph = mIsDouble ? 220 : 166;
		int px = (width - pw) / 2, py = (height - ph) / 2;

		for (int r = 0; r < rows; ++r) {
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 7 + c * 18, py + 21 + r * 18)) {
					int idx = r * 9 + c;
					ItemInstance cur = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, idx);
					bool changed = context->shiftDown
						? quickMoveToPlayerInventory(context, cur)
						: handlePcNormalSlotClick(cur, mCarriedItem, button);
					if (changed) {
						setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, idx, cur);
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
					return;
				}
			}
		}

		int invAnchorY = py + ph - 166;
		if (context->shiftDown) {
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, invAnchorY + 84 + r * 18)) {
						if (moveIntoChest(context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)])) {
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
						return;
					}
				}
			}
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 8 + c * 18, invAnchorY + 142)) {
					if (moveIntoChest(context->inventorySlots[static_cast<size_t>(c)])) {
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
					return;
				}
			}
		}
		if (handlePcPlayerInventoryClick(context, mCarriedItem, px, invAnchorY, x, y, button)) {
			return;
		}
		if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) {
			return;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void ChestScreen::mouseReleased(int x, int y, int button) {
	if (mDragPane != 0 && !mDidDrag && isTouchUI(context) && context && button == 0) {
		int margin = 8;
		int paneGap = 10;
		int paneW = (width - margin * 2 - paneGap) / 2;
		int paneY = 30;
		int paneH = std::max(24, height - paneY - 8);
		int rightX = margin + paneW + paneGap;
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		int totalChest = mIsDouble ? 54 : 27;

		auto moveIntoChest = [&](ItemInstance& src) -> bool {
			if (src.isNull() || src.getStackSize() <= 0) return false;
			bool anyMoved = false;
			for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
				for (int i = 0; i < totalChest && !src.isNull() && src.getStackSize() > 0; ++i) {
					ItemInstance dst = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i);
					if (pass == 0) {
						if (!dst.isNull() && dst.sameItemAndAux(&src) && dst.hasSameUserData(src)) {
							int maxS = std::max(1, static_cast<int>(dst.getMaxStackSize()));
							int space = maxS - static_cast<int>(dst.getStackSize());
							if (space > 0) {
								int move = std::min(space, static_cast<int>(src.getStackSize()));
								dst.add(move);
								setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i, dst);
								src.remove(move);
								if (src.getStackSize() <= 0) src.setNull();
								anyMoved = true;
							}
						}
					} else if (dst.isNull()) {
						setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, i, src);
						src.setNull();
						anyMoved = true;
					}
				}
			}
			return anyMoved;
		};

		if (mDragPane == 1 && x >= margin && x < margin + paneW && y >= paneY && y < paneY + paneH) {
			int col = (x - margin - 4) / slotSize;
			int row = (y - paneY - 4 + mInvScrollY) / slotSize;
			int idx = row * cols + col;
			if (col >= 0 && col < cols && idx >= 0 && idx < 36) {
				if (moveIntoChest(context->inventorySlots[static_cast<size_t>(idx)])) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
			}
		} else if (mDragPane == 2 && x >= rightX && x < rightX + paneW && y >= paneY && y < paneY + paneH) {
			int col = (x - rightX - 4) / slotSize;
			int row = (y - paneY - 4 + mChestScrollY) / slotSize;
			int idx = row * cols + col;
			if (col >= 0 && col < cols && idx >= 0 && idx < totalChest) {
				ItemInstance src = getChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, idx);
				if (!src.isNull()) {
					int prevCnt = static_cast<int>(src.getStackSize());
					ItemInstance rem = context->addItemToInventoryRemainder(src);
					int afterCnt = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
					if (afterCnt < prevCnt) {
						setChestSlotItem(context, mPrimaryPos, mIsDouble, mSecondaryPos, idx, rem);
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
				}
			}
		}
	}
	mDragPane = 0;
	mDidDrag = false;
	Screen::mouseReleased(x, y, button);
}

void ChestScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void ChestScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */ || key == 69 /* E */) {
		handleBackEvent(true);
		return;
	}
	Screen::keyPressed(key);
}

bool ChestScreen::handleBackEvent(bool /*isDown*/) {
	closeScreen();
	return true;
}

// --- TextEditScreen ---
TextEditScreen::TextEditScreen(SignBlockEntity* sign) : mSign(sign) {
	if (mSign) {
		for (int i = 0; i < 4; ++i) {
			mLines[i] = mSign->getMessage(i);
		}
	}
}

void TextEditScreen::init() {
	mDoneButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	buttons.push_back(mDoneButton);
}

void TextEditScreen::setupPositions() {
	if (mDoneButton) {
		mDoneButton->width = isTouchUI(context) ? 18 : 21;
		mDoneButton->height = isTouchUI(context) ? 18 : 21;
		mDoneButton->posX = width - mDoneButton->width - 4;
		mDoneButton->posY = 4;
	}
}

void TextEditScreen::render(int mouseX, int mouseY, float partialTicks) {
	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	float scale = std::max(1.0f, static_cast<float>(height / 64) * 0.9f);
	int bx = static_cast<int>(width * 0.5f - 32.0f * scale);
	int by = 10;
	int bw = static_cast<int>(64.0f * scale);
	int bh = static_cast<int>(32.0f * scale);
	if (bindTexture("textures/entity/sign.png")) {
		blitScaled(bx, by, bw, bh, 2, 2, 24, 12, 64, 32);
	} else {
		fill(bx, by, bx + bw, by + bh, 0xFF9C7B49);
		drawRect(bx, by, bx + bw, by + bh, 0xFF403018);
	}
	if (font) {
		for (int i = 0; i < 4; ++i) {
			std::string line = mLines[i];
			if (mActiveLine == i && line.size() <= 13) {
				line = "> " + line + " <";
			}
			int lineY = by + static_cast<int>((2.5f + i * 7.5f) * scale);
			drawCenteredString(font, line, width / 2, lineY, 0xFF000000);
		}
	}
	Screen::render(mouseX, mouseY, partialTicks);
}

void TextEditScreen::mouseClicked(int x, int y, int button) {
	if (button == 0) {
		float scale = std::max(1.0f, static_cast<float>(height / 64) * 0.9f);
		int bx = static_cast<int>(width * 0.5f - 32.0f * scale);
		int by = 10;
		int bw = static_cast<int>(64.0f * scale);
		int bh = static_cast<int>(32.0f * scale);
		if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
			mActiveLine = static_cast<int>((y - by) / (static_cast<float>(bh) / 4.0f));
			if (mActiveLine < 0) mActiveLine = 0;
			if (mActiveLine > 3) mActiveLine = 3;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void TextEditScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */) {
		handleBackEvent(true);
		return;
	}
	if (key == 259 /* BACKSPACE */) {
		if (!mLines[mActiveLine].empty()) mLines[mActiveLine].pop_back();
	} else if (key == 257 /* ENTER */ || key == 264 /* DOWN */) {
		mActiveLine = (mActiveLine + 1) % 4;
	} else if (key == 265 /* UP */) {
		mActiveLine = (mActiveLine + 3) % 4;
	}
	Screen::keyPressed(key);
}

void TextEditScreen::charTyped(unsigned int codepoint) {
	if (codepoint >= 32 && codepoint <= 126 && mLines[mActiveLine].size() < 15) {
		if (!font || font->width(mLines[mActiveLine] + static_cast<char>(codepoint)) <= 90) {
			mLines[mActiveLine].push_back(static_cast<char>(codepoint));
		}
	}
}

bool TextEditScreen::handleBackEvent(bool /*isDown*/) {
	if (mSign) {
		for (int i = 0; i < 4; ++i) {
			mSign->setMessage(i, mLines[i]);
		}
		mSign->setChanged();
		if (context && context->activeRegion) {
			markBlockEntityChunkDirty(context->activeRegion, mSign->getPosition());
		}
	}
	if (context) context->startGame();
	return true;
}

void TextEditScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) {
		handleBackEvent(false);
	}
}

// --- ContainerBlockEntityScreen (Dispenser / Dropper / Hopper / ChestMinecart / HopperMinecart) ---
ContainerBlockEntityScreen::ContainerBlockEntityScreen(const BlockCoordKey& pos, const std::string& title, int cols, int rows, Container* directContainer)
	: mPos(pos), mTitle(title), mCols(cols), mRows(rows), mDirectContainer(directContainer) {}

Container* ContainerBlockEntityScreen::resolveContainer() const {
	if (mDirectContainer) return mDirectContainer;
	if (!context || !context->activeRegion) return nullptr;
	BlockEntity* be = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
	return dynamic_cast<Container*>(be);
}

void ContainerBlockEntityScreen::closeScreen() {
	if (context) {
		if (!mCarriedItem.isNull()) {
			returnOrDropItem(context, mCarriedItem);
		}
		context->startGame();
	}
}

void ContainerBlockEntityScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mCarriedItem.setNull();
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	buttons.push_back(mCloseButton);
}

void ContainerBlockEntityScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) { mCloseButton->posX = width - 20; mCloseButton->posY = 4; mCloseButton->width = 18; mCloseButton->height = 18; }
		return;
	}
	int pw = 176;
	int ph = (mRows == 1) ? 133 : 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

void ContainerBlockEntityScreen::render(int mouseX, int mouseY, float partialTicks) {
	Container* cont = resolveContainer();
	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);
		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, mTitle);

		int margin = 8, paneGap = 10, paneW = (width - margin * 2 - paneGap) / 2, paneY = 30, paneH = std::max(24, height - paneY - 8);
		int rightX = margin + paneW + paneGap;
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		fill(rightX, paneY, rightX + paneW, paneY + paneH, 0xFF333333);

		if (context) {
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
			}
			int totalCont = cont ? cont->getContainerSize() : (mCols * mRows);
			for (int i = 0; i < totalCont; ++i) {
				int sx = rightX + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (cont && cont->getItem(i) && !cont->getItem(i)->isNull()) drawPcItemStack(this, font, *cont->getItem(i), sx + 4, sy + 4);
			}
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);
		paneFrame.draw(rightX - 1, paneY - 1, paneW + 2, paneH + 2);
		Screen::render(mouseX, mouseY, partialTicks);
		return;
	}

	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 176;
	int ph = (mRows == 1) ? 133 : 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);
	if (font) {
		if (mRows == 1) {
			drawString(font, mTitle, px + 7, py + 7, 0xFF404040, false);
		} else {
			drawString(font, mTitle, px + (pw - font->width(mTitle)) / 2, py + 5, 0xFF404040, false);
		}
	}

	std::vector<TooltipLine> hoverLines;
	int startX = px + (pw - mCols * 18) / 2;
	int gridTop = (mRows == 1) ? (py + 20) : (py + 18);
	for (int r = 0; r < mRows; ++r) {
		for (int c = 0; c < mCols; ++c) {
			int idx = r * mCols + c;
			ItemInstance slotItem;
			if (cont && idx < cont->getContainerSize()) {
				if (ItemInstance* it = cont->getItem(idx)) slotItem = *it;
			}
			renderPcSlotWithItem(this, font, startX + c * 18, gridTop + r * 18, slotItem, mouseX, mouseY, nullptr, hoverLines);
		}
	}

	int invAnchorY = py + ph - 166;
	if (font) drawString(font, "Inventory", px + 8, invAnchorY + 74, 0xFF404040, false);
	renderPcPlayerInventorySlots(this, font, context, px, invAnchorY, mouseX, mouseY, hoverLines);

	Screen::render(mouseX, mouseY, partialTicks);
	if (mCarriedItem.isNull() && !hoverLines.empty()) drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	if (!mCarriedItem.isNull()) drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
}

void ContainerBlockEntityScreen::mouseClicked(int x, int y, int button) {
	Container* cont = resolveContainer();
	auto notifyCont = [&]() {
		if (cont && context && context->activeRegion) {
			if (auto* be = dynamic_cast<BlockEntity*>(cont)) {
				be->onChanged(*context->activeRegion);
			}
			if (!mDirectContainer) {
				BlockPos bp(mPos.x, mPos.y, mPos.z);
				context->activeRegion->updateNeighborsAt(bp);
				markBlockEntityChunkDirty(context->activeRegion, bp);
			}
		}
	};

	if (isTouchUI(context)) {
		if (button == 0 && context && cont) {
			int margin = 8, paneGap = 10, paneW = (width - margin * 2 - paneGap) / 2, paneY = 30, paneH = std::max(24, height - paneY - 8);
			int rightX = margin + paneW + paneGap;
			int slotSize = 24;
			int cols = std::max(1, (paneW - 8) / slotSize);
			int totalCont = cont->getContainerSize();
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(i)];
					bool moved = false;
					for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
						for (int t = 0; t < totalCont && !src.isNull() && src.getStackSize() > 0; ++t) {
							ItemInstance* dst = cont->getItem(t);
							if (pass == 0 && dst && !dst->isNull() && dst->sameItemAndAux(&src) && dst->hasSameUserData(src)) {
								int sp = std::max(1, static_cast<int>(dst->getMaxStackSize())) - static_cast<int>(dst->getStackSize());
								if (sp > 0) {
									int mv = std::min(sp, static_cast<int>(src.getStackSize()));
									ItemInstance copy(*dst); copy.add(mv);
									cont->setItem(t, &copy);
									src.remove(mv); if (src.getStackSize() <= 0) src.setNull();
									moved = true;
								}
							} else if (pass == 1 && (!dst || dst->isNull())) {
								cont->setItem(t, &src);
								src.setNull();
								moved = true;
							}
						}
					}
					if (moved) { context->playUISound("random.pop2", 1.0f, 0.3f); notifyCont(); }
					return;
				}
			}
			for (int i = 0; i < totalCont; ++i) {
				int sx = rightX + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
					ItemInstance* src = cont->getItem(i);
					if (src && !src->isNull()) {
						int prev = static_cast<int>(src->getStackSize());
						ItemInstance rem = context->addItemToInventoryRemainder(*src);
						int after = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
						if (after < prev) {
							cont->setItem(i, &rem);
							context->playUISound("random.pop2", 1.0f, 0.3f);
							notifyCont();
						}
					}
					return;
				}
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		int pw = 176;
		int ph = (mRows == 1) ? 133 : 166;
		int px = (width - pw) / 2, py = (height - ph) / 2;
		int startX = px + (pw - mCols * 18) / 2;
		int gridTop = (mRows == 1) ? (py + 20) : (py + 18);

		if (cont) {
			for (int r = 0; r < mRows; ++r) {
				for (int c = 0; c < mCols; ++c) {
					if (pointInSlot(x, y, startX + c * 18, gridTop + r * 18)) {
						int idx = r * mCols + c;
						if (idx < cont->getContainerSize()) {
							ItemInstance slotCopy;
							if (ItemInstance* it = cont->getItem(idx)) slotCopy = *it;
							bool changed = context->shiftDown
								? quickMoveToPlayerInventory(context, slotCopy)
								: handlePcNormalSlotClick(slotCopy, mCarriedItem, button);
							if (changed) {
								cont->setItem(idx, &slotCopy);
								notifyCont();
								context->playUISound("random.pop2", 1.0f, 0.3f);
							}
						}
						return;
					}
				}
			}
		}

		int invAnchorY = py + ph - 166;
		if (context->shiftDown && cont) {
			auto shiftIntoCont = [&](ItemInstance& src) {
				if (src.isNull()) return;
				bool moved = false;
				int totalCont = cont->getContainerSize();
				for (int pass = 0; pass < 2 && !src.isNull() && src.getStackSize() > 0; ++pass) {
					for (int t = 0; t < totalCont && !src.isNull() && src.getStackSize() > 0; ++t) {
						ItemInstance* dst = cont->getItem(t);
						if (pass == 0 && dst && !dst->isNull() && dst->sameItemAndAux(&src) && dst->hasSameUserData(src)) {
							int sp = std::max(1, static_cast<int>(dst->getMaxStackSize())) - static_cast<int>(dst->getStackSize());
							if (sp > 0) {
								int mv = std::min(sp, static_cast<int>(src.getStackSize()));
								ItemInstance copy(*dst); copy.add(mv);
								cont->setItem(t, &copy);
								src.remove(mv); if (src.getStackSize() <= 0) src.setNull();
								moved = true;
							}
						} else if (pass == 1 && (!dst || dst->isNull())) {
							cont->setItem(t, &src);
							src.setNull();
							moved = true;
						}
					}
				}
				if (moved) { context->playUISound("random.pop2", 1.0f, 0.3f); notifyCont(); }
			};
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, invAnchorY + 84 + r * 18)) {
						shiftIntoCont(context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)]);
						return;
					}
				}
			}
			for (int c = 0; c < 9; ++c) {
				if (pointInSlot(x, y, px + 8 + c * 18, invAnchorY + 142)) {
					shiftIntoCont(context->inventorySlots[static_cast<size_t>(c)]);
					return;
				}
			}
		}
		if (handlePcPlayerInventoryClick(context, mCarriedItem, px, invAnchorY, x, y, button)) return;
		if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) return;
	}
	Screen::mouseClicked(x, y, button);
}

void ContainerBlockEntityScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void ContainerBlockEntityScreen::keyPressed(int key) {
	if (key == 256 || key == 69) { handleBackEvent(true); return; }
	Screen::keyPressed(key);
}

bool ContainerBlockEntityScreen::handleBackEvent(bool) {
	closeScreen();
	return true;
}

// --- BrewingStandScreen ---
namespace {
	bool isValidBrewingBottle(const ItemInstance& item) {
		if (item.isNull()) return false;
		if (Item::mGlass_bottle && item.getItem() == Item::mGlass_bottle) return true;
		return PotionBrewing::isContainer(item);
	}

	void drawBrewingGraphics(const Screen* s, int baseX, int baseY, const BrewingStandBlockEntity* be) {
		if (!s->bindTexture("textures/gui/spritesheet2.png")) return;
		s->blitScaled(baseX + 73, baseY + 31, 30, 20, 59, 1, 30, 20, 256, 256);
		s->blitScaled(baseX + 65, baseY + 13, 12, 29, 0, 0, 12, 29, 256, 256);
		s->blitScaled(baseX + 98, baseY + 14, 9, 28, 24, 0, 9, 28, 256, 256);

		if (be && be->getBrewTime() > 0) {
			static const int BUBBLE_LENGTHS[7] = { 29, 24, 20, 16, 11, 6, 0 };
			int bh = BUBBLE_LENGTHS[(be->getBrewTime() / 2) % 7];
			if (bh > 0) {
				s->blitScaled(baseX + 65, baseY + 13 + (29 - bh), 12, bh, 12, 29 - bh, 12, bh, 256, 256);
			}
			float frac = 1.0f - std::clamp(static_cast<float>(be->getBrewTime()) / static_cast<float>(BrewingStandBlockEntity::BREW_TIME), 0.0f, 1.0f);
			int ah = std::max(1, std::min(28, static_cast<int>(std::round(28.0f * frac))));
			s->blitScaled(baseX + 98, baseY + 14, 9, ah, 33, 0, 9, ah, 256, 256);
		}
	}
}

BrewingStandScreen::BrewingStandScreen(const BlockCoordKey& pos) : mPos(pos) {}

void BrewingStandScreen::closeScreen() {
	if (context) {
		if (!mCarriedItem.isNull()) {
			returnOrDropItem(context, mCarriedItem);
		}
		context->startGame();
	}
}

void BrewingStandScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mCarriedItem.setNull();
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	buttons.push_back(mCloseButton);
}

void BrewingStandScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) { mCloseButton->posX = width - 20; mCloseButton->posY = 4; mCloseButton->width = 18; mCloseButton->height = 18; }
		return;
	}
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

void BrewingStandScreen::render(int mouseX, int mouseY, float partialTicks) {
	BrewingStandBlockEntity* be = nullptr;
	if (context && context->activeRegion) {
		BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		if (raw && raw->isType(BlockEntityType::BrewingStand)) be = static_cast<BrewingStandBlockEntity*>(raw);
	}
	auto getSlot = [&](int idx) -> ItemInstance {
		if (be && be->getItem(idx)) return *be->getItem(idx);
		return ItemInstance();
	};

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);
		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, "Brewing Stand");

		int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		if (context) {
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
			}
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);

		int baseX = halfW + (width - halfW - 176) / 2;
		int baseY = paneY + 6;
		drawBrewingGraphics(this, baseX, baseY, be);
		const int bPos[4][2] = { { baseX + 79, baseY + 17 }, { baseX + 56, baseY + 51 }, { baseX + 79, baseY + 58 }, { baseX + 102, baseY + 51 } };
		for (int i = 0; i < 4; ++i) {
			drawPcSlotBox(this, bPos[i][0], bPos[i][1]);
			ItemInstance it = getSlot(i);
			if (it.isNull() && i > 0) {
				if (bindTexture("textures/gui/spritesheet2.png")) {
					blitScaled(bPos[i][0] + 1, bPos[i][1] + 1, 16, 16, 42, 0, 16, 16, 256, 256);
				}
			} else if (!it.isNull()) {
				drawPcItemStack(this, font, it, bPos[i][0] + 1, bPos[i][1] + 1);
			}
		}
		Screen::render(mouseX, mouseY, partialTicks);
		return;
	}

	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);
	std::string title = (be && be->hasCustomName()) ? be->getName() : "Brewing Stand";
	if (font) drawString(font, title, px + (pw - font->width(title)) / 2, py + 4, 0xFF404040, false);

	drawBrewingGraphics(this, px, py, be);

	std::vector<TooltipLine> hoverLines;
	renderPcSlotWithItem(this, font, px + 79, py + 17, getSlot(0), mouseX, mouseY, nullptr, hoverLines);
	const int bx[3] = { px + 56, px + 79, px + 102 };
	const int by[3] = { py + 51, py + 58, py + 51 };
	for (int i = 0; i < 3; ++i) {
		ItemInstance it = getSlot(i + 1);
		drawPcSlotBox(this, bx[i], by[i]);
		if (it.isNull()) {
			if (bindTexture("textures/gui/spritesheet2.png")) {
				blitScaled(bx[i] + 1, by[i] + 1, 16, 16, 42, 0, 16, 16, 256, 256);
			}
		} else {
			drawPcItemStack(this, font, it, bx[i] + 1, by[i] + 1);
		}
		if (pointInSlot(mouseX, mouseY, bx[i], by[i])) {
			fill(bx[i] + 1, by[i] + 1, bx[i] + 17, by[i] + 17, 0x80FFFFFF);
			if (!it.isNull()) hoverLines = buildItemTooltipLines(it);
		}
	}

	if (font) drawString(font, "Inventory", px + 8, py + 72, 0xFF404040, false);
	renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);
	Screen::render(mouseX, mouseY, partialTicks);
	if (mCarriedItem.isNull() && !hoverLines.empty()) drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
	if (!mCarriedItem.isNull()) drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
}

void BrewingStandScreen::mouseClicked(int x, int y, int button) {
	BrewingStandBlockEntity* be = nullptr;
	if (context && context->activeRegion) {
		BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		if (raw && raw->isType(BlockEntityType::BrewingStand)) be = static_cast<BrewingStandBlockEntity*>(raw);
	}
	auto notifyBe = [&]() {
		if (be && context && context->activeRegion) {
			be->onChanged(*context->activeRegion);
			markBlockEntityChunkDirty(context->activeRegion, be->getPosition());
		}
	};

	if (isTouchUI(context)) {
		if (button == 0 && context && be) {
			int halfW = width / 2;
			int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
			int slotSize = 24;
			int cols = std::max(1, (paneW - 8) / slotSize);
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(i)];
					if (PotionBrewing::isIngredient(src)) {
						ItemInstance ing = be->getItem(0) ? *be->getItem(0) : ItemInstance();
						if (quickMoveSlotIntoSingle(src, ing, 64)) {
							be->setItem(0, &ing);
							notifyBe();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
					} else if (isValidBrewingBottle(src)) {
						for (int b = 1; b <= 3 && !src.isNull(); ++b) {
							ItemInstance* dst = be->getItem(b);
							if (!dst || dst->isNull()) {
								ItemInstance one(src); one.set(1);
								be->setItem(b, &one);
								src.remove(1); if (src.getStackSize() <= 0) src.setNull();
								notifyBe();
								context->playUISound("random.pop2", 1.0f, 0.3f);
								break;
							}
						}
					}
					return;
				}
			}
			int baseX = halfW + (width - halfW - 176) / 2;
			int baseY = paneY + 6;
			const int bPos[4][2] = { { baseX + 79, baseY + 17 }, { baseX + 56, baseY + 51 }, { baseX + 79, baseY + 58 }, { baseX + 102, baseY + 51 } };
			for (int i = 0; i < 4; ++i) {
				if (pointInSlot(x, y, bPos[i][0], bPos[i][1])) {
					ItemInstance* cur = be->getItem(i);
					if (cur && !cur->isNull()) {
						ItemInstance rem = context->addItemToInventoryRemainder(*cur);
						be->setItem(i, &rem);
						notifyBe();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
					return;
				}
			}
		}
		Screen::mouseClicked(x, y, button);
		return;
	}

	if ((button == 0 || button == 1) && context) {
		int pw = 176, ph = 166;
		int px = (width - pw) / 2, py = (height - ph) / 2;
		const int sx[4] = { px + 79, px + 56, px + 79, px + 102 };
		const int sy[4] = { py + 17, py + 51, py + 58, py + 51 };
		if (be) {
			for (int i = 0; i < 4; ++i) {
				if (pointInSlot(x, y, sx[i], sy[i])) {
					ItemInstance copy = be->getItem(i) ? *be->getItem(i) : ItemInstance();
					if (context->shiftDown) {
						if (quickMoveToPlayerInventory(context, copy)) {
							be->setItem(i, &copy);
							notifyBe();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
						return;
					}
					if (!mCarriedItem.isNull()) {
						if (i == 0 && !PotionBrewing::isIngredient(mCarriedItem)) return;
						if (i > 0 && !isValidBrewingBottle(mCarriedItem)) return;
						if (i > 0) {
							if (copy.isNull()) {
								ItemInstance one(mCarriedItem);
								one.set(1);
								be->setItem(i, &one);
								mCarriedItem.remove(1);
								if (mCarriedItem.getStackSize() <= 0) mCarriedItem.setNull();
								notifyBe();
								context->playUISound("random.pop2", 1.0f, 0.3f);
							} else if (button == 0 && mCarriedItem.getStackSize() == 1) {
								ItemInstance prev = copy;
								be->setItem(i, &mCarriedItem);
								mCarriedItem = prev;
								notifyBe();
								context->playUISound("random.pop2", 1.0f, 0.3f);
							}
							return;
						}
					}
					if (handlePcNormalSlotClick(copy, mCarriedItem, button)) {
						be->setItem(i, &copy);
						notifyBe();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
					return;
				}
			}
			if (context->shiftDown) {
				auto shiftInv = [&](ItemInstance& src) {
					if (src.isNull()) return;
					if (PotionBrewing::isIngredient(src)) {
						ItemInstance ing = be->getItem(0) ? *be->getItem(0) : ItemInstance();
						if (quickMoveSlotIntoSingle(src, ing, 64)) {
							be->setItem(0, &ing);
							notifyBe();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
					} else if (isValidBrewingBottle(src)) {
						for (int b = 1; b <= 3 && !src.isNull(); ++b) {
							ItemInstance* dst = be->getItem(b);
							if (!dst || dst->isNull()) {
								ItemInstance one(src); one.set(1);
								be->setItem(b, &one);
								src.remove(1); if (src.getStackSize() <= 0) src.setNull();
								notifyBe();
								context->playUISound("random.pop2", 1.0f, 0.3f);
								break;
							}
						}
					}
				};
				for (int r = 0; r < 3; ++r) {
					for (int c = 0; c < 9; ++c) {
						if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
							shiftInv(context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)]);
							return;
						}
					}
				}
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
						shiftInv(context->inventorySlots[static_cast<size_t>(c)]);
						return;
					}
				}
			}
		}
		if (handlePcPlayerInventoryClick(context, mCarriedItem, px, py, x, y, button)) return;
		if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) return;
	}
	Screen::mouseClicked(x, y, button);
}

void BrewingStandScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void BrewingStandScreen::keyPressed(int key) {
	if (key == 256 || key == 69) { handleBackEvent(true); return; }
	Screen::keyPressed(key);
}

bool BrewingStandScreen::handleBackEvent(bool) {
	closeScreen();
	return true;
}

// --- AnvilScreen ---
namespace {
	struct EnchantMeta {
		int id;
		int maxLevel;
		int weight; // 1=Common, 2=Uncommon, 4=Rare, 8=VeryRare (book halves it)
		int slotMask;
		int minCostBase;
		int minCostStep;
		int span;
	};

	const EnchantMeta kEnchantMetas[] = {
		{ 0,  4, 1, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 1, 11, 20 }, // Protection
		{ 1,  4, 2, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 10, 8, 12 }, // Fire Protection
		{ 2,  4, 2, EnchantSlot::ArmorFeet, 5, 6, 10 }, // Feather Falling
		{ 3,  4, 4, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 5, 8, 12 }, // Blast Protection
		{ 4,  4, 2, EnchantSlot::ArmorHead | EnchantSlot::ArmorTorso | EnchantSlot::ArmorLegs | EnchantSlot::ArmorFeet, 3, 6, 15 }, // Projectile Protection
		{ 5,  3, 8, EnchantSlot::ArmorTorso, 10, 20, 50 }, // Thorns
		{ 6,  3, 4, EnchantSlot::ArmorHead, 10, 10, 30 }, // Respiration
		{ 7,  3, 4, EnchantSlot::ArmorFeet, 10, 10, 15 }, // Depth Strider
		{ 8,  1, 4, EnchantSlot::ArmorHead, 1, 0, 40 }, // Aqua Affinity
		{ 9,  5, 1, EnchantSlot::Sword, 1, 11, 20 }, // Sharpness
		{ 10, 5, 2, EnchantSlot::Sword, 5, 8, 20 }, // Smite
		{ 11, 5, 2, EnchantSlot::Sword, 5, 8, 20 }, // Bane of Arthropods
		{ 12, 2, 2, EnchantSlot::Sword, 5, 20, 50 }, // Knockback
		{ 13, 2, 4, EnchantSlot::Sword, 10, 20, 50 }, // Fire Aspect
		{ 14, 3, 4, EnchantSlot::Sword, 15, 9, 50 }, // Looting
		{ 15, 5, 1, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 1, 10, 50 }, // Efficiency
		{ 16, 1, 8, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 15, 0, 50 }, // Silk Touch
		{ 17, 3, 2, EnchantSlot::All, 5, 8, 50 }, // Unbreaking
		{ 18, 3, 4, EnchantSlot::Pickaxe | EnchantSlot::Shovel | EnchantSlot::Axe, 15, 9, 50 }, // Fortune
		{ 19, 5, 1, EnchantSlot::Bow, 1, 10, 15 }, // Power
		{ 20, 2, 4, EnchantSlot::Bow, 12, 20, 25 }, // Punch
		{ 21, 1, 4, EnchantSlot::Bow, 20, 0, 30 }, // Flame
		{ 22, 1, 8, EnchantSlot::Bow, 20, 0, 30 }, // Infinity
		{ 23, 3, 4, EnchantSlot::FishingRod, 15, 9, 50 }, // Luck of the Sea
		{ 24, 3, 4, EnchantSlot::FishingRod, 15, 9, 50 }, // Lure
		{ 25, 2, 4, EnchantSlot::ArmorFeet, 10, 10, 15 }, // Frost Walker
		{ 26, 1, 4, EnchantSlot::All, 25, 0, 50 } // Mending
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
}

AnvilScreen::AnvilScreen(const BlockCoordKey& pos) : mPos(pos) {}

void AnvilScreen::closeScreen() {
	if (context) {
		returnOrDropItem(context, mInputA);
		returnOrDropItem(context, mInputB);
		returnOrDropItem(context, mCarriedItem);
		context->startGame();
	}
}

void AnvilScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mInputA.setNull(); mInputB.setNull(); mOutput.setNull(); mCarriedItem.setNull();
	mRenameText.clear(); mNameFocused = false; mLevelCost = 0; mMaterialCost = 0; mTooExpensive = false;
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	buttons.push_back(mCloseButton);
}

void AnvilScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) { mCloseButton->posX = width - 20; mCloseButton->posY = 4; mCloseButton->width = 18; mCloseButton->height = 18; }
		return;
	}
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
}

void AnvilScreen::updateRepairOutput() {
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
	if (onlyRename && totalCost >= 40) {
		totalCost = 39;
	}
	bool isCreative = context && context->isCreative;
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

void AnvilScreen::render(int mouseX, int mouseY, float partialTicks) {
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);
		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, "Repair & Name");

		int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		if (context) {
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
			}
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);

		px = halfW + (width - halfW - pw) / 2;
		py = paneY + 4;
	} else {
		fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
		drawPcBevelPanel(this, px, py, pw, ph);
	}

	if (bindTexture("textures/gui/newgui/anvil-hammer.png")) {
		blitScaled(px + 7, py + 11, 30, 30, 0, 0, 15, 15, 16, 16);
	}
	if (font) drawString(font, "Repair & Name", px + 54, py + 7, isTouchUI(context) ? 0xFFFFFFFF : 0xFF404040, false);

	int bx = px + 54, by = py + 20, bw = 114, bh = 16;
	bool boxEnabled = !mInputA.isNull();
	fill(bx, by, bx + bw, by + bh, boxEnabled ? (mNameFocused ? 0xFF000000 : 0xFF202020) : 0xFF606060);
	drawRect(bx, by, bx + bw, by + bh, (boxEnabled && mNameFocused) ? 0xFFFFFFFF : 0xFF333333);
	if (font && boxEnabled) {
		std::string shown = mRenameText + (mNameFocused ? "_" : "");
		drawString(font, shown, bx + 4, by + 4, 0xFFFFFFFF, false);
	}

	std::vector<TooltipLine> hoverLines;
	renderPcSlotWithItem(this, font, px + 25, py + 47, mInputA, mouseX, mouseY, nullptr, hoverLines);
	if (bindTexture("textures/gui/newgui/anvil-plus.png")) {
		blitScaled(px + 52, py + 49, 13, 13, 0, 0, 13, 13, 13, 13);
	}
	renderPcSlotWithItem(this, font, px + 74, py + 47, mInputB, mouseX, mouseY, nullptr, hoverLines);
	if (bindTexture("textures/gui/newgui/anvil-arrow.png")) {
		blitScaled(px + 101, py + 50, 18, 12, 0, 0, 22, 15, 22, 15);
	}
	bool invalidRecipe = mTooExpensive || (!mInputA.isNull() && !mInputB.isNull() && mOutput.isNull());
	if (invalidRecipe && bindTexture("textures/gui/newgui/anvil-crossout.png")) {
		blitScaled(px + 101, py + 50, 18, 12, 0, 0, 15, 15, 15, 15);
	}
	renderPcSlotWithItem(this, font, px + 132, py + 47, mOutput, mouseX, mouseY, nullptr, hoverLines);

	if (font && (mTooExpensive || mLevelCost > 0)) {
		bool canPay = !mTooExpensive && context && (context->isCreative || context->xpLevel >= mLevelCost);
		std::string costStr = mTooExpensive ? "Too Expensive!" : ("XP Cost: " + std::to_string(mLevelCost));
		int cw = font->width(costStr);
		font->drawShadow(costStr, px + 168 - cw, py + 69, canPay ? 0xFF80FF20 : 0xFFFF5E5E);
	}

	if (!isTouchUI(context)) {
		if (font) drawString(font, "Inventory", px + 8, py + 72, 0xFF404040, false);
		renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);
	}
	Screen::render(mouseX, mouseY, partialTicks);
	if (!isTouchUI(context)) {
		if (mCarriedItem.isNull() && !hoverLines.empty()) drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
		if (!mCarriedItem.isNull()) drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void AnvilScreen::mouseClicked(int x, int y, int button) {
	if ((button == 0 || button == 1) && context) {
		int pw = 176, ph = 166;
		int px = (width - pw) / 2, py = (height - ph) / 2;
		if (isTouchUI(context)) {
			int halfW = width / 2;
			int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
			int slotSize = 24;
			int cols = std::max(1, (paneW - 8) / slotSize);
			px = halfW + (width - halfW - pw) / 2;
			py = paneY + 4;
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(i)];
					if (!src.isNull()) {
						if (mInputA.isNull()) {
							mInputA = src; src.setNull();
							mRenameText = mInputA.hasCustomHoverName() ? mInputA.getCustomName() : getItemDisplayName(mInputA);
							updateRepairOutput();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						} else if (mInputB.isNull()) {
							mInputB = src; src.setNull();
							updateRepairOutput();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
					}
					return;
				}
			}
		}

		int bx = px + 54, by = py + 20, bw = 114, bh = 16;
		mNameFocused = (!mInputA.isNull() && x >= bx && x < bx + bw && y >= by && y < by + bh);
		if (mNameFocused) return;

		if (pointInSlot(x, y, px + 25, py + 47)) {
			bool wasNull = mInputA.isNull();
			bool changed = (isTouchUI(context) || context->shiftDown)
				? quickMoveToPlayerInventory(context, mInputA)
				: handlePcNormalSlotClick(mInputA, mCarriedItem, button);
			if (changed) {
				if (wasNull && !mInputA.isNull()) {
					mRenameText = mInputA.hasCustomHoverName() ? mInputA.getCustomName() : getItemDisplayName(mInputA);
				} else if (mInputA.isNull()) {
					mRenameText.clear();
				}
				updateRepairOutput();
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
			return;
		}
		if (pointInSlot(x, y, px + 74, py + 47)) {
			bool changed = (isTouchUI(context) || context->shiftDown)
				? quickMoveToPlayerInventory(context, mInputB)
				: handlePcNormalSlotClick(mInputB, mCarriedItem, button);
			if (changed) {
				updateRepairOutput();
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
			return;
		}
		if (pointInSlot(x, y, px + 132, py + 47)) {
			if (!mOutput.isNull() && !mTooExpensive && (context->isCreative || context->xpLevel >= mLevelCost)) {
				bool took = false;
				if (isTouchUI(context) || context->shiftDown) {
					ItemInstance copy(mOutput);
					if (quickMoveToPlayerInventory(context, copy) && copy.isNull()) {
						took = true;
					}
				} else if (mCarriedItem.isNull()) {
					mCarriedItem = mOutput;
					took = true;
				} else if (mCarriedItem.sameItemAndAux(&mOutput) && mCarriedItem.hasSameUserData(mOutput) &&
				           static_cast<int>(mCarriedItem.getStackSize()) + static_cast<int>(mOutput.getStackSize()) <= mCarriedItem.getMaxStackSize()) {
					mCarriedItem.add(mOutput.getStackSize());
					took = true;
				}
				if (took) {
					if (!context->isCreative) {
						context->xpLevel = std::max(0, context->xpLevel - mLevelCost);
						if (context->localPlayer) context->localPlayer->addLevels(-mLevelCost);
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

					bool anvilBroken = false;
					if (!context->isCreative && context->activeRegion && Block::mAnvil) {
						BlockPos bp(mPos.x, mPos.y, mPos.z);
						FullBlock fb = context->activeRegion->getBlockAndData(bp);
						if (fb.id == Block::mAnvil->mID && Math::random() < 0.12f) {
							int stage = (fb.data >> 2) + 1;
							if (stage >= 3) {
								context->activeRegion->removeBlock(bp);
								context->playIndividualSound("anvil.break", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
								anvilBroken = true;
							} else {
								DataID newData = static_cast<DataID>((fb.data & 3) | (stage << 2));
								context->activeRegion->setBlockAndData(bp, FullBlock(fb.id, newData), Block::UPDATE_ALL);
							}
						}
					}
					if (!anvilBroken) {
						context->playIndividualSound("anvil.use", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
					} else {
						closeScreen();
					}
				}
			}
			return;
		}

		if (!isTouchUI(context)) {
			if (context->shiftDown) {
				auto shiftInv = [&](ItemInstance& src) {
					if (src.isNull()) return;
					if (mInputA.isNull()) {
						mInputA = src; src.setNull();
						mRenameText = mInputA.hasCustomHoverName() ? mInputA.getCustomName() : getItemDisplayName(mInputA);
						updateRepairOutput();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					} else if (quickMoveSlotIntoSingle(src, mInputB)) {
						updateRepairOutput();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
				};
				for (int r = 0; r < 3; ++r) {
					for (int c = 0; c < 9; ++c) {
						if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
							shiftInv(context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)]);
							return;
						}
					}
				}
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
						shiftInv(context->inventorySlots[static_cast<size_t>(c)]);
						return;
					}
				}
			}
			if (handlePcPlayerInventoryClick(context, mCarriedItem, px, py, x, y, button)) return;
			if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) return;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void AnvilScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void AnvilScreen::keyPressed(int key) {
	if (key == 256) { handleBackEvent(true); return; }
	if (mNameFocused) {
		if (key == 259) {
			if (!mRenameText.empty()) { mRenameText.pop_back(); updateRepairOutput(); }
		} else if (key == 257) {
			mNameFocused = false;
		}
		return;
	}
	if (key == 69) { handleBackEvent(true); return; }
	Screen::keyPressed(key);
}

void AnvilScreen::charTyped(unsigned int codepoint) {
	if (mNameFocused && !mInputA.isNull() && codepoint >= 32 && codepoint <= 126 && mRenameText.size() < 30) {
		mRenameText.push_back(static_cast<char>(codepoint));
		updateRepairOutput();
	}
}

bool AnvilScreen::handleBackEvent(bool) {
	closeScreen();
	return true;
}

// --- EnchantingScreen ---
namespace {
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

	void drawSgaString(const Screen* s, const std::string& text, int x, int y, uint32_t color) {
		if (!s->bindTexture("font/ascii_sga.png")) return;
		int cx = x;
		for (unsigned char ch : text) {
			if (ch == ' ') { cx += 4; continue; }
			int u = (ch & 15) * 8;
			int v = ((ch >> 4) & 15) * 8;
			s->blitScaledTinted(cx, y, 7, 7, u, v, 8, 8, 128, 128, color);
			cx += 6;
		}
	}
}

EnchantingScreen::EnchantingScreen(const BlockCoordKey& pos) : mPos(pos) {}

void EnchantingScreen::closeScreen() {
	if (context) {
		returnOrDropItem(context, mItemSlot);
		returnOrDropItem(context, mLapisSlot);
		returnOrDropItem(context, mCarriedItem);
		context->startGame();
	}
}

int EnchantingScreen::countBookshelves() const {
	if (!context || !context->activeRegion || !Block::mBookshelf) return 0;
	BlockSource& reg = *context->activeRegion;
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

void EnchantingScreen::refreshOffers() {
	for (int i = 0; i < 3; ++i) {
		mCosts[i] = 0; mOffers[i] = -1; mOfferLvls[i] = 1;
		mOfferNames[i].clear(); mOfferEnchants[i].clear(); mOfferRunes[i].clear();
	}
	if (mItemSlot.isNull() || mItemSlot.getStackSize() != 1 || mItemSlot.isEnchanted() || mItemSlot.getEnchantValue() < 1) return;

	int shelves = countBookshelves();
	uint32_t seed = context ? context->enchantSeed : 0x1337BEEFu;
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

		auto collectCandidates = [&](int lvl) {
			std::vector<std::pair<int, int>> cands;
			int totalW = 0;
			for (const auto& m : kEnchantMetas) {
				if (m.id == 25 || m.id == 26) continue; // Treasure enchants not on table
				if (!isBook && !canApplyEnchantToItem(m.id, mItemSlot)) continue;
				int chosenLvl = 0;
				for (int l = m.maxLevel; l >= 1; --l) {
					int minC = m.minCostBase + (l - 1) * m.minCostStep;
					int maxC = minC + m.span;
					if (lvl >= minC && lvl <= maxC) { chosenLvl = l; break; }
				}
				if (chosenLvl > 0) {
					cands.push_back({ m.id, chosenLvl });
					totalW += std::max(1, 10 / m.weight);
				}
			}
			return std::make_pair(cands, totalW);
		};

		auto pickOne = [&](int lvl, const std::vector<std::pair<int, int>>& already) -> std::pair<int, int> {
			auto [cands, _] = collectCandidates(lvl);
			std::vector<std::pair<int, int>> filtered;
			int totalW = 0;
			for (const auto& c : cands) {
				bool ok = true;
				for (const auto& ex : already) {
					if (ex.first == c.first || !areEnchantsCompatible(ex.first, c.first)) { ok = false; break; }
				}
				if (ok) {
					filtered.push_back(c);
					const EnchantMeta* em = findEnchantMeta(c.first);
					totalW += em ? std::max(1, 12 / em->weight) : 1;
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
		mOfferLvls[slot] = first.second;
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

void EnchantingScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mItemSlot.setNull(); mLapisSlot.setNull(); mCarriedItem.setNull();
	refreshOffers();
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1, true);
	buttons.push_back(mCloseButton);
}

void EnchantingScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) { mCloseButton->posX = width - 20; mCloseButton->posY = 4; mCloseButton->width = 18; mCloseButton->height = 18; }
		return;
	}
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 13; }
}

void EnchantingScreen::render(int mouseX, int mouseY, float partialTicks) {
	int pw = 176, ph = 166;
	int px = (width - pw) / 2, py = (height - ph) / 2;

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);
		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, "Enchant");

		int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		if (context) {
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
			}
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);
		px = halfW + (width - halfW - pw) / 2;
		py = paneY + 4;
	} else {
		fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
		drawPcBevelPanel(this, px, py, pw, ph);
		if (font) drawString(font, "Enchant", px + 8, py + 6, 0xFF404040, false);
	}

	std::vector<TooltipLine> hoverLines;
	renderPcSlotWithItem(this, font, px + 13, py + 47, mItemSlot, mouseX, mouseY, nullptr, hoverLines);
	drawPcSlotBox(this, px + 33, py + 47);
	if (mLapisSlot.isNull()) {
		if (bindTexture("textures/gui/enchanting_table.png")) {
			blitScaled(px + 34, py + 48, 16, 16, 0, 90, 16, 16, 128, 128);
		}
	} else {
		drawPcItemStack(this, font, mLapisSlot, px + 34, py + 48);
	}
	if (pointInSlot(mouseX, mouseY, px + 33, py + 47)) {
		fill(px + 34, py + 48, px + 50, py + 64, 0x80FFFFFF);
		if (!mLapisSlot.isNull()) hoverLines = buildItemTooltipLines(mLapisSlot);
	}

	// Book icon above slots
	if (bindTexture("textures/gui/enchanting_table.png")) {
		blitScaled(px + 18, py + 15, 28, 28, 0, 0, 32, 32, 128, 128);
	}

	int lapisHave = (!mLapisSlot.isNull() && Item::mDye_powder && mLapisSlot.getItem() == Item::mDye_powder && mLapisSlot.getAuxValue() == 4)
		? static_cast<int>(mLapisSlot.getStackSize()) : 0;

	static NinePatchLayer offerFrame("textures/gui/newgui/Indent.png", IntRectangle{ 0, 0, 5, 5 }, 1, 1, 1, 1, 8, 8);
	offerFrame.draw(px + 59, py + 13, 110, 59);

	for (int i = 0; i < 3; ++i) {
		int ox = px + 60, oy = py + 14 + i * 19, ow = 108, oh = 19;
		bool hasOffer = mOffers[i] >= 0;
		bool valid = hasOffer && context && (context->isCreative || (context->xpLevel >= mCosts[i] && lapisHave >= (i + 1)));
		bool hovered = (mouseX >= ox && mouseX < ox + ow && mouseY >= oy && mouseY < oy + oh);
		if (bindTexture("textures/gui/enchanting_table.png")) {
			int v = !valid ? 52 : (hovered ? 71 : 33);
			blitScaled(ox, oy, ow, oh, 0, v, 108, 19, 128, 128);
			if (hasOffer) {
				static const int kOrbU[3] = { 52, 68, 83 };
				blitScaled(ox + 3, oy + 4, 13, 11, kOrbU[i], valid ? 2 : 19, 13, 11, 128, 128);
			}
		} else {
			fill(ox, oy, ox + ow, oy + oh, valid ? (hovered ? 0xFF7B6B4D : 0xFF5D5037) : 0xFF4A4235);
		}
		if (hasOffer) {
			drawSgaString(this, mOfferRunes[i], ox + 18, oy + 4, valid ? (hovered ? 0xFFFFFF80 : 0xFF685E4A) : 0xFF4A4235);
			if (font) {
				std::string cStr = std::to_string(mCosts[i]);
				int cw = font->width(cStr);
				font->drawShadow(cStr, ox + ow - cw - 3, oy + oh - 10, valid ? 0xFF80FF20 : 0xFF8A5E5C);
			}
			if (hovered && !isTouchUI(context)) {
				hoverLines.clear();
				hoverLines.push_back({ mOfferNames[i] + " . . . ?", 0xFFFFFFFF });
				if (context && !context->isCreative) {
					hoverLines.push_back({ std::to_string(i + 1) + " Lapis Lazuli", lapisHave >= (i + 1) ? 0xFFAAAAAA : 0xFFFF5555 });
					hoverLines.push_back({ std::to_string(i + 1) + " Enchantment Level(s)", context->xpLevel >= mCosts[i] ? 0xFFAAAAAA : 0xFFFF5555 });
				}
			}
		}
	}

	if (!isTouchUI(context)) {
		if (font) drawString(font, "Inventory", px + 8, py + 72, 0xFF404040, false);
		renderPcPlayerInventorySlots(this, font, context, px, py, mouseX, mouseY, hoverLines);
	}
	Screen::render(mouseX, mouseY, partialTicks);
	if (!isTouchUI(context)) {
		if (mCarriedItem.isNull() && !hoverLines.empty()) drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
		if (!mCarriedItem.isNull()) drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void EnchantingScreen::mouseClicked(int x, int y, int button) {
	if ((button == 0 || button == 1) && context) {
		int pw = 176, ph = 166;
		int px = (width - pw) / 2, py = (height - ph) / 2;
		if (isTouchUI(context)) {
			int halfW = width / 2;
			int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
			int slotSize = 24;
			int cols = std::max(1, (paneW - 8) / slotSize);
			px = halfW + (width - halfW - pw) / 2;
			py = paneY + 4;
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
					ItemInstance& src = context->inventorySlots[static_cast<size_t>(i)];
					if (!src.isNull()) {
						if (Item::mDye_powder && src.getItem() == Item::mDye_powder && src.getAuxValue() == 4) {
							if (quickMoveSlotIntoSingle(src, mLapisSlot, 64)) context->playUISound("random.pop2", 1.0f, 0.3f);
						} else if (mItemSlot.isNull() && src.getEnchantValue() >= 1 && !src.isEnchanted()) {
							mItemSlot = src; mItemSlot.set(1);
							src.remove(1); if (src.getStackSize() <= 0) src.setNull();
							refreshOffers();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
					}
					return;
				}
			}
		}

		if (pointInSlot(x, y, px + 13, py + 47)) {
			if (isTouchUI(context) || context->shiftDown) {
				if (quickMoveToPlayerInventory(context, mItemSlot)) {
					refreshOffers();
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
				return;
			}
			if (!mCarriedItem.isNull() && mItemSlot.isNull()) {
				mItemSlot = mCarriedItem;
				mItemSlot.set(1);
				mCarriedItem.remove(1);
				if (mCarriedItem.getStackSize() <= 0) mCarriedItem.setNull();
				refreshOffers();
				context->playUISound("random.pop2", 1.0f, 0.3f);
				return;
			}
			if (mCarriedItem.isNull() && handlePcNormalSlotClick(mItemSlot, mCarriedItem, button)) {
				refreshOffers();
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
			return;
		}
		if (pointInSlot(x, y, px + 33, py + 47)) {
			if (isTouchUI(context) || context->shiftDown) {
				if (quickMoveToPlayerInventory(context, mLapisSlot)) {
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
				return;
			}
			bool validLapis = (mCarriedItem.isNull() || (Item::mDye_powder && mCarriedItem.getItem() == Item::mDye_powder && mCarriedItem.getAuxValue() == 4));
			if (validLapis && handlePcNormalSlotClick(mLapisSlot, mCarriedItem, button)) {
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
			return;
		}
		int lapisHave = (!mLapisSlot.isNull() && Item::mDye_powder && mLapisSlot.getItem() == Item::mDye_powder && mLapisSlot.getAuxValue() == 4)
			? static_cast<int>(mLapisSlot.getStackSize()) : 0;
		for (int i = 0; i < 3; ++i) {
			int ox = px + 60, oy = py + 14 + i * 19, ow = 108, oh = 19;
			if (x >= ox && x < ox + ow && y >= oy && y < oy + oh) {
				if (mOffers[i] >= 0 && !mOfferEnchants[i].empty() &&
				    (context->isCreative || (context->xpLevel >= mCosts[i] && lapisHave >= (i + 1)))) {
					if (Item::mBook && mItemSlot.getItem() == Item::mBook && Item::mEnchanted_book) {
						mItemSlot = ItemInstance(Item::mEnchanted_book, 1, 0);
					}
					Unique<CompoundTag> ud = mItemSlot.hasUserData() ? mItemSlot.getUserData()->clone() : make_unique<CompoundTag>("tag");
					auto enchList = make_unique<ListTag>(ItemInstance::TAG_ENCHANTS);
					for (const auto& ep : mOfferEnchants[i]) {
						auto et = make_unique<CompoundTag>();
						et->putShort("id", static_cast<short>(ep.first));
						et->putShort("lvl", static_cast<short>(ep.second));
						enchList->add(std::move(et));
					}
					ud->put(ItemInstance::TAG_ENCHANTS, std::move(enchList));
					mItemSlot.setUserData(std::move(ud));

					nextLcg(context->enchantSeed);
					if (!context->isCreative) {
						int lvlCost = i + 1;
						context->xpLevel = std::max(0, context->xpLevel - lvlCost);
						if (context->localPlayer) context->localPlayer->addLevels(-lvlCost);
						mLapisSlot.remove(lvlCost);
						if (mLapisSlot.getStackSize() <= 0) mLapisSlot.setNull();
					}
					refreshOffers();
					context->playIndividualSound("orb", mPos.x + 0.5f, mPos.y + 0.5f, mPos.z + 0.5f);
				}
				return;
			}
		}

		if (!isTouchUI(context)) {
			if (context->shiftDown) {
				auto shiftInv = [&](ItemInstance& src) {
					if (src.isNull()) return;
					if (Item::mDye_powder && src.getItem() == Item::mDye_powder && src.getAuxValue() == 4) {
						if (quickMoveSlotIntoSingle(src, mLapisSlot, 64)) context->playUISound("random.pop2", 1.0f, 0.3f);
					} else if (mItemSlot.isNull() && src.getEnchantValue() >= 1 && !src.isEnchanted()) {
						mItemSlot = src; mItemSlot.set(1);
						src.remove(1); if (src.getStackSize() <= 0) src.setNull();
						refreshOffers();
						context->playUISound("random.pop2", 1.0f, 0.3f);
					}
				};
				for (int r = 0; r < 3; ++r) {
					for (int c = 0; c < 9; ++c) {
						if (pointInSlot(x, y, px + 8 + c * 18, py + 84 + r * 18)) {
							shiftInv(context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)]);
							return;
						}
					}
				}
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 8 + c * 18, py + 142)) {
						shiftInv(context->inventorySlots[static_cast<size_t>(c)]);
						return;
					}
				}
			}
			if (handlePcPlayerInventoryClick(context, mCarriedItem, px, py, x, y, button)) return;
			if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) return;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void EnchantingScreen::buttonClicked(Button* button) {
	if (button && button->id == 1) closeScreen();
}

void EnchantingScreen::keyPressed(int key) {
	if (key == 256 || key == 69) { handleBackEvent(true); return; }
	Screen::keyPressed(key);
}

bool EnchantingScreen::handleBackEvent(bool) {
	closeScreen();
	return true;
}

// --- BeaconScreen ---
BeaconScreen::BeaconScreen(const BlockCoordKey& pos) : mPos(pos) {}

void BeaconScreen::closeScreen() {
	if (context) {
		if (context->activeRegion) {
			if (BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
			    raw && raw->isType(BlockEntityType::Beacon)) {
				auto* be = static_cast<BeaconBlockEntity*>(raw);
				if (ItemInstance* pay = be->getItem(0); pay && !pay->isNull()) {
					ItemInstance copy(*pay);
					returnOrDropItem(context, copy);
					be->setItem(0, nullptr);
				}
			}
		}
		returnOrDropItem(context, mCarriedItem);
		context->startGame();
	}
}

void BeaconScreen::init() {
	if (context) context->ensureInventoryInitialized();
	mCarriedItem.setNull();
	mSelectedPrimary = 0; mSelectedSecondary = 0;
	if (context && context->activeRegion) {
		if (BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		    raw && raw->isType(BlockEntityType::Beacon)) {
			auto* be = static_cast<BeaconBlockEntity*>(raw);
			mSelectedPrimary = be->getPrimaryEffect();
			mSelectedSecondary = be->getSecondaryEffect();
		}
	}
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	mDoneButton = new Button(2, "");
	mCancelButton = new Button(3, "");
	buttons.push_back(mCloseButton);
	buttons.push_back(mDoneButton);
	buttons.push_back(mCancelButton);
}

void BeaconScreen::setupPositions() {
	if (isTouchUI(context)) {
		if (mCloseButton) { mCloseButton->posX = width - 20; mCloseButton->posY = 4; mCloseButton->width = 18; mCloseButton->height = 18; }
		int halfW = width / 2;
		int px = halfW + (width - halfW - 256) / 2;
		int py = 34;
		if (mDoneButton) { mDoneButton->posX = px + 167; mDoneButton->posY = py + 105; mDoneButton->width = 22; mDoneButton->height = 22; }
		if (mCancelButton) { mCancelButton->posX = px + 193; mCancelButton->posY = py + 105; mCancelButton->width = 22; mCancelButton->height = 22; }
		return;
	}
	int pw = 256, ph = 219;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
	if (mDoneButton) { mDoneButton->posX = px + 167; mDoneButton->posY = py + 105; mDoneButton->width = 22; mDoneButton->height = 22; }
	if (mCancelButton) { mCancelButton->posX = px + 193; mCancelButton->posY = py + 105; mCancelButton->width = 22; mCancelButton->height = 22; }
}

void BeaconScreen::render(int mouseX, int mouseY, float partialTicks) {
	int pw = 256, ph = 219;
	int px = (width - pw) / 2, py = (height - ph) / 2;

	if (isTouchUI(context)) {
		static NinePatchLayer bgLayer("textures/gui/spritesheet.png", IntRectangle{ 0, 0, 16, 16 }, 4, 4, 4, 4, 256, 256);
		static NinePatchLayer paneFrame("textures/gui/spritesheet.png", IntRectangle{ 28, 42, 4, 4 }, 1, 1, 1, 1, 256, 256);
		paneFrame.setExcluded(16);
		bgLayer.draw(0, 0, width, height);
		int halfW = width / 2;
		drawPocketTopBar(this, font, 0, 0, halfW, 27, "Inventory");
		drawPocketTopBar(this, font, halfW, 0, width - halfW, 27, "Beacon");

		int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
		int slotSize = 24;
		int cols = std::max(1, (paneW - 8) / slotSize);
		fill(margin, paneY, margin + paneW, paneY + paneH, 0xFF333333);
		if (context) {
			for (int i = 0; i < 36; ++i) {
				int sx = margin + 4 + (i % cols) * slotSize;
				int sy = paneY + 4 + (i / cols) * slotSize;
				if (sy + slotSize > paneY + paneH) break;
				if (bindTexture("textures/gui/gui.png")) blitScaled(sx, sy, slotSize, slotSize, 200, 46, 16, 16, 256, 256);
				if (!context->inventorySlots[static_cast<size_t>(i)].isNull()) drawPcItemStack(this, font, context->inventorySlots[static_cast<size_t>(i)], sx + 4, sy + 4);
			}
		}
		paneFrame.draw(margin - 1, paneY - 1, paneW + 2, paneH + 2);
		px = halfW + (width - halfW - pw) / 2;
		py = paneY + 4;
	} else {
		fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
		drawPcBevelPanel(this, px, py, pw, ph);
	}

	BeaconBlockEntity* be = nullptr;
	if (context && context->activeRegion) {
		if (BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		    raw && raw->isType(BlockEntityType::Beacon)) {
			be = static_cast<BeaconBlockEntity*>(raw);
		}
	}
	int levels = be ? be->getLevels() : 0;

	// Blueish inner panel
	static NinePatchLayer innerPanel("textures/gui/gui.png", IntRectangle{ 130, 106, 120, 32 }, 4, 4, 4, 4, 256, 256);
	innerPanel.draw(px + 22, py + 4, 212, 97);
	if (bindTexture("textures/gui/gui.png")) {
		blitScaled(px + 127, py + 7, 2, 91, 131, 118, 2, 1, 256, 256);
		// 4 pyramid diagrams
		blitScaled(px + 30, py + 22, 19, 20, 144, 228, 19, 20, 256, 256);
		blitScaled(px + 30, py + 47, 19, 20, 163, 228, 19, 20, 256, 256);
		blitScaled(px + 30, py + 72, 19, 20, 182, 228, 19, 20, 256, 256);
		blitScaled(px + 170, py + 22, 19, 20, 201, 228, 19, 20, 256, 256);
	}

	if (font) {
		drawCenteredString(font, "Primary Power", px + 74, py + 10, 0xFFFFFFFF);
		drawCenteredString(font, "Secondary Power", px + 180, py + 10, 0xFFFFFFFF);
	}

	struct EffBtn { int tier; int effId; int bx; int by; int iconU; int iconV; };
	const int centerTopX = px + 128;
	const int innerTopY = py + 4;
	const EffBtn btns[7] = {
		{ 1, 1,  centerTopX - 63, innerTopY + 18, 0,   184 }, // Speed
		{ 1, 3,  centerTopX - 39, innerTopY + 18, 36,  184 }, // Haste
		{ 2, 11, centerTopX - 63, innerTopY + 43, 108, 202 }, // Resistance
		{ 2, 8,  centerTopX - 39, innerTopY + 43, 36,  202 }, // Jump Boost
		{ 3, 5,  centerTopX - 51, innerTopY + 68, 72,  184 }, // Strength
		{ 4, 10, centerTopX + 28, innerTopY + 43, 126, 184 }, // Regeneration
		{ 4, -1, centerTopX + 52, innerTopY + 43, 0,   184 }  // Primary Level II
	};
	for (int i = 0; i < 7; ++i) {
		int bx = btns[i].bx, by = btns[i].by;
		bool unlocked = (levels >= btns[i].tier) && (i != 6 || mSelectedPrimary > 0);
		bool selected = (i < 5) ? (mSelectedPrimary == btns[i].effId)
		              : (i == 5 ? (mSelectedSecondary == 10) : (mSelectedPrimary > 0 && mSelectedSecondary == mSelectedPrimary));
		bool hovered = (mouseX >= bx && mouseX < bx + 22 && mouseY >= by && mouseY < by + 22);
		int bgU = !unlocked ? 210 : (selected ? 188 : (hovered ? 232 : 166));
		if (bindTexture("textures/gui/gui.png")) {
			blitScaled(bx, by, 22, 22, bgU, 184, 22, 22, 256, 256);
			int iu = btns[i].iconU, iv = btns[i].iconV;
			if (i == 6 && mSelectedPrimary > 0) {
				for (int j = 0; j < 5; ++j) {
					if (btns[j].effId == mSelectedPrimary) { iu = btns[j].iconU; iv = btns[j].iconV; break; }
				}
			}
			if (i != 6 || mSelectedPrimary > 0) {
				blitScaled(bx + 2, by + 2, 18, 18, iu, iv, 18, 18, 256, 256);
			}
		}
	}

	// Payment row
	const Item* payIcons[4] = { Item::mEmerald, Item::mDiamond, Item::mGoldIngot, Item::mIronIngot };
	for (int i = 0; i < 4; ++i) {
		if (payIcons[i]) drawPcItemStack(this, font, ItemInstance(payIcons[i], 1, 0), px + 36 + i * 24, py + 108);
		if (i < 3 && bindTexture("textures/gui/gui.png")) {
			blitScaled(px + 54 + i * 24, py + 107, 5, 18, 171, 206, 5, 18, 256, 256);
		}
	}

	std::vector<TooltipLine> hoverLines;
	ItemInstance payItem = (be && be->getItem(0)) ? *be->getItem(0) : ItemInstance();
	renderPcSlotWithItem(this, font, px + 138, py + 107, payItem, mouseX, mouseY, nullptr, hoverLines);

	bool canConfirm = be && levels > 0 && mSelectedPrimary > 0 && !payItem.isNull() && BeaconBlockEntity::isPaymentItem(payItem) &&
	                  (mSelectedPrimary != be->getPrimaryEffect() || mSelectedSecondary != be->getSecondaryEffect());
	if (mDoneButton) mDoneButton->active = canConfirm;

	if (!isTouchUI(context)) {
		renderPcPlayerInventorySlots(this, font, context, px + 39, py + 53, mouseX, mouseY, hoverLines);
	}

	Screen::render(mouseX, mouseY, partialTicks);

	// Draw Confirm check and Cancel X icons over buttons
	if (bindTexture("textures/gui/gui.png")) {
		if (mDoneButton) blitScaled(mDoneButton->posX + 4, mDoneButton->posY + 5, 14, 12, 144, 206, 14, 12, 256, 256);
		if (mCancelButton) blitScaled(mCancelButton->posX + 4, mCancelButton->posY + 4, 13, 13, 158, 206, 13, 13, 256, 256);
	}

	if (!isTouchUI(context)) {
		if (mCarriedItem.isNull() && !hoverLines.empty()) drawPcTooltipLines(this, font, hoverLines, mouseX, mouseY, width, height);
		if (!mCarriedItem.isNull()) drawPcItemStack(this, font, mCarriedItem, mouseX - 8, mouseY - 8);
	}
}

void BeaconScreen::mouseClicked(int x, int y, int button) {
	if ((button == 0 || button == 1) && context) {
		int pw = 256, ph = 219;
		int px = (width - pw) / 2, py = (height - ph) / 2;
		BeaconBlockEntity* be = nullptr;
		if (context->activeRegion) {
			if (BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
			    raw && raw->isType(BlockEntityType::Beacon)) {
				be = static_cast<BeaconBlockEntity*>(raw);
			}
		}
		if (isTouchUI(context)) {
			int halfW = width / 2;
			int margin = 8, paneW = halfW - 14, paneY = 30, paneH = std::max(24, height - paneY - 8);
			int slotSize = 24;
			int cols = std::max(1, (paneW - 8) / slotSize);
			px = halfW + (width - halfW - pw) / 2;
			py = paneY + 4;
			if (be) {
				for (int i = 0; i < 36; ++i) {
					int sx = margin + 4 + (i % cols) * slotSize;
					int sy = paneY + 4 + (i / cols) * slotSize;
					if (sy + slotSize > paneY + paneH) break;
					if (x >= sx && x < sx + slotSize && y >= sy && y < sy + slotSize) {
						ItemInstance& src = context->inventorySlots[static_cast<size_t>(i)];
						if (BeaconBlockEntity::isPaymentItem(src) && (!be->getItem(0) || be->getItem(0)->isNull())) {
							ItemInstance one(src); one.set(1);
							be->setItem(0, &one);
							src.remove(1); if (src.getStackSize() <= 0) src.setNull();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
						return;
					}
				}
			}
		}

		int levels = be ? be->getLevels() : 0;
		const int centerTopX = px + 128;
		const int innerTopY = py + 4;
		const int bCoords[7][4] = {
			{ 1, 1,  centerTopX - 63, innerTopY + 18 },
			{ 1, 3,  centerTopX - 39, innerTopY + 18 },
			{ 2, 11, centerTopX - 63, innerTopY + 43 },
			{ 2, 8,  centerTopX - 39, innerTopY + 43 },
			{ 3, 5,  centerTopX - 51, innerTopY + 68 },
			{ 4, 10, centerTopX + 28, innerTopY + 43 },
			{ 4, -1, centerTopX + 52, innerTopY + 43 }
		};
		for (int i = 0; i < 7; ++i) {
			int bx = bCoords[i][2], by = bCoords[i][3];
			if (x >= bx && x < bx + 22 && y >= by && y < by + 22 && levels >= bCoords[i][0]) {
				if (i < 5) {
					if (mSelectedSecondary == mSelectedPrimary) mSelectedSecondary = bCoords[i][1];
					mSelectedPrimary = bCoords[i][1];
				} else if (i == 5) {
					mSelectedSecondary = (mSelectedSecondary == 10) ? 0 : 10;
				} else if (mSelectedPrimary > 0) {
					mSelectedSecondary = (mSelectedSecondary == mSelectedPrimary) ? 0 : mSelectedPrimary;
				}
				return;
			}
		}

		if (be && pointInSlot(x, y, px + 138, py + 107)) {
			ItemInstance copy = be->getItem(0) ? *be->getItem(0) : ItemInstance();
			if (isTouchUI(context) || context->shiftDown) {
				if (quickMoveToPlayerInventory(context, copy)) {
					be->setItem(0, &copy);
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
				return;
			}
			if (!mCarriedItem.isNull()) {
				if (BeaconBlockEntity::isPaymentItem(mCarriedItem) && copy.isNull()) {
					ItemInstance one(mCarriedItem); one.set(1);
					be->setItem(0, &one);
					mCarriedItem.remove(1); if (mCarriedItem.getStackSize() <= 0) mCarriedItem.setNull();
					context->playUISound("random.pop2", 1.0f, 0.3f);
				}
			} else if (handlePcNormalSlotClick(copy, mCarriedItem, button)) {
				be->setItem(0, &copy);
				context->playUISound("random.pop2", 1.0f, 0.3f);
			}
			return;
		}
		if (!isTouchUI(context)) {
			if (context->shiftDown && be && (!be->getItem(0) || be->getItem(0)->isNull())) {
				for (int r = 0; r < 3; ++r) {
					for (int c = 0; c < 9; ++c) {
						if (pointInSlot(x, y, px + 39 + 8 + c * 18, py + 53 + 84 + r * 18)) {
							ItemInstance& src = context->inventorySlots[static_cast<size_t>(9 + r * 9 + c)];
							if (BeaconBlockEntity::isPaymentItem(src)) {
								ItemInstance one(src); one.set(1);
								be->setItem(0, &one);
								src.remove(1); if (src.getStackSize() <= 0) src.setNull();
								context->playUISound("random.pop2", 1.0f, 0.3f);
							}
							return;
						}
					}
				}
				for (int c = 0; c < 9; ++c) {
					if (pointInSlot(x, y, px + 39 + 8 + c * 18, py + 53 + 142)) {
						ItemInstance& src = context->inventorySlots[static_cast<size_t>(c)];
						if (BeaconBlockEntity::isPaymentItem(src)) {
							ItemInstance one(src); one.set(1);
							be->setItem(0, &one);
							src.remove(1); if (src.getStackSize() <= 0) src.setNull();
							context->playUISound("random.pop2", 1.0f, 0.3f);
						}
						return;
					}
				}
			}
			if (handlePcPlayerInventoryClick(context, mCarriedItem, px + 39, py + 53, x, y, button)) return;
			if (handlePcOutsideDrop(context, mCarriedItem, px, py, pw, ph, x, y, button)) return;
		}
	}
	Screen::mouseClicked(x, y, button);
}

void BeaconScreen::buttonClicked(Button* button) {
	if (!button) return;
	if (button->id == 1 || button->id == 3) { closeScreen(); return; }
	if (button->id == 2 && context && context->activeRegion) {
		if (BlockEntity* raw = context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z));
		    raw && raw->isType(BlockEntityType::Beacon)) {
			auto* be = static_cast<BeaconBlockEntity*>(raw);
			ItemInstance* pay = be->getItem(0);
			if (be->getLevels() > 0 && mSelectedPrimary > 0 && pay && !pay->isNull() && BeaconBlockEntity::isPaymentItem(*pay) &&
			    (mSelectedPrimary != be->getPrimaryEffect() || mSelectedSecondary != be->getSecondaryEffect())) {
				be->removeItem(0, 1);
				be->setPrimaryEffect(mSelectedPrimary);
				be->setSecondaryEffect(mSelectedSecondary);
				be->applyImmediate(*context->activeRegion);
				markBlockEntityChunkDirty(context->activeRegion, be->getPosition());
				closeScreen();
			}
		}
	}
}

void BeaconScreen::keyPressed(int key) {
	if (key == 256 || key == 69) { handleBackEvent(true); return; }
	Screen::keyPressed(key);
}

bool BeaconScreen::handleBackEvent(bool) {
	closeScreen();
	return true;
}

// --- ChalkboardScreen ---
ChalkboardScreen::ChalkboardScreen(const BlockCoordKey& pos) : mPos(pos) {
	if (context && context->activeRegion) {
		if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
			mText = cb->getText();
		}
	}
}

void ChalkboardScreen::init() {
	if (context && context->activeRegion && mText.empty()) {
		if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
			mText = cb->getText();
		}
	}
	mOkButton = makeInvBtn(context, 2, "OK");
	mCloseButton = isTouchUI(context) ? static_cast<Button*>(new PocketCloseButton(1)) : new PcCloseButton(1);
	buttons.push_back(mOkButton);
	buttons.push_back(mCloseButton);
}

void ChalkboardScreen::setupPositions() {
	int pw = 220, ph = 160;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	if (mCloseButton) { mCloseButton->posX = px + pw - 23; mCloseButton->posY = py + 2; mCloseButton->width = 21; mCloseButton->height = 21; }
	if (mOkButton) { mOkButton->posX = px + (pw - 80) / 2; mOkButton->posY = py + ph - 28; mOkButton->width = 80; mOkButton->height = 20; }
}

void ChalkboardScreen::render(int mouseX, int mouseY, float partialTicks) {
	fillGradient(0, 0, width, height, 0xA0101010, 0xB0101010);
	int pw = 220, ph = 160;
	int px = (width - pw) / 2, py = (height - ph) / 2;
	drawPcBevelPanel(this, px, py, pw, ph);

	std::string title = "Slate";
	if (context && context->activeRegion) {
		if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
			if (cb->getChalkboardSize() == ChalkboardSize::TwobyOne) title = "Poster";
			else if (cb->getChalkboardSize() == ChalkboardSize::ThreebyTwo) title = "Board";
		}
	}
	if (font) drawCenteredString(font, title, px + pw / 2, py + 8, 0xFF404040);

	int tx = px + 12, ty = py + 24, tw = pw - 24, th = ph - 60;
	fill(tx, ty, tx + tw, ty + th, 0xFF1F2B1F);
	drawRect(tx, ty, tx + tw, ty + th, 0xFF5A4024);

	if (font) {
		std::istringstream iss(mText + "_");
		std::string line;
		int ly = ty + 6;
		while (std::getline(iss, line, '\n') && ly < ty + th - 10) {
			drawString(font, line, tx + 6, ly, 0xFFF0F0F0, false);
			ly += 11;
		}
	}
	Screen::render(mouseX, mouseY, partialTicks);
}

void ChalkboardScreen::buttonClicked(Button* button) {
	if (!button) return;
	if (button->id == 1 || button->id == 2) {
		handleBackEvent(false);
	}
}

void ChalkboardScreen::keyPressed(int key) {
	if (key == 256 /* ESCAPE */) { handleBackEvent(true); return; }
	if (key == 259 /* BACKSPACE */) {
		if (!mText.empty()) mText.pop_back();
		return;
	}
	if (key == 257 /* ENTER */ && mText.size() < 256) {
		mText.push_back('\n');
		return;
	}
	Screen::keyPressed(key);
}

void ChalkboardScreen::charTyped(unsigned int codepoint) {
	if (codepoint >= 32 && codepoint <= 126 && mText.size() < 256) {
		mText.push_back(static_cast<char>(codepoint));
	}
}

bool ChalkboardScreen::handleBackEvent(bool) {
	if (context && context->activeRegion) {
		if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(context->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
			cb->setText(mText);
			cb->setChanged();
			markBlockEntityChunkDirty(context->activeRegion, cb->getPosition());
		}
	}
	if (context) context->startGame();
	return true;
}
