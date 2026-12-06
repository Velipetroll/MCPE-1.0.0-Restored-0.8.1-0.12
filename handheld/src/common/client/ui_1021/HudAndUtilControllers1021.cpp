#include "client/ui_1021/HudAndUtilControllers1021.h"
#include "client/ui_1021/UIScene.h"
#include "client/ui_1021/BedrockScreenController.h"
#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/gui/Font.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Options.h"
#include "client/gui/ScreenFactory.h"
#include "locale/I18n.h"
#include "util/Random.h"
#include "world/attribute/AttributeInstance.h"
#include "world/attribute/SharedAttributes.h"
#include "world/crafting/CraftingRecipes.h"
#include "world/effect/MobEffect.h"
#include "world/effect/MobEffectInstance.h"
#include "world/entity/player/Player.h"
#include "world/food/FoodConstants.h"
#include "world/item/ItemInstance.h"
#include "world/level/BlockSource.h"
#include "world/level/block/entity/ChalkboardBlockEntity.h"
#include "world/level/chunk/LevelChunk.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace ui1021 {

namespace {

// ============================================================================
// 1. HudScreenController1021 -> hud.hud_screen (Dual Classic + Pocket HUD)
// ============================================================================
class HudScreenController1021 : public BedrockScreenController {
public:
	void addStaticScreenVars(Json::Value& vars) override {
		bool isPocket = mCtx && mCtx->options && mCtx->options->is1021PocketProfile();
		vars["$is_not_centered_gui"] = isPocket;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		auto isCreativeFn = [this]() {
			if (!mCtx) return false;
			return mCtx->localPlayer ? mCtx->localPlayer->isCreative() : mCtx->isCreative;
		};
		auto isClassicFn = [this]() {
			return mCtx && mCtx->options && mCtx->options->is1021ClassicProfile();
		};
		auto isPocketFn = [this]() {
			return !(mCtx && mCtx->options && mCtx->options->is1021ClassicProfile());
		};
		auto hudVisibleFn = [this]() {
			return !(mCtx && mCtx->options && mCtx->options->hideGUI);
		};

		bindBool("#hud_visible", hudVisibleFn);
		bindBool("#hud_visible_centered", [hudVisibleFn, isClassicFn]() { return hudVisibleFn() && isClassicFn(); });
		bindBool("#hud_visible_not_centered", [hudVisibleFn, isPocketFn]() { return hudVisibleFn() && isPocketFn(); });
		bindBool("#hud_visible_centered_ridingvr", []() { return false; });

		bindBool("#is_creative_mode", isCreativeFn);
		bindBool("#is_not_creative_mode", [isCreativeFn]() { return !isCreativeFn(); });
		bindBool("#is_riding", [this]() { return mCtx && mCtx->isRidingMount; });
		bindBool("#is_not_riding", [this]() { return !(mCtx && mCtx->isRidingMount); });

		// Verified polarity from libminecraftpe.so (0x00ef0a4e): #exp_progress = 1.0f - xpProgress
		bindFloat("#exp_progress", [this]() {
			if (!mCtx) return 1.0f;
			float p = mCtx->localPlayer ? mCtx->localPlayer->getLevelProgress() : mCtx->xpProgress;
			return 1.0f - std::max(0.0f, std::min(1.0f, p));
		});
		bindString("#level_number", [this]() {
			if (!mCtx) return std::string();
			int lv = mCtx->localPlayer ? mCtx->localPlayer->getPlayerLevel() : mCtx->xpLevel;
			return lv > 0 ? std::to_string(lv) : std::string();
		});
		bindBool("#level_number_visible", [this, isCreativeFn]() {
			if (!mCtx || isCreativeFn()) return false;
			int lv = mCtx->localPlayer ? mCtx->localPlayer->getPlayerLevel() : mCtx->xpLevel;
			return lv > 0;
		});

		bindJson("#hotbar_grid_dimensions", []() {
			Json::Value a(Json::arrayValue); a.append(9); a.append(1); return a;
		});
		bindBool("#hotbar_elipses_right_visible", [this, isPocketFn]() {
			return isPocketFn() && !(mCtx && mCtx->options && mCtx->options->leftHanded);
		});
		bindBool("#hotbar_elipses_left_visible", [this, isPocketFn]() {
			return isPocketFn() && (mCtx && mCtx->options && mCtx->options->leftHanded);
		});
		bindBool("#inventory_touch_button", isPocketFn);
		bindBool("#edu_hotbar_fixed_inventory_visible", []() { return false; });
		bindJson("#hotbar_grid_dimensions_fixed_inventory", []() {
			Json::Value a(Json::arrayValue); a.append(0); a.append(0); return a;
		});

		bindBool("#player_position_visible", []() { return false; });
		bindString("#player_position_text", [this]() {
			if (!mCtx) return std::string();
			return "Position: " + std::to_string(static_cast<int>(std::floor(mCtx->playerX))) + ", " +
			       std::to_string(static_cast<int>(std::floor(mCtx->playerY))) + ", " +
			       std::to_string(static_cast<int>(std::floor(mCtx->playerZ)));
		});

		bindJson("#boss_grid_dimension", [this]() {
			Json::Value a(Json::arrayValue);
			bool has = mCtx && mCtx->hasBossBar && !mCtx->bossName.empty();
			a.append(has ? 1 : 0);
			a.append(has ? 1 : 0);
			return a;
		});
		bindBool("#boss_hud_padding", []() { return false; });
		bindBool("#vr_riding", []() { return false; });
		bindBool("#vr_non_riding", []() { return false; });
		bindBool("#selected_item_durability_visible", []() { return false; });
		bindBool("#gamepad_helper_visible", []() { return false; });

		// Hotbar collection bindings
		bindBoolForCollection("hotbar_items", "#slot_selected", [this](int idx) {
			return mCtx && idx == mCtx->selectedHotbarSlot;
		});
		bindStringForCollection("hotbar_items", "#inventory_stack_count", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 9) return std::string();
			const ItemInstance& it = mCtx->inventorySlots[static_cast<size_t>(idx)];
			return (!it.isNull() && it.getStackSize() > 1) ? std::to_string(it.getStackSize()) : std::string();
		});
		bindBoolForCollection("hotbar_items", "#stack_count_visible", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 9) return false;
			const ItemInstance& it = mCtx->inventorySlots[static_cast<size_t>(idx)];
			return !it.isNull() && it.getStackSize() > 1;
		});
		bindBoolForCollection("hotbar_items", "#item_durability_visible", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 9) return false;
			const ItemInstance& it = mCtx->inventorySlots[static_cast<size_t>(idx)];
			return !it.isNull() && getItemMaxDurability(it) > 0 && it.getAuxValue() > 0;
		});
		bindFloatForCollection("hotbar_items", "#item_durability_total_amount", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 9) return 1.0f;
			return static_cast<float>(std::max(1, getItemMaxDurability(mCtx->inventorySlots[static_cast<size_t>(idx)])));
		});
		bindFloatForCollection("hotbar_items", "#item_durability_current_amount", [this](int idx) {
			if (!mCtx || idx < 0 || idx >= 9) return 0.0f;
			const ItemInstance& it = mCtx->inventorySlots[static_cast<size_t>(idx)];
			int maxD = getItemMaxDurability(it);
			return static_cast<float>(std::max(0, maxD - it.getAuxValue()));
		});

		// Boss bar collection bindings (polarity: 1.0f - bossHealthFrac)
		bindBoolForCollection("boss_bars", "#bar_visible", [this](int idx) {
			return idx == 0 && mCtx && mCtx->hasBossBar && !mCtx->bossName.empty();
		});
		bindStringForCollection("boss_bars", "#bossName", [this](int idx) {
			return (idx == 0 && mCtx) ? mCtx->bossName : std::string();
		});
		bindFloatForCollection("boss_bars", "#progress_percentage", [this](int idx) {
			if (idx != 0 || !mCtx) return 1.0f;
			return 1.0f - std::max(0.0f, std::min(1.0f, mCtx->bossHealthFrac));
		});

		// Hotbar interactive buttons
		registerButtonClickHandler("button.hotbar_inventory_button", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openInventory(ctx); });
		});
		auto selectSlotFn = [this](UIControl& ctrl, UIPropertyBag&) {
			if (mCtx && ctrl.inheritedCollectionIndex >= 0 && ctrl.inheritedCollectionIndex < 9) {
				mCtx->selectedHotbarSlot = ctrl.inheritedCollectionIndex;
			}
		};
		registerButtonClickHandler("button.hotbar_select", selectSlotFn);
		registerButtonClickHandler("button.slot_pressed", selectSlotFn);
		registerButtonClickHandler("button.hotbar_ok", selectSlotFn);
	}

	void onTreeBuilt(VisualTree& tree) override {
		// Hide cursor grabbed-item overlay inside HUD so it never blocks HUD clicks
		if (UIControl* selBtn = tree.findControl("inventory_selected_icon_button")) {
			selBtn->visible = false;
			selBtn->enabled = false;
		}
	}

	// Must run AFTER VisualTree::updateBindings() so newly revealed Survival/Creative
	// hotbar_grid children are aligned before layout & render. Returns true if any node changed.
	bool ensureHotbarAligned(VisualTree& tree) {
		if (!tree.root) return false;
		const bool isClassic = mCtx && mCtx->options && mCtx->options->is1021ClassicProfile();
		bool modified = false;

		auto setAnchorTopLeft = [&modified](UIControl* n) {
			if (n->anchorFrom != AnchorPoint::TopLeft) { n->anchorFrom = AnchorPoint::TopLeft; modified = true; }
			if (n->anchorTo != AnchorPoint::TopLeft) { n->anchorTo = AnchorPoint::TopLeft; modified = true; }
		};
		auto setAxisPx = [&modified](UISizeAxis& ax, float px) {
			if (ax.isDefault || ax.isFill || ax.parentPct != 0.0f || ax.childPct != 0.0f ||
			    ax.selfXPct != 0.0f || ax.selfYPct != 0.0f || std::fabs(ax.px - px) > 0.001f) {
				ax = UISizeAxis::parse(Json::Value(px), false);
				modified = true;
			}
		};
		auto setFloat = [&modified](float& dst, float val) {
			if (std::fabs(dst - val) > 0.001f) { dst = val; modified = true; }
		};

		std::vector<UIControl*> st = { tree.root.get() };
		while (!st.empty()) {
			UIControl* n = st.back(); st.pop_back();
			if (!n) continue;

			if (n->name == "hotbar" && n->parent && n->parent->name == "exp_rend") {
				// Match Survival's effective layer (empty_progress_bar(1) + full_progress_bar(2) + progress_bar_nub(3) = 6)
				// so Creative's hotbar renders above vignette_renderer (layer 4) identically to Survival.
				if (n->layer != 6) {
					n->layer = 6;
					modified = true;
				}
			} else if (n->name == "pocket_hotbar") {
				// exp_progress_bar_and_hotbar has odd height 31 (center .5). Shift from -2 -> -0.5 so
				// Pocket hotbar sits on exact integer GUI Y (guiH - 23), avoiding texel-edge jitter and
				// giving the 24x24 selector & hotbar a clean gap below the Pocket XP bar (guiH - 29..24).
				setAxisPx(n->offsetY, -0.5f);
			} else if (n->name == "desktop_hotbar") {
				// Shift from 0 -> +0.5 to cancel exp_progress_bar_and_hotbar's odd-height .5 fractional Y,
				// landing Classic hotbar on exact integer GUI Y (guiH - 24) with zero sub-pixel texel jitter.
				setAxisPx(n->offsetY, 0.5f);
			} else if (n->name == "start_cap_image") {
				setAnchorTopLeft(n);
				setAxisPx(n->offsetX, 1.0f);
				setAxisPx(n->offsetY, -1.0f);
			} else if (n->name == "end_cap_image") {
				setAnchorTopLeft(n);
				setAxisPx(n->offsetX, 1.0f);
				setAxisPx(n->offsetY, -1.0f);
			} else if (n->name == "hotbar_slot_image") {
				setAnchorTopLeft(n);
				setAxisPx(n->offsetX, 1.0f);
				setAxisPx(n->offsetY, -1.0f);
				// In Classic mode (no ellipsis), slot 8 uses the full 20px right-end slice [162..181]
				// which includes the 2px right end-cap [180..181] in one seamless quad (exact 182px bar).
				if (isClassic && n->inheritedCollectionIndex == 8) {
					setAxisPx(n->sizeX, 20.0f);
					setFloat(n->uv[0], 162.0f);
					setFloat(n->uvSize[0], 20.0f);
				}
			} else if (n->name == "hotbar_slot_selected_image") {
				// Use full 24x24 selection frame from gui.png (0,22 24x24) centered symmetrically on the slot
				setAxisPx(n->sizeX, 24.0f);
				setAxisPx(n->sizeY, 24.0f);
				setFloat(n->uv[0], 0.0f);
				setFloat(n->uv[1], 22.0f);
				setFloat(n->uvSize[0], 24.0f);
				setFloat(n->uvSize[1], 24.0f);
				setAxisPx(n->offsetX, 0.0f);
				setAxisPx(n->offsetY, -1.0f);
			} else if (n->name == "hotbar_parent") {
				// Align 18x18 item holder directly over the 16x16 slot interior
				setAxisPx(n->offsetX, 0.0f);
				setAxisPx(n->offsetY, -1.0f);
			} else if (n->name == "hotbar_elipses_panel_right_pocket" ||
			           n->name == "hotbar_elipses_panel_left_pocket") {
				if (UIControl* slotImg = n->findChildByName("slot", false)) {
					setAnchorTopLeft(slotImg);
					setAxisPx(slotImg->sizeX, 18.0f);
					setAxisPx(slotImg->sizeY, 22.0f);
					setAxisPx(slotImg->offsetX, 1.0f);
					setAxisPx(slotImg->offsetY, -1.0f);
					setFloat(slotImg->uv[0], (n->name == "hotbar_elipses_panel_right_pocket") ? 162.0f : 2.0f);
					setFloat(slotImg->uv[1], 0.0f);
					setFloat(slotImg->uvSize[0], 18.0f);
					setFloat(slotImg->uvSize[1], 22.0f);
				}
				if (UIControl* btn = n->findChildByName("button", false)) {
					setAxisPx(btn->offsetX, 1.0f);
					setAxisPx(btn->offsetY, -1.0f);
				}
			}

			for (auto& ch : n->children) {
				if (ch) st.push_back(ch.get());
			}
		}
		return modified;
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (!mCtx) return;
		mCtx->ensureInventoryInitialized();
		float dt = std::max(0.0f, std::min(0.1f, mCtx->deltaTime));

		// Track selected hotbar item name fade toast
		int slot = std::max(0, std::min(8, mCtx->selectedHotbarSlot));
		const ItemInstance& held = mCtx->inventorySlots[static_cast<size_t>(slot)];
		int curSig = held.isNull() ? 0 : ((held.getId() << 16) | (held.getAuxValue() & 0xFFFF));
		if (slot != mLastSlot || curSig != mLastItemSig) {
			mLastSlot = slot;
			mLastItemSig = curSig;
			if (!held.isNull() && held.getStackSize() > 0) {
				mItemToastText = getItemDisplayName(held);
				mItemToastTimer = 2.0f;
			} else {
				mItemToastText.clear();
				mItemToastTimer = 0.0f;
			}
		} else if (mItemToastTimer > 0.0f) {
			mItemToastTimer = std::max(0.0f, mItemToastTimer - dt);
		}
	}

	const ItemInstance* resolveItemForControl(const UIControl& ctrl) const override {
		if (!mCtx) return nullptr;
		if (ctrl.inheritedCollectionName == "hotbar_items" &&
		    ctrl.inheritedCollectionIndex >= 0 && ctrl.inheritedCollectionIndex < 9) {
			return &mCtx->inventorySlots[static_cast<size_t>(ctrl.inheritedCollectionIndex)];
		}
		return nullptr;
	}

	bool renderCustomControl(UIControl& ctrl, MinecraftUIRenderContext& rctx, int /*mouseX*/, int /*mouseY*/) override {
		if (!mCtx) return false;
		const bool isCreative = mCtx->localPlayer ? mCtx->localPlayer->isCreative() : mCtx->isCreative;
		const bool isClassic = mCtx->options && mCtx->options->is1021ClassicProfile();

		if (ctrl.rendererName == "hotbar_renderer") {
			// Classic slot 8's hotbar_slot_image directly samples gui.png [162..181] (20x22)
			// including the 2px right end-cap, so no extra custom quad is needed here.
			return true;
		}
		if (ctrl.rendererName == "hotbar_cooldown_renderer" ||
		    ctrl.rendererName == "debug_overlay_renderer" ||
		    ctrl.rendererName == "progress_indicator_renderer") {
			return true;
		}

		if (ctrl.rendererName == "cursor_renderer") {
			// Crosshair in center (only when no modal screen is open)
			if (!mCtx->currentScreen) {
				GuiTextureInfo icons = MinecraftUIRenderContext::load1021Texture("textures/gui/icons.png");
				if (icons.id != 0) {
					float cx = rctx.getGuiWidth() * 0.5f - 8.0f;
					float cy = rctx.getGuiHeight() * 0.5f - 8.0f;
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, icons.id);
					glEnable(GL_BLEND);
					glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
					glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
					float u0 = 0.0f, v0 = 0.0f, u1 = 16.0f / 256.0f, v1 = 16.0f / 256.0f;
					glBegin(GL_QUADS);
					glTexCoord2f(u0, v1); glVertex2f(cx, cy + 16.0f);
					glTexCoord2f(u1, v1); glVertex2f(cx + 16.0f, cy + 16.0f);
					glTexCoord2f(u1, v0); glVertex2f(cx + 16.0f, cy);
					glTexCoord2f(u0, v0); glVertex2f(cx, cy);
					glEnd();
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				}
			}
			return true;
		}

		if (ctrl.rendererName == "heart_renderer") {
			if (isCreative) return true;
			int hp = mCtx->localPlayer ? mCtx->localPlayer->getHealth() : mCtx->health;
			int maxHp = mCtx->localPlayer ? mCtx->localPlayer->getMaxHealth() : 20;
			int maxHearts = std::max(1, (maxHp + 1) / 2);
			bool flash = mCtx->hurtFlashTimer > 0.0f && ((static_cast<int>(mCtx->hurtFlashTimer * 20.0f) / 3) % 2 == 1);
			int bgU = flash ? 25 : 16;
			int fullU = mCtx->playerHasWither ? 124 : (mCtx->playerHasPoison ? 88 : 52);
			int halfU = mCtx->playerHasWither ? 133 : (mCtx->playerHasPoison ? 97 : 61);

			Random rng(mCtx->hudTickCount * 312871);
			for (int i = 0; i < maxHearts; ++i) {
				int row = i / 10;
				int col = i % 10;
				float hx = ctrl.rect.x + static_cast<float>(col * 8);
				float hy = isClassic ? (ctrl.rect.y - static_cast<float>(row * 10))
				                     : (ctrl.rect.y + static_cast<float>(row * 10));
				if (hp <= 4) hy += static_cast<float>(rng.nextInt(2));
				rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, static_cast<float>(bgU), 0.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				int val = i * 2 + 1;
				if (val < hp) {
					rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, static_cast<float>(fullU), 0.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				} else if (val == hp) {
					rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, static_cast<float>(halfU), 0.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				}
			}
			return true;
		}

		if (ctrl.rendererName == "armor_renderer") {
			if (isCreative) return true;
			int armor = getTotalArmorDefense(mCtx->armorSlots);
			if (armor <= 0) return true;
			int maxHp = mCtx->localPlayer ? mCtx->localPlayer->getMaxHealth() : 20;
			int heartRows = std::max(1, ((maxHp + 1) / 2 + 9) / 10);
			float ay = isClassic ? (ctrl.rect.y - static_cast<float>(heartRows * 10))
			                     : (ctrl.rect.y + static_cast<float>((heartRows - 1) * 10));
			for (int i = 0; i < 10; ++i) {
				float ax = ctrl.rect.x + static_cast<float>(i * 8);
				int val = i * 2 + 1;
				int u = (val < armor) ? 34 : (val == armor ? 25 : 16);
				rctx.drawTexturedQuad("textures/gui/icons.png", ax, ay, 9.0f, 9.0f, static_cast<float>(u), 9.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
			}
			return true;
		}

		if (ctrl.rendererName == "hunger_renderer") {
			if (isCreative) return true;
			int hungerVal = FoodConstants::MAX_FOOD;
			float satVal = 5.0f;
			bool hasHungerFx = false;
			if (mCtx->localPlayer) {
				hungerVal = static_cast<int>(mCtx->localPlayer->getAttribute(Player::HUNGER).getCurrentValue());
				satVal = mCtx->localPlayer->getAttribute(Player::SATURATION).getCurrentValue();
				if (MobEffect::HUNGER) hasHungerFx = mCtx->localPlayer->hasEffect(*MobEffect::HUNGER);
			}
			int bgU = hasHungerFx ? 133 : 16;
			int fullU = hasHungerFx ? 88 : 52;
			int halfU = hasHungerFx ? 97 : 61;
			Random rng(mCtx->hudTickCount * 312871 + 7);
			for (int i = 0; i < 10; ++i) {
				float fx = ctrl.rect.x - static_cast<float>(i * 8) - 9.0f;
				float fy = ctrl.rect.y;
				if (satVal <= 0.0f && (mCtx->hudTickCount % (std::max(0, hungerVal) * 3 + 1) == 0)) {
					fy += static_cast<float>(rng.nextInt(3) - 1);
				}
				rctx.drawTexturedQuad("textures/gui/icons.png", fx, fy, 9.0f, 9.0f, static_cast<float>(bgU), 27.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				int val = i * 2 + 1;
				if (val < hungerVal) {
					rctx.drawTexturedQuad("textures/gui/icons.png", fx, fy, 9.0f, 9.0f, static_cast<float>(fullU), 27.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				} else if (val == hungerVal) {
					rctx.drawTexturedQuad("textures/gui/icons.png", fx, fy, 9.0f, 9.0f, static_cast<float>(halfU), 27.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				}
			}
			return true;
		}

		if (ctrl.rendererName == "horse_heart_renderer") {
			if (!mCtx->isRidingMount || mCtx->riddenMobMaxHealth <= 0) return true;
			int maxH = std::max(1, (mCtx->riddenMobMaxHealth + 1) / 2);
			int hp = mCtx->riddenMobHealth;
			for (int i = 0; i < maxH; ++i) {
				int row = i / 10;
				int col = i % 10;
				float hx = ctrl.rect.x - static_cast<float>(col * 8) - 9.0f;
				float hy = isClassic ? (ctrl.rect.y - static_cast<float>(row * 10))
				                     : (ctrl.rect.y + static_cast<float>(row * 10));
				rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, 52.0f, 9.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				int val = i * 2 + 1;
				if (val < hp) {
					rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, 88.0f, 9.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				} else if (val == hp) {
					rctx.drawTexturedQuad("textures/gui/icons.png", hx, hy, 9.0f, 9.0f, 97.0f, 9.0f, 9.0f, 9.0f, 1.f, 1.f, 1.f, 1.f);
				}
			}
			return true;
		}

		if (ctrl.rendererName == "horse_jump_renderer") {
			if (!mCtx->isRidingJumpableMount) return true;
			float bx = rctx.getGuiWidth() * 0.5f - 91.0f;
			float by = ctrl.rect.y;
			rctx.drawTexturedQuad("textures/gui/icons.png", bx, by, 182.0f, 5.0f, 0.0f, 84.0f, 182.0f, 5.0f, 1.f, 1.f, 1.f, 1.f);
			float fillW = std::max(0.0f, std::min(182.0f, mCtx->horseJumpCharge * 182.0f));
			if (fillW > 0.5f) {
				rctx.drawTexturedQuad("textures/gui/icons.png", bx, by, fillW, 5.0f, 0.0f, 89.0f, fillW, 5.0f, 1.f, 1.f, 1.f, 1.f);
			}
			return true;
		}

		if (ctrl.rendererName == "bubbles_renderer") {
			return true; // Air supply bubbles rendered once Entity::mAirSupply is re-enabled
		}

		if (ctrl.rendererName == "mob_effects_renderer") {
			if (!mCtx->localPlayer) return true;
			const auto& effects = mCtx->localPlayer->getAllEffects();
			if (effects.empty()) return true;
			// Exact MCPE 1.0.2.1 HudMobEffectsRenderer::render (0x00e2959c) + MobEffectsOverlay::render (0x00e82d64):
			// Atlas = textures/gui/gui.png (GuiData::getGuiTex), 22x22 slot frame at (144, 184) with alpha=1.0,
			// 18x18 effect icon at ((icon % 8) * 18, 184 + (icon / 8) * 18) with blinking alpha when duration <= 200.
			int row = 0;
			int col = 0;
			const float startY = isClassic ? 4.0f : 26.0f;
			const float maxY = static_cast<float>(rctx.getGuiHeight() - 30);
			for (const auto& inst : effects) {
				if (inst.getDuration() <= 0) continue;
				const MobEffect* eff = MobEffect::getById(inst.getId());
				if (!eff || !eff->hasIcon()) continue;
				float ey = startY + static_cast<float>(row * 24);
				if (ey + 22.0f > maxY && row > 0) {
					row = 0;
					++col;
					ey = startY;
				}
				float ex = static_cast<float>(rctx.getGuiWidth() - 24 - col * 24);
				float iconAlpha = 1.0f;
				if (inst.getDuration() <= 200) {
					iconAlpha = 0.5f + 0.5f * std::sin(static_cast<float>(inst.getDuration()) * 0.5f);
				}
				rctx.drawTexturedQuad("textures/gui/gui.png", ex, ey, 22.0f, 22.0f, 144.0f, 184.0f, 22.0f, 22.0f, 1.f, 1.f, 1.f, 1.0f);
				int icon = eff->getIcon();
				float iu = static_cast<float>((icon % 8) * 18);
				float iv = static_cast<float>(184 + (icon / 8) * 18);
				rctx.drawTexturedQuad("textures/gui/gui.png", ex + 2.0f, ey + 2.0f, 18.0f, 18.0f, iu, iv, 18.0f, 18.0f, 1.f, 1.f, 1.f, iconAlpha);
				++row;
			}
			return true;
		}

		return false;
	}

	void renderOverlay(MinecraftUIRenderContext& rctx, int /*mouseX*/, int /*mouseY*/) override {
		if (!mCtx || (mCtx->options && mCtx->options->hideGUI)) return;
		Font* font = rctx.getFont();
		const int guiW = rctx.getGuiWidth();
		const int guiH = rctx.getGuiHeight();
		const bool isPocket = mCtx->options && mCtx->options->is1021PocketProfile();
		const bool isCreative = mCtx->localPlayer ? mCtx->localPlayer->isCreative() : mCtx->isCreative;

		// Top Pause & Chat buttons in 1.0.2.1 Pocket profile (always shown in Pocket; D-pad only if useTouchJoypad)
		if (isPocket && !mCtx->currentScreen) {
			float chatX = static_cast<float>(guiW / 2 - 20);
			float pauseX = static_cast<float>(guiW / 2 + 2);
			rctx.drawTexturedQuad("textures/gui/gui.png", chatX, 4.0f, 18.0f, 18.0f, 200.0f, 82.0f, 18.0f, 18.0f, 1.f, 1.f, 1.f, 0.85f);
			rctx.drawTexturedQuad("textures/gui/gui.png", pauseX, 4.0f, 18.0f, 18.0f, 200.0f, 64.0f, 18.0f, 18.0f, 1.f, 1.f, 1.f, 0.85f);

			// Optional D-Pad / Jump touch movement controls ONLY when useTouchJoypad is enabled
			if (mCtx->options && mCtx->options->useTouchJoypad) {
				float sz = 18.0f + mCtx->options->dpadSize * 12.0f;
				float bx = 8.0f;
				float by = static_cast<float>(guiH) - sz * 3.0f - 10.0f;
				rctx.drawRectFilled(bx + sz, by, sz, sz, 0.85f, 0.85f, 0.85f, 0.30f);          // Up
				rctx.drawRectFilled(bx, by + sz, sz, sz, 0.85f, 0.85f, 0.85f, 0.30f);          // Left
				rctx.drawRectFilled(bx + sz * 2.0f, by + sz, sz, sz, 0.85f, 0.85f, 0.85f, 0.30f); // Right
				rctx.drawRectFilled(bx + sz, by + sz * 2.0f, sz, sz, 0.85f, 0.85f, 0.85f, 0.30f); // Down
				rctx.drawRectFilled(static_cast<float>(guiW) - sz - 12.0f, by + sz, sz, sz, 0.85f, 0.85f, 0.85f, 0.30f); // Jump
			}
		}

		// Selected item name toast above hotbar
		if (font && mItemToastTimer > 0.0f && !mItemToastText.empty()) {
			float fade = std::min(1.0f, mItemToastTimer * 2.0f);
			if (fade > 0.04f) {
				uint32_t alpha = static_cast<uint32_t>(fade * 255.0f);
				std::string cp = I18n::utf8ToCp437(mItemToastText);
				int tw = font->width(cp);
				int y = isPocket ? (guiH - 42) : (isCreative ? (guiH - 44) : (guiH - 58));
				font->drawShadow(cp, static_cast<float>(guiW / 2 - tw / 2), static_cast<float>(y), (alpha << 24) | 0x00FFFFFF);
			}
		}

		// Action-bar / status banner toast
		if (font && mCtx->statusBannerTimer > 0.0f && !mCtx->statusBannerText.empty()) {
			float fade = std::min(1.0f, mCtx->statusBannerTimer * 2.0f);
			if (fade > 0.04f) {
				uint32_t alpha = static_cast<uint32_t>(fade * 255.0f);
				std::string cp = I18n::utf8ToCp437(mCtx->statusBannerText);
				int tw = font->width(cp);
				int y = isPocket ? (guiH - 54) : (guiH - 70);
				font->drawShadow(cp, static_cast<float>(guiW / 2 - tw / 2), static_cast<float>(y), (alpha << 24) | 0x00FFFFFF);
			}
		}

		// Recent HUD chat messages (hidden while Chat screen is open)
		if (font && !mCtx->chatMessages.empty() && ScreenFactory::getLastOpenedTag() != ScreenFactory::ActiveScreenTag::Chat) {
			float topY = isPocket ? 32.0f : 6.0f;
			int shown = 0;
			for (size_t i = 0; i < mCtx->chatMessages.size() && shown < 6; ++i) {
				const auto& msg = mCtx->chatMessages[i];
				if (msg.age >= msg.maxAge) continue;
				float fade = 1.0f;
				if (msg.age > msg.maxAge - 20) {
					fade = static_cast<float>(msg.maxAge - msg.age) / 20.0f;
				}
				if (fade <= 0.04f) continue;
				std::string cp = I18n::utf8ToCp437(msg.formattedText);
				float tw = static_cast<float>(font->width(cp));
				float y = topY + static_cast<float>(shown * 11);
				rctx.drawRectFilled(4.0f, y - 1.0f, tw + 6.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.45f * fade);
				uint32_t alpha = static_cast<uint32_t>(fade * 255.0f);
				font->drawShadow(cp, 7.0f, y, (alpha << 24) | 0x00FFFFFF);
				++shown;
			}
		}
	}

private:
	int mLastSlot = -1;
	int mLastItemSig = -1;
	std::string mItemToastText;
	float mItemToastTimer = 0.0f;
};

// ============================================================================
// 2. DeathScreenController1021 -> death.death_screen
// ============================================================================
class DeathScreenController1021 : public BedrockScreenController {
public:
	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return false; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		mElapsed = 0.0f;

		bindBool("#gamepad_helper_visible", []() { return false; });

		registerButtonClickHandler("button.respawn_button", [this](UIControl&, UIPropertyBag&) {
			if (mElapsed < 1.5f || !mCtx) return;
			scheduleDeferredAction([ctx = mCtx]() {
				ctx->resetSurvivalStats();
				ctx->invulnerableTime = 60;
				ctx->resetXp();
				if (ctx->localPlayer) ctx->localPlayer->mHasDroppedExperience = false;
				ctx->respawnRequested = true;
				ctx->startGame();
			});
		});

		registerButtonClickHandler("button.main_menu_button", [this](UIControl&, UIPropertyBag&) {
			if (mElapsed < 1.5f || !mCtx) return;
			scheduleDeferredAction([ctx = mCtx]() {
				ctx->resetSurvivalStats();
				ctx->resetXp();
				if (ctx->localPlayer) ctx->localPlayer->mHasDroppedExperience = false;
				ctx->respawnRequested = true;
				ctx->quitToTitle();
			});
		});
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (mCtx) {
			mElapsed += std::max(0.0f, std::min(0.1f, mCtx->deltaTime));
		}
	}

	bool handleBackPressed() override {
		return true; // Do not allow ESC to dismiss Death screen
	}

private:
	float mElapsed = 0.0f;
};

// ============================================================================
// 3. ChatScreenController1021 -> chat.chat_screen
// ============================================================================
class ChatScreenController1021 : public BedrockScreenController {
public:
	explicit ChatScreenController1021(const std::string& initialText)
		: mInputText(initialText) {}

	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return false; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		mHistoryIdx = static_cast<int>(sSentHistory.size());

		bindString("#text_box_text", [this]() { return mInputText; });
		bindBool("#text_box_enabled", []() { return true; });
		bindBool("#send_button_visible", []() { return true; });
		bindBool("#buttons_visible", []() { return true; });
		bindBool("#chat_visible", [this]() { return !mChatHidden; });
		bindBool("#keyboard_being_used", []() { return false; });
		bindBool("#keyboard_not_being_used", []() { return true; });
		bindBool("#gamepad_helper_visible", []() { return false; });

		auto onText = [this](UIControl& ctrl, const std::string& text, bool finished) {
			mInputText = text;
			if (finished) {
				sendCurrentMessage(&ctrl);
			}
		};
		registerTextEditHandler("#message_text_box", onText);
		registerTextEditHandler("#text_box_text", onText);
		registerTextEditHandler("text_box", onText);

		registerButtonClickHandler("button.send_message", [this](UIControl&, UIPropertyBag&) {
			sendCurrentMessage(mEditBox);
		});
		registerButtonClickHandler("button.hide_chat", [this](UIControl&, UIPropertyBag&) {
			mChatHidden = !mChatHidden;
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		});
		registerButtonClickHandler("button.menu_cancel", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		});
		registerButtonClickHandler("button.menu_autocomplete", [this](UIControl&, UIPropertyBag&) {
			autocompleteCommand();
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		mMessagesPanel = tree.findControl("messages_scrolling_panel");
		mEditBox = tree.findControl("text_box");
		if (mEditBox) {
			mEditBox->editText = mInputText;
			mEditBox->autoFocus = true;
			mEditBox->canBeDeselected = false;
		}
	}

	bool handleKeyPressed(int key) override {
		if (key == GLFW_KEY_UP) {
			if (!sSentHistory.empty()) {
				mHistoryIdx = std::max(0, mHistoryIdx - 1);
				mInputText = sSentHistory[static_cast<size_t>(mHistoryIdx)];
				if (mEditBox) mEditBox->editText = mInputText;
			}
			return true;
		}
		if (key == GLFW_KEY_DOWN) {
			if (!sSentHistory.empty()) {
				mHistoryIdx = std::min(static_cast<int>(sSentHistory.size()), mHistoryIdx + 1);
				mInputText = (mHistoryIdx < static_cast<int>(sSentHistory.size()))
					? sSentHistory[static_cast<size_t>(mHistoryIdx)]
					: std::string();
				if (mEditBox) mEditBox->editText = mInputText;
			}
			return true;
		}
		if (key == GLFW_KEY_TAB) {
			autocompleteCommand();
			return true;
		}
		return false;
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		return true;
	}

	void renderOverlay(MinecraftUIRenderContext& rctx, int /*mouseX*/, int /*mouseY*/) override {
		if (mChatHidden || !mCtx || mCtx->chatMessages.empty()) return;
		Font* font = rctx.getFont();
		if (!font) return;

		UIRect area{ 6.0f, 28.0f, static_cast<float>(rctx.getGuiWidth() - 12), static_cast<float>(rctx.getGuiHeight() - 62) };
		if (mMessagesPanel && mMessagesPanel->rect.w > 20.0f && mMessagesPanel->rect.h > 20.0f) {
			area = mMessagesPanel->rect;
		}

		rctx.pushScissor(area.x, area.y, area.w, area.h);
		float y = area.y + area.h - 12.0f;
		for (size_t i = 0; i < mCtx->chatMessages.size() && y >= area.y - 10.0f; ++i) {
			std::string cp = I18n::utf8ToCp437(mCtx->chatMessages[i].formattedText);
			rctx.drawRectFilled(area.x + 2.0f, y - 1.0f, std::min(area.w - 4.0f, static_cast<float>(font->width(cp)) + 8.0f), 11.0f, 0.0f, 0.0f, 0.0f, 0.55f);
			font->drawShadow(cp, area.x + 5.0f, y, 0xFFFFFFFF);
			y -= 12.0f;
		}
		rctx.popScissor();
	}

private:
	void sendCurrentMessage(UIControl* box) {
		if (!mCtx) return;
		if (!mInputText.empty()) {
			if (mInputText[0] == '/') {
				mCtx->executeCommand(mInputText);
			} else {
				std::string name = mCtx->options ? mCtx->options->username : "Player";
				mCtx->addChatMessage("<" + name + "> " + mInputText);
			}
			sSentHistory.push_back(mInputText);
			if (sSentHistory.size() > 50) sSentHistory.erase(sSentHistory.begin());
			mHistoryIdx = static_cast<int>(sSentHistory.size());
			mInputText.clear();
			if (box) box->editText.clear();
		}
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
	}

	void autocompleteCommand() {
		static const char* kCommands[] = {
			"/help", "/gamemode", "/time", "/give", "/clear", "/tp", "/spawnpoint",
			"/kill", "/heal", "/summon", "/setblock", "/difficulty", "/say", "/me", "/seed"
		};
		if (mInputText.empty() || mInputText[0] != '/') return;
		for (const char* cmd : kCommands) {
			std::string c(cmd);
			if (c.size() > mInputText.size() && c.compare(0, mInputText.size(), mInputText) == 0) {
				mInputText = c + " ";
				if (mEditBox) mEditBox->editText = mInputText;
				return;
			}
		}
	}

	static std::vector<std::string> sSentHistory;
	std::string mInputText;
	int mHistoryIdx = 0;
	bool mChatHidden = false;
	UIControl* mMessagesPanel = nullptr;
	UIControl* mEditBox = nullptr;
};

std::vector<std::string> ChatScreenController1021::sSentHistory;

// ============================================================================
// 4. InBedScreenController1021 -> bed.in_bed_screen
// ============================================================================
class InBedScreenController1021 : public BedrockScreenController {
public:
	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return false; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		mSleepTimer = 0.0f;
		bindBool("#gamepad_helper_visible", []() { return false; });
		registerButtonClickHandler("button.wake_up_button", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		});
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (!mCtx) return;
		mSleepTimer += std::max(0.001f, std::min(0.05f, mCtx->deltaTime));
		if (mSleepTimer >= 5.0f) {
			mCtx->sleepCompleteRequested = true;
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		}
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		return true;
	}

private:
	float mSleepTimer = 0.0f;
};

// ============================================================================
// 5. ProgressScreenController1021 -> progress.world_loading_progress_screen
// ============================================================================
class ProgressScreenController1021 : public BedrockScreenController {
public:
	explicit ProgressScreenController1021(const std::string& title)
		: mTitle(title) {}

	bool renderGameBehind() const override { return false; }
	bool isPauseScreen() const override { return false; }

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$force_render_below"] = false;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		if (mCtx) {
			mCtx->loadingChunks = true;
			mCtx->loadingProgress = 0.0f;
		}

		bindString("#title_text", [this]() { return mTitle; });
		bindString("#progress_text", [this]() {
			float p = mCtx ? mCtx->loadingProgress : 0.0f;
			if (p < 0.3f) return I18n::get("progressScreen.generating");
			if (p < 0.99f) return I18n::get("progressScreen.message.building");
			return I18n::get("progressScreen.message.done");
		});
		bindBool("#loading_bar_visible", []() { return true; });
		bindFloat("#loading_bar_total_amount", []() { return 1.0f; });
		bindFloat("#loading_bar_current_amount", [this]() {
			return mCtx ? std::max(0.0f, std::min(1.0f, mCtx->loadingProgress)) : 0.0f;
		});
		bindBool("#bar_animation_visible", []() { return true; });
		bindBool("#cancel_visible", []() { return false; });
		bindBool("#cancel_not_visible", []() { return true; });
		bindBool("#gamepad_helper_visible", []() { return false; });

		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			if (mCtx) mCtx->loadingChunks = false;
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->quitToTitle(); });
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		mAnimBar = tree.findControl("progress_loading_bars");
		if (mAnimBar) {
			mAnimBar->hasUv = true;
			mAnimBar->hasUvSize = true;
			mAnimBar->uv[0] = 0.0f;
			mAnimBar->uv[1] = 0.0f;
			mAnimBar->uvSize[0] = 64.0f;
			mAnimBar->uvSize[1] = 8.0f;
		}
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (!mCtx) return;
		mAnimSec += std::max(0.0f, std::min(0.1f, mCtx->deltaTime));
		if (mAnimBar) {
			int frame = static_cast<int>(mAnimSec * 10.0f) % 18;
			if (frame >= 10) frame = 18 - frame;
			mAnimBar->uv[0] = static_cast<float>(frame * 64);
		}
		if (mCtx->loadingProgress >= 1.0f) {
			mCtx->loadingChunks = false;
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->startGame(); });
		}
	}

	void onLeave() override {
		if (mCtx) mCtx->loadingChunks = false;
	}

private:
	std::string mTitle;
	float mAnimSec = 0.0f;
	UIControl* mAnimBar = nullptr;
};

// ============================================================================
// 6. DisconnectScreenController1021 -> disconnect.disconnect_screen
// ============================================================================
class DisconnectScreenController1021 : public BedrockScreenController {
public:
	explicit DisconnectScreenController1021(const std::string& reason)
		: mReason(reason) {}

	bool renderGameBehind() const override { return false; }
	bool isPauseScreen() const override { return true; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		bindString("#title_text", []() { return I18n::get("disconnectionScreen.disconnected"); });
		bindString("#disconnect_text", [this]() { return mReason; });
		bindBool("#gamepad_helper_visible", []() { return false; });

		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->quitToTitle(); });
		});
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->quitToTitle(); });
		return true;
	}

private:
	std::string mReason;
};

// ============================================================================
// 7. ChalkboardScreenController1021 -> chalkboard.screen
// ============================================================================
class ChalkboardScreenController1021 : public BedrockScreenController {
public:
	explicit ChalkboardScreenController1021(const BlockCoordKey& pos)
		: mPos(pos) {}

	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return false; }

	void addStaticScreenVars(Json::Value& vars) override {
		ChalkboardSize sz = ChalkboardSize::OnebyOne;
		if (mCtx && mCtx->activeRegion) {
			if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
				sz = cb->getChalkboardSize();
			}
		}
		Json::Value tbSize(Json::arrayValue), tpSize(Json::arrayValue), btnSize(Json::arrayValue);
		if (sz == ChalkboardSize::ThreebyTwo) {
			vars["$chalkboard_name"] = "tile.chalkboard.threeByTwo.name";
			tbSize.append("275px"); tbSize.append("154px");
			tpSize.append("301px"); tpSize.append("218px");
			btnSize.append("120px"); btnSize.append("20px");
			vars["$text_max_length"] = 360;
		} else if (sz == ChalkboardSize::TwobyOne) {
			vars["$chalkboard_name"] = "tile.chalkboard.twoByOne.name";
			tbSize.append("180px"); tbSize.append("64px");
			tpSize.append("206px"); tpSize.append("128px");
			btnSize.append("120px"); btnSize.append("20px");
			vars["$text_max_length"] = 180;
		} else {
			vars["$chalkboard_name"] = "tile.chalkboard.oneByOne.name";
			tbSize.append("85px"); tbSize.append("64px");
			tpSize.append("111px"); tpSize.append("128px");
			btnSize.append("85px"); btnSize.append("20px");
			vars["$text_max_length"] = 90;
		}
		vars["$text_box_size"] = tbSize;
		vars["$text_panel_size"] = tpSize;
		vars["$set_button_size"] = btnSize;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		if (mCtx && mCtx->activeRegion) {
			if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
				mText = cb->getText();
			}
		}

		bindString("#text_box_item_name", [this]() { return mText; });
		bindBool("#text_box_enabled", []() { return true; });
		bindBool("#gamepad_helper_visible", []() { return false; });

		auto onText = [this](UIControl&, const std::string& t, bool) { mText = t; };
		registerTextEditHandler("#text_box_name", onText);
		registerTextEditHandler("#text_box_item_name", onText);
		registerTextEditHandler("edit_box", onText);

		auto saveAndExit = [this](UIControl&, UIPropertyBag&) { commitAndClose(); };
		registerButtonClickHandler("button.set_text", saveAndExit);
		registerButtonClickHandler("button.menu_exit", saveAndExit);
	}

	void onTreeBuilt(VisualTree& tree) override {
		if (UIControl* box = tree.findControl("edit_box")) {
			box->editText = mText;
			box->autoFocus = true;
			box->multiline = true;
			box->canBeDeselected = false;
		}
	}

	bool handleBackPressed() override {
		commitAndClose();
		return true;
	}

private:
	void commitAndClose() {
		if (mCtx && mCtx->activeRegion) {
			if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(mCtx->activeRegion->getBlockEntity(BlockPos(mPos.x, mPos.y, mPos.z)))) {
				cb->setText(mText);
				cb->setChanged();
				if (LevelChunk* lc = mCtx->activeRegion->getChunkAt(cb->getPosition())) {
					lc->setUnsaved();
				}
			}
		}
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->startGame(); });
	}

	BlockCoordKey mPos;
	std::string mText;
};

} // namespace

// ============================================================================
// HudOverlay1021 Singleton Implementation
// ============================================================================
HudOverlay1021& HudOverlay1021::instance() {
	static HudOverlay1021 inst;
	return inst;
}

void HudOverlay1021::invalidate() {
	mScene.reset();
	mLastProfile = -1;
}

void HudOverlay1021::ensureBuilt(int guiW, int guiH, Options* options, Font* font, GuiContext* ctx) {
	int prof = options ? options->getUIProfile() : 1;
	if (!mScene || prof != mLastProfile) {
		mLastProfile = prof;
		mLastGuiW = guiW;
		mLastGuiH = guiH;
		mScene = std::make_unique<UIScene>("hud.hud_screen", std::make_shared<HudScreenController1021>(), false);
		mScene->font = font;
		mScene->init(ctx, guiW, guiH);
	} else if (guiW != mLastGuiW || guiH != mLastGuiH) {
		mLastGuiW = guiW;
		mLastGuiH = guiH;
		mScene->width = guiW;
		mScene->height = guiH;
		mScene->font = font;
		mScene->setupPositions();
	}
}

void HudOverlay1021::render(float partialTicks, int guiW, int guiH, Options* options, Font* font, GuiContext* ctx) {
	if (options && options->hideGUI) return;
	ensureBuilt(guiW, guiH, options, font, ctx);
	if (!mScene) return;
	mScene->tick();
	// Re-align newly expanded Survival/Creative hotbar grid children AFTER updateBindings() runs inside tick(),
	// then re-run layout immediately so even the very first Creative/Survival frame is 100% pixel-flush!
	if (auto* ctrl = dynamic_cast<HudScreenController1021*>(mScene->getController().get())) {
		if (ctrl->ensureHotbarAligned(mScene->getVisualTree())) {
			mScene->setupPositions();
		}
	}
	mScene->render(-1000, -1000, partialTicks);
}

bool HudOverlay1021::handleClick(int guiX, int guiY, int guiW, int guiH, GuiContext* ctx) {
	if (!ctx || !ctx->options) return false;
	const bool isPocket = ctx->options->is1021PocketProfile();
	if (isPocket) {
		// Top-center Chat & Pause icons drawn in Pocket HUD overlay
		int chatX = guiW / 2 - 20;
		int pauseX = guiW / 2 + 2;
		if (guiX >= chatX && guiX < chatX + 18 && guiY >= 4 && guiY < 22) {
			ScreenFactory::openChat(ctx);
			return true;
		}
		if (guiX >= pauseX && guiX < pauseX + 18 && guiY >= 4 && guiY < 22) {
			ctx->pauseGame();
			return true;
		}
	}
	if (!mScene) return false;
	mScene->mouseClicked(guiX, guiY, 0);
	mScene->mouseReleased(guiX, guiY, 0);
	return ctx->currentScreen != nullptr;
}

// ============================================================================
// Phase 4 Scene Factories
// ============================================================================
Screen* createDeathScene1021() {
	return new UIScene("death.death_screen", std::make_shared<DeathScreenController1021>(), false);
}

Screen* createChatScene1021(const std::string& initialText) {
	return new UIScene("chat.chat_screen", std::make_shared<ChatScreenController1021>(initialText), false);
}

Screen* createInBedScene1021() {
	return new UIScene("bed.in_bed_screen", std::make_shared<InBedScreenController1021>(), false);
}

Screen* createProgressScene1021(const std::string& title) {
	return new UIScene("progress.world_loading_progress_screen", std::make_shared<ProgressScreenController1021>(title), true);
}

Screen* createDisconnectScene1021(const std::string& reason) {
	return new UIScene("disconnect.disconnect_screen", std::make_shared<DisconnectScreenController1021>(reason), true);
}

Screen* createChalkboardScene1021(const BlockCoordKey& pos) {
	return new UIScene("chalkboard.screen", std::make_shared<ChalkboardScreenController1021>(pos), false);
}

} // namespace ui1021
