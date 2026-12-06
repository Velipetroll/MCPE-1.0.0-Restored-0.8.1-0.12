#pragma once

#include "client/gui/Screen.h"
#include <string>

struct GuiContext;

namespace ui1021 {

enum class XblSignInContext {
	General,
	Achievements,
	Friends,
	Realms
};

enum class XblSignInReturnTarget {
	StartMenu,
	PlayFriends,
	SettingsStart,
	SettingsPause,
	WorldTemplates,
	CreateWorldUpsell,
	Invite
};

struct WorldCreateDraft1021 {
	std::string name = "My World";
	std::string seed;
	bool isCreative = false;
	int difficulty = 2;
	bool allowCheats = false;
	bool alwaysDay = false;
	int worldType = 1; // 0=Flat, 1=Infinite, 2=Old
	bool multiplayerGame = true;
	bool serverVisible = true;
	bool xboxLiveVisible = true;
};

WorldCreateDraft1021& getWorldCreateDraft1021();
void resetWorldCreateDraft1021(const std::string& name = "My World", const std::string& seed = "");

// Factory functions creating MCPE 1.0.2.1 JSON-UI UIScene instances for Phase 3 menus.
Screen* createStartMenuScene1021();
Screen* createPlayScene1021(bool localWorldsTab = true);
Screen* createAddExternalServerScene1021(int editServerId = -1);
Screen* createSettingsScene1021(bool fromPause);
Screen* createWorldCreateScene1021();
Screen* createWorldEditScene1021(const std::string& worldDir);
Screen* createPauseScene1021();
Screen* createSkinPickerScene1021();
Screen* createStoreScene1021();
Screen* createAchievementsScene1021(bool fromPause = false);
Screen* createWorldTemplatesScene1021();
Screen* createCreateWorldUpsellScene1021(bool realmsOnly = false);
Screen* createPatchNotesScene1021(bool fromPause = false);
Screen* createInviteScene1021();
Screen* createSeedPickerScene1021();
Screen* createXblSignInScene1021(XblSignInContext reason, XblSignInReturnTarget returnTarget);

} // namespace ui1021
