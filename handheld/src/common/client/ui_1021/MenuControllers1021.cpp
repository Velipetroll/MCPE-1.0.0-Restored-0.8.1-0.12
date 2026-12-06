#include "client/ui_1021/MenuControllers1021.h"
#include "client/ui_1021/UIScene.h"
#include "client/ui_1021/UIDefRepository.h"
#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/ui_1021/BedrockScreenController.h"
#include "client/gui/Font.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Options.h"
#include "client/gui/ScreenFactory.h"
#include "client/gui/WorldPersistence.h"
#include "client/game/ExternalServersFile.h"
#include "locale/I18n.h"
#include "locale/Localization.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>

namespace ui1021 {

WorldCreateDraft1021& getWorldCreateDraft1021() {
	static WorldCreateDraft1021 sDraft;
	return sDraft;
}

void resetWorldCreateDraft1021(const std::string& name, const std::string& seed) {
	auto& d = getWorldCreateDraft1021();
	d = WorldCreateDraft1021{};
	d.name = name;
	d.seed = seed;
}

namespace {

struct KeyBindingEntry1021 {
	std::string labelKey;
	std::string fallbackLabel;
	std::string defaultKey;
	std::string currentKey;
};

std::vector<KeyBindingEntry1021>& getKeyboardBindings1021() {
	static std::vector<KeyBindingEntry1021> sKeys = {
		{ "key.attack", "Attack/Destroy", "Button 1", "Button 1" },
		{ "key.pickItem", "Pick Block", "Button 3", "Button 3" },
		{ "key.use", "Use Item/Place Block", "Button 2", "Button 2" },
		{ "key.drop", "Drop Item", "Q", "Q" },
		{ "key.forward", "Walk Forwards", "W", "W" },
		{ "key.back", "Walk Backwards", "S", "S" },
		{ "key.left", "Strafe Left", "A", "A" },
		{ "key.right", "Strafe Right", "D", "D" },
		{ "key.jump", "Jump/Fly Up", "SPACE", "SPACE" },
		{ "key.sneak", "Sneak/Fly Down", "LSHIFT", "LSHIFT" },
		{ "key.sprint", "Sprint", "LCTRL", "LCTRL" },
		{ "key.inventory", "Inventory", "E", "E" },
		{ "key.chat", "Open Chat", "T", "T" },
		{ "key.command", "Open Command", "/", "/" },
		{ "key.togglePerspective", "Toggle Perspective", "F5", "F5" }
	};
	return sKeys;
}

std::vector<KeyBindingEntry1021>& getGamepadBindings1021() {
	static std::vector<KeyBindingEntry1021> sPad = {
		{ "key.attack", "Attack/Destroy", "RT", "RT" },
		{ "key.use", "Use Item/Place Block", "LT", "LT" },
		{ "key.pickItem", "Pick Block", "D-Pad Left", "D-Pad Left" },
		{ "key.jump", "Jump/Fly Up", "A", "A" },
		{ "key.sneak", "Sneak/Fly Down", "B", "B" },
		{ "key.inventory", "Inventory", "Y", "Y" },
		{ "key.drop", "Drop Item", "D-Pad Down", "D-Pad Down" },
		{ "key.chat", "Open Chat", "D-Pad Right", "D-Pad Right" },
		{ "key.togglePerspective", "Toggle Perspective", "D-Pad Up", "D-Pad Up" },
		{ "key.cyclefixedinventory", "Cycle Left", "LB", "LB" },
		{ "key.cyclefixedinventory", "Cycle Right", "RB", "RB" }
	};
	return sPad;
}

std::string glfwKeyToLabel1021(int key) {
	if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) {
		return std::string(1, static_cast<char>('A' + (key - GLFW_KEY_A)));
	}
	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) {
		return std::string(1, static_cast<char>('0' + (key - GLFW_KEY_0)));
	}
	if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12) {
		return "F" + std::to_string(1 + (key - GLFW_KEY_F1));
	}
	switch (key) {
	case GLFW_KEY_SPACE: return "SPACE";
	case GLFW_KEY_LEFT_SHIFT: return "LSHIFT";
	case GLFW_KEY_RIGHT_SHIFT: return "RSHIFT";
	case GLFW_KEY_LEFT_CONTROL: return "LCTRL";
	case GLFW_KEY_RIGHT_CONTROL: return "RCTRL";
	case GLFW_KEY_LEFT_ALT: return "LALT";
	case GLFW_KEY_RIGHT_ALT: return "RALT";
	case GLFW_KEY_TAB: return "TAB";
	case GLFW_KEY_ENTER: return "ENTER";
	case GLFW_KEY_BACKSPACE: return "BACKSPACE";
	case GLFW_KEY_SLASH: return "/";
	case GLFW_KEY_PERIOD: return ".";
	case GLFW_KEY_COMMA: return ",";
	case GLFW_KEY_UP: return "UP";
	case GLFW_KEY_DOWN: return "DOWN";
	case GLFW_KEY_LEFT: return "LEFT";
	case GLFW_KEY_RIGHT: return "RIGHT";
	default: return "KEY " + std::to_string(key);
	}
}

struct LocalWorldSummary {
	std::string name;
	std::string path;
	int64_t seed = 0;
	bool isCreative = false;
	bool isDefault = false;
	std::string dateText;
	std::string sizeText;
};

std::string formatFolderSize(const std::string& dirPath) {
	std::error_code ec;
	uintmax_t bytes = 0;
	if (std::filesystem::exists(dirPath, ec)) {
		for (auto& entry : std::filesystem::recursive_directory_iterator(dirPath, ec)) {
			if (entry.is_regular_file(ec)) {
				bytes += entry.file_size(ec);
			}
		}
	}
	double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
	std::ostringstream ss;
	ss.precision(1);
	ss << std::fixed << std::max(0.1, mb) << " MB";
	return ss.str();
}

std::vector<LocalWorldSummary> scanLocalWorlds() {
	std::vector<LocalWorldSummary> out;
	std::error_code ec;

	auto addDir = [&](const std::string& fallbackName, const std::string& dirPath, bool isDefault) {
		LocalWorldSummary w;
		w.path = dirPath;
		w.isDefault = isDefault;
		WorldMetadata meta;
		if (loadWorldMetadata(dirPath, meta)) {
			w.name = meta.name.empty() ? fallbackName : meta.name;
			w.seed = meta.seed;
			w.isCreative = meta.isCreative;
		} else {
			w.name = fallbackName;
		}
		w.dateText = isDefault ? "Default" : "Local";
		w.sizeText = formatFolderSize(dirPath);
		out.push_back(std::move(w));
	};

	if (std::filesystem::exists("./restore", ec) && std::filesystem::is_directory("./restore", ec)) {
		addDir("Restored World", "./restore", true);
	}
	if (std::filesystem::exists("./worlds", ec) && std::filesystem::is_directory("./worlds", ec)) {
		for (const auto& entry : std::filesystem::directory_iterator("./worlds", ec)) {
			if (entry.is_directory(ec)) {
				addDir(entry.path().filename().string(), entry.path().string(), false);
			}
		}
	}
	return out;
}

std::string stripColons(const std::string& s) {
	std::string r;
	r.reserve(s.size());
	for (char c : s) {
		if (c != ':') r.push_back(c);
	}
	return r;
}

// ============================================================================
// 1. StartMenuScreenController1021 -> start.start_screen
// ============================================================================
class StartMenuScreenController1021 : public BedrockScreenController {
public:
	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindString("#version", []() { return std::string("v1.0.2.1"); });
		bindString("#development_version", []() { return std::string(); });
		bindString("#playername", [this]() {
			return (mCtx && mCtx->options) ? mCtx->options->username : std::string("Steve");
		});
		bindString("#signingin_text", []() { return std::string(); });

		bindBool("#achievements_visible", []() { return true; });
		bindBool("#new_offers", []() { return true; });
		bindBool("#trial_game_mode", []() { return false; });
		bindBool("#feedback_visible", []() { return true; });
		bindBool("#sign_in_visible", []() { return true; });
		bindBool("#signingin_visible", []() { return false; });
		bindBool("#realms_notification_visible", []() { return false; });

		registerButtonClickHandler("button.menu_play", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		});
		registerButtonClickHandler("button.menu_settings", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openOptions(ctx, false); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			if (mCtx) mCtx->requestQuit();
		});
		registerButtonClickHandler("button.menu_achievements", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openAchievements(ctx, false); });
		});
		registerButtonClickHandler("button.xbl_signin", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::General),
					static_cast<int>(XblSignInReturnTarget::StartMenu));
			});
		});
		registerButtonClickHandler("button.menu_store", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStore(ctx); });
		});
		registerButtonClickHandler("button.menu_skins", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openSkinPicker(ctx); });
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		// Keep splash text anchored to the bottom-right corner of the visible title letters across all guiScales
		// (vanilla Pocket JSON uses fixed -106px tuned for 427px width; -24.8% matches -106px at 427px and scales cleanly).
		if (UIControl* splash = tree.findControl("splash_text")) {
			splash->offsetX = UISizeAxis::parse(Json::Value("-24.8%"), false);
			splash->offsetY = UISizeAxis::parse(Json::Value("15%"), false);
		}
	}

	bool handleBackPressed() override {
		if (mCtx) mCtx->requestQuit();
		return true;
	}
};

// ============================================================================
// 2. PlayScreenController1021 -> play.play_screen
// ============================================================================
class PlayScreenController1021 : public BedrockScreenController {
public:
	explicit PlayScreenController1021(bool localWorldsTab)
		: mDefaultTab(localWorldsTab ? 0 : 1)
		, mServers(".") {}

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$default_tab"] = mDefaultTab;
		vars["$local_world_upload"] = false;
		vars["$realms_disabled_for_beta"] = false;
	}

	void refreshLists() {
		mWorlds = scanLocalWorlds();
		mServers.load();
		mServerEntries.clear();
		for (const auto& kv : mServers.getExternalServers()) {
			if (!kv.second) continue;
			ServerEntry e;
			e.id = kv.first;
			e.name = kv.second->getName();
			e.address = kv.second->getAddress();
			e.port = kv.second->getPort();
			mServerEntries.push_back(std::move(e));
		}
		std::sort(mServerEntries.begin(), mServerEntries.end(), [](const ServerEntry& a, const ServerEntry& b) {
			return a.id < b.id;
		});
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		refreshLists();

		bindString("#world_item_count", [this]() { return std::to_string(mWorlds.size()); });
		bindString("#friend_world_item_count", [this]() { return std::to_string(mServerEntries.size()); });

		bindBool("#local_worlds_visible", [this]() { return !mWorlds.empty(); });
		bindBool("#no_local_worlds", [this]() { return mWorlds.empty(); });
		bindJson("#local_world_item_grid_dimension", [this]() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(mWorlds.size()));
			return a;
		});

		bindStringForCollection("local_worlds", "#local_world_name", [this](int idx) {
			return (idx >= 0 && idx < static_cast<int>(mWorlds.size())) ? mWorlds[static_cast<size_t>(idx)].name : std::string();
		});
		bindStringForCollection("local_worlds", "#local_world_game_mode", [this](int idx) {
			if (idx < 0 || idx >= static_cast<int>(mWorlds.size())) return std::string();
			return mWorlds[static_cast<size_t>(idx)].isCreative
				? I18n::get("createWorldScreen.gameMode.creative")
				: I18n::get("createWorldScreen.gameMode.survival");
		});
		bindStringForCollection("local_worlds", "#local_world_date", [this](int idx) {
			return (idx >= 0 && idx < static_cast<int>(mWorlds.size())) ? mWorlds[static_cast<size_t>(idx)].dateText : std::string();
		});
		bindStringForCollection("local_worlds", "#local_worldfile_size", [this](int idx) {
			return (idx >= 0 && idx < static_cast<int>(mWorlds.size())) ? mWorlds[static_cast<size_t>(idx)].sizeText : std::string();
		});
		bindBoolForCollection("local_worlds", "#local_and_cloud_storage_visible", [](int) { return false; });
		bindBoolForCollection("local_worlds", "#local_only_storage_visible", [](int) { return true; });
		bindBoolForCollection("local_worlds", "#cloud_only_storage_visible", [](int) { return false; });

		// External servers
		bindBool("#servers_grid_visible", [this]() { return !mServerEntries.empty(); });
		bindJson("#servers_network_world_item_grid_dimension", [this]() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(mServerEntries.size()));
			return a;
		});
		bindStringForCollection("servers_network_worlds", "#network_world_header", [this](int idx) {
			return (idx >= 0 && idx < static_cast<int>(mServerEntries.size())) ? mServerEntries[static_cast<size_t>(idx)].name : std::string();
		});
		bindStringForCollection("servers_network_worlds", "#network_world_details", [this](int idx) {
			if (idx < 0 || idx >= static_cast<int>(mServerEntries.size())) return std::string();
			const auto& s = mServerEntries[static_cast<size_t>(idx)];
			return s.address + ":" + std::to_string(s.port);
		});
		bindStringForCollection("servers_network_worlds", "#network_world_player_count", [](int) { return std::string(); });
		bindBoolForCollection("servers_network_worlds", "#game_online", [](int) { return false; });
		bindBoolForCollection("servers_network_worlds", "#game_unavailable", [](int) { return false; });
		bindBoolForCollection("servers_network_worlds", "#game_offline", [](int) { return true; });

		// Suppress offline LAN/Friends/Realms spinners
		auto emptyGrid = []() {
			Json::Value a(Json::arrayValue); a.append(1); a.append(0); return a;
		};
		bindBool("#lan_grid_visible", []() { return false; });
		bindJson("#lan_network_world_item_grid_dimension", emptyGrid);
		bindBool("#friends_grid_visible", []() { return false; });
		bindJson("#friends_network_world_item_grid_dimension", emptyGrid);
		bindBool("#no_friends_grid_visible", [this]() { return mServerEntries.empty(); });
		bindBool("#multiplayer_privileges_blocked_visible", []() { return false; });
		bindString("#player_gamertag", [this]() {
			return (mCtx && mCtx->options && !mCtx->options->username.empty()) ? mCtx->options->username : std::string("Steve");
		});
		bindBool("#realm_label_visible", [this]() {
			return !(mCtx && mCtx->options && mCtx->options->hideRealmsTrial);
		});
		bindJson("#personal_realms_grid_dimension", emptyGrid);
		bindBool("#loading_personal_realms_grid_visible", []() { return false; });
		bindJson("#loading_personal_realms_grid_dimension", emptyGrid);
		bindBool("#realm_trial_button_visible", [this]() {
			return !(mCtx && mCtx->options && mCtx->options->hideRealmsTrial);
		});
		bindBool("#friends_realms_visible", []() { return false; });
		bindJson("#friend_realms_grid_dimension", emptyGrid);
		bindBool("#loading_friends_realms_grid_visible", []() { return false; });
		bindJson("#loading_friends_realms_grid_dimension", emptyGrid);
		bindBool("#no_friends_realms_visible", []() { return true; });
		bindBool("#realms_notification_button_visible", []() { return false; });
		bindBool("#realms_notification_button_invisible", []() { return true; });
		bindBool("#loading_bars_animation_visible", []() { return false; });

		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		});
		registerButtonClickHandler("button.menu_local_world_create", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openWorldTemplates(ctx); });
		});
		registerButtonClickHandler("button.menu_realm_world_create", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openCreateWorldUpsell(ctx, true); });
		});
		registerButtonClickHandler("button.menu_network_add_friend", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::Friends),
					static_cast<int>(XblSignInReturnTarget::PlayFriends));
			});
		});
		registerButtonClickHandler("button.menu_xbox_signin", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::General),
					static_cast<int>(XblSignInReturnTarget::PlayFriends));
			});
		});
		registerButtonClickHandler("button.menu_local_world_item", [this](UIControl& ctrl, UIPropertyBag&) {
			int idx = ctrl.inheritedCollectionIndex;
			if (idx < 0 || idx >= static_cast<int>(mWorlds.size()) || !mCtx) return;
			const auto sel = mWorlds[static_cast<size_t>(idx)];
			scheduleDeferredAction([ctx = mCtx, sel]() {
				ctx->activeWorldDir = sel.path;
				ctx->activeWorldName = sel.name;
				ctx->activeWorldSeed = sel.seed;
				ctx->isCreative = sel.isCreative;
				ctx->worldOpenRequested = true;
				ScreenFactory::openProgress(ctx);
			});
		});
		registerButtonClickHandler("button.menu_local_world_item_edit", [this](UIControl& ctrl, UIPropertyBag&) {
			int idx = ctrl.inheritedCollectionIndex;
			if (idx < 0 || idx >= static_cast<int>(mWorlds.size()) || !mCtx) return;
			std::string path = mWorlds[static_cast<size_t>(idx)].path;
			scheduleDeferredAction([ctx = mCtx, path]() { ScreenFactory::openEditWorld(ctx, path); });
		});
		registerButtonClickHandler("button.menu_network_add_external", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openAddExternalServer(ctx); });
		});
		registerButtonClickHandler("button.menu_network_server_world_edit", [this](UIControl& ctrl, UIPropertyBag&) {
			int idx = ctrl.inheritedCollectionIndex;
			if (idx < 0 || idx >= static_cast<int>(mServerEntries.size()) || !mCtx) return;
			int sid = mServerEntries[static_cast<size_t>(idx)].id;
			scheduleDeferredAction([ctx = mCtx, sid]() {
				ctx->setScreen(createAddExternalServerScene1021(sid));
			});
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		const char* tabName = (mDefaultTab == 1) ? "friends_navigation_tab_toggle" : "world_navigation_tab_toggle";
		if (UIControl* tab = tree.findControl(tabName)) {
			tree.setRadioToggleSelected(*tab);
		}
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		return true;
	}

private:
	struct ServerEntry {
		int id = 0;
		std::string name;
		std::string address;
		int port = 19132;
	};

	int mDefaultTab = 0;
	std::vector<LocalWorldSummary> mWorlds;
	ExternalServerFile mServers;
	std::vector<ServerEntry> mServerEntries;
};

// ============================================================================
// 3. AddExternalServerScreenController1021
// ============================================================================
class AddExternalServerScreenController1021 : public BedrockScreenController {
public:
	explicit AddExternalServerScreenController1021(int editId)
		: mEditId(editId)
		, mServers(".") {}

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$edit_mode"] = (mEditId >= 0);
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		mServers.load();
		if (mEditId >= 0) {
			auto info = mServers.getServerInfo(mEditId);
			mName = std::get<0>(info);
			mAddress = std::get<1>(info);
			mPort = std::to_string(std::get<2>(info));
		} else {
			mName.clear();
			mAddress.clear();
			mPort = "19132";
		}

		bindString("#title_text", [this]() {
			return I18n::get(mEditId >= 0 ? "addExternalServerScreen.editTitle" : "addExternalServerScreen.addTitle");
		});
		bindString("#name_text_box_content", [this]() { return mName; });
		bindString("#ip_text_box_content", [this]() { return mAddress; });
		bindString("#port_text_box_content", [this]() { return mPort; });
		bindBool("#text_box_enabled", []() { return true; });
		bindBool("#save_button_enabled", [this]() { return !mName.empty() && !mAddress.empty(); });
		bindBool("#save_button_disabled", [this]() { return mName.empty() || mAddress.empty(); });
		bindBool("#play_button_enabled", [this]() { return !mName.empty() && !mAddress.empty(); });
		bindBool("#play_button_disabled", [this]() { return mName.empty() || mAddress.empty(); });

		registerTextEditHandler("#name_text_box", [this](UIControl&, const std::string& t, bool) { mName = t; });
		registerTextEditHandler("#name_text_box_content", [this](UIControl&, const std::string& t, bool) { mName = t; });
		registerTextEditHandler("#ip_text_box", [this](UIControl&, const std::string& t, bool) { mAddress = t; });
		registerTextEditHandler("#ip_text_box_content", [this](UIControl&, const std::string& t, bool) { mAddress = t; });
		registerTextEditHandler("#port_text_box", [this](UIControl&, const std::string& t, bool) { mPort = t; });
		registerTextEditHandler("#port_text_box_content", [this](UIControl&, const std::string& t, bool) { mPort = t; });

		auto saveAndReturn = [this](UIControl&, UIPropertyBag&) {
			if (mName.empty() || mAddress.empty()) return;
			int portNum = 19132;
			try { portNum = std::max(1, std::min(65535, std::stoi(mPort))); } catch (...) {}
			if (mEditId >= 0) {
				mServers.editServer(mEditId, stripColons(mName), stripColons(mAddress), portNum);
			} else {
				mServers.addServer(stripColons(mName), stripColons(mAddress), portNum);
			}
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, false); });
		};
		registerButtonClickHandler("button.save_button", saveAndReturn);
		registerButtonClickHandler("button.play_button", saveAndReturn);
		registerButtonClickHandler("button.remove_button", [this](UIControl&, UIPropertyBag&) {
			if (mEditId >= 0) mServers.removeServer(mEditId);
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, false); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, false); });
		});
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, false); });
		return true;
	}

private:
	int mEditId = -1;
	ExternalServerFile mServers;
	std::string mName;
	std::string mAddress;
	std::string mPort = "19132";
};

// ============================================================================
// 4. SettingsScreenController1021 -> settings.screen_*
//    Covers Controls+Settings (Start/Pause), World Create, and World Edit.
// ============================================================================
enum class SettingsMode1021 {
	ControlsAndSettings,
	WorldControlsAndSettings,
	WorldCreate,
	WorldEdit
};

class SettingsScreenController1021 : public BedrockScreenController {
public:
	SettingsScreenController1021(SettingsMode1021 mode, const std::string& worldDir = "")
		: mMode(mode)
		, mWorldDir(worldDir) {}

	bool renderGameBehind() const override {
		return mMode == SettingsMode1021::WorldControlsAndSettings;
	}

	bool isPauseScreen() const override {
		return mMode == SettingsMode1021::WorldControlsAndSettings;
	}

	void addStaticScreenVars(Json::Value& vars) override {
		bool pregame = (mMode != SettingsMode1021::WorldControlsAndSettings);
		vars["$is_pregame"] = pregame;
		vars["$is_world_create"] = (mMode == SettingsMode1021::WorldCreate);
		vars["$is_world_edit"] = (mMode == SettingsMode1021::WorldEdit);
		vars["$is_template_create"] = false;
		vars["$is_mp_host"] = (mMode == SettingsMode1021::WorldControlsAndSettings);
		vars["$is_mp_client"] = false;
		vars["$non_config_realms_env"] = true;
		vars["$export_disabled"] = true;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		Options* opts = mCtx ? mCtx->options : nullptr;
		mThirdPersonMode = opts ? opts->getPlayerViewPerspective() : 0;

		// Load world state for Create / Edit / In-Game World settings
		if (mMode == SettingsMode1021::WorldCreate) {
			const auto& d = getWorldCreateDraft1021();
			mWorldName = d.name;
			mWorldSeed = d.seed;
			mWorldCreative = d.isCreative;
			mWorldDifficulty = d.difficulty;
			mAllowCheats = d.allowCheats;
			mAlwaysDay = d.alwaysDay;
			mWorldType = d.worldType;
			mMultiplayerGame = d.multiplayerGame;
			mServerVisible = d.serverVisible;
			mXboxLiveVisible = opts ? opts->xboxLiveVisible : d.xboxLiveVisible;
		} else if (mMode == SettingsMode1021::WorldEdit && !mWorldDir.empty()) {
			WorldMetadata meta;
			if (loadWorldMetadata(mWorldDir, meta)) {
				mWorldMeta = meta;
				mHasLoadedMeta = true;
				mWorldName = meta.name;
				mWorldSeed = std::to_string(meta.seed);
				mWorldCreative = meta.isCreative;
			} else {
				mWorldName = std::filesystem::path(mWorldDir).filename().string();
			}
			mWorldDifficulty = opts ? opts->difficulty : 2;
			mMultiplayerGame = opts ? opts->serverVisible : true;
			mServerVisible = opts ? opts->serverVisible : true;
			mXboxLiveVisible = opts ? opts->xboxLiveVisible : true;
		} else if (mMode == SettingsMode1021::WorldControlsAndSettings && mCtx) {
			mWorldName = mCtx->activeWorldName;
			mWorldSeed = std::to_string(mCtx->activeWorldSeed);
			mWorldCreative = mCtx->isCreative;
			mPlayerCreative = mCtx->isCreative;
			mWorldDifficulty = opts ? opts->difficulty : 2;
			mMultiplayerGame = opts ? opts->serverVisible : true;
			mServerVisible = opts ? opts->serverVisible : true;
			mXboxLiveVisible = opts ? opts->xboxLiveVisible : true;
		}

		// Titles
		bindString("#dialog_title", [this]() {
			if (mMode == SettingsMode1021::WorldCreate) return I18n::get("createWorldScreen.header.local");
			if (mMode == SettingsMode1021::WorldEdit) return I18n::get("createWorldScreen.header.editLocal");
			return I18n::get("menu.settings");
		});
		bindString("#section_title", [this]() {
			return I18n::exists(mSectionTitleKey) ? I18n::get(mSectionTitleKey) : mSectionTitleKey;
		});

		// Sidebar tab clicks update #section_title
		registerToggleChangeHandler("navigation_tab", [this](UIControl& ctrl, bool state) {
			if (state) {
				std::string pt = ctrl.propertyBag.getString("#panel_title", "");
				if (!pt.empty()) mSectionTitleKey = pt;
			}
		});

		// Profile bindings
		bindBool("#not_logged_in", []() { return true; });
		bindBool("#logged_in", []() { return false; });
		bindString("#player_name", [this]() {
			return (mCtx && mCtx->options) ? mCtx->options->username : std::string("Steve");
		});
		bindBool("#player_name_enabled", [this]() { return mMode != SettingsMode1021::WorldControlsAndSettings; });
		registerTextEditHandler("player_name_text_box", [this](UIControl&, const std::string& t, bool) {
			if (mCtx && mCtx->options && !t.empty()) {
				mCtx->options->username = t;
				mCtx->options->save("options.txt");
			}
		});
		registerTextEditHandler("#player_name", [this](UIControl&, const std::string& t, bool) {
			if (mCtx && mCtx->options && !t.empty()) {
				mCtx->options->username = t;
				mCtx->options->save("options.txt");
			}
		});
		bindBool("#allow_cellular_data", [this]() { return mCtx && mCtx->options && mCtx->options->allowCellularData; });
		bindBool("#allow_cellular_data_enabled", []() { return true; });
		registerToggleChangeHandler("#allow_cellular_data", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->allowCellularData = s;
		});
		registerButtonClickHandler("sign_in_button", [this](UIControl&, UIPropertyBag&) {
			bool fromPause = (mMode == SettingsMode1021::WorldControlsAndSettings);
			scheduleDeferredAction([ctx = mCtx, fromPause]() {
				ScreenFactory::openXblSignIn(ctx,
					static_cast<int>(XblSignInContext::General),
					static_cast<int>(fromPause ? XblSignInReturnTarget::SettingsPause : XblSignInReturnTarget::SettingsStart));
			});
		});
		registerButtonClickHandler("patch_notes_button", [this](UIControl&, UIPropertyBag&) {
			bool fromPause = (mMode == SettingsMode1021::WorldControlsAndSettings);
			scheduleDeferredAction([ctx = mCtx, fromPause]() {
				ScreenFactory::openPatchNotes(ctx, fromPause);
			});
		});

		// Video bindings
		bindFloat("#gui_scale", [this]() {
			if (!mCtx || !mCtx->options) return 0.33f;
			return static_cast<float>(std::max(1, std::min(4, mCtx->options->guiScale)) - 1) / 3.0f;
		});
		bindInt("#gui_scale_steps", []() { return 4; });
		bindBool("#gui_scale_enabled", []() { return true; });
		bindString("#gui_scale_slider_label", [this]() {
			int sc = (mCtx && mCtx->options) ? mCtx->options->guiScale : 2;
			return I18n::get("options.guiScale") + ": " + std::to_string(sc) + "x";
		});
		registerSliderChangeHandler("gui_scale", [this](UIControl&, float, int step) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::GUI_SCALE, step + 1);
		});

		bindFloat("#render_distance", [this]() {
			if (!mCtx || !mCtx->options) return 0.66f;
			return static_cast<float>(std::max(0, std::min(3, mCtx->options->renderDistance))) / 3.0f;
		});
		bindInt("#render_distance_steps", []() { return 4; });
		bindBool("#render_distance_enabled", []() { return true; });
		bindString("#render_distance_slider_label", [this]() {
			return (mCtx && mCtx->options) ? mCtx->options->getMessage(Options::Option::RENDER_DISTANCE) : std::string("Render Distance");
		});
		registerSliderChangeHandler("render_distance", [this](UIControl&, float, int step) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::RENDER_DISTANCE, step);
		});

		static float sGamma1021 = 0.5f;
		static float sFov1021 = 0.5f;

		bindFloat("#gamma", []() { return sGamma1021; });
		bindBool("#gamma_enabled", []() { return true; });
		bindString("#gamma_slider_label", []() {
			int pct = static_cast<int>(std::round(sGamma1021 * 100.0f));
			return I18n::get("options.gamma") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("gamma", [](UIControl&, float v, int) {
			sGamma1021 = std::max(0.0f, std::min(1.0f, v));
		});

		bindFloat("#field_of_view", []() { return sFov1021; });
		bindBool("#field_of_view_enabled", []() { return true; });
		bindString("#field_of_view_slider_label", []() {
			int deg = 30 + static_cast<int>(std::round(sFov1021 * 80.0f));
			return I18n::get("options.fov") + ": " + std::to_string(deg);
		});
		registerSliderChangeHandler("field_of_view", [](UIControl&, float v, int) {
			sFov1021 = std::max(0.0f, std::min(1.0f, v));
		});
		bindBool("#advanced_video_options", [this]() { return mCtx && mCtx->options && mCtx->options->advancedVideoOptions; });
		registerToggleChangeHandler("#advanced_video_options", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->advancedVideoOptions = s;
		});
		registerToggleChangeHandler("advanced_video_options", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->advancedVideoOptions = s;
		});
		bindBool("#show_msaa", []() { return true; });
		bindFloat("#msaa", [this]() {
			int lvl = (mCtx && mCtx->options) ? std::max(0, std::min(4, mCtx->options->msaaLevel)) : 0;
			return static_cast<float>(lvl) / 4.0f;
		});
		bindInt("#msaa_steps", []() { return 5; });
		bindBool("#msaa_enabled", []() { return true; });
		bindString("#msaa_slider_label", [this]() {
			static const int kMsaaVals[5] = { 1, 2, 4, 8, 16 };
			int lvl = (mCtx && mCtx->options) ? std::max(0, std::min(4, mCtx->options->msaaLevel)) : 0;
			std::string lbl = I18n::exists("options.msaa") ? I18n::get("options.msaa") : std::string("Anti-Aliasing");
			return lbl + ": " + std::to_string(kMsaaVals[lvl]);
		});
		registerSliderChangeHandler("msaa", [this](UIControl&, float, int step) {
			if (mCtx && mCtx->options) mCtx->options->msaaLevel = std::max(0, std::min(4, step));
		});
		bindBool("#show_texel_aa", []() { return true; });
		bindBool("#texel_aa", [this]() { return mCtx && mCtx->options && mCtx->options->texelAA; });
		bindBool("#texel_aa_enabled", []() { return true; });
		registerToggleChangeHandler("#texel_aa", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->texelAA = s;
		});
		bindBool("#limit_world_size", [this]() { return mCtx && mCtx->options && mCtx->options->limitWorldSize; });
		bindBool("#limit_world_size_enabled", []() { return true; });
		registerToggleChangeHandler("#limit_world_size", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->limitWorldSize = s;
		});

		bindBool("#view_bobbing", [this]() { return mCtx && mCtx->options && mCtx->options->viewBobbing; });
		bindBool("#view_bobbing_enabled", []() { return true; });
		registerToggleChangeHandler("#view_bobbing", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->viewBobbing = s; });

		bindBool("#graphics_toggle", [this]() { return mCtx && mCtx->options && mCtx->options->fancyGraphics; });
		bindBool("#graphics_toggle_enabled", []() { return true; });
		registerToggleChangeHandler("#graphics_toggle", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->fancyGraphics = s; });

		bindBool("#fancy_skies", [this]() { return mCtx && mCtx->options && mCtx->options->fancySkies; });
		bindBool("#fancy_skies_enabled", []() { return true; });
		registerToggleChangeHandler("#fancy_skies", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->fancySkies = s; });

		bindBool("#hide_gui", [this]() { return mCtx && mCtx->options && mCtx->options->hideGUI; });
		bindBool("#hide_gui_enabled", []() { return true; });
		registerToggleChangeHandler("#hide_gui", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->hideGUI = s; });

		// Third-person dropdown (0=First Person, 1=Third Person Back, 2=Third Person Front)
		bindBool("#third_person_dropdown_enabled", []() { return true; });
		bindString("#third_person_dropdown_toggle_label", [this]() {
			int mode = (mCtx && mCtx->options) ? mCtx->options->getPlayerViewPerspective() : mThirdPersonMode;
			if (mode == 1) return I18n::get("options.thirdperson.thirdpersonback");
			if (mode == 2) return I18n::get("options.thirdperson.thirdpersonfront");
			return I18n::get("options.thirdperson.firstperson");
		});
		bindBool("#thirdperson_radio_first", [this]() {
			int mode = (mCtx && mCtx->options) ? mCtx->options->getPlayerViewPerspective() : mThirdPersonMode;
			return mode == 0;
		});
		bindBool("#thirdperson_radio_third_back", [this]() {
			int mode = (mCtx && mCtx->options) ? mCtx->options->getPlayerViewPerspective() : mThirdPersonMode;
			return mode == 1;
		});
		bindBool("#thirdperson_radio_third_front", [this]() {
			int mode = (mCtx && mCtx->options) ? mCtx->options->getPlayerViewPerspective() : mThirdPersonMode;
			return mode == 2;
		});
		registerToggleChangeHandler("#thirdperson_radio_first", [this](UIControl&, bool s) {
			if (s) {
				mThirdPersonMode = 0;
				if (mCtx && mCtx->options) mCtx->options->setPlayerViewPerspective(0);
			}
		});
		registerToggleChangeHandler("#thirdperson_radio_third_back", [this](UIControl&, bool s) {
			if (s) {
				mThirdPersonMode = 1;
				if (mCtx && mCtx->options) mCtx->options->setPlayerViewPerspective(1);
			}
		});
		registerToggleChangeHandler("#thirdperson_radio_third_front", [this](UIControl&, bool s) {
			if (s) {
				mThirdPersonMode = 2;
				if (mCtx && mCtx->options) mCtx->options->setPlayerViewPerspective(2);
			}
		});

		// Native 1.0.2.1 UI Profile dropdown housing all 4 UI styles (Classic, Pocket, MCPE 0.8.1, PC)
		bindBool("#ui_profile_dropdown_enabled", []() { return true; });
		bindString("#ui_profile_dropdown_toggle_label", [this]() -> std::string {
			if (!mCtx || !mCtx->options) return I18n::get("options.uiprofile.pocket");
			int preset = mCtx->options->getUIStylePresetIndex();
			if (preset == 0) return "PC";
			if (preset == 1) return "MCPE 0.8.1";
			if (preset == 3) return I18n::get("options.uiprofile.classic");
			return I18n::get("options.uiprofile.pocket");
		});
		bindBool("#ui_profile_radio_classic", [this]() {
			return mCtx && mCtx->options && mCtx->options->getUIStylePresetIndex() == 3;
		});
		bindBool("#ui_profile_radio_pocket", [this]() {
			return !mCtx || !mCtx->options || mCtx->options->getUIStylePresetIndex() == 2;
		});
		bindBool("#ui_profile_radio_081", [this]() {
			return mCtx && mCtx->options && mCtx->options->getUIStylePresetIndex() == 1;
		});
		bindBool("#ui_profile_radio_pc", [this]() {
			return mCtx && mCtx->options && mCtx->options->getUIStylePresetIndex() == 0;
		});
		auto selectUiStylePreset = [this](int presetIdx) {
			if (!mCtx || !mCtx->options) return;
			if (mCtx->options->getUIStylePresetIndex() == presetIdx) return;
			mCtx->options->setUIStylePresetIndex(presetIdx);
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::refreshActiveScreenForUIMode(ctx); });
		};
		registerToggleChangeHandler("#ui_profile_radio_classic", [selectUiStylePreset](UIControl&, bool s) {
			if (s) selectUiStylePreset(3);
		});
		registerToggleChangeHandler("#ui_profile_radio_pocket", [selectUiStylePreset](UIControl&, bool s) {
			if (s) selectUiStylePreset(2);
		});
		registerToggleChangeHandler("#ui_profile_radio_081", [selectUiStylePreset](UIControl&, bool s) {
			if (s) selectUiStylePreset(1);
		});
		registerToggleChangeHandler("#ui_profile_radio_pc", [selectUiStylePreset](UIControl&, bool s) {
			if (s) selectUiStylePreset(0);
		});

		// Audio bindings
		bindFloat("#music_volume", [this]() { return (mCtx && mCtx->options) ? mCtx->options->musicVolume : 1.0f; });
		bindBool("#music_volume_enabled", []() { return true; });
		bindString("#music_volume_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->musicVolume : 1.0f) * 100.0f);
			return I18n::get("options.music") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("music_volume", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::MUSIC, v);
		});

		bindFloat("#sound_volume", [this]() { return (mCtx && mCtx->options) ? mCtx->options->soundVolume : 1.0f; });
		bindBool("#sound_volume_enabled", []() { return true; });
		bindString("#sound_volume_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->soundVolume : 1.0f) * 100.0f);
			return I18n::get("options.sound") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("sound_volume", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::SOUND, v);
		});
		bindBool("#enable_chat_text_to_speech", [this]() { return mCtx && mCtx->options && mCtx->options->chatTextToSpeech; });
		bindBool("#enable_chat_text_to_speech_enabled", []() { return true; });
		registerToggleChangeHandler("#enable_chat_text_to_speech", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->chatTextToSpeech = s;
		});

		// Controls (Keyboard & Mouse / Controller / Touch)
		bindFloat("#keyboard_mouse_sensitivity", [this]() { return (mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f; });
		bindBool("#keyboard_mouse_sensitivity_enabled", []() { return true; });
		bindString("#keyboard_mouse_sensitivity_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f) * 100.0f);
			return I18n::get("options.sensitivity") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("keyboard_mouse_sensitivity", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::SENSITIVITY, v);
		});
		bindFloat("#controller_sensitivity", [this]() { return (mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f; });
		bindBool("#controller_sensitivity_enabled", []() { return true; });
		bindString("#controller_sensitivity_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f) * 100.0f);
			return I18n::get("options.sensitivity") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("controller_sensitivity", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::SENSITIVITY, v);
		});
		bindBool("#vr_roll_turn_sensitivity_visible", []() { return false; });
		bindBool("#keyboard_mouse_invert_y_axis", [this]() { return mCtx && mCtx->options && mCtx->options->invertMouse; });
		bindBool("#keyboard_mouse_invert_y_axis_enabled", []() { return true; });
		registerToggleChangeHandler("#keyboard_mouse_invert_y_axis", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->invertMouse = s;
		});
		bindBool("#keyboard_mouse_autojump", [this]() { return mCtx && mCtx->options && mCtx->options->autoJump; });
		bindBool("#keyboard_mouse_autojump_enabled", []() { return true; });
		registerToggleChangeHandler("#keyboard_mouse_autojump", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->autoJump = s;
		});

		bindBool("#controller_invert_y_axis", [this]() { return mCtx && mCtx->options && mCtx->options->controllerInvertY; });
		bindBool("#controller_invert_y_axis_enabled", []() { return true; });
		registerToggleChangeHandler("#controller_invert_y_axis", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->controllerInvertY = s;
		});
		bindBool("#controller_autojump", [this]() { return mCtx && mCtx->options && mCtx->options->controllerAutoJump; });
		bindBool("#controller_autojump_enabled", []() { return true; });
		registerToggleChangeHandler("#controller_autojump", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->controllerAutoJump = s;
		});
		bindBool("#controller_vibration", [this]() { return mCtx && mCtx->options && mCtx->options->controllerVibration; });
		bindBool("#controller_vibration_enabled", []() { return true; });
		registerToggleChangeHandler("#controller_vibration", [this](UIControl&, bool s) {
			if (mCtx && mCtx->options) mCtx->options->controllerVibration = s;
		});

		// Keyboard & Gamepad keymapping grids
		bindJson("#keyboard_grid_dimension", []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(getKeyboardBindings1021().size()));
			return a;
		});
		bindStringForCollection("keyboard_collection", "#keymapping_name", [](int idx) {
			const auto& kb = getKeyboardBindings1021();
			if (idx < 0 || idx >= static_cast<int>(kb.size())) return std::string();
			return I18n::exists(kb[static_cast<size_t>(idx)].labelKey)
				? I18n::get(kb[static_cast<size_t>(idx)].labelKey)
				: kb[static_cast<size_t>(idx)].fallbackLabel;
		});
		bindStringForCollection("keyboard_collection", "#binding_button_text", [this](int idx) {
			const auto& kb = getKeyboardBindings1021();
			if (idx < 0 || idx >= static_cast<int>(kb.size())) return std::string();
			if (mListeningKeyboardIdx == idx) return std::string("> ... <");
			return kb[static_cast<size_t>(idx)].currentKey;
		});

		bindJson("#gamepad_grid_dimension", []() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(getGamepadBindings1021().size()));
			return a;
		});
		bindStringForCollection("gamepad_collection", "#keymapping_name", [](int idx) {
			const auto& gp = getGamepadBindings1021();
			if (idx < 0 || idx >= static_cast<int>(gp.size())) return std::string();
			return I18n::exists(gp[static_cast<size_t>(idx)].labelKey)
				? I18n::get(gp[static_cast<size_t>(idx)].labelKey)
				: gp[static_cast<size_t>(idx)].fallbackLabel;
		});
		bindStringForCollection("gamepad_collection", "#binding_button_text", [](int idx) {
			const auto& gp = getGamepadBindings1021();
			if (idx < 0 || idx >= static_cast<int>(gp.size())) return std::string();
			return gp[static_cast<size_t>(idx)].currentKey;
		});

		registerButtonClickHandler("button.binding_button", [this](UIControl& ctrl, UIPropertyBag& bag) {
			std::string col = bag.getString("#collection_name", ctrl.inheritedCollectionName);
			int idx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			if (col == "keyboard_collection" && idx >= 0 && idx < static_cast<int>(getKeyboardBindings1021().size())) {
				mListeningKeyboardIdx = (mListeningKeyboardIdx == idx) ? -1 : idx;
			}
		});
		registerButtonClickHandler("button.reset_binding", [this](UIControl& ctrl, UIPropertyBag& bag) {
			std::string col = bag.getString("#collection_name", ctrl.inheritedCollectionName);
			int idx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			if (col == "keyboard_collection") {
				auto& kb = getKeyboardBindings1021();
				if (idx >= 0 && idx < static_cast<int>(kb.size())) {
					kb[static_cast<size_t>(idx)].currentKey = kb[static_cast<size_t>(idx)].defaultKey;
					if (mListeningKeyboardIdx == idx) mListeningKeyboardIdx = -1;
				}
			} else if (col == "gamepad_collection") {
				auto& gp = getGamepadBindings1021();
				if (idx >= 0 && idx < static_cast<int>(gp.size())) {
					gp[static_cast<size_t>(idx)].currentKey = gp[static_cast<size_t>(idx)].defaultKey;
				}
			}
		});
		registerButtonClickHandler("button.reset_keyboard_bindings", [this](UIControl&, UIPropertyBag&) {
			mListeningKeyboardIdx = -1;
			for (auto& e : getKeyboardBindings1021()) e.currentKey = e.defaultKey;
		});
		registerButtonClickHandler("button.reset_gamepad_bindings", [](UIControl&, UIPropertyBag&) {
			for (auto& e : getGamepadBindings1021()) e.currentKey = e.defaultKey;
		});

		bindFloat("#touch_sensitivity", [this]() { return (mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f; });
		bindBool("#touch_sensitivity_enabled", []() { return true; });
		bindString("#touch_sensitivity_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->sensitivity : 0.5f) * 100.0f);
			return I18n::get("options.sensitivity") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("touch_sensitivity", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::SENSITIVITY, v);
		});
		bindFloat("#button_size", [this]() { return (mCtx && mCtx->options) ? mCtx->options->dpadSize : 0.5f; });
		bindBool("#button_size_enabled", []() { return true; });
		bindString("#button_size_slider_label", [this]() {
			int pct = static_cast<int>(((mCtx && mCtx->options) ? mCtx->options->dpadSize : 0.5f) * 100.0f);
			return I18n::get("options.buttonSize") + ": " + std::to_string(pct) + "%";
		});
		registerSliderChangeHandler("button_size", [this](UIControl&, float v, int) {
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::PIXELS_PER_MILLIMETER, v);
		});
		bindBool("#touch_invert_y_axis", [this]() { return mCtx && mCtx->options && mCtx->options->invertMouse; });
		bindBool("#touch_invert_y_axis_enabled", []() { return true; });
		registerToggleChangeHandler("#touch_invert_y_axis", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->invertMouse = s; });
		bindBool("#touch_autojump", [this]() { return mCtx && mCtx->options && mCtx->options->autoJump; });
		bindBool("#touch_autojump_enabled", []() { return true; });
		registerToggleChangeHandler("#touch_autojump", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->autoJump = s; });
		bindBool("#left_handed", [this]() { return mCtx && mCtx->options && mCtx->options->leftHanded; });
		bindBool("#left_handed_enabled", []() { return true; });
		registerToggleChangeHandler("#left_handed", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->leftHanded = s; });
		bindBool("#split_controls", [this]() { return mCtx && mCtx->options && mCtx->options->useTouchJoypad; });
		bindBool("#split_controls_enabled", []() { return true; });
		registerToggleChangeHandler("#split_controls", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->useTouchJoypad = s; });
		bindBool("#touch_vibration", [this]() { return mCtx && mCtx->options && mCtx->options->destroyVibration; });
		bindBool("#touch_vibration_enabled", []() { return true; });
		registerToggleChangeHandler("#touch_vibration", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->destroyVibration = s; });
		bindBool("#swap_jump_and_sneak", [this]() { return mCtx && mCtx->options && mCtx->options->swapJumpAndSneak; });
		bindBool("#swap_jump_and_sneak_enabled", []() { return true; });
		registerToggleChangeHandler("#swap_jump_and_sneak", [this](UIControl&, bool s) { if (mCtx && mCtx->options) mCtx->options->swapJumpAndSneak = s; });

		// Language grid (Pre-game)
		const auto& locales = I18n::getSupportedLocales();
		bindJson("#language_grid_dimension", [&locales]() {
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(locales.size()));
			return a;
		});
		bindStringForCollection("languages", "#language_description", [](int idx) {
			const auto& locs = I18n::getSupportedLocales();
			if (idx < 0 || idx >= static_cast<int>(locs.size())) return std::string();
			return locs[static_cast<size_t>(idx)]->getDisplayName();
		});
		bindBoolForCollection("languages", "#language_initial_selected", [](int idx) {
			const auto& locs = I18n::getSupportedLocales();
			const Localization* cur = I18n::getCurrentLanguage();
			if (!cur || idx < 0 || idx >= static_cast<int>(locs.size())) return false;
			return locs[static_cast<size_t>(idx)].get() == cur;
		});
		registerToggleChangeHandler("languages", [this](UIControl& ctrl, bool state) {
			if (!state) return;
			const auto& locs = I18n::getSupportedLocales();
			int idx = ctrl.inheritedCollectionIndex;
			if (idx < 0 || idx >= static_cast<int>(locs.size())) return;
			std::string code = locs[static_cast<size_t>(idx)]->getFullLanguageCode();
			I18n::chooseLanguage(code);
			if (mCtx && mCtx->options) {
				mCtx->options->language = code;
			}
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::refreshActiveScreenForUIMode(ctx); });
		});

		// World Create / Edit / In-Game Game Section bindings
		bindBool("#achievment_warning_visible", [this]() { return mWorldCreative || mAllowCheats; });
		bindString("#achievement_warning_text", []() {
			if (I18n::exists("createWorldScreen.achievementsDisabled")) {
				return I18n::get("createWorldScreen.achievementsDisabled");
			}
			return std::string("Achievements cannot be earned in this world with Creative or Cheats enabled.");
		});
		bindString("#world_name", [this]() { return mWorldName; });
		bindBool("#world_name_enabled", [this]() { return mMode != SettingsMode1021::WorldControlsAndSettings; });
		registerTextEditHandler("world_name_text_box", [this](UIControl&, const std::string& t, bool) { mWorldName = t; });
		registerTextEditHandler("#world_name", [this](UIControl&, const std::string& t, bool) { mWorldName = t; });

		bindBool("#world_game_mode_dropdown_enabled", []() { return true; });
		bindString("#world_game_mode_dropdown_toggle_label", [this]() {
			return I18n::get(mWorldCreative ? "createWorldScreen.gameMode.creative" : "createWorldScreen.gameMode.survival");
		});
		bindBool("#world_game_mode_radio_survival", [this]() { return !mWorldCreative; });
		bindBool("#world_game_mode_radio_creative", [this]() { return mWorldCreative; });
		registerToggleChangeHandler("#world_game_mode_radio_survival", [this](UIControl&, bool s) {
			if (s) {
				mWorldCreative = false;
				if (mMode == SettingsMode1021::WorldControlsAndSettings && mCtx) {
					mCtx->isCreative = false;
					mPlayerCreative = false;
				}
			}
		});
		registerToggleChangeHandler("#world_game_mode_radio_creative", [this](UIControl&, bool s) {
			if (s) {
				mWorldCreative = true;
				if (mMode == SettingsMode1021::WorldControlsAndSettings && mCtx) {
					mCtx->isCreative = true;
					mPlayerCreative = true;
				}
			}
		});
		bindBool("#player_game_mode_dropdown_visible", [this]() { return mMode == SettingsMode1021::WorldControlsAndSettings; });
		bindBool("#player_game_mode_dropdown_enabled", []() { return true; });
		bindString("#player_game_mode_dropdown_toggle_label", [this]() {
			return I18n::get(mPlayerCreative ? "createWorldScreen.gameMode.creative" : "createWorldScreen.gameMode.survival");
		});
		bindBool("#player_game_mode_radio_survival", [this]() { return !mPlayerCreative; });
		bindBool("#player_game_mode_radio_creative", [this]() { return mPlayerCreative; });
		registerToggleChangeHandler("#player_game_mode_radio_survival", [this](UIControl&, bool s) {
			if (s) {
				mPlayerCreative = false;
				if (mCtx) mCtx->isCreative = false;
			}
		});
		registerToggleChangeHandler("#player_game_mode_radio_creative", [this](UIControl&, bool s) {
			if (s) {
				mPlayerCreative = true;
				if (mCtx) mCtx->isCreative = true;
			}
		});

		bindBool("#world_difficulty_dropdown_enabled", []() { return true; });
		bindString("#world_difficulty_dropdown_toggle_label", [this]() {
			static const char* kKeys[4] = { "options.difficulty.peaceful", "options.difficulty.easy", "options.difficulty.normal", "options.difficulty.hard" };
			int d = std::max(0, std::min(3, mWorldDifficulty));
			return I18n::get(kKeys[d]);
		});
		bindBool("#world_difficulty_radio_peaceful", [this]() { return mWorldDifficulty == 0; });
		bindBool("#world_difficulty_radio_easy", [this]() { return mWorldDifficulty == 1; });
		bindBool("#world_difficulty_radio_normal", [this]() { return mWorldDifficulty == 2; });
		bindBool("#world_difficulty_radio_hard", [this]() { return mWorldDifficulty == 3; });
		auto setDiff = [this](int d) {
			mWorldDifficulty = d;
			if (mCtx && mCtx->options) mCtx->options->set(Options::Option::DIFFICULTY, d);
		};
		registerToggleChangeHandler("#world_difficulty_radio_peaceful", [setDiff](UIControl&, bool s) { if (s) setDiff(0); });
		registerToggleChangeHandler("#world_difficulty_radio_easy", [setDiff](UIControl&, bool s) { if (s) setDiff(1); });
		registerToggleChangeHandler("#world_difficulty_radio_normal", [setDiff](UIControl&, bool s) { if (s) setDiff(2); });
		registerToggleChangeHandler("#world_difficulty_radio_hard", [setDiff](UIControl&, bool s) { if (s) setDiff(3); });

		bindBool("#allow_cheats", [this]() { return mAllowCheats; });
		bindBool("#allow_cheats_enabled", []() { return true; });
		registerToggleChangeHandler("#allow_cheats", [this](UIControl&, bool s) { mAllowCheats = s; });
		bindBool("#always_day", [this]() { return mAlwaysDay; });
		bindBool("#always_day_enabled", []() { return true; });
		registerToggleChangeHandler("#always_day", [this](UIControl&, bool s) { mAlwaysDay = s; });

		bindString("#world_seed", [this]() { return mWorldSeed; });
		bindBool("#world_seed_enabled", [this]() { return mMode == SettingsMode1021::WorldCreate; });
		registerTextEditHandler("world_seed_text_box", [this](UIControl&, const std::string& t, bool) { mWorldSeed = t; });
		registerTextEditHandler("#world_seed", [this](UIControl&, const std::string& t, bool) { mWorldSeed = t; });
		registerButtonClickHandler("choose_ugc_level_seed", [this](UIControl&, UIPropertyBag&) {
			saveDraftForSeedPicker();
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openSeedPicker(ctx); });
		});

		bindBool("#show_world_type_options", [this]() { return mMode == SettingsMode1021::WorldCreate; });
		bindBool("#world_type_dropdown_enabled", [this]() { return mMode == SettingsMode1021::WorldCreate; });
		bindString("#world_type_dropdown_toggle_label", [this]() {
			if (mWorldType == 0) return I18n::get("generator.flat");
			if (mWorldType == 2) return I18n::get("generator.old");
			return I18n::get("generator.infinite");
		});
		bindBool("#world_type_radio_flat", [this]() { return mWorldType == 0; });
		bindBool("#world_type_radio_infinite", [this]() { return mWorldType == 1; });
		bindBool("#world_type_radio_old", [this]() { return mWorldType == 2; });
		registerToggleChangeHandler("#world_type_radio_flat", [this](UIControl&, bool s) { if (s) mWorldType = 0; });
		registerToggleChangeHandler("#world_type_radio_infinite", [this](UIControl&, bool s) { if (s) mWorldType = 1; });
		registerToggleChangeHandler("#world_type_radio_old", [this](UIControl&, bool s) { if (s) mWorldType = 2; });
		bindBool("#show_convert_to_infinite_button", []() { return false; });

		bindBool("#multiplayer_game", [this]() { return mMultiplayerGame; });
		bindBool("#multiplayer_game_enabled", []() { return true; });
		registerToggleChangeHandler("#multiplayer_game", [this](UIControl&, bool s) {
			mMultiplayerGame = s;
			if (!s) {
				mServerVisible = false;
				mXboxLiveVisible = false;
				if (mCtx && mCtx->options) {
					mCtx->options->serverVisible = false;
					mCtx->options->xboxLiveVisible = false;
				}
			}
		});
		bindBool("#can_be_xboxlive_visible", []() { return true; });
		bindBool("#xboxlive_visible", [this]() { return mMultiplayerGame && mXboxLiveVisible; });
		bindBool("#xboxlive_visibility_enabled", [this]() { return mMultiplayerGame; });
		registerToggleChangeHandler("#xboxlive_visible", [this](UIControl&, bool s) {
			mXboxLiveVisible = s;
			if (mCtx && mCtx->options) mCtx->options->xboxLiveVisible = s;
		});
		bindBool("#server_visible", [this]() { return mMultiplayerGame && mServerVisible; });
		bindBool("#server_visibility_enabled", [this]() { return mMultiplayerGame; });
		bindBool("#can_be_server_visible", []() { return true; });

		// Global Resources, Level Resource Packs, and Behavior Packs sidebar & card icons (1.0.2.1 pack_icon.png)
		static const std::string kResPackIcon = "textures/gui/pack_icons/vanilla_resource_pack.png";
		static const std::string kBehPackIcon = "textures/gui/pack_icons/vanilla_behavior_pack.png";
		bindString("#cycling_icon_path_global", []() { return kResPackIcon; });
		bindString("#cycling_icon_zip_global", []() { return std::string(); });
		bindString("#cycling_icon_file_system_global", []() { return std::string(); });
		bindString("#cycling_icon_path_level", []() { return kResPackIcon; });
		bindString("#cycling_icon_zip_level", []() { return std::string(); });
		bindString("#cycling_icon_file_system_level", []() { return std::string(); });
		bindString("#cycling_icon_path_addon", []() { return kBehPackIcon; });
		bindString("#cycling_icon_zip_addon", []() { return std::string(); });
		bindString("#cycling_icon_file_system_addon", []() { return std::string(); });

		bindString("#default_item_texture_global", []() { return kResPackIcon; });
		bindString("#default_item_file_system_global", []() { return std::string(); });
		bindString("#default_item_texture_level", []() { return kResPackIcon; });
		bindString("#default_item_file_system_level", []() { return std::string(); });
		bindString("#default_item_texture_addon", []() { return kBehPackIcon; });
		bindString("#default_item_file_system_addon", []() { return std::string(); });

		bindBool("#force_user_agreement_level", []() { return false; });
		bindBool("#force_user_agreement_level_enabled", []() { return true; });
		bindString("#total_size_binding_global", []() { return std::string("0.0 MB"); });
		bindString("#total_size_binding_level", []() { return std::string("0.0 MB"); });
		bindString("#total_size_binding_addon", []() { return std::string("0.0 MB"); });

		struct BuiltinPackInfo { const char* name; const char* desc; const char* icon; const char* size; };
		static const BuiltinPackInfo kAvailResourcePacks[] = {
			{ "Festive Mash-up 2016", "Festive textures and winter wonderland style.", "textures/gui/pack_icons/festivemashup2016.png", "4.2 MB" },
			{ "Plastic Texture Pack", "Simple, colorful, and vibrant plastic textures.", "textures/gui/pack_icons/plastic.png", "1.4 MB" },
			{ "Natural Texture Pack", "Realistic and natural look for your Minecraft worlds.", "textures/gui/pack_icons/natural.png", "3.1 MB" },
			{ "Cartoon Texture Pack", "Googly eyes and vibrant cartoon textures.", "textures/gui/pack_icons/cartoon.png", "2.6 MB" },
			{ "City Texture Pack", "Modern urban textures for city builders.", "textures/gui/pack_icons/city.png", "2.9 MB" },
			{ "Fantasy Texture Pack", "Medieval fantasy style textures.", "textures/gui/pack_icons/fantasy.png", "3.4 MB" }
		};
		const int kAvailResCount = static_cast<int>(sizeof(kAvailResourcePacks) / sizeof(kAvailResourcePacks[0]));

		auto emptyDim = []() {
			Json::Value a(Json::arrayValue); a.append(1); a.append(0); return a;
		};
		auto resAvailDim = [kAvailResCount]() {
			Json::Value a(Json::arrayValue); a.append(1); a.append(kAvailResCount); return a;
		};
		bindJson("#selected_grid_dimensions_global", emptyDim);
		bindJson("#invalid_grid_dimensions_global", emptyDim);
		bindJson("#available_grid_dimensions_global", resAvailDim);
		bindJson("#selected_grid_dimensions_level", emptyDim);
		bindJson("#invalid_grid_dimensions_level", emptyDim);
		bindJson("#available_grid_dimensions_level", resAvailDim);
		bindJson("#selected_grid_dimensions_addon", emptyDim);
		bindJson("#invalid_grid_dimensions_addon", emptyDim);
		bindJson("#available_grid_dimensions_addon", emptyDim);

		for (const char* col : { "#available_pack_items_global", "#available_pack_items_level" }) {
			bindStringForCollection(col, "#icon_path", [kAvailResCount](int idx) {
				if (idx < 0 || idx >= kAvailResCount) return kResPackIcon;
				return std::string(kAvailResourcePacks[idx].icon);
			});
			bindStringForCollection(col, "#icon_zip", [](int) { return std::string(); });
			bindStringForCollection(col, "#icon_file_system", [](int) { return std::string(); });
			bindStringForCollection(col, "#name", [kAvailResCount](int idx) {
				if (idx < 0 || idx >= kAvailResCount) return std::string();
				return std::string(kAvailResourcePacks[idx].name);
			});
			bindStringForCollection(col, "#description", [kAvailResCount](int idx) {
				if (idx < 0 || idx >= kAvailResCount) return std::string();
				return std::string(kAvailResourcePacks[idx].desc);
			});
			bindStringForCollection(col, "#size", [kAvailResCount](int idx) {
				if (idx < 0 || idx >= kAvailResCount) return std::string();
				return std::string(kAvailResourcePacks[idx].size);
			});
			bindBoolForCollection(col, "#is_selected", [](int) { return false; });
			bindBoolForCollection(col, "#is_not_selected", [](int) { return true; });
			bindBoolForCollection(col, "#show_description", [](int) { return true; });
			bindBoolForCollection(col, "#is_premium_locked", [](int) { return false; });
			bindBoolForCollection(col, "#is_premium_unlocked", [](int) { return true; });
			bindBoolForCollection(col, "#direction_button_visible", [](int) { return false; });
			bindBoolForCollection(col, "#can_move", [](int) { return false; });
			bindBoolForCollection(col, "#can_sort_up", [](int) { return false; });
			bindBoolForCollection(col, "#can_sort_down", [](int) { return false; });
			bindBoolForCollection(col, "#has_errors", [](int) { return false; });
		}
		registerToggleChangeHandler("#server_visible", [this](UIControl&, bool s) {
			mServerVisible = s;
			if (mCtx && mCtx->options) mCtx->options->serverVisible = s;
		});

		// Create / Play / Delete world actions
		registerButtonClickHandler("create_world_button", [this](UIControl&, UIPropertyBag&) {
			if (!mCtx) return;
			std::string displayName = mWorldName.empty() ? "My World" : mWorldName;
			int64_t seed = parseSeedString(mWorldSeed);
			std::string folder = sanitizeWorldFolderName(displayName);
			std::string worldDir = "./worlds/" + folder;
			std::error_code ec;
			int suffix = 1;
			while (std::filesystem::exists(worldDir, ec)) {
				worldDir = "./worlds/" + folder + "_" + std::to_string(suffix++);
			}
			std::filesystem::create_directories(worldDir, ec);
			WorldMetadata meta;
			meta.name = displayName;
			meta.seed = seed;
			meta.isCreative = mWorldCreative;
			meta.worldTime = 1000;
			saveWorldMetadata(worldDir, meta);

			scheduleDeferredAction([ctx = mCtx, worldDir, displayName, seed, creative = mWorldCreative]() {
				ctx->activeWorldDir = worldDir;
				ctx->activeWorldName = displayName;
				ctx->activeWorldSeed = seed;
				ctx->isCreative = creative;
				ctx->resetSurvivalStats();
				ctx->resetXp();
				ctx->respawnRequested = true;
				ctx->worldOpenRequested = true;
				ScreenFactory::openProgress(ctx);
			});
		});

		registerButtonClickHandler("play_world_button", [this](UIControl&, UIPropertyBag&) {
			saveEditedWorldMetadata();
			if (!mCtx || mWorldDir.empty()) return;
			scheduleDeferredAction([ctx = mCtx, dir = mWorldDir, name = mWorldName, seed = mWorldMeta.seed, creative = mWorldCreative]() {
				ctx->activeWorldDir = dir;
				ctx->activeWorldName = name.empty() ? "My World" : name;
				ctx->activeWorldSeed = seed;
				ctx->isCreative = creative;
				ctx->worldOpenRequested = true;
				ScreenFactory::openProgress(ctx);
			});
		});

		registerButtonClickHandler("delete_world_button", [this](UIControl&, UIPropertyBag&) {
			if (!mCtx || mWorldDir.empty() || mWorldDir == "./restore") return;
			std::error_code ec;
			std::filesystem::remove_all(mWorldDir, ec);
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		});

		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			handleExit();
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		// Extend the original 1.0.2.1 UI Profile dropdown with MCPE 0.8.1 and PC options
		// by cloning its native radio_with_label row template (no custom UIStyleBar injection).
		if (UIControl* uiProfDd = tree.findControl("ui_profile_dropdown")) {
			UIControl* ddContent = uiProfDd->parent ? uiProfDd->parent->findChildByName("dropdown_content", false) : nullptr;
			UIControl* templateRow = ddContent ? ddContent->findChildByName("radio_with_label", true) : nullptr;
			UIControl* radioGroup = templateRow ? templateRow->parent : nullptr;
			if (radioGroup && templateRow) {
				auto appendProfileRadio = [&](const std::string& rowName, const std::string& bindingName, const std::string& labelText) {
					auto row = templateRow->cloneSubtree(radioGroup, rowName, "", -1);
					std::vector<UIControl*> st = { row.get() };
					while (!st.empty()) {
						UIControl* n = st.back(); st.pop_back();
						if (!n) continue;
						if (n->type == UIControlType::Toggle) {
							n->toggleStateBinding = bindingName;
							n->toggleName = bindingName;
							n->toggleState = false;
							n->propertyBag.set("#toggle_state", Json::Value(false));
							for (auto& b : n->bindings) {
								if (b.bindingName == "#ui_profile_radio_classic") {
									b.bindingName = bindingName;
									b.evaluatedOnce = false;
								}
							}
							n->updateVisualStateChildren();
						} else if (n->type == UIControlType::Label) {
							n->text = labelText;
							n->rawTextTemplate = labelText;
							n->localize = false;
						}
						for (auto& ch : n->children) if (ch) st.push_back(ch.get());
					}
					radioGroup->children.push_back(std::move(row));
				};
				appendProfileRadio("ui_profile_radio_081_row", "#ui_profile_radio_081", "MCPE 0.8.1");
				appendProfileRadio("ui_profile_radio_pc_row", "#ui_profile_radio_pc", "PC");
				tree.mControlIndexDirty = true;
			}
		}

		// Fix world_section create button text ($button_label_text vs $button_text in vanilla JSON)
		if (mMode == SettingsMode1021::WorldCreate) {
			if (UIControl* btn = tree.findControl("create_or_play_button")) {
				if (UIControl* lbl = btn->findChildByName("button_label", true)) {
					lbl->text = I18n::get("createWorldScreen.create");
				}
			}
		}

		// Select initial valid tab matching authentic Android 1.0.2.1 sidebar order
		const char* initTab = "keyboard_and_mouse_button";
		if (mMode == SettingsMode1021::WorldCreate ||
		    mMode == SettingsMode1021::WorldEdit ||
		    mMode == SettingsMode1021::WorldControlsAndSettings) {
			initTab = "game_button";
		}
		if (UIControl* tab = tree.findControl(initTab)) {
			tree.setRadioToggleSelected(*tab);
			std::string pt = tab->propertyBag.getString("#panel_title", "");
			if (!pt.empty()) mSectionTitleKey = pt;
		}
		mTree = &tree;
		tree.rebuildControlIndex();
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (mTree && mTree->root) {
			// Always keep section header title synced with whichever sidebar navigation_tab is active
			std::vector<UIControl*> st = { mTree->root.get() };
			while (!st.empty()) {
				UIControl* n = st.back(); st.pop_back();
				if (!n) continue;
				if ((n->type == UIControlType::Toggle || n->type == UIControlType::Tab) &&
				    n->toggleName == "navigation_tab" && n->toggleState) {
					std::string pt = n->propertyBag.getString("#panel_title", "");
					if (!pt.empty()) mSectionTitleKey = pt;
					break;
				}
				for (auto& ch : n->children) if (ch) st.push_back(ch.get());
			}
		}
	}

	bool handleKeyPressed(int key) override {
		if (mListeningKeyboardIdx >= 0) {
			if (key == GLFW_KEY_ESCAPE) {
				mListeningKeyboardIdx = -1;
				return true;
			}
			auto& kb = getKeyboardBindings1021();
			if (mListeningKeyboardIdx < static_cast<int>(kb.size())) {
				kb[static_cast<size_t>(mListeningKeyboardIdx)].currentKey = glfwKeyToLabel1021(key);
			}
			mListeningKeyboardIdx = -1;
			return true;
		}
		return false;
	}

	void onLeave() override {
		if (mCtx && mCtx->options) {
			mCtx->options->save("options.txt");
		}
	}

	bool handleBackPressed() override {
		if (mListeningKeyboardIdx >= 0) {
			mListeningKeyboardIdx = -1;
			return true;
		}
		handleExit();
		return true;
	}

private:
	void saveDraftForSeedPicker() {
		auto& d = getWorldCreateDraft1021();
		d.name = mWorldName;
		d.seed = mWorldSeed;
		d.isCreative = mWorldCreative;
		d.difficulty = mWorldDifficulty;
		d.allowCheats = mAllowCheats;
		d.alwaysDay = mAlwaysDay;
		d.worldType = mWorldType;
		d.multiplayerGame = mMultiplayerGame;
		d.serverVisible = mServerVisible;
		d.xboxLiveVisible = mXboxLiveVisible;
	}

	void saveEditedWorldMetadata() {
		if (mMode != SettingsMode1021::WorldEdit || mWorldDir.empty()) return;
		WorldMetadata meta = mHasLoadedMeta ? mWorldMeta : WorldMetadata{};
		if (!mWorldName.empty()) meta.name = mWorldName;
		meta.isCreative = mWorldCreative;
		saveWorldMetadata(mWorldDir, meta);
	}

	void handleExit() {
		if (mCtx && mCtx->options) {
			mCtx->options->save("options.txt");
		}
		if (mMode == SettingsMode1021::WorldEdit) {
			saveEditedWorldMetadata();
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		} else if (mMode == SettingsMode1021::WorldCreate) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPlay(ctx, true); });
		} else if (mMode == SettingsMode1021::WorldControlsAndSettings) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openPause(ctx); });
		} else {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		}
	}

	SettingsMode1021 mMode;
	std::string mWorldDir;
	WorldMetadata mWorldMeta;
	bool mHasLoadedMeta = false;
	std::string mWorldName = "My World";
	std::string mWorldSeed;
	bool mWorldCreative = false;
	bool mPlayerCreative = false;
	int mWorldDifficulty = 2;
	bool mAllowCheats = false;
	bool mAlwaysDay = false;
	int mWorldType = 1;
	bool mMultiplayerGame = true;
	bool mServerVisible = true;
	bool mXboxLiveVisible = true;
	int mListeningKeyboardIdx = -1;
	int mThirdPersonMode = 0;
	VisualTree* mTree = nullptr;
	std::string mSectionTitleKey = "options.keyboardAndMouseSettings";
};

// ============================================================================
// 5. PauseScreenController1021 -> pause.pause_screen
// ============================================================================
class PauseScreenController1021 : public BedrockScreenController {
public:
	bool renderGameBehind() const override { return true; }
	bool isPauseScreen() const override { return true; }

	void addStaticScreenVars(Json::Value& vars) override {
		// Authentic Android 1.0.2.1 4-button layout (Resume, Settings, Achievements, Save & Quit)
		vars["$achievements_ignored"] = false;
	}

	void onTreeBuilt(VisualTree& tree) override {
		// Fix Pause Menu logo sizing & panel height across all guiScales (1..4):
		// 1. Preserve exact 274x63 (22.993%x) pixel aspect ratio of title.png crop instead of squashed 21.769%x.
		// 2. Cap logo cleanly at 220x50.6 (80% of left pane) so it never collides with edges at 427x240.
		// 3. Cap pause_logo_panel height to 50.6px so it never bloats to 106-176px dead vertical space at guiScale=2.
		if (UIControl* logoPanel = tree.findControl("pause_logo_panel")) {
			logoPanel->sizeY = UISizeAxis::parse(Json::Value("18.4%x"), false);
			logoPanel->hasMaxSize = true;
			logoPanel->maxSizeX = UISizeAxis::parse(Json::Value("100%"), true);
			logoPanel->maxSizeY = UISizeAxis::parse(Json::Value(50.6), false);
		}
		if (UIControl* logo = tree.findControl("logo")) {
			logo->sizeX = UISizeAxis::parse(Json::Value("80%"), true);
			logo->sizeY = UISizeAxis::parse(Json::Value("22.993%x"), false);
			logo->hasMaxSize = true;
			logo->maxSizeX = UISizeAxis::parse(Json::Value(220), false);
			logo->maxSizeY = UISizeAxis::parse(Json::Value("22.993%x"), false);
		}
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);

		bindBool("#is_full_version", []() { return true; });
		bindBool("#achievements_visible", []() { return true; });
		bindBool("#invite_button_visible", []() { return true; });
		bindBool("#is_trial_version", []() { return false; });
		bindString("#ip_address_text", []() { return std::string(); });

		bindJson("#players_grid_dimension", []() {
			Json::Value a(Json::arrayValue); a.append(1); a.append(1); return a;
		});
		bindStringForCollection("players_collection", "#gamertag", [this](int) {
			return (mCtx && mCtx->options) ? mCtx->options->username : std::string("Steve");
		});
		bindBoolForCollection("players_collection", "#button_enabled", [](int) { return false; });
		bindBoolForCollection("players_collection", "#button_disabled", [](int) { return true; });
		bindBoolForCollection("players_collection", "#local_icon_visible", [](int) { return true; });
		bindBoolForCollection("players_collection", "#gamerpic_visible", [](int) { return false; });

		registerButtonClickHandler("button.menu_continue", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		});
		registerButtonClickHandler("button.menu_settings", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openOptions(ctx, true); });
		});
		registerButtonClickHandler("button.menu_quit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->quitToTitle(); });
		});
		registerButtonClickHandler("button.menu_achievements", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openAchievements(ctx, true); });
		});
		registerButtonClickHandler("button.menu_invite_players", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openInvite(ctx); });
		});
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { if (ctx) ctx->resumeGame(); });
		return true;
	}
};

// ============================================================================
// 6. SkinPickerScreenController1021 -> skin_picker.skin_picker_screen
// ============================================================================
struct SkinEntry1021 {
	std::string id;
	std::string name;
	std::string texture;
	bool slim = false;
};

struct SkinPack1021 {
	std::string id;
	std::string name;
	std::vector<SkinEntry1021> skins;
};

struct SkinCatalog1021 {
	std::vector<SkinEntry1021> defaultSkins;
	std::vector<SkinPack1021> packs;
};

const SkinCatalog1021& getSkinCatalog1021() {
	static SkinCatalog1021 sCat;
	static bool sLoaded = false;
	if (!sLoaded) {
		sLoaded = true;
		std::string path = UIDefRepository::resolve1021AssetPath("skinpacks/catalog.json");
		std::ifstream f(path, std::ios::binary);
		if (f.is_open()) {
			std::ostringstream ss;
			ss << f.rdbuf();
			std::string doc = ss.str();
			if (doc.size() >= 3 &&
			    static_cast<unsigned char>(doc[0]) == 0xEF &&
			    static_cast<unsigned char>(doc[1]) == 0xBB &&
			    static_cast<unsigned char>(doc[2]) == 0xBF) {
				doc.erase(0, 3);
			}
			Json::Value root;
			Json::Reader reader(Json::Features::all());
			if (reader.parse(doc, root, false) && root.isObject()) {
				const Json::Value& defs = root["default_skins"];
				if (defs.isArray()) {
					for (Json::ArrayIndex i = 0; i < defs.size(); ++i) {
						const Json::Value& s = defs[i];
						if (!s.isObject()) continue;
						SkinEntry1021 e;
						e.id = s["id"].asString();
						e.name = s["name"].asString();
						e.texture = s["texture"].asString();
						e.slim = s["slim"].asBool();
						if (!e.texture.empty()) sCat.defaultSkins.push_back(std::move(e));
					}
				}
				const Json::Value& packs = root["packs"];
				if (packs.isArray()) {
					for (Json::ArrayIndex i = 0; i < packs.size(); ++i) {
						const Json::Value& p = packs[i];
						if (!p.isObject()) continue;
						SkinPack1021 pk;
						pk.id = p["id"].asString();
						pk.name = p["name"].asString();
						const Json::Value& arr = p["skins"];
						if (arr.isArray()) {
							for (Json::ArrayIndex j = 0; j < arr.size(); ++j) {
								const Json::Value& s = arr[j];
								if (!s.isObject()) continue;
								SkinEntry1021 e;
								e.id = s["id"].asString();
								e.name = s["name"].asString();
								e.texture = s["texture"].asString();
								e.slim = s["slim"].asBool();
								if (!e.texture.empty()) pk.skins.push_back(std::move(e));
							}
						}
						if (!pk.skins.empty()) sCat.packs.push_back(std::move(pk));
					}
				}
			}
		}
		if (sCat.defaultSkins.empty()) {
			sCat.defaultSkins.push_back(SkinEntry1021{ "default_steve", "Steve", "skinpacks/Base/steve.png", false });
			sCat.defaultSkins.push_back(SkinEntry1021{ "default_alex", "Alex", "skinpacks/Base/alex.png", true });
		}
	}
	return sCat;
}

std::vector<SkinEntry1021>& getRecentSkins1021() {
	static std::vector<SkinEntry1021> sRecent = {
		SkinEntry1021{ "default_steve", "Steve", "skinpacks/Base/steve.png", false },
		SkinEntry1021{ "default_alex", "Alex", "skinpacks/Base/alex.png", true }
	};
	return sRecent;
}

void pushRecentSkin1021(const SkinEntry1021& entry) {
	if (entry.texture.empty()) return;
	auto& rec = getRecentSkins1021();
	rec.erase(std::remove_if(rec.begin(), rec.end(), [&](const SkinEntry1021& x) {
		return x.texture == entry.texture;
	}), rec.end());
	rec.insert(rec.begin(), entry);
	if (rec.size() > 3) rec.resize(3);
}

struct CapeEntry1021 {
	std::string id;
	std::string name;
	std::string texture; // empty = no cape
};

class SkinPickerScreenController1021 : public BedrockScreenController {
public:
	static constexpr int kSkinsPerPackRow = 5;

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		const auto& cat = getSkinCatalog1021();
		mPackPageOffset.assign(cat.packs.size(), 0);
		mCapePageOffset = 0;
		mPreviewYawOffset = 0.0f;

		const bool isSpanish = (ctx && ctx->options && ctx->options->language.rfind("es", 0) == 0);

		// Initialize Custom slot (index 0) + Steve + Alex matching authentic Android 1.0.2.1 Skin Picker
		std::string customTex = "skinpacks/Base/dummy.png";
		{
			std::error_code ec;
			const std::string defaultCustomSkin = (std::filesystem::path(Options::getCustomSkinsDir()) / "custom_skin.png").string();
			if (ctx && ctx->options && !ctx->options->customSkinPath.empty() &&
			    std::filesystem::is_regular_file(ctx->options->customSkinPath, ec)) {
				customTex = ctx->options->customSkinPath;
			} else if (std::filesystem::is_regular_file(defaultCustomSkin, ec)) {
				customTex = defaultCustomSkin;
			}
		}
		mDefaultSlots.clear();
		const bool savedCustomSlim = (ctx && ctx->options)
			? (ctx->options->customSkinSlim ||
			   (!ctx->options->customSkinPath.empty() &&
			    ctx->options->selectedSkinTexture == ctx->options->customSkinPath &&
			    ctx->options->selectedSkinSlim))
			: false;
		mDefaultSlots.push_back(SkinEntry1021{ "default_custom", "Custom", customTex, savedCustomSlim });
		for (const auto& d : cat.defaultSkins) {
			mDefaultSlots.push_back(d);
		}
		mShowChooseSkinTypeDialog = false;
		mShowInvalidCustomSkinDialog = false;
		mPendingCustomSkinPath.clear();

		// Initialize Capes catalog: None, Custom Cape, + 5 official MCPE 1.0.2.1 Minecon capes
		std::string customCapeTex;
		{
			std::error_code ec;
			const std::string defaultCustomCape = (std::filesystem::path(Options::getCustomSkinsDir()) / "custom_cape.png").string();
			if (ctx && ctx->options && !ctx->options->customCapePath.empty() &&
			    std::filesystem::is_regular_file(ctx->options->customCapePath, ec)) {
				customCapeTex = ctx->options->customCapePath;
			} else if (std::filesystem::is_regular_file(defaultCustomCape, ec)) {
				customCapeTex = defaultCustomCape;
			}
		}
		mCapeSlots.clear();
		mCapeSlots.push_back(CapeEntry1021{ "cape_none", isSpanish ? "Sin capa" : "No Cape", "" });
		mCapeSlots.push_back(CapeEntry1021{ "cape_custom", isSpanish ? "Capa personalizada" : "Custom Cape", customCapeTex });
		mCapeSlots.push_back(CapeEntry1021{ "cape_minecon_2011", "Minecon 2011", "skinpacks/Minecon/Minecon2011Cape.png" });
		mCapeSlots.push_back(CapeEntry1021{ "cape_minecon_2012", "Minecon 2012", "skinpacks/Minecon/Minecon2012Cape.png" });
		mCapeSlots.push_back(CapeEntry1021{ "cape_minecon_2013", "Minecon 2013", "skinpacks/Minecon/Minecon2013Cape.png" });
		mCapeSlots.push_back(CapeEntry1021{ "cape_minecon_2015", "Minecon 2015", "skinpacks/Minecon/Minecon2015Cape.png" });
		mCapeSlots.push_back(CapeEntry1021{ "cape_minecon_2016", "Minecon 2016", "skinpacks/Minecon/Minecon2016Cape.png" });

		// Initialize equipped & preview skin from Options
		mEquippedSkin = (mDefaultSlots.size() > 1) ? mDefaultSlots[1] : mDefaultSlots[0];
		if (ctx && ctx->options && !ctx->options->selectedSkinTexture.empty()) {
			mEquippedSkin.id = ctx->options->selectedSkinTexture;
			mEquippedSkin.texture = ctx->options->selectedSkinTexture;
			mEquippedSkin.name = ctx->options->selectedSkinName.empty() ? "Steve" : ctx->options->selectedSkinName;
			mEquippedSkin.slim = ctx->options->selectedSkinSlim;
			if (!ctx->options->customSkinPath.empty() && mEquippedSkin.texture == ctx->options->customSkinPath) {
				mEquippedSkin = mDefaultSlots[0];
			}
			for (const auto& d : mDefaultSlots) {
				if (d.texture == mEquippedSkin.texture) { mEquippedSkin = d; break; }
			}
			for (const auto& pk : cat.packs) {
				for (const auto& s : pk.skins) {
					if (s.texture == mEquippedSkin.texture) { mEquippedSkin = s; break; }
				}
			}
		}
		mPreviewSkin = mEquippedSkin;

		// Initialize equipped & preview cape from Options (persists independently of skin)
		mEquippedCape = mCapeSlots[0];
		if (ctx && ctx->options && !ctx->options->selectedCapeTexture.empty()) {
			bool matched = false;
			for (const auto& cp : mCapeSlots) {
				if (!cp.texture.empty() && cp.texture == ctx->options->selectedCapeTexture) {
					mEquippedCape = cp;
					matched = true;
					break;
				}
			}
			if (!matched) {
				std::error_code ec;
				if (std::filesystem::is_regular_file(ctx->options->selectedCapeTexture, ec)) {
					mCapeSlots[1].texture = ctx->options->selectedCapeTexture;
					mEquippedCape = mCapeSlots[1];
				}
			}
		}
		mPreviewCape = mEquippedCape;

		bindString("#skin_name", [this]() {
			if (!mPreviewCape.texture.empty()) {
				return mPreviewSkin.name + " + " + mPreviewCape.name;
			}
			return mPreviewSkin.name;
		});
		bindString("#preview_skin", [this]() { return mPreviewSkin.id; });
		bindString("#accept_skin_button_text", []() {
			return I18n::exists("skins.picker.accept.button")
				? I18n::get("skins.picker.accept.button")
				: std::string("Confirm");
		});
		bindBool("#show_reload_custom_skin_button", [this]() { return mPreviewSkin.id == "default_custom"; });
		bindBool("#show_reload_custom_cape_button", [this]() { return mPreviewCape.id == "cape_custom"; });
		bindString("#capes_section_title", [isSpanish]() {
			return isSpanish ? std::string("Capas") : std::string("Capes");
		});
		bindString("#custom_cape_button_text", [isSpanish]() {
			return isSpanish ? std::string("Elegir nueva capa") : std::string("Choose New Cape");
		});
		bindBool("#cycle_capes_visible", [this]() {
			return static_cast<int>(mCapeSlots.size()) > kSkinsPerPackRow;
		});
		bindJson("#capes_grid_dimensions", [this]() {
			Json::Value a(Json::arrayValue);
			a.append(std::min(kSkinsPerPackRow, std::max(1, static_cast<int>(mCapeSlots.size()))));
			a.append(1);
			return a;
		});
		bindIntForCollection("capes_collection", "#cape_index", [this](int slotIdx) {
			if (mCapeSlots.empty()) return -1;
			return (mCapePageOffset + slotIdx) % static_cast<int>(mCapeSlots.size());
		});
		bindBool("#show_preview_skin_lock", []() { return false; });
		bindBool("#cycle_pack_left_button_visible", []() { return true; });
		bindBool("#choose_skin_type_dialog_visible", [this]() { return mShowChooseSkinTypeDialog; });
		bindBool("#invalid_custom_skin_dialog_visible", [this]() { return mShowInvalidCustomSkinDialog; });
		bindInt("#skinny_skin_index", []() { return 0; });
		bindInt("#fat_skin_index", []() { return 1; });

		bindJson("#default_skins_grid_dimensions", [this]() {
			Json::Value a(Json::arrayValue);
			a.append(static_cast<int>(mDefaultSlots.size()));
			a.append(1);
			return a;
		});
		bindJson("#recent_skins_grid_dimensions", []() {
			const auto& rec = getRecentSkins1021();
			Json::Value a(Json::arrayValue);
			a.append(std::max(1, static_cast<int>(rec.size())));
			a.append(1);
			return a;
		});
		bindJson("#premium_packs_grid_dimensions", []() {
			const auto& catRef = getSkinCatalog1021();
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(catRef.packs.size()));
			return a;
		});
		bindJson("#premium_skins_grid_dimensions", []() {
			Json::Value a(Json::arrayValue);
			a.append(kSkinsPerPackRow);
			a.append(1);
			return a;
		});

		// Default & recent collections
		bindIntForCollection("default_skins_collection", "#skin_index", [](int idx) { return idx; });
		bindIntForCollection("recent_skins_collection", "#skin_index", [](int idx) { return idx; });

		// Premium packs collection
		bindStringForCollection("premium_packs_collection", "#pack_name", [](int packIdx) {
			const auto& catRef = getSkinCatalog1021();
			if (packIdx < 0 || packIdx >= static_cast<int>(catRef.packs.size())) return std::string();
			return catRef.packs[static_cast<size_t>(packIdx)].name;
		});
		bindBoolForCollection("premium_packs_collection", "#show_new_pack_icon", [](int packIdx) {
			return packIdx == 0; // Festive Mash-up 2016 flagship 1.0.2.1 pack
		});
		bindBoolForCollection("premium_packs_collection", "#show_pack_locked", [](int) { return false; });
		bindBoolForCollection("premium_packs_collection", "#show_pack_unlocked", [](int) { return true; });

		// Nested premium skins collection
		bindNestedForCollection("premium_skins_collection", "#skin_index", [this](int slotIdx, const std::unordered_map<std::string, int>& anc) {
			int packIdx = 0;
			auto it = anc.find("premium_packs_collection");
			if (it != anc.end()) packIdx = it->second;
			const auto& catRef = getSkinCatalog1021();
			if (packIdx < 0 || packIdx >= static_cast<int>(catRef.packs.size())) return Json::Value(-1);
			const auto& skins = catRef.packs[static_cast<size_t>(packIdx)].skins;
			if (skins.empty()) return Json::Value(-1);
			int off = (packIdx < static_cast<int>(mPackPageOffset.size())) ? mPackPageOffset[static_cast<size_t>(packIdx)] : 0;
			int realIdx = (off + slotIdx) % static_cast<int>(skins.size());
			return Json::Value(realIdx);
		});
		bindNestedForCollection("premium_skins_collection", "#skin_lock_visible", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(false);
		});

		// Click handlers
		registerButtonClickHandler("button.view_default_skin", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int idx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			if (idx >= 0 && idx < static_cast<int>(mDefaultSlots.size())) {
				mPreviewSkin = mDefaultSlots[static_cast<size_t>(idx)];
				mPreviewYawOffset = 0.0f;
			}
		});
		registerButtonClickHandler("button.view_cape", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int slotIdx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			if (slotIdx < 0) {
				auto it = ctrl.collectionIndices.find("capes_collection");
				if (it != ctrl.collectionIndices.end()) slotIdx = it->second;
			}
			if (!mCapeSlots.empty() && slotIdx >= 0) {
				int realIdx = (mCapePageOffset + slotIdx) % static_cast<int>(mCapeSlots.size());
				mPreviewCape = mCapeSlots[static_cast<size_t>(realIdx)];
				mPreviewYawOffset = 180.0f; // Turn preview doll to show back & cape immediately
			}
		});
		registerButtonClickHandler("button.cycle_capes_left", [this](UIControl&, UIPropertyBag&) {
			int n = static_cast<int>(mCapeSlots.size());
			if (n > kSkinsPerPackRow) {
				mCapePageOffset = ((mCapePageOffset - 1) % n + n) % n;
			}
		});
		registerButtonClickHandler("button.cycle_capes_right", [this](UIControl&, UIPropertyBag&) {
			int n = static_cast<int>(mCapeSlots.size());
			if (n > kSkinsPerPackRow) {
				mCapePageOffset = (mCapePageOffset + 1) % n;
			}
		});
		registerButtonClickHandler("button.choose_custom_cape", [this](UIControl&, UIPropertyBag&) {
			std::string picked;
			if (!std::getenv("MCPE_HEADLESS") && !std::getenv("MCPE_TEST_HEADLESS") &&
			    (std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY"))) {
				auto runPicker = [](const char* cmd) -> std::string {
					std::string out;
					FILE* pipe = popen(cmd, "r");
					if (pipe) {
						char buf[1024];
						if (fgets(buf, sizeof(buf), pipe)) {
							out = buf;
							while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
						}
						pclose(pipe);
					}
					return out;
				};
				picked = runPicker("zenity --file-selection --title='Choose Custom Cape' --file-filter='PNG images (*.png)|*.png' 2>/dev/null");
				if (picked.empty()) {
					picked = runPicker("kdialog --getopenfilename . '*.png |PNG images' --title 'Choose Custom Cape' 2>/dev/null");
				}
			}
			std::error_code ec;
			if (picked.empty() && std::filesystem::is_regular_file("./skins/custom_cape.png", ec)) {
				picked = "./skins/custom_cape.png";
			}
			if (!picked.empty() && std::filesystem::is_regular_file(picked, ec)) {
				// Copy into persistent <exe_dir>/skins/custom_cape.png so it always survives restarts
				namespace fs = std::filesystem;
				std::string storedPath = picked;
				fs::path skinsDir(Options::getCustomSkinsDir());
				fs::create_directories(skinsDir, ec);
				fs::path destPath = skinsDir / "custom_cape.png";
				if (!ec) {
					bool sameFile = fs::exists(destPath, ec) && fs::equivalent(fs::path(picked), destPath, ec);
					if (!sameFile) {
						ec.clear();
						fs::copy_file(fs::path(picked), destPath, fs::copy_options::overwrite_existing, ec);
					}
					if (!ec && fs::is_regular_file(destPath, ec)) {
						storedPath = destPath.string();
					}
				}
				MinecraftUIRenderContext::invalidate1021Texture(storedPath);
				if (mCapeSlots.size() > 1) {
					mCapeSlots[1].texture = storedPath;
					mPreviewCape = mCapeSlots[1];
					mEquippedCape = mCapeSlots[1];
					mPreviewYawOffset = 180.0f;
				}
				if (mCtx && mCtx->options) {
					mCtx->options->customCapePath = storedPath;
					mCtx->options->selectedCapeTexture = storedPath;
					mCtx->options->selectedCapeName = mPreviewCape.name;
					mCtx->options->save("options.txt");
				}
			}
		});
		registerButtonClickHandler("button.choose_custom_skin", [this](UIControl&, UIPropertyBag&) {
			std::string picked;
			if (!std::getenv("MCPE_HEADLESS") && !std::getenv("MCPE_TEST_HEADLESS") &&
			    (std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY"))) {
				auto runPicker = [](const char* cmd) -> std::string {
					std::string out;
					FILE* pipe = popen(cmd, "r");
					if (pipe) {
						char buf[1024];
						if (fgets(buf, sizeof(buf), pipe)) {
							out = buf;
							while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
						}
						pclose(pipe);
					}
					return out;
				};
				picked = runPicker("zenity --file-selection --title='Choose Custom Skin' --file-filter='PNG images (*.png)|*.png' 2>/dev/null");
				if (picked.empty()) {
					picked = runPicker("kdialog --getopenfilename . '*.png |PNG images' --title 'Choose Custom Skin' 2>/dev/null");
				}
			}
			std::error_code ec;
			if (picked.empty() && std::filesystem::is_regular_file("./skins/custom.png", ec)) {
				picked = "./skins/custom.png";
			}
			if (!picked.empty() && std::filesystem::is_regular_file(picked, ec)) {
				// Validate PNG before copying & opening the model-type selection popup
				MinecraftUIRenderContext::invalidate1021Texture(picked);
				GuiTextureInfo checkTex = MinecraftUIRenderContext::load1021Texture(picked);
				if (checkTex.id == 0 || checkTex.width < 32 || checkTex.height < 32) {
					mShowInvalidCustomSkinDialog = true;
					return;
				}
				// Copy into persistent <exe_dir>/skins/custom_skin.png so it always survives restarts
				namespace fs = std::filesystem;
				std::string storedPath = picked;
				fs::path skinsDir(Options::getCustomSkinsDir());
				fs::create_directories(skinsDir, ec);
				fs::path destPath = skinsDir / "custom_skin.png";
				if (!ec) {
					bool sameFile = fs::exists(destPath, ec) && fs::equivalent(fs::path(picked), destPath, ec);
					if (!sameFile) {
						ec.clear();
						fs::copy_file(fs::path(picked), destPath, fs::copy_options::overwrite_existing, ec);
					}
					if (!ec && fs::is_regular_file(destPath, ec)) {
						storedPath = destPath.string();
					}
				}
				MinecraftUIRenderContext::invalidate1021Texture(storedPath);
				mPendingCustomSkinPath = storedPath;
				mShowChooseSkinTypeDialog = true;
			}
		});
		auto applyCustomSkinModel = [this](bool slim) {
			if (mPendingCustomSkinPath.empty()) {
				mShowChooseSkinTypeDialog = false;
				return;
			}
			if (!mDefaultSlots.empty()) {
				mDefaultSlots[0].texture = mPendingCustomSkinPath;
				mDefaultSlots[0].slim = slim;
				mPreviewSkin = mDefaultSlots[0];
				mEquippedSkin = mDefaultSlots[0];
				mPreviewYawOffset = 0.0f;
			}
			if (mCtx && mCtx->options) {
				mCtx->options->customSkinPath = mPendingCustomSkinPath;
				mCtx->options->customSkinSlim = slim;
				mCtx->options->selectedSkinTexture = mPendingCustomSkinPath;
				mCtx->options->selectedSkinName = mPreviewSkin.name;
				mCtx->options->selectedSkinSlim = slim;
				mCtx->options->save("options.txt");
			}
			mShowChooseSkinTypeDialog = false;
		};
		registerButtonClickHandler("button.choose_skinny", [applyCustomSkinModel](UIControl&, UIPropertyBag&) {
			applyCustomSkinModel(true);
		});
		registerButtonClickHandler("button.choose_fat", [applyCustomSkinModel](UIControl&, UIPropertyBag&) {
			applyCustomSkinModel(false);
		});
		registerButtonClickHandler("button.close_dialog", [this](UIControl&, UIPropertyBag&) {
			mShowInvalidCustomSkinDialog = false;
			mShowChooseSkinTypeDialog = false;
		});
		registerButtonClickHandler("modal.escape", [this](UIControl&, UIPropertyBag&) {
			mShowInvalidCustomSkinDialog = false;
			mShowChooseSkinTypeDialog = false;
		});
		registerButtonClickHandler("button.view_recent_skin", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int idx = bag.getInt("#collection_index", ctrl.inheritedCollectionIndex);
			const auto& rec = getRecentSkins1021();
			if (idx >= 0 && idx < static_cast<int>(rec.size())) {
				mPreviewSkin = rec[static_cast<size_t>(idx)];
				mPreviewYawOffset = 0.0f;
			}
		});
		registerButtonClickHandler("button.view_premium_skin", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int packIdx = bag.getInt("#packs_collection_index", -1);
			int slotIdx = bag.getInt("#skins_collection_index", -1);
			if (packIdx < 0) {
				auto it = ctrl.collectionIndices.find("premium_packs_collection");
				if (it != ctrl.collectionIndices.end()) packIdx = it->second;
			}
			if (slotIdx < 0) {
				auto it = ctrl.collectionIndices.find("premium_skins_collection");
				if (it != ctrl.collectionIndices.end()) slotIdx = it->second;
			}
			const auto& packs = getSkinCatalog1021().packs;
			if (packIdx >= 0 && packIdx < static_cast<int>(packs.size()) && slotIdx >= 0) {
				const auto& skins = packs[static_cast<size_t>(packIdx)].skins;
				if (!skins.empty() && slotIdx < static_cast<int>(skins.size())) {
					int off = (packIdx < static_cast<int>(mPackPageOffset.size())) ? mPackPageOffset[static_cast<size_t>(packIdx)] : 0;
					int realIdx = (off + slotIdx) % static_cast<int>(skins.size());
					mPreviewSkin = skins[static_cast<size_t>(realIdx)];
					mPreviewYawOffset = 0.0f;
				}
			}
		});
		registerButtonClickHandler("button.cycle_pack_left", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int packIdx = bag.getInt("#collection_index", -1);
			if (packIdx < 0) {
				auto it = ctrl.collectionIndices.find("premium_packs_collection");
				if (it != ctrl.collectionIndices.end()) packIdx = it->second;
			}
			const auto& packs = getSkinCatalog1021().packs;
			if (packIdx >= 0 && packIdx < static_cast<int>(packs.size())) {
				int n = static_cast<int>(packs[static_cast<size_t>(packIdx)].skins.size());
				if (n > kSkinsPerPackRow) {
					int step = kSkinsPerPackRow;
					int& off = mPackPageOffset[static_cast<size_t>(packIdx)];
					off = ((off - step) % n + n) % n;
				}
			}
		});
		registerButtonClickHandler("button.cycle_pack_right", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int packIdx = bag.getInt("#collection_index", -1);
			if (packIdx < 0) {
				auto it = ctrl.collectionIndices.find("premium_packs_collection");
				if (it != ctrl.collectionIndices.end()) packIdx = it->second;
			}
			const auto& packs = getSkinCatalog1021().packs;
			if (packIdx >= 0 && packIdx < static_cast<int>(packs.size())) {
				int n = static_cast<int>(packs[static_cast<size_t>(packIdx)].skins.size());
				if (n > kSkinsPerPackRow) {
					int step = kSkinsPerPackRow;
					int& off = mPackPageOffset[static_cast<size_t>(packIdx)];
					off = (off + step) % n;
				}
			}
		});
		registerButtonClickHandler("button.undo_skin", [this](UIControl&, UIPropertyBag&) {
			mPreviewSkin = mEquippedSkin;
			mPreviewCape = mEquippedCape;
		});
		registerButtonClickHandler("button.accept_skin", [this](UIControl&, UIPropertyBag&) {
			mEquippedSkin = mPreviewSkin;
			mEquippedCape = mPreviewCape;
			pushRecentSkin1021(mEquippedSkin);
			if (mCtx && mCtx->options) {
				mCtx->options->selectedSkinTexture = mEquippedSkin.texture;
				mCtx->options->selectedSkinName = mEquippedSkin.name;
				mCtx->options->selectedSkinSlim = mEquippedSkin.slim;
				mCtx->options->selectedCapeTexture = mEquippedCape.texture;
				mCtx->options->selectedCapeName = mEquippedCape.name;
				mCtx->options->save("options.txt");
			}
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		mTree = &tree;
		mPolishedDynamicRows = false;
		// Vertically center title bar labels nicely inside the 18px dialog header
		if (UIControl* titleLbl = tree.findControl("change_skin_title")) {
			titleLbl->offsetY = UISizeAxis::parse(Json::Value(3), false);
		}
		if (UIControl* nameHolder = tree.findControl("skin_name_holder")) {
			nameHolder->sizeX = UISizeAxis::parse(Json::Value("40% - 32px"), true);
		}
		if (UIControl* nameLbl = tree.findControl("preview_skin_name")) {
			nameLbl->offsetY = UISizeAxis::parse(Json::Value(3), false);
		}
		// Keep scrollbar visible on the 13-pack skins list so users can drag or mouse-wheel smoothly
		if (UIControl* scroll = tree.findControl("change_skin_scroll")) {
			if (UIControl* bar = scroll->findChildByName("bar_and_track", true)) {
				bar->visible = true;
			}
		}
		// Give Default & Recent headers crisp 11px height so text never crowds the banner frame
		if (UIControl* stdPanel = tree.findControl("standard_panel")) {
			std::vector<UIControl*> st = { stdPanel };
			while (!st.empty()) {
				UIControl* n = st.back(); st.pop_back();
				if (n->name == "header") {
					n->sizeY = UISizeAxis::parse(Json::Value(11), false);
				}
				for (auto& ch : n->children) if (ch) st.push_back(ch.get());
			}
		}
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (mTree) {
			// Keep custom_cape_button stacked cleanly below custom_skin_button when both are active
			if (UIControl* capeBtn = mTree->findControl("custom_cape_button")) {
				const float wantY = (mPreviewSkin.id == "default_custom") ? 28.0f : 4.0f;
				if (std::abs(capeBtn->offsetY.px - wantY) > 0.1f) {
					capeBtn->offsetY = UISizeAxis::parse(Json::Value(wantY), false);
				}
			}
		}
		if (mTree && !mPolishedDynamicRows) {
			if (UIControl* pGrid = mTree->findControl("premium_packs_grid")) {
				if (!pGrid->children.empty()) {
					mPolishedDynamicRows = true;
					for (auto& row : pGrid->children) {
						if (!row) continue;
						row->offsetX = UISizeAxis::parse(Json::Value(0), false);
						if (UIControl* hdr = row->findChildByName("header", false)) {
							hdr->sizeY = UISizeAxis::parse(Json::Value(13), false);
							hdr->offsetX = UISizeAxis::parse(Json::Value(2), false);
						}
						if (UIControl* bg = row->findChildByName("bg", false)) {
							bg->sizeY = UISizeAxis::parse(Json::Value("100% - 14px"), false);
							bg->offsetY = UISizeAxis::parse(Json::Value(6.5), false);
						}
					}
				}
			}
		}
	}

	bool renderCustomControl(UIControl& ctrl, MinecraftUIRenderContext& rctx, int mouseX, int mouseY) override {
		if (ctrl.rendererName != "paper_doll_renderer") return false;

		// 0. Model-type selector popup (left = slim/Alex 3px arms, right = classic/Steve 4px arms)
		if (mShowChooseSkinTypeDialog && ctrl.parent &&
		    (ctrl.parent->name == "left" || ctrl.parent->name == "right") &&
		    ctrl.parent->parent && ctrl.parent->parent->name == "choose_skin_type_dialog") {
			const bool isSlim = (ctrl.parent->name == "left");
			UIRect dollRect = ctrl.parent->rect;
			dollRect.x += 6.0f;
			dollRect.y += 6.0f;
			dollRect.w = std::max(24.0f, dollRect.w - 12.0f);
			dollRect.h = std::max(36.0f, dollRect.h - 14.0f);
			const std::string& tex = !mPendingCustomSkinPath.empty() ? mPendingCustomSkinPath : mPreviewSkin.texture;
			rctx.renderPaperDoll(dollRect, mouseX, mouseY, false, 0.0f, 0.0f, tex, isSlim, false, "");
			return true;
		}

		// 1. Large interactive preview doll on the right 40% panel
		if (ctrl.paperDollRotatable) {
			UIRect dollRect = ctrl.rect;
			if (ctrl.parent && ctrl.parent->rect.h > 40.0f) {
				// Compensate skin_picker_screen.json offset:[0,-30] so the preview doll fills the stage cleanly.
				// Leave top clearance for 1 or 2 custom picker buttons when Custom Skin / Custom Cape is selected.
				dollRect = ctrl.parent->rect;
				const int numTopBtns = (mPreviewSkin.id == "default_custom" ? 1 : 0) +
				                       (mPreviewCape.id == "cape_custom" ? 1 : 0);
				const float topInset = (numTopBtns == 2) ? 56.0f : (numTopBtns == 1 ? 34.0f : 4.0f);
				dollRect.y += topInset;
				dollRect.h = std::max(40.0f, dollRect.h - (topInset + 4.0f));
			}
			float yaw = ctrl.propertyBag.getFloat("#gesture_yaw", 0.0f) + mPreviewYawOffset;
			rctx.renderPaperDoll(dollRect, mouseX, mouseY, false, yaw, 0.0f,
			                     mPreviewSkin.texture, mPreviewSkin.slim, true, mPreviewCape.texture);
			return true;
		}

		// 2. Capes grid thumbnails (back-facing view of current preview skin wearing each cape)
		auto itCape = ctrl.collectionIndices.find("capes_collection");
		if (itCape != ctrl.collectionIndices.end()) {
			int slotIdx = itCape->second;
			if (mCapeSlots.empty() || slotIdx < 0) return true;
			int realIdx = (mCapePageOffset + slotIdx) % static_cast<int>(mCapeSlots.size());
			const CapeEntry1021& cape = mCapeSlots[static_cast<size_t>(realIdx)];

			UIRect cellRect = ctrl.rect;
			if (ctrl.parent && ctrl.parent->rect.w > 12.0f && ctrl.parent->rect.h > 24.0f) {
				cellRect = ctrl.parent->rect;
			} else if (ctrl.offsetY.px < -1.0f) {
				cellRect.y -= ctrl.offsetY.px;
			}
			UIRect dollRect = cellRect;
			dollRect.y += 2.0f;
			dollRect.h = std::max(20.0f, dollRect.h - 4.0f);

			if (cape.id == mPreviewCape.id) {
				rctx.drawRectFilled(cellRect.x + 1.0f, cellRect.y + 1.0f, std::max(0.0f, cellRect.w - 2.0f), std::max(0.0f, cellRect.h - 2.0f), 1.0f, 1.0f, 1.0f, 0.14f);
				rctx.drawBorder(cellRect.x + 1.0f, cellRect.y + 1.0f, std::max(0.0f, cellRect.w - 2.0f), std::max(0.0f, cellRect.h - 2.0f), 1.0f, 1.0f, 1.0f, 1.0f, 0.90f);
			}
			// Show back view (yaw=180°) of the current preview skin with this cape
			const std::string thumbSkin = (cape.id == "cape_custom" && cape.texture.empty())
				? std::string("skinpacks/Base/dummy.png")
				: mPreviewSkin.texture;
			rctx.renderPaperDoll(dollRect, mouseX, mouseY, false, 180.0f, 0.0f,
			                     thumbSkin, mPreviewSkin.slim, false, cape.texture);
			if (Font* f = rctx.getFont()) {
				const char* tag = nullptr;
				if (cape.id == "cape_none") tag = "OFF";
				else if (cape.id == "cape_custom" && cape.texture.empty()) tag = "+";
				if (tag) {
					float tw = static_cast<float>(f->width(tag));
					float tx = cellRect.x + (cellRect.w - tw) * 0.5f;
					float ty = cellRect.y + cellRect.h - 11.0f;
					rctx.drawRectFilled(tx - 2.0f, ty - 1.0f, tw + 4.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.55f);
					f->draw(tag, tx, ty, 0xFFFFFFFF, false);
				}
			}
			return true;
		}

		// 3. Thumbnail 3D skin doll inside Default / Recent / Pack grids
		const SkinEntry1021* entry = resolveThumbnailSkin(ctrl);
		if (!entry) return true; // Empty slot (e.g. pack has fewer than 5 skins)

		// Undo skin_model JSON offset:[0,-10] so head and feet both fit cleanly inside the banner cell
		UIRect cellRect = ctrl.rect;
		if (ctrl.parent && ctrl.parent->rect.w > 12.0f && ctrl.parent->rect.h > 24.0f) {
			cellRect = ctrl.parent->rect;
		} else if (ctrl.offsetY.px < -1.0f) {
			cellRect.y -= ctrl.offsetY.px;
		}
		UIRect dollRect = cellRect;
		dollRect.y += 2.0f;
		dollRect.h = std::max(20.0f, dollRect.h - 4.0f);

		// Crisp selection highlight when this thumbnail matches the previewed skin
		if (entry->texture == mPreviewSkin.texture) {
			rctx.drawRectFilled(cellRect.x + 1.0f, cellRect.y + 1.0f, std::max(0.0f, cellRect.w - 2.0f), std::max(0.0f, cellRect.h - 2.0f), 1.0f, 1.0f, 1.0f, 0.14f);
			rctx.drawBorder(cellRect.x + 1.0f, cellRect.y + 1.0f, std::max(0.0f, cellRect.w - 2.0f), std::max(0.0f, cellRect.h - 2.0f), 1.0f, 1.0f, 1.0f, 1.0f, 0.90f);
		}
		rctx.renderPaperDoll(dollRect, mouseX, mouseY, false, 0.0f, 0.0f, entry->texture, entry->slim, false, "");
		return true;
	}

	bool handleBackPressed() override {
		if (mShowChooseSkinTypeDialog || mShowInvalidCustomSkinDialog) {
			mShowChooseSkinTypeDialog = false;
			mShowInvalidCustomSkinDialog = false;
			return true;
		}
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		return true;
	}

private:
	const SkinEntry1021* resolveThumbnailSkin(const UIControl& ctrl) const {
		const auto& cat = getSkinCatalog1021();
		auto itDef = ctrl.collectionIndices.find("default_skins_collection");
		if (itDef != ctrl.collectionIndices.end()) {
			int idx = itDef->second;
			if (idx >= 0 && idx < static_cast<int>(mDefaultSlots.size())) {
				return &mDefaultSlots[static_cast<size_t>(idx)];
			}
			return nullptr;
		}
		auto itRec = ctrl.collectionIndices.find("recent_skins_collection");
		if (itRec != ctrl.collectionIndices.end()) {
			int idx = itRec->second;
			const auto& rec = getRecentSkins1021();
			if (idx >= 0 && idx < static_cast<int>(rec.size())) {
				return &rec[static_cast<size_t>(idx)];
			}
			return nullptr;
		}
		auto itPack = ctrl.collectionIndices.find("premium_packs_collection");
		auto itSkin = ctrl.collectionIndices.find("premium_skins_collection");
		if (itPack != ctrl.collectionIndices.end() && itSkin != ctrl.collectionIndices.end()) {
			int packIdx = itPack->second;
			int slotIdx = itSkin->second;
			if (packIdx < 0 || packIdx >= static_cast<int>(cat.packs.size())) return nullptr;
			const auto& skins = cat.packs[static_cast<size_t>(packIdx)].skins;
			if (slotIdx < 0 || slotIdx >= static_cast<int>(skins.size())) return nullptr;
			int off = (packIdx < static_cast<int>(mPackPageOffset.size())) ? mPackPageOffset[static_cast<size_t>(packIdx)] : 0;
			int realIdx = (off + slotIdx) % static_cast<int>(skins.size());
			return &skins[static_cast<size_t>(realIdx)];
		}
		return nullptr;
	}

	VisualTree* mTree = nullptr;
	bool mPolishedDynamicRows = false;
	std::vector<SkinEntry1021> mDefaultSlots;
	std::vector<CapeEntry1021> mCapeSlots;
	SkinEntry1021 mEquippedSkin;
	SkinEntry1021 mPreviewSkin;
	CapeEntry1021 mEquippedCape;
	CapeEntry1021 mPreviewCape;
	int mCapePageOffset = 0;
	float mPreviewYawOffset = 0.0f;
	bool mShowChooseSkinTypeDialog = false;
	bool mShowInvalidCustomSkinDialog = false;
	std::string mPendingCustomSkinPath;
	std::vector<int> mPackPageOffset;
};

// ============================================================================
// 7. StoreScreenController1021 -> store.store_screen
// ============================================================================
struct StoreOffer1021 {
	std::string sku;
	std::string category;
	std::string title;
	std::string description;
	std::string texture;
	int priority = 0;
	bool featured = false;
};

struct StoreCategory1021 {
	std::string id;
	std::string name;
	std::vector<StoreOffer1021> offers;
};

const std::vector<StoreCategory1021>& getStoreCategories1021() {
	static std::vector<StoreCategory1021> sCats;
	static bool sLoaded = false;
	if (!sLoaded) {
		sLoaded = true;
		StoreCategory1021 mashups{ "mashup", "Mash-up Packs", {} };
		StoreCategory1021 textures{ "resourcepack", "Texture Packs", {} };
		StoreCategory1021 skins{ "skinpack", "Skin Packs", {} };

		std::string path = UIDefRepository::resolve1021AssetPath("store/catalog.json");
		std::ifstream f(path, std::ios::binary);
		if (f.is_open()) {
			std::ostringstream ss;
			ss << f.rdbuf();
			std::string doc = ss.str();
			if (doc.size() >= 3 &&
			    static_cast<unsigned char>(doc[0]) == 0xEF &&
			    static_cast<unsigned char>(doc[1]) == 0xBB &&
			    static_cast<unsigned char>(doc[2]) == 0xBF) {
				doc.erase(0, 3);
			}
			Json::Value root;
			Json::Reader reader(Json::Features::all());
			if (reader.parse(doc, root, false) && root.isObject() && root["offers"].isArray()) {
				const Json::Value& arr = root["offers"];
				for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
					const Json::Value& o = arr[i];
					if (!o.isObject()) continue;
					StoreOffer1021 item;
					item.sku = o["sku"].asString();
					item.category = o["category"].asString();
					item.title = o["title"].asString();
					item.description = o["description"].asString();
					item.texture = o["texture"].asString();
					item.priority = o["priority"].asInt();
					item.featured = o["featured"].asBool();
					if (item.category == "mashup") mashups.offers.push_back(std::move(item));
					else if (item.category == "resourcepack") textures.offers.push_back(std::move(item));
					else if (item.category == "skinpack") skins.offers.push_back(std::move(item));
				}
			}
		}
		if (!mashups.offers.empty()) sCats.push_back(std::move(mashups));
		if (!textures.offers.empty()) sCats.push_back(std::move(textures));
		if (!skins.offers.empty()) sCats.push_back(std::move(skins));
	}
	return sCats;
}

class StoreScreenController1021 : public BedrockScreenController {
public:
	static constexpr int kOffersPerRow = 3;

	void addStaticScreenVars(Json::Value& vars) override {
		vars["$requires_restore_button"] = false;
	}

	void onOpen(GuiContext* ctx) override {
		BedrockScreenController::onOpen(ctx);
		const auto& cats = getStoreCategories1021();
		mCategoryOffsets.assign(cats.size(), 0);
		if (!cats.empty() && !cats[0].offers.empty()) {
			mFeatured = cats[0].offers[0];
		}

		bindString("#featured_texture_path", [this]() { return mFeatured.texture; });
		bindString("#featured_texture_file_system", []() { return std::string(); });
		bindBool("#new_featured_offer", [this]() { return mFeatured.featured; });
		bindString("#featured_title", [this]() { return mFeatured.title; });
		bindString("#featured_desc", [this]() { return mFeatured.description; });
		bindString("#featured_price", [this]() {
			if (mFeatured.category == "skinpack" || mFeatured.category == "mashup") {
				return std::string("Included - Open Skins");
			}
			return std::string("Included");
		});

		bindJson("#category_grid_dimensions", []() {
			const auto& catsRef = getStoreCategories1021();
			Json::Value a(Json::arrayValue);
			a.append(1);
			a.append(static_cast<int>(catsRef.size()));
			return a;
		});
		bindJson("#offer_grid_dimensions", []() {
			Json::Value a(Json::arrayValue);
			a.append(kOffersPerRow);
			a.append(1);
			return a;
		});

		bindStringForCollection("category_collection", "#offer_category_name", [](int catIdx) {
			const auto& catsRef = getStoreCategories1021();
			if (catIdx < 0 || catIdx >= static_cast<int>(catsRef.size())) return std::string();
			return catsRef[static_cast<size_t>(catIdx)].name;
		});

		bindNestedForCollection("offers_collection", "#valid_offer_index", [this](int slotIdx, const std::unordered_map<std::string, int>& anc) {
			return Json::Value(resolveOffer(slotIdx, anc) != nullptr);
		});
		bindNestedForCollection("offers_collection", "#offer_texture_name", [this](int slotIdx, const std::unordered_map<std::string, int>& anc) {
			const StoreOffer1021* o = resolveOffer(slotIdx, anc);
			return Json::Value(o ? o->texture : std::string());
		});
		bindNestedForCollection("offers_collection", "#offer_texture_file_system", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(std::string());
		});
		bindNestedForCollection("offers_collection", "#progress_visible", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(false);
		});
		bindNestedForCollection("offers_collection", "#progress_percentage", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(0.0f);
		});
		bindNestedForCollection("offers_collection", "#offer_debug_visible", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(false);
		});
		bindNestedForCollection("offers_collection", "#offer_debug_text", [](int, const std::unordered_map<std::string, int>&) {
			return Json::Value(std::string());
		});
		bindNestedForCollection("offers_collection", "#new_offer", [this](int slotIdx, const std::unordered_map<std::string, int>& anc) {
			int catIdx = 0;
			auto it = anc.find("category_collection");
			if (it != anc.end()) catIdx = it->second;
			int off = (catIdx >= 0 && catIdx < static_cast<int>(mCategoryOffsets.size())) ? mCategoryOffsets[static_cast<size_t>(catIdx)] : 0;
			return Json::Value(catIdx == 0 && off == 0 && slotIdx == 0);
		});

		registerButtonClickHandler("button.cycle_offer_left", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int catIdx = bag.getInt("#collection_index", -1);
			if (catIdx < 0) {
				auto it = ctrl.collectionIndices.find("category_collection");
				if (it != ctrl.collectionIndices.end()) catIdx = it->second;
			}
			const auto& catsRef = getStoreCategories1021();
			if (catIdx >= 0 && catIdx < static_cast<int>(catsRef.size())) {
				int n = static_cast<int>(catsRef[static_cast<size_t>(catIdx)].offers.size());
				if (n > kOffersPerRow) {
					int& off = mCategoryOffsets[static_cast<size_t>(catIdx)];
					off = ((off - kOffersPerRow) % n + n) % n;
				}
			}
		});
		registerButtonClickHandler("button.cycle_offer_right", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int catIdx = bag.getInt("#collection_index", -1);
			if (catIdx < 0) {
				auto it = ctrl.collectionIndices.find("category_collection");
				if (it != ctrl.collectionIndices.end()) catIdx = it->second;
			}
			const auto& catsRef = getStoreCategories1021();
			if (catIdx >= 0 && catIdx < static_cast<int>(catsRef.size())) {
				int n = static_cast<int>(catsRef[static_cast<size_t>(catIdx)].offers.size());
				if (n > kOffersPerRow) {
					int& off = mCategoryOffsets[static_cast<size_t>(catIdx)];
					off = (off + kOffersPerRow) % n;
				}
			}
		});
		registerButtonClickHandler("button.select_offer", [this](UIControl& ctrl, UIPropertyBag& bag) {
			int catIdx = bag.getInt("#category_collection_index", -1);
			int slotIdx = bag.getInt("#offers_collection_index", -1);
			if (catIdx < 0) {
				auto it = ctrl.collectionIndices.find("category_collection");
				if (it != ctrl.collectionIndices.end()) catIdx = it->second;
			}
			if (slotIdx < 0) {
				auto it = ctrl.collectionIndices.find("offers_collection");
				if (it != ctrl.collectionIndices.end()) slotIdx = it->second;
			}
			std::unordered_map<std::string, int> anc;
			anc["category_collection"] = catIdx;
			if (const StoreOffer1021* o = resolveOffer(slotIdx, anc)) {
				mFeatured = *o;
			}
		});
		registerButtonClickHandler("button.select_featured", [this](UIControl&, UIPropertyBag&) {
			if (mFeatured.category == "skinpack" || mFeatured.category == "mashup") {
				scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openSkinPicker(ctx); });
			}
		});
		registerButtonClickHandler("button.menu_exit", [this](UIControl&, UIPropertyBag&) {
			scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		});
	}

	void onTreeBuilt(VisualTree& tree) override {
		mTree = &tree;
		mPolishedCategories = false;
	}

	void tick(GuiContext* ctx) override {
		BedrockScreenController::tick(ctx);
		if (mTree && !mPolishedCategories) {
			if (UIControl* cGrid = mTree->findControl("category_grid")) {
				if (!cGrid->children.empty()) {
					mPolishedCategories = true;
					const auto& catsRef = getStoreCategories1021();
					for (size_t i = 0; i < cGrid->children.size() && i < catsRef.size(); ++i) {
						UIControl* row = cGrid->children[i].get();
						if (!row) continue;
						const bool canCycle = static_cast<int>(catsRef[i].offers.size()) > kOffersPerRow;
						if (!canCycle) {
							std::vector<UIControl*> st = { row };
							while (!st.empty()) {
								UIControl* n = st.back(); st.pop_back();
								if (!n) continue;
								if (n->type == UIControlType::Button) {
									std::string act = n->getPrimaryClickAction();
									if (act == "button.cycle_offer_left" || act == "button.cycle_offer_right") {
										n->enabled = false;
										n->updateVisualStateChildren();
									}
								}
								for (auto& ch : n->children) if (ch) st.push_back(ch.get());
							}
						}
					}
				}
			}
		}
	}

	bool handleBackPressed() override {
		scheduleDeferredAction([ctx = mCtx]() { ScreenFactory::openStartMenu(ctx); });
		return true;
	}

private:
	const StoreOffer1021* resolveOffer(int slotIdx, const std::unordered_map<std::string, int>& anc) const {
		int catIdx = 0;
		auto it = anc.find("category_collection");
		if (it != anc.end()) catIdx = it->second;
		const auto& catsRef = getStoreCategories1021();
		if (catIdx < 0 || catIdx >= static_cast<int>(catsRef.size())) return nullptr;
		const auto& offers = catsRef[static_cast<size_t>(catIdx)].offers;
		if (slotIdx < 0 || slotIdx >= static_cast<int>(offers.size())) return nullptr;
		int off = (catIdx < static_cast<int>(mCategoryOffsets.size())) ? mCategoryOffsets[static_cast<size_t>(catIdx)] : 0;
		int realIdx = (off + slotIdx) % static_cast<int>(offers.size());
		return &offers[static_cast<size_t>(realIdx)];
	}

	VisualTree* mTree = nullptr;
	bool mPolishedCategories = false;
	StoreOffer1021 mFeatured;
	std::vector<int> mCategoryOffsets;
};

} // namespace

Screen* createStartMenuScene1021() {
	return new UIScene("start.start_screen", std::make_shared<StartMenuScreenController1021>(), true);
}

Screen* createPlayScene1021(bool localWorldsTab) {
	return new UIScene("play.play_screen", std::make_shared<PlayScreenController1021>(localWorldsTab), true);
}

Screen* createAddExternalServerScene1021(int editServerId) {
	const char* def = (editServerId >= 0)
		? "add_external_server.add_external_server_screen_edit"
		: "add_external_server.add_external_server_screen_new";
	return new UIScene(def, std::make_shared<AddExternalServerScreenController1021>(editServerId), true);
}

Screen* createSettingsScene1021(bool fromPause) {
	const char* def = fromPause
		? "settings.screen_world_controls_and_settings"
		: "settings.screen_controls_and_settings";
	SettingsMode1021 mode = fromPause
		? SettingsMode1021::WorldControlsAndSettings
		: SettingsMode1021::ControlsAndSettings;
	return new UIScene(def, std::make_shared<SettingsScreenController1021>(mode), !fromPause);
}

Screen* createWorldCreateScene1021() {
	return new UIScene("settings.screen_world_create", std::make_shared<SettingsScreenController1021>(SettingsMode1021::WorldCreate), true);
}

Screen* createWorldEditScene1021(const std::string& worldDir) {
	return new UIScene("settings.screen_world_edit", std::make_shared<SettingsScreenController1021>(SettingsMode1021::WorldEdit, worldDir), true);
}

Screen* createPauseScene1021() {
	return new UIScene("pause.pause_screen", std::make_shared<PauseScreenController1021>(), false);
}

Screen* createSkinPickerScene1021() {
	return new UIScene("skin_picker.skin_picker_screen", std::make_shared<SkinPickerScreenController1021>(), true);
}

Screen* createStoreScene1021() {
	return new UIScene("store.store_screen", std::make_shared<StoreScreenController1021>(), true);
}

} // namespace ui1021
