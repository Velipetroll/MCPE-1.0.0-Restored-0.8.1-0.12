#include "Gui.h"
#include "GuiContext.h"
#include "ChatScreen.h"
#include "ScreenFactory.h"
#include "client/ui_1021/HudAndUtilControllers1021.h"
#include "Options.h"
#include "Font.h"
#include "util/Random.h"
#include "world/attribute/AttributeInstance.h"
#include "world/crafting/CraftingRecipes.h"
#include "world/effect/MobEffect.h"
#include "world/effect/MobEffectInstance.h"
#include "world/entity/player/Player.h"
#include "world/food/FoodConstants.h"
#include <glad/glad.h>
#include <cmath>

static bool s_useTouchUI = true;

void Gui::render(float partialTicks, int guiW, int guiH, Options* options, Font* font, GuiContext* ctx) {
	if (options && options->hideGUI) return;
	if (options && options->isBedrock1021UI()) {
		ui1021::HudOverlay1021::instance().render(partialTicks, guiW, guiH, options, font, ctx);
		return;
	}
	s_useTouchUI = (!options || options->useTouchUI);
	bool showSurvivalHud = true;
	if (ctx) {
		ctx->ensureInventoryInitialized();
		selectedSlot = ctx->selectedHotbarSlot;
		if (ctx->localPlayer) {
			health = ctx->localPlayer->getHealth();
			maxHealth = ctx->localPlayer->getMaxHealth();
			hunger = (int)ctx->localPlayer->getAttribute(Player::HUNGER).getCurrentValue();
			showSurvivalHud = !ctx->localPlayer->isCreative();
		} else {
			health = ctx->health;
			maxHealth = 20;
			hunger = FoodConstants::MAX_FOOD;
			showSurvivalHud = !ctx->isCreative;
		}
		armor = getTotalArmorDefense(ctx->armorSlots);
	}

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	if (ctx && ctx->hasBossBar && !ctx->bossName.empty()) {
		const int barW = 182;
		const int barH = 5;
		const int bx = guiW / 2 - barW / 2;
		const int by = 14;
		if (font) {
			drawCenteredString(font, ctx->bossName, guiW / 2, 4, 0xFFFFFFFF);
		}
		const float frac = std::max(0.0f, std::min(1.0f, ctx->bossHealthFrac));
		const int fillW = static_cast<int>(static_cast<float>(barW) * frac);
		if (bindTexture("textures/gui/newgui/EventBars.png")) {
			// EventBars.png is 16x16: [0,0..13,5] empty bar, [0,5..13,10] filled bar,
			// with horizontal 9-slice caps [4, 5, 4] matching ui_common.json / hud_screen.json.
			auto drawNineSliceBar = [](int x, int y, int w, int h, int clipW, float texY) {
				if (clipW <= 0) return;
				const float clipX = static_cast<float>(x + std::min(w, clipW));
				const float y0 = static_cast<float>(y);
				const float y1 = static_cast<float>(y + h);
				const float v0 = texY / 16.0f;
				const float v1 = (texY + 5.0f) / 16.0f;
				const float segX0[3] = { static_cast<float>(x), static_cast<float>(x + 4), static_cast<float>(x + w - 4) };
				const float segX1[3] = { static_cast<float>(x + 4), static_cast<float>(x + w - 4), static_cast<float>(x + w) };
				const float segU0[3] = { 0.0f, 4.0f / 16.0f, 9.0f / 16.0f };
				const float segU1[3] = { 4.0f / 16.0f, 9.0f / 16.0f, 13.0f / 16.0f };
				glBegin(GL_QUADS);
				for (int i = 0; i < 3; ++i) {
					float sx0 = segX0[i];
					float sx1 = segX1[i];
					if (sx1 <= sx0 || clipX <= sx0) continue;
					float ex = std::min(sx1, clipX);
					float t = (ex - sx0) / (sx1 - sx0);
					float eu = segU0[i] + (segU1[i] - segU0[i]) * t;
					glTexCoord2f(segU0[i], v0); glVertex2f(sx0, y0);
					glTexCoord2f(eu, v0);       glVertex2f(ex,  y0);
					glTexCoord2f(eu, v1);       glVertex2f(ex,  y1);
					glTexCoord2f(segU0[i], v1); glVertex2f(sx0, y1);
				}
				glEnd();
			};
			glEnable(GL_TEXTURE_2D);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			drawNineSliceBar(bx, by, barW, barH, barW, 0.0f);
			if (fillW > 0) {
				glColor4f(1.0f, 0.0f, 1.0f, 1.0f);
				drawNineSliceBar(bx, by, barW, barH, fillW, 5.0f);
			}
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		} else {
			fill(bx, by, bx + barW, by + barH, 0xFF3A1244);
			if (fillW > 0) {
				fill(bx, by, bx + fillW, by + barH, 0xFFD129E0);
			}
		}
	}

	renderCrosshair(guiW, guiH);
	renderHotbar(guiW, guiH, font, ctx);
	if (showSurvivalHud) {
		if (ctx && ctx->isRidingJumpableMount) {
			renderHorseJumpBar(guiW, guiH, ctx);
		} else {
			renderExperienceBar(guiW, guiH, font, ctx);
		}
		renderHearts(guiW, guiH, ctx);
		if (ctx && ctx->isRidingMount && ctx->riddenMobMaxHealth > 0) {
			renderMountHearts(guiW, guiH, ctx);
		} else {
			renderHunger(guiW, guiH, ctx);
		}
		if (armor > 0) {
			renderArmor(guiW, guiH);
		}
	} else if (ctx && ctx->isRidingJumpableMount && ctx->horseJumpCharge > 0.0f) {
		renderHorseJumpBar(guiW, guiH, ctx);
	}
	if (ctx && ctx->statusBannerTimer > 0.0f && !ctx->statusBannerText.empty() && font) {
		float fade = std::min(1.0f, ctx->statusBannerTimer * 2.0f);
		uint32_t alpha = static_cast<uint32_t>(fade * 255.0f);
		int bannerY = showSurvivalHud ? (guiH - 64) : (guiH - 58);
		drawCenteredString(font, ctx->statusBannerText, guiW / 2, bannerY, (alpha << 24) | 0x00FFFFFF);
	}
	if (options && options->useTouchUI) {
		renderTouchButtons(guiW, guiH, font);
	}
	renderMobEffects(guiW, guiH, ctx);
	renderChat(guiW, guiH, font, ctx);
}

bool Gui::handleHudClick(int guiX, int guiY, int guiW, int guiH, GuiContext* ctx) {
	if (!ctx) return false;
	if (ctx->options && ctx->options->isBedrock1021UI()) {
		return ui1021::HudOverlay1021::instance().handleClick(guiX, guiY, guiW, guiH, ctx);
	}
	if (!ctx->options || !ctx->options->useTouchUI) return false;
	// [...] slot at the end of the hotbar (MCPE 0.8.1: numSlots = 10 -> sp = guiW/2 - 100)
	int dotX = guiW / 2 - 100 + 181;
	int dotY = guiH - 22;
	if (guiX >= dotX && guiX < dotX + 20 && guiY >= dotY && guiY < dotY + 22) {
		ScreenFactory::openInventory(ctx);
		return true;
	}
	// Chat icon (guiW - 42, 4, 18, 18)
	if (guiX >= guiW - 42 && guiX < guiW - 24 && guiY >= 4 && guiY < 22) {
		ScreenFactory::openChat(ctx);
		return true;
	}
	// Pause icon (guiW - 20, 4, 18, 18)
	if (guiX >= guiW - 20 && guiX < guiW - 2 && guiY >= 4 && guiY < 22) {
		ctx->pauseGame();
		return true;
	}
	return false;
}

void Gui::renderTouchButtons(int guiW, int guiH, Font* font) {
	if (bindTexture("textures/gui/gui.png")) {
		blit(guiW - 42, 4, 200, 82, 18, 18, 256, 256); // Chat
		blit(guiW - 20, 4, 200, 64, 18, 18, 256, 256); // Pause
	} else {
		fill(guiW - 42, 4, guiW - 24, 22, 0x80000000);
		if (font) drawCenteredString(font, "T", guiW - 33, 9, 0xFFFFFFFF);
		fill(guiW - 20, 4, guiW - 2, 22, 0x80000000);
		if (font) drawCenteredString(font, "||", guiW - 11, 9, 0xFFFFFFFF);
	}
}

void Gui::renderChat(int guiW, int /*guiH*/, Font* font, GuiContext* ctx) {
	if (!ctx || !font) return;
	ctx->tickChatMessages();
	if (dynamic_cast<ChatScreen*>(ctx->currentScreen) != nullptr) return;
	if (ctx->chatMessages.empty()) return;

	int activeCount = 0;
	for (int i = static_cast<int>(ctx->chatMessages.size()) - 1; i >= 0; --i) {
		if (ctx->chatMessages[i].age < ctx->chatMessages[i].maxAge) {
			++activeCount;
		}
	}

	int lineIdx = 0;
	for (int i = static_cast<int>(ctx->chatMessages.size()) - 1; i >= 0; --i) {
		const auto& msg = ctx->chatMessages[i];
		if (msg.age >= msg.maxAge) continue;

		float t = (1.0f - static_cast<float>(msg.age) / static_cast<float>(msg.maxAge)) * 10.0f;
		if (t < 0.0f) t = 0.0f;
		else if (t > 1.0f) t = 1.0f;

		int alpha = static_cast<int>(t * t * 255.0f);
		if (alpha <= 0) continue;

		if (activeCount <= 10) {
			++lineIdx;
			int y = 9 * lineIdx + 18;
			uint32_t bgColor = static_cast<uint32_t>((alpha >> 1) << 24);
			fill(2, y - 1, guiW / 2 + 2, y + 8, bgColor);

			uint32_t baseRgb = (!msg.rawText.empty() && msg.rawText[0] == '/') ? 0x00A0A0A0u : 0x00FFFFFFu;
			uint32_t textColor = (static_cast<uint32_t>(alpha) << 24) | baseRgb;
			font->drawShadow(msg.formattedText, 2, y, textColor);
		} else {
			--activeCount;
		}
	}
}

void Gui::renderCrosshair(int guiW, int guiH) {
	int cx = guiW / 2 - 8;
	int cy = guiH / 2 - 8;
	if (bindTexture("textures/gui/icons.png")) {
		glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
		blit(cx, cy, 0, 0, 16, 16, 256, 256);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	} else {
		fill(guiW / 2 - 4, guiH / 2 - 1, guiW / 2 + 4, guiH / 2 + 1, 0xCCFFFFFF);
		fill(guiW / 2 - 1, guiH / 2 - 4, guiW / 2 + 1, guiH / 2 + 4, 0xCCFFFFFF);
	}
}

void Gui::renderHotbar(int guiW, int guiH, Font* font, GuiContext* ctx) {
	// MCPE 0.8.1 Gui::renderToolBar: 9 item slots + 1 [...] slot in Touch UI, 9 slots in PC UI
	const int numSlots = s_useTouchUI ? 10 : 9;
	int sp = guiW / 2 - 10 * numSlots;
	int sp2 = guiH - 22;

	if (bindTexture("textures/gui/gui.png")) {
		glColor4f(1.0f, 1.0f, 1.0f, 0.65f);
		if (s_useTouchUI) {
			blit(sp, sp2, 0, 0, 181, 22, 256, 256);
			blit(sp + 181, sp2, 161, 0, 20, 22, 256, 256);
			blit(sp + 201, sp2, 181, 0, 1, 22, 256, 256);
		} else {
			blit(sp, sp2, 0, 0, 182, 22, 256, 256);
		}
		blit(sp - 1 + 20 * selectedSlot, sp2 - 1, 0, 22, 24, 24, 256, 256);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	} else {
		fill(sp, sp2, sp + 20 * numSlots + 2, sp2 + 22, 0xAA222222);
		drawRect(sp + selectedSlot * 20, sp2, sp + (selectedSlot + 1) * 20, sp2 + 22, 0xFFFFFFFF);
	}

	if (ctx) {
		for (int i = 0; i < 9; ++i) {
			const ItemInstance& item = ctx->inventorySlots[static_cast<size_t>(i)];
			if (!item.isNull()) {
				drawItemInSlot(font, item, sp + 3 + i * 20, sp2 + 3);
			}
		}
	}

	if (s_useTouchUI) {
		// [...] icon in the last slot (MCPE 0.8.1: 10*NumSlots + v7/2 - 16, v8 - 13, 228, 248, 14, 4, 28, 8)
		int dotIconX = 10 * numSlots + guiW / 2 - 16;
		int dotIconY = guiH - 13;
		if (bindTexture("textures/gui/gui.png")) {
			blitScaled(dotIconX, dotIconY, 14, 4, 228, 248, 28, 8, 256, 256);
		} else if (font) {
			drawCenteredString(font, "...", dotIconX + 7, dotIconY - 2, 0xFFE0E0E0);
		}
	}
}

void Gui::renderExperienceBar(int guiW, int guiH, Font* font, GuiContext* ctx) {
	int xpLevel = 0;
	float xpProgress = 0.0f;
	if (ctx) {
		if (ctx->localPlayer) {
			xpLevel = ctx->localPlayer->getPlayerLevel();
			xpProgress = ctx->localPlayer->getLevelProgress();
		} else {
			xpLevel = ctx->xpLevel;
			xpProgress = ctx->xpProgress;
		}
	}
	xpProgress = std::max(0.0f, std::min(1.0f, xpProgress));

	int barX = guiW / 2 - 91;
	int barY = guiH - 29;
	int fillW = std::max(0, std::min(182, static_cast<int>(xpProgress * 183.0f)));

	if (bindTexture("textures/gui/icons.png")) {
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		blit(barX, barY, 0, 64, 182, 5, 256, 256);
		if (fillW > 0) {
			blit(barX, barY, 0, 69, fillW, 5, 256, 256);
		}
	} else {
		fill(barX, barY, barX + 182, barY + 5, 0xFF222222);
		if (fillW > 0) {
			fill(barX, barY, barX + fillW, barY + 5, 0xFF80FF20);
		}
	}

	if (xpLevel > 0 && font) {
		std::string lvlStr = std::to_string(xpLevel);
		int tx = guiW / 2 - font->width(lvlStr) / 2;
		int ty = guiH - 35;
		font->draw(lvlStr, tx + 1, ty, 0xFF000000, false);
		font->draw(lvlStr, tx - 1, ty, 0xFF000000, false);
		font->draw(lvlStr, tx, ty + 1, 0xFF000000, false);
		font->draw(lvlStr, tx, ty - 1, 0xFF000000, false);
		font->draw(lvlStr, tx, ty, 0xFF80FF20, false);
	}
}

void Gui::renderHorseJumpBar(int guiW, int guiH, GuiContext* ctx) {
	float charge = ctx ? std::max(0.0f, std::min(1.0f, ctx->horseJumpCharge)) : 0.0f;
	int barX = guiW / 2 - 91;
	int barY = guiH - 29;
	int fillW = std::max(0, std::min(182, static_cast<int>(charge * 183.0f)));

	if (bindTexture("textures/gui/icons.png")) {
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		blit(barX, barY, 0, 84, 182, 5, 256, 256);
		if (fillW > 0) {
			blit(barX, barY, 0, 89, fillW, 5, 256, 256);
		}
	} else {
		fill(barX, barY, barX + 182, barY + 5, 0xFF222222);
		if (fillW > 0) {
			fill(barX, barY, barX + fillW, barY + 5, 0xFFE8A030);
		}
	}
}

void Gui::renderMountHearts(int guiW, int guiH, GuiContext* ctx) {
	if (!ctx || ctx->riddenMobMaxHealth <= 0) return;
	const int numSlots = s_useTouchUI ? 10 : 9;
	int rightEdge = guiW / 2 + 10 * numSlots + 2;
	int baseY = guiH - 39;
	int totalHearts = std::min(30, (ctx->riddenMobMaxHealth + 1) / 2);
	int hp = std::max(0, ctx->riddenMobHealth);

	if (bindTexture("textures/gui/icons.png")) {
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		for (int i = 0; i < totalHearts; ++i) {
			int row = i / 10;
			int col = i % 10;
			int hx = rightEdge - col * 8 - 9;
			int hy = baseY - row * 10;
			blit(hx, hy, 52, 9, 9, 9, 256, 256);
			int threshold = i * 2 + 1;
			if (threshold < hp) {
				blit(hx, hy, 88, 9, 9, 9, 256, 256);
			} else if (threshold == hp) {
				blit(hx, hy, 97, 9, 9, 9, 256, 256);
			}
		}
	} else {
		for (int i = 0; i < totalHearts; ++i) {
			int row = i / 10;
			int col = i % 10;
			int hx = rightEdge - col * 9 - 8;
			int hy = baseY - row * 10;
			fill(hx, hy, hx + 7, hy + 7, (i * 2 < hp) ? 0xFFC06030 : 0xFF333333);
		}
	}
}

void Gui::renderHearts(int guiW, int guiH, GuiContext* ctx) {
	const int numSlots = s_useTouchUI ? 10 : 9;
	int startX = guiW / 2 - 10 * numSlots;
	int y = guiH - 39;

	const bool hasWither = (ctx && ctx->playerHasWither);
	const bool hasPoison = (ctx && ctx->playerHasPoison && !hasWither);

	if (bindTexture("textures/gui/icons.png")) {
		for (int i = 0; i < 10; ++i) {
			int hx = startX + i * 8;
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			blit(hx, y, 16, 0, 9, 9, 256, 256); // empty heart container
			if (hasWither) {
				glColor4f(0.18f, 0.15f, 0.18f, 1.0f);
			} else if (hasPoison) {
				glColor4f(0.52f, 0.72f, 0.18f, 1.0f);
			}
			if (i * 2 + 1 < health) {
				blit(hx, y, 52, 0, 9, 9, 256, 256); // full heart
			} else if (i * 2 + 1 == health) {
				blit(hx, y, 61, 0, 9, 9, 256, 256); // half heart
			}
		}
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	} else {
		for (int i = 0; i < 10; ++i) {
			int hx = startX + i * 9;
			uint32_t col = hasWither ? 0xFF2E262E : (hasPoison ? 0xFF85B82E : 0xFFFF2020);
			fill(hx, y, hx + 7, y + 7, (i * 2 < health) ? col : 0xFF333333);
		}
	}
}

void Gui::renderHunger(int guiW, int guiH, GuiContext* ctx) {
	Player* player = ctx ? ctx->localPlayer : nullptr;
	if (player && player->isCreative()) {
		return;
	}

	int hungerVal = player ? (int)player->getAttribute(Player::HUNGER).getCurrentValue() : hunger;
	int satVal = player ? (int)player->getAttribute(Player::SATURATION).getCurrentValue() : (int)FoodConstants::START_SATURATION;
	bool hasHungerEffect = player && MobEffect::HUNGER && player->hasEffect(*MobEffect::HUNGER);
	int tickCount = ctx ? ctx->hudTickCount : 0;

	const int numSlots = s_useTouchUI ? 10 : 9;
	int rightEdge = guiW / 2 + 10 * numSlots + 2;
	int baseY = guiH - 39;
	const int NUM_ICONS = FoodConstants::MAX_FOOD / 2;

	int bgU = hasHungerEffect ? 133 : 16;
	int fullU = (hasHungerEffect ? 52 : 16) + 36;
	int halfU = (hasHungerEffect ? 52 : 16) + 45;
	Random rand;
	int shakeMod = std::max(0, hungerVal) * 3 + 1;
	bool doShake = (satVal <= 0) && ((tickCount % shakeMod) == 0);

	if (bindTexture("textures/gui/icons.png")) {
		for (int i = 0; i < NUM_ICONS; ++i) {
			int fx = rightEdge - i * 8 - 9;
			int y = doShake ? (baseY - 1 + (rand.nextUnsignedInt() & 1)) : baseY;
			blit(fx, y, bgU, 27, 9, 9, 256, 256);
			int threshold = i * 2 + 1;
			if (threshold < hungerVal) {
				blit(fx, y, fullU, 27, 9, 9, 256, 256);
			} else if (threshold == hungerVal) {
				blit(fx, y, halfU, 27, 9, 9, 256, 256);
			}
		}
	} else {
		for (int i = 0; i < NUM_ICONS; ++i) {
			int fx = rightEdge - i * 9 - 8;
			fill(fx, baseY, fx + 7, baseY + 7, (i * 2 < hungerVal) ? 0xFFD27D2D : 0xFF333333);
		}
	}
}

void Gui::renderArmor(int guiW, int guiH) {
	const int numSlots = s_useTouchUI ? 10 : 9;
	int startX = guiW / 2 - 10 * numSlots;
	int y = guiH - 49;

	if (bindTexture("textures/gui/icons.png")) {
		for (int i = 0; i < 10; ++i) {
			int ax = startX + i * 8;
			if (i * 2 + 1 < armor) {
				blit(ax, y, 34, 9, 9, 9, 256, 256); // full armor
			} else if (i * 2 + 1 == armor) {
				blit(ax, y, 25, 9, 9, 9, 256, 256); // half armor
			} else {
				blit(ax, y, 16, 9, 9, 9, 256, 256); // empty armor
			}
		}
	} else {
		for (int i = 0; i < 10; ++i) {
			int ax = startX + i * 9;
			fill(ax, y, ax + 7, y + 7, (i * 2 < armor) ? 0xFFC0C8D0 : 0xFF333333);
		}
	}
}

void Gui::renderMobEffects(int guiW, int guiH, GuiContext* ctx) {
	if (!ctx || !ctx->localPlayer) return;
	const auto& effects = ctx->localPlayer->getAllEffects();
	if (effects.empty()) return;
	if (!bindTexture("textures/gui/gui.png")) return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	int row = 0;
	int col = 0;
	const int startY = s_useTouchUI ? 26 : 4;
	const int maxY = guiH - 30;
	for (const auto& inst : effects) {
		if (inst.getDuration() <= 0) continue;
		const MobEffect* eff = MobEffect::getById(inst.getId());
		if (!eff || !eff->hasIcon()) continue;
		int ey = startY + row * 24;
		if (ey + 22 > maxY && row > 0) {
			row = 0;
			++col;
			ey = startY;
		}
		int ex = guiW - 24 - col * 24;
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		blit(ex, ey, 144, 184, 22, 22, 256, 256);

		float iconAlpha = 1.0f;
		if (inst.getDuration() <= 200) {
			iconAlpha = 0.5f + 0.5f * std::sin(static_cast<float>(inst.getDuration()) * 0.5f);
		}
		glColor4f(1.0f, 1.0f, 1.0f, iconAlpha);
		int icon = eff->getIcon();
		int iu = (icon % 8) * 18;
		int iv = 184 + (icon / 8) * 18;
		blit(ex + 2, ey + 2, iu, iv, 18, 18, 256, 256);
		++row;
	}
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}
