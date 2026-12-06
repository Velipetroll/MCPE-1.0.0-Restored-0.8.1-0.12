#include "client/ui_1021/MenuControllers1021.h"
#include "client/ui_1021/UIScene.h"
#include "client/ui_1021/BedrockScreenController.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Options.h"
#include "client/gui/ScreenFactory.h"
#include "locale/I18n.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace ui1021 {

namespace {

std::string replacePlaceholder(std::string s, const std::string& tok, const std::string& val) {
	size_t pos = s.find(tok);
	if (pos != std::string::npos) {
		s.replace(pos, tok.size(), val);
	}
	return s;
}

std::string toLowerCopy(const std::string& s) {
	std::string out = s;
	for (char& c : out) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return out;
}

// ============================================================================
// 1. AchievementsScreenController1021 -> achievement.achievement_screen
// ============================================================================
struct AchievementEntry1021 {
	const char* titleKey;
	const char* descKey;
	const char* fallbackTitle;
	const char* fallbackDesc;
	int gamerscore;
	bool unlocked;
	float progress; // 0.0 .. 1.0
};

const std::vector<AchievementEntry1021>& getAchievementList1021() {
	static const std::vector<AchievementEntry1021> kList = {
		{ "achievement.openInventory", "achievement.openInventory.desc", "Taking Inventory", "Open your inventory.", 10, true, 1.0f },
		{ "achievement.mineWood", "achievement.mineWood.desc", "Getting Wood", "Punch a tree until a block of wood pops out.", 10, true, 1.0f },
		{ "achievement.buildWorkBench", "achievement.buildWorkBench.desc", "Benchmarking", "Craft a workbench with four blocks of planks.", 10, true, 1.0f },
		{ "achievement.buildPickaxe", "achievement.buildPickaxe.desc", "Time to Mine!", "Use planks and sticks to make a pickaxe.", 10, false, 0.5f },
		{ "achievement.buildFurnace", "achievement.buildFurnace.desc", "Hot Topic", "Construct a furnace out of eight stone blocks.", 15, false, 0.25f },
		{ "achievement.acquireIron", "achievement.acquireIron.desc", "Acquire Hardware", "Smelt an iron ingot.", 15, false, 0.0f },
		{ "achievement.buildHoe", "achievement.buildHoe.desc", "Time to Farm!", "Use planks and sticks to make a hoe.", 10, false, 0.0f },
		{ "achievement.makeBread", "achievement.makeBread.desc", "Bake Bread", "Turn wheat into bread.", 20, false, 0.0f },
		{ "achievement.bakeCake", "achievement.bakeCake.desc", "The Lie", "Wheat, sugar, milk and eggs!", 40, false, 0.0f },
		{ "achievement.buildBetterPickaxe", "achievement.buildBetterPickaxe.desc", "Getting an Upgrade", "Construct a better pickaxe.", 15, false, 0.0f },
		{ "achievement.cookFish", "achievement.cookFish.desc", "Delicious Fish", "Catch and cook fish!", 15, false, 0.0f },
		{ "achievement.onARail", "achievement.onARail.desc", "On A Rail", "Travel by minecart to a point at least 500m in a single direction.", 40, false, 0.0f },
		{ "achievement.buildSword", "achievement.buildSword.desc", "Time to Strike!", "Use planks and sticks to make a sword.", 10, false, 0.0f },
		{ "achievement.killEnemy", "achievement.killEnemy.desc", "Monster Hunter", "Attack and destroy a monster.", 20, false, 0.0f },
		{ "achievement.killCow", "achievement.killCow.desc", "Cow Tipper", "Harvest some leather.", 15, false, 0.0f },
		{ "achievement.flyPig", "achievement.flyPig.desc", "When Pigs Fly", "Use a saddle to ride a pig, and then have the pig get hurt from fall damage.", 40, false, 0.0f },
		{ "achievement.diamonds", "achievement.diamonds.desc", "DIAMONDS!", "Acquire diamonds with your iron tools.", 20, false, 0.0f },
		{ "achievement.portal", "achievement.portal.desc", "Into The Nether", "Construct a Nether Portal.", 30, false, 0.0f },
		{ "achievement.ghast", "achievement.ghast.desc", "Return to Sender", "Destroy a Ghast with a fireball.", 30, false, 0.0f },
		{ "achievement.blaze_rod", "achievement.blaze_rod.desc", "Into Fire", "Relieve a Blaze of its rod.", 30, false, 0.0f },
		{ "achievement.potion", "achievement.potion.desc", "Local Brewery", "Brew a potion.", 20, false, 0.0f },
		{ "achievement.enchantments", "achievement.enchantments.desc", "Enchanter", "Use a book, obsidian and diamonds to construct an enchantment table.", 20, false, 0.0f },
		{ "achievement.bookcase", "achievement.bookcase.desc", "Librarian", "Build some bookshelves to improve your enchantment table.", 20, false, 0.0f },
		{ "achievement.theEnd", "achievement.theEnd.desc", "The End?", "Enter an End Portal.", 20, false, 0.0f },
		{ "achievement.theEnd2", "achievement.theEnd2.desc", "The End.", "Kill the Ender Dragon.", 40, false, 0.0f },
		{ "achievement.fullBeacon", "achievement.fullBeacon.desc", "Beaconator", "Create a full beacon.", 50, false, 0.0f },
		{ "achievement.exploreAllBiomes", "achievement.exploreAllBiomes.desc", "Adventuring Time", "Discover 17 biomes.", 40, false, 0.2f }
	};
	return kList;
}

class AchievementsScreenController1021 : public BedrockScreenController {
public:
	explicit AchievementsScreenController1021(bool fromPause) : mFromPause(fromPause) {}

	bool renderGameBehind() const override { return mFromPause; }
	bool isPauseScreen() const override { return mFromPause; }

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		const auto& list = getAchievementList1021();
		int unlockedCount = 0;
		int unlockedScore = 0;
		int totalScore = 0;
		for (const auto& a : list) {
			totalScore += a.gamerscore;
			if (a.unlocked) {
				++unlockedCount;
				unlockedScore += a.gamerscore;
			}
		}
		float frac = list.empty() ? 0.0f : static_cast<float>(unlockedCount) / static_cast<float>(list.size());
		int pct = static_cast<int>(std::round(frac * 100.0f));

		bindString("#gamerscore_value", [unlockedScore, totalScore]() {
			return std::to_string(unlockedScore) + " / " + std::to_string(totalScore);
		});
		bindString("#achievements_value", [unlockedCount, total = static_cast<int>(list.size())]() {
			return std::to_string(unlockedCount) + " / " + std::to_string(total);
		});
		bindString("#time_played_value", []() {
			if (I18n::exists("achievementScreen.hour")) {
				return replacePlaceholder(I18n::get("achievementScreen.hour"), "%d", "1");
			}
			return std::string("1 hour");
		});
		bindString("#achievement_percentage", [pct]() {
			return std::to_string(pct) + "%";
		});
		bindFloat("#trophy_progress_percentage", [frac]() {
			return std::max(0.0f, std::min(1.0f, 1.0f - frac));
		});
		bindJson("#achievement_grid_dimension", [total = static_cast<int>(list.size())]() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(total);
			return a;
		});

		bindBoolForCollection("achievement_list", "#is_unlocked", [](int idx) {
			const auto& l = getAchievementList1021();
			return idx >= 0 && idx < static_cast<int>(l.size()) && l[static_cast<size_t>(idx)].unlocked;
		});
		bindBoolForCollection("achievement_list", "#is_locked", [](int idx) {
			const auto& l = getAchievementList1021();
			return idx >= 0 && idx < static_cast<int>(l.size()) && !l[static_cast<size_t>(idx)].unlocked;
		});
		bindStringForCollection("achievement_list", "#achievement_name", [](int idx) {
			const auto& l = getAchievementList1021();
			if (idx < 0 || idx >= static_cast<int>(l.size())) return std::string();
			const auto& e = l[static_cast<size_t>(idx)];
			return I18n::exists(e.titleKey) ? I18n::get(e.titleKey) : std::string(e.fallbackTitle);
		});
		bindStringForCollection("achievement_list", "#achievement_description", [](int idx) {
			const auto& l = getAchievementList1021();
			if (idx < 0 || idx >= static_cast<int>(l.size())) return std::string();
			const auto& e = l[static_cast<size_t>(idx)];
			std::string s = I18n::exists(e.descKey) ? I18n::get(e.descKey) : std::string(e.fallbackDesc);
			s = replacePlaceholder(s, "%1$s", "E");
			return s;
		});
		bindStringForCollection("achievement_list", "#achievement_gamer_score", [](int idx) {
			const auto& l = getAchievementList1021();
			if (idx < 0 || idx >= static_cast<int>(l.size())) return std::string();
			return std::to_string(l[static_cast<size_t>(idx)].gamerscore);
		});
		bindStringForCollection("achievement_list", "#achievement_world_score", [](int) { return std::string(); });
		bindStringForCollection("achievement_list", "#texture_name", [](int idx) {
			static const char* kThumbs[] = {
				"textures/gui/newgui/WorldDemoScreen",
				"textures/gui/newgui/snowy",
				"textures/gui/newgui/RealmDemoScreen",
				"textures/gui/newgui/lava",
				"textures/gui/newgui/train",
				"textures/gui/default_world",
				"textures/gui/newgui/CheevList"
			};
			const auto& l = getAchievementList1021();
			if (idx >= 0 && idx < static_cast<int>(l.size()) && l[static_cast<size_t>(idx)].unlocked) {
				return std::string(kThumbs[idx % 7]);
			}
			return std::string("textures/gui/achievements/placeholder");
		});
		bindStringForCollection("achievement_list", "#texture_locationtype", [](int) { return std::string(); });
		bindBoolForCollection("achievement_list", "#grayscale_texture", [](int idx) {
			const auto& l = getAchievementList1021();
			return idx >= 0 && idx < static_cast<int>(l.size()) && !l[static_cast<size_t>(idx)].unlocked;
		});
		bindFloatForCollection("achievement_list", "#progress_percentage", [](int idx) {
			const auto& l = getAchievementList1021();
			if (idx < 0 || idx >= static_cast<int>(l.size())) return 1.0f;
			return 1.0f - std::max(0.0f, std::min(1.0f, l[static_cast<size_t>(idx)].progress));
		});

		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			handleExit();
		});
	}

	bool handleBackPressed() override {
		handleExit();
		return true;
	}

	void onTreeBuilt(VisualTree& tree) override {
		mTree = &tree;
		mPolishedRows = false;
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (mTree && !mPolishedRows) {
			if (UIControl* grid = mTree->findControl("achievement_grid")) {
				if (!grid->children.empty()) {
					mPolishedRows = true;
					std::vector<UIControl*> st = { grid };
					while (!st.empty()) {
						UIControl* n = st.back(); st.pop_back();
						if (!n) continue;
						if (n->name == "achievement_locked_title") {
							if (UIControl* ttl = n->findChildByName("achievement_title", false)) {
								ttl->offsetX = UISizeAxis::parse(Json::Value(11), false);
							}
						}
						for (auto& ch : n->children) if (ch) st.push_back(ch.get());
					}
				}
			}
		}
	}

private:
	void handleExit() {
		bool fp = mFromPause;
		scheduleDeferredAction([ctx = mCtx, fp]() {
			if (fp) ScreenFactory::openPause(ctx);
			else ScreenFactory::openStartMenu(ctx);
		});
	}

	bool mFromPause = false;
	VisualTree* mTree = nullptr;
	bool mPolishedRows = false;
};

// ============================================================================
// 2. WorldTemplatesScreenController1021 -> world_templates.world_templates_screen
// ============================================================================
class WorldTemplatesScreenController1021 : public BedrockScreenController {
public:
	void addStaticScreenVars(Json::Value& vars) override {
		vars["$default_tab"] = 0;
		vars["$hide_top_bar"] = false;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindString("#generate_random_button_text", [this]() {
			if (mSelectedRealmTab) {
				return I18n::exists("selectTemplate.signIn")
					? I18n::get("selectTemplate.signIn")
					: std::string("Sign in to Create Realm");
			}
			return I18n::exists("selectTemplate.generateRandom")
				? I18n::get("selectTemplate.generateRandom")
				: std::string("Generate Random");
		});
		bindBool("#templates_visible", [this]() { return !mSelectedRealmTab; });
		bindBool("#realms_info_visible", [this]() { return mSelectedRealmTab; });

		bindJson("#world_template_item_grid_dimension", []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(1);
			return a;
		});
		auto emptyDim = []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(0);
			return a;
		};
		bindJson("#invalid_world_template_item_grid_dimension", emptyDim);
		bindJson("#loading_world_template_item_grid_dimension", emptyDim);

		bindStringForCollection("world_templates", "#world_template_name", [](int) {
			return std::string("Festive Mash-up 2016");
		});
		bindStringForCollection("world_templates", "#world_template_description", [](int) {
			return std::string("Mojang - Winter Wonderland");
		});
		bindStringForCollection("world_templates", "#world_template_version", [](int) {
			return std::string("v1.0.2");
		});
		bindStringForCollection("world_templates", "#screenshot_texture", [](int) {
			return std::string("store/mashup.festivemashup2016.jpg");
		});
		bindStringForCollection("world_templates", "#screenshot_zip_folder", [](int) { return std::string(); });
		bindStringForCollection("world_templates", "#screenshot_file_system", [](int) { return std::string(); });
		bindBoolForCollection("world_templates", "#is_premium_locked", [](int) { return false; });
		bindBoolForCollection("world_templates", "#is_premium_unlocked", [](int) { return true; });

		registerToggleChangeHandler("world_toggle", [this](UIControl& ctrl, bool state) {
			if (state) {
				mSelectedRealmTab = (ctrl.toggleGroupForcedIndex == 1);
			}
		});

		registerButtonClickHandler("button.generate_random", [this](UIControl&, UIPropertyBag&) {
			if (mSelectedRealmTab) {
				scheduleDeferredAction([ctx = mCtx]() {
					ScreenFactory::openXblSignIn(ctx,
						static_cast<int>(XblSignInContext::Realms),
						static_cast<int>(XblSignInReturnTarget::WorldTemplates));
				});
			} else {
				resetWorldCreateDraft1021("My World", "");
				scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
			}
		});
		registerButtonClickHandler("button.menu_world_template_clicked", [this](UIControl&, UIPropertyBag&) {
			resetWorldCreateDraft1021("Festive Mash-up 2016", "2016");
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
		});
		registerButtonClickHandler("button.help", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorldUpsell(ctx, false); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		if (UIControl* wt = tree.findControl("new_world_radio_toggle")) {
			tree.setRadioToggleSelected(*wt);
		}
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		return true;
	}

private:
	bool mSelectedRealmTab = false;
};

// ============================================================================
// 3. CreateWorldUpsellScreenController1021 -> create_world_upsell.*
// ============================================================================
class CreateWorldUpsellScreenController1021 : public BedrockScreenController {
public:
	explicit CreateWorldUpsellScreenController1021(bool realmsOnly) : mRealmsOnly(realmsOnly) {}

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$show_button"] = mRealmsOnly;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindBool("#templates_visible", []() { return true; });
		bindBool("#realm_trial_available", []() { return true; });
		bindString("#realm_price", []() {
			if (I18n::exists("createWorldUpsell.price.realm")) {
				return replacePlaceholder(I18n::get("createWorldUpsell.price.realm"), "%1$s", "$3.99");
			}
			return std::string("$3.99/Month");
		});
		bindString("#realm_button_text", []() {
			return I18n::exists("createWorldUpsell.button.realm")
				? I18n::get("createWorldUpsell.button.realm")
				: std::string("New Realm");
		});

		bindJson("#world_grid_dimension", []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(3);
			return a;
		});
		bindJson("#realm_grid_dimension", []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(4);
			return a;
		});

		auto whiteColor = [](int) {
			Json::Value c(Json::arrayValue);
			c.append(1.0); c.append(1.0); c.append(1.0);
			return c;
		};
		bindBoolForCollection("world_list", "#dark_banner_visible", [](int idx) { return (idx % 2) == 0; });
		bindBoolForCollection("world_list", "#grey_banner_visible", [](int idx) { return (idx % 2) != 0; });
		bindJsonForCollection("world_list", "#color", whiteColor);
		bindStringForCollection("world_list", "#upsell_text", [](int idx) {
			static const char* kKeys[3] = {
				"createWorldUpsell.world.sellPoint1",
				"createWorldUpsell.world.sellPoint2",
				"createWorldUpsell.world.sellPoint3"
			};
			if (idx < 0 || idx >= 3) return std::string();
			return I18n::exists(kKeys[idx]) ? I18n::get(kKeys[idx]) : std::string();
		});

		bindBoolForCollection("realm_list", "#dark_banner_visible", [](int idx) { return (idx % 2) == 0; });
		bindBoolForCollection("realm_list", "#grey_banner_visible", [](int idx) { return (idx % 2) != 0; });
		bindJsonForCollection("realm_list", "#color", whiteColor);
		bindStringForCollection("realm_list", "#upsell_text", [](int idx) {
			static const char* kKeys[4] = {
				"createWorldUpsell.realm.sellPoint1",
				"createWorldUpsell.realm.sellPoint2",
				"createWorldUpsell.realm.sellPoint3",
				"createWorldUpsell.realm.sellPoint4"
			};
			if (idx < 0 || idx >= 4) return std::string();
			std::string s = I18n::exists(kKeys[idx]) ? I18n::get(kKeys[idx]) : std::string();
			return replacePlaceholder(s, "%d", "10");
		});

		registerButtonClickHandler("button.new_world", [this](UIControl&, UIPropertyBag&) {
			resetWorldCreateDraft1021("My World", "");
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
		});
		registerButtonClickHandler("button.new_realm", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::Realms),
					static_cast<int>(XblSignInReturnTarget::CreateWorldUpsell));
			});
		});
		registerButtonClickHandler("button.remove_trial", [this](UIControl&, UIPropertyBag&) {
			if (mCtx && mCtx->options) {
				mCtx->options->hideRealmsTrial = true;
				mCtx->options->save("options.txt");
			}
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			handleExit();
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		// Align both side-by-side comparison columns to top-left so their headers sit on the exact same line
		if (UIControl* row = tree.findControl("create_new_world_or_realm_content")) {
			for (auto& ch : row->children) {
				if (!ch) continue;
				ch->anchorFrom = AnchorPoint::TopLeft;
				ch->anchorTo = AnchorPoint::TopLeft;
			}
		}
	}

	bool handleBackPressed() override {
		handleExit();
		return true;
	}

private:
	void handleExit() {
		bool ro = mRealmsOnly;
		scheduleDeferredAction([ctx = mCtx, ro]() {
			if (ro) ScreenFactory::openPlay(ctx, true);
			else ScreenFactory::openWorldTemplates(ctx);
		});
	}

	bool mRealmsOnly = false;
};

// ============================================================================
// 4. PatchNotesScreenController1021 -> patch_notes.patch_notes_screen
// ============================================================================
class PatchNotesScreenController1021 : public BedrockScreenController {
public:
	explicit PatchNotesScreenController1021(bool fromPause) : mFromPause(fromPause) {}

	bool renderGameBehind() const override { return mFromPause; }
	bool isPauseScreen() const override { return mFromPause; }

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$show_offer"] = !mFromPause;
		Json::Value paneSize(Json::arrayValue);
		paneSize.append("100%");
		paneSize.append("100%");
		vars["$scrolling_pane_size"] = paneSize;
	}

	void onTreeBuilt(VisualTree& tree) override {
		if (UIControl* sp = tree.findControl("scrolling_panel")) {
			for (auto& ch : sp->children) {
				if (ch && ch->sizeY.isDefault) {
					ch->sizeY = UISizeAxis::parse(Json::Value("100%"), false);
				}
			}
		}
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindString("#dialog_title", []() { return std::string("What's New - v1.0.2.1"); });
		bindString("#main_image_texture", []() { return std::string("textures/gui/newgui/snowy"); });
		bindString("#main_image_texture_source", []() { return std::string(); });
		bindString("#store_image_texture", []() { return std::string("store/mashup.festivemashup2016.jpg"); });
		bindString("#store_image_texture_source", []() { return std::string(); });
		bindString("#store_button_offer_text", []() { return std::string("Festive Mash-up 2016"); });
		bindString("#patch_description", []() {
			return std::string(
				"Minecraft: Pocket Edition 1.0.2.1 (The Ender Update)\n\n"
				"New Features:\n"
				"- The End dimension, Ender Dragon boss battle, End Cities, End Ships, Elytra & Shulkers\n"
				"- 256 World Height limit\n"
				"- Igloos, Polar Bears, Ender Pearls, Eye of Ender, Dragon's Breath & Lingering Potions\n"
				"- Festive Mash-up 2016 pack (world, texture pack & skins)\n"
				"- World Seeds Library (Seed Picker) in Create New World\n\n"
				"Bug Fixes:\n"
				"- Stability and performance improvements for Android & Pocket UI\n"
				"- Fixed inventory, crafting, and skin rendering issues");
		});

		registerButtonClickHandler("button.menu_store_offer", [this](UIControl&, UIPropertyBag&) {
			if (!mFromPause) {
				scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStore(ctx); });
			}
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			handleExit();
		});
	}

	bool handleBackPressed() override {
		handleExit();
		return true;
	}

private:
	void handleExit() {
		bool fp = mFromPause;
		scheduleDeferredAction([ctx = mCtx, fp]() { ScreenFactory::openOptions(ctx, fp); });
	}

	bool mFromPause = false;
};

// ============================================================================
// 5. InviteScreenController1021 -> invite.invite_screen
// ============================================================================
class InviteScreenController1021 : public BedrockScreenController {
public:
	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return true; }

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$is_inviting_to_realm"] = false;
		vars["$is_realm_owner"] = false;
		vars["$hide_err_message"] = true;
		vars["$err_message_text"] = "";
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		auto emptyDim = []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(0);
			return a;
		};
		bindBool("#online_friends_visible", []() { return false; });
		bindBool("#offline_friends_visible", []() { return false; });
		bindBool("#no_friends_visible", []() { return true; });
		bindJson("#online_friend_grid_dimension", emptyDim);
		bindJson("#offline_friend_grid_dimension", emptyDim);
		bindString("#send_button", []() {
			if (I18n::exists("invite.send")) {
				return replacePlaceholder(I18n::get("invite.send"), "%d", "0");
			}
			return std::string("Send 0 Invites");
		});

		registerButtonClickHandler("button.add_friend", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::Friends),
					static_cast<int>(XblSignInReturnTarget::Invite));
			});
		});
		registerButtonClickHandler("button.send_invites", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPause(ctx); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPause(ctx); });
		});
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPause(ctx); });
		return true;
	}
};

// ============================================================================
// 6. SeedPickerScreenController1021 -> ugc_viewer.ugc_viewer_screen
// ============================================================================
struct SeedPreset1021 {
	const char* name;
	const char* seed;
	const char* texture;
};

const std::vector<SeedPreset1021>& getSeedPresets1021() {
	static const std::vector<SeedPreset1021> kSeeds = {
		{ "Coastal Village", "1404986100", "textures/gui/newgui/WorldDemoScreen" },
		{ "Ice Spikes", "1410403532", "textures/gui/newgui/snowy" },
		{ "Stronghold Below", "805967637", "textures/gui/newgui/lava" },
		{ "Mesa Plateau", "1408803813", "textures/gui/newgui/RealmDemoScreen" },
		{ "Survival Island", "1413755523", "textures/gui/default_world" },
		{ "Mushroom Island", "-2093069911", "textures/gui/newgui/train" },
		{ "Desert Temple", "1405009527", "textures/gui/pack_icons/natural.png" },
		{ "Spruce Village", "1408106526", "textures/gui/pack_icons/festivemashup2016.png" },
		{ "Taiga Village", "1411938605", "textures/gui/pack_icons/fantasy.png" },
		{ "Savanna Plateau", "1407027646", "textures/gui/pack_icons/city.png" },
		{ "Sunflower Plains", "1406209996", "textures/gui/pack_icons/cartoon.png" },
		{ "Roofed Forest", "1408642073", "textures/gui/pack_icons/plastic.png" }
	};
	return kSeeds;
}

class SeedPickerScreenController1021 : public BedrockScreenController {
public:
	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		rebuildFilter();

		bindString("#search_box_binding", [this]() { return mSearchQuery; });
		registerTextEditHandler("#search_box_name", [this](UIControl&, const std::string& t, bool) {
			mSearchQuery = t;
			rebuildFilter();
		});
		registerTextEditHandler("#search_box_binding", [this](UIControl&, const std::string& t, bool) {
			mSearchQuery = t;
			rebuildFilter();
		});

		bindInt("#ugc_max_grid_items", [this]() {
			return static_cast<int>(mFilteredIndices.size());
		});

		bindStringForCollection("ugc_items", "#text", [this](int idx) {
			if (idx < 0 || idx >= static_cast<int>(mFilteredIndices.size())) return std::string();
			return std::string(getSeedPresets1021()[mFilteredIndices[static_cast<size_t>(idx)]].name);
		});
		bindStringForCollection("ugc_items", "#texture_name", [this](int idx) {
			if (idx < 0 || idx >= static_cast<int>(mFilteredIndices.size())) return std::string();
			return std::string(getSeedPresets1021()[mFilteredIndices[static_cast<size_t>(idx)]].texture);
		});
		bindStringForCollection("ugc_items", "#texture_locationtype", [](int) { return std::string(); });

		registerButtonClickHandler("button.ugc_item", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int idx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			if (idx >= 0 && idx < static_cast<int>(mFilteredIndices.size())) {
				const auto& preset = getSeedPresets1021()[mFilteredIndices[static_cast<size_t>(idx)]];
				getWorldCreateDraft1021().seed = preset.seed;
				scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
			}
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
		});
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorld(ctx); });
		return true;
	}

private:
	void rebuildFilter() {
		mFilteredIndices.clear();
		std::string q = toLowerCopy(mSearchQuery);
		const auto& all = getSeedPresets1021();
		for (size_t i = 0; i < all.size(); ++i) {
			if (q.empty() ||
			    toLowerCopy(all[i].name).find(q) != std::string::npos ||
			    std::string(all[i].seed).find(q) != std::string::npos) {
				mFilteredIndices.push_back(i);
			}
		}
	}

	std::string mSearchQuery;
	std::vector<size_t> mFilteredIndices;
};

// ============================================================================
// 7. XblOptionalSignInController1021 -> xbl_optional_signin.xbl_optional_signin_screen
// ============================================================================
class XblOptionalSignInController1021 : public BedrockScreenController {
public:
	XblOptionalSignInController1021(XblSignInContext reason, XblSignInReturnTarget returnTarget)
		: mReason(reason)
		, mReturnTarget(returnTarget) {}

	bool renderGameBehind() const override {
		return mReturnTarget == XblSignInReturnTarget::SettingsPause || mReturnTarget == XblSignInReturnTarget::Invite;
	}
	bool isPauseScreen() const override {
		return renderGameBehind();
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindString("#title", []() {
			return I18n::exists("xbox.signinFree")
				? I18n::get("xbox.signinFree")
				: std::string("Sign In For Free");
		});
		bindString("#texture", [this]() {
			switch (mReason) {
			case XblSignInContext::Achievements: return std::string("textures/gui/newgui/CheevList");
			case XblSignInContext::Friends: return std::string("textures/gui/newgui/snowy");
			case XblSignInContext::Realms: return std::string("textures/gui/newgui/lava");
			default: return std::string("textures/gui/newgui/CheevList");
			}
		});
		bindString("#message", [this]() {
			if (mAttemptedSignIn) {
				return std::string("Xbox Live services are offline in this restored build. Local worlds, LAN multiplayer, and External Servers remain available.");
			}
			if (I18n::exists("xbox.signin.error")) {
				return I18n::get("xbox.signin.error");
			}
			return std::string("Please sign in with your Xbox Live account to play with friends, earn gamerscore and achievements.");
		});

		registerButtonClickHandler("button.xbl_signin", [this](UIControl&, UIPropertyBag&) {
			mAttemptedSignIn = true;
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			handleExit();
		});
	}

	bool handleBackPressed() override {
		handleExit();
		return true;
	}

private:
	void handleExit() {
		auto tgt = mReturnTarget;
		scheduleDeferredAction([ctx = mCtx, tgt]() {
			switch (tgt) {
			case XblSignInReturnTarget::PlayFriends:
				ScreenFactory::openPlay(ctx, false);
				break;
			case XblSignInReturnTarget::SettingsStart:
				ScreenFactory::openOptions(ctx, false);
				break;
			case XblSignInReturnTarget::SettingsPause:
				ScreenFactory::openOptions(ctx, true);
				break;
			case XblSignInReturnTarget::WorldTemplates:
				ScreenFactory::openWorldTemplates(ctx);
				break;
			case XblSignInReturnTarget::CreateWorldUpsell:
				ScreenFactory::openCreateWorldUpsell(ctx, true);
				break;
			case XblSignInReturnTarget::Invite:
				ScreenFactory::openInvite(ctx);
				break;
			case XblSignInReturnTarget::StartMenu:
			default:
				ScreenFactory::openStartMenu(ctx);
				break;
			}
		});
	}

	XblSignInContext mReason;
	XblSignInReturnTarget mReturnTarget;
	bool mAttemptedSignIn = false;
};

} // namespace

Screen* createAchievementsScene1021(bool fromPause) {
	return new UIScene("achievement.achievement_screen", std::make_shared<AchievementsScreenController1021>(fromPause), !fromPause);
}

Screen* createWorldTemplatesScene1021() {
	return new UIScene("world_templates.world_templates_screen", std::make_shared<WorldTemplatesScreenController1021>(), true);
}

Screen* createCreateWorldUpsellScene1021(bool realmsOnly) {
	const char* def = realmsOnly
		? "create_world_upsell.create_world_upsell_realms"
		: "create_world_upsell.create_world_upsell";
	return new UIScene(def, std::make_shared<CreateWorldUpsellScreenController1021>(realmsOnly), true);
}

Screen* createPatchNotesScene1021(bool fromPause) {
	return new UIScene("patch_notes.patch_notes_screen", std::make_shared<PatchNotesScreenController1021>(fromPause), !fromPause);
}

Screen* createInviteScene1021() {
	return new UIScene("invite.invite_screen", std::make_shared<InviteScreenController1021>(), false);
}

Screen* createSeedPickerScene1021() {
	return new UIScene("ugc_viewer.ugc_viewer_screen", std::make_shared<SeedPickerScreenController1021>(), true);
}

Screen* createXblSignInScene1021(XblSignInContext reason, XblSignInReturnTarget returnTarget) {
	bool isPreGame = (returnTarget != XblSignInReturnTarget::SettingsPause && returnTarget != XblSignInReturnTarget::Invite);
	return new UIScene("xbl_optional_signin.xbl_optional_signin_screen", std::make_shared<XblOptionalSignInController1021>(reason, returnTarget), isPreGame);
}

} // namespace ui1021
