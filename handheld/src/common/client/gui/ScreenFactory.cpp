#include "ScreenFactory.h"
#include "Options.h"
#include "Screen.h"
#include "StartMenuScreen.h"
#include "PlayScreen.h"
#include "SelectWorldScreen.h"
#include "CreateWorldScreen.h"
#include "DeleteWorldScreen.h"
#include "AddExternalServerScreen.h"
#include "OptionsScreen.h"
#include "PauseScreen.h"
#include "ProgressScreen.h"
#include "ChatScreen.h"
#include "DeathScreen.h"
#include "InBedScreen.h"
#include "DisconnectionScreen.h"
#include "InventoryScreens.h"
#include "client/ui_1021/MenuControllers1021.h"
#include "client/ui_1021/HudAndUtilControllers1021.h"
#include "client/ui_1021/ContainerControllers1021.h"

namespace ScreenFactory {

namespace {
ActiveScreenTag gLastTag = ActiveScreenTag::None;
bool gLastLocalWorlds = true;
std::string gLastWorldName;
std::string gLastWorldPath;
std::string gLastProgressTitle = "Generating world";
std::string gLastChatInitial;
std::string gLastDisconnectReason = "Disconnected from server";
bool gLastWorkbench2x2 = false;
BlockCoordKey gLastPos{};
BlockCoordKey gLastPos2{};
bool gLastChestDouble = false;
int gLastHorseMobId = 0;
std::string gLastContainerTitle;
int gLastContainerCols = 3;
int gLastContainerRows = 3;
Container* gLastDirectContainer = nullptr;
SignBlockEntity* gLastSign = nullptr;
bool gLastFromPause = false;
bool gLastUpsellRealmsOnly = false;
int gLastXblContext = 0;
int gLastXblReturnTarget = 0;

inline bool isTouch081(GuiContext* ctx) {
	return ctx && ctx->options && ctx->options->isClassic081UI();
}
inline bool isBedrock1021(GuiContext* ctx) {
	return ctx && ctx->options && ctx->options->isBedrock1021UI();
}
} // namespace

ActiveScreenTag getLastOpenedTag() {
	return gLastTag;
}

void openStartMenu(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::StartMenu;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createStartMenuScene1021());
		return;
	}
	ctx->setScreen(new StartMenuScreen());
}

void openPlay(GuiContext* ctx, bool localWorlds) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Play;
	gLastLocalWorlds = localWorlds;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createPlayScene1021(localWorlds));
		return;
	}
	if (isTouch081(ctx) || !localWorlds) {
		ctx->setScreen(new PlayScreen(localWorlds));
	} else {
		ctx->setScreen(new SelectWorldScreen());
	}
}

void openCreateWorld(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::CreateWorld;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createWorldCreateScene1021());
		return;
	}
	ctx->setScreen(new CreateWorldScreen());
}

void openEditWorld(GuiContext* ctx, const std::string& worldPath) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::EditWorld;
	gLastWorldPath = worldPath;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createWorldEditScene1021(worldPath));
		return;
	}
	openPlay(ctx, true);
}

void openDeleteWorld(GuiContext* ctx, const std::string& worldName, const std::string& worldPath) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::DeleteWorld;
	gLastWorldName = worldName;
	gLastWorldPath = worldPath;
	ctx->setScreen(new DeleteWorldScreen(worldName, worldPath));
}

void openAddExternalServer(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::AddExternalServer;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createAddExternalServerScene1021(-1));
		return;
	}
	ctx->setScreen(new AddExternalServerScreen());
}

void openOptions(GuiContext* ctx, bool fromPause) {
	if (!ctx) return;
	gLastTag = fromPause ? ActiveScreenTag::OptionsFromPause : ActiveScreenTag::OptionsFromStart;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createSettingsScene1021(fromPause));
		return;
	}
	ctx->setScreen(new OptionsScreen(fromPause));
}

void openSkinPicker(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::SkinPicker;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createSkinPickerScene1021());
		return;
	}
	openStartMenu(ctx);
}

void openStore(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Store;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createStoreScene1021());
		return;
	}
	openStartMenu(ctx);
}

void openAchievements(GuiContext* ctx, bool fromPause) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Achievements;
	gLastFromPause = fromPause;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createAchievementsScene1021(fromPause));
		return;
	}
	if (fromPause) openPause(ctx);
	else openStartMenu(ctx);
}

void openWorldTemplates(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::WorldTemplates;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createWorldTemplatesScene1021());
		return;
	}
	openCreateWorld(ctx);
}

void openCreateWorldUpsell(GuiContext* ctx, bool realmsOnly) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::CreateWorldUpsell;
	gLastUpsellRealmsOnly = realmsOnly;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createCreateWorldUpsellScene1021(realmsOnly));
		return;
	}
	openPlay(ctx, true);
}

void openPatchNotes(GuiContext* ctx, bool fromPause) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::PatchNotes;
	gLastFromPause = fromPause;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createPatchNotesScene1021(fromPause));
		return;
	}
	openOptions(ctx, fromPause);
}

void openInvite(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Invite;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createInviteScene1021());
		return;
	}
	openPause(ctx);
}

void openSeedPicker(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::SeedPicker;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createSeedPickerScene1021());
		return;
	}
	openCreateWorld(ctx);
}

void openXblSignIn(GuiContext* ctx, int contextId, int returnTargetId) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::XblSignIn;
	gLastXblContext = contextId;
	gLastXblReturnTarget = returnTargetId;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createXblSignInScene1021(
			static_cast<ui1021::XblSignInContext>(contextId),
			static_cast<ui1021::XblSignInReturnTarget>(returnTargetId)));
		return;
	}
	openStartMenu(ctx);
}

void openPause(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Pause;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createPauseScene1021());
		return;
	}
	ctx->setScreen(new PauseScreen());
}

void openProgress(GuiContext* ctx, const std::string& title) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Progress;
	gLastProgressTitle = title;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createProgressScene1021(title));
		return;
	}
	ctx->setScreen(new ProgressScreen(title));
}

void openChat(GuiContext* ctx, const std::string& initialText) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Chat;
	gLastChatInitial = initialText;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createChatScene1021(initialText));
		return;
	}
	ctx->setScreen(new ChatScreen(initialText));
}

void openDeath(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Death;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createDeathScene1021());
		return;
	}
	ctx->setScreen(new DeathScreen());
}

void openInBed(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::InBed;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createInBedScene1021());
		return;
	}
	ctx->setScreen(new InBedScreen());
}

void openDisconnect(GuiContext* ctx, const std::string& reason) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Disconnect;
	gLastDisconnectReason = reason;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createDisconnectScene1021(reason));
		return;
	}
	ctx->setScreen(new DisconnectionScreen(reason));
}

void openInventory(GuiContext* ctx) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Inventory;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createInventoryScene1021(ctx->isCreative));
		return;
	}
	if (ctx->isCreative) {
		ctx->setScreen(new CreativeInventoryScreen());
	} else {
		ctx->setScreen(new InventoryScreen());
	}
}

void openWorkbench(GuiContext* ctx, bool is2x2, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Workbench;
	gLastWorkbench2x2 = is2x2;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createWorkbenchScene1021(is2x2, pos));
		return;
	}
	ctx->setScreen(new WorkbenchScreen(is2x2));
}

void openChest(GuiContext* ctx, const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Chest;
	gLastPos = primaryPos;
	gLastPos2 = secondaryPos;
	gLastChestDouble = isDouble;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createChestScene1021(primaryPos, isDouble, secondaryPos));
		return;
	}
	ctx->setScreen(new ChestScreen(primaryPos, isDouble, secondaryPos));
}

void openEnderChest(GuiContext* ctx, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::EnderChest;
	gLastPos = storagePos;
	gLastPos2 = visualPos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createEnderChestScene1021(storagePos, visualPos));
		return;
	}
	ctx->setScreen(new ChestScreen(storagePos, visualPos));
}

void openHorseChest(GuiContext* ctx, int mobId, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::HorseChest;
	gLastHorseMobId = mobId;
	gLastPos = storagePos;
	gLastPos2 = visualPos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createHorseScene1021(mobId, storagePos, visualPos));
		return;
	}
	ctx->setScreen(new ChestScreen(storagePos, visualPos));
}

void openFurnace(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Furnace;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createFurnaceScene1021(pos));
		return;
	}
	ctx->setScreen(new FurnaceScreen(pos));
}

void openAnvil(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Anvil;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createAnvilScene1021(pos));
		return;
	}
	ctx->setScreen(new AnvilScreen(pos));
}

void openEnchanting(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Enchanting;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createEnchantingScene1021(pos));
		return;
	}
	ctx->setScreen(new EnchantingScreen(pos));
}

void openBrewingStand(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::BrewingStand;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createBrewingStandScene1021(pos));
		return;
	}
	ctx->setScreen(new BrewingStandScreen(pos));
}

void openBeacon(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Beacon;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createBeaconScene1021(pos));
		return;
	}
	ctx->setScreen(new BeaconScreen(pos));
}

void openRedstoneContainer(GuiContext* ctx, const BlockCoordKey& pos, const std::string& title, int cols, int rows, Container* directContainer) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::RedstoneContainer;
	gLastPos = pos;
	gLastContainerTitle = title;
	gLastContainerCols = cols;
	gLastContainerRows = rows;
	gLastDirectContainer = directContainer;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createRedstoneContainerScene1021(pos, title, cols, rows, directContainer));
		return;
	}
	ctx->setScreen(new ContainerBlockEntityScreen(pos, title, cols, rows, directContainer));
}

void openChalkboard(GuiContext* ctx, const BlockCoordKey& pos) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::Chalkboard;
	gLastPos = pos;
	if (isBedrock1021(ctx)) {
		ctx->setScreen(ui1021::createChalkboardScene1021(pos));
		return;
	}
	ctx->setScreen(new ChalkboardScreen(pos));
}

void openTextEdit(GuiContext* ctx, SignBlockEntity* sign) {
	if (!ctx) return;
	gLastTag = ActiveScreenTag::TextEdit;
	gLastSign = sign;
	ctx->setScreen(new TextEditScreen(sign));
}

void refreshActiveScreenForUIMode(GuiContext* ctx) {
	ui1021::HudOverlay1021::instance().invalidate();
	if (!ctx || !ctx->currentScreen) return;
	switch (gLastTag) {
	case ActiveScreenTag::StartMenu: openStartMenu(ctx); break;
	case ActiveScreenTag::Play: openPlay(ctx, gLastLocalWorlds); break;
	case ActiveScreenTag::CreateWorld: openCreateWorld(ctx); break;
	case ActiveScreenTag::EditWorld: openEditWorld(ctx, gLastWorldPath); break;
	case ActiveScreenTag::DeleteWorld: openDeleteWorld(ctx, gLastWorldName, gLastWorldPath); break;
	case ActiveScreenTag::AddExternalServer: openAddExternalServer(ctx); break;
	case ActiveScreenTag::OptionsFromStart: openOptions(ctx, false); break;
	case ActiveScreenTag::OptionsFromPause: openOptions(ctx, true); break;
	case ActiveScreenTag::SkinPicker: openSkinPicker(ctx); break;
	case ActiveScreenTag::Store: openStore(ctx); break;
	case ActiveScreenTag::Achievements: openAchievements(ctx, gLastFromPause); break;
	case ActiveScreenTag::WorldTemplates: openWorldTemplates(ctx); break;
	case ActiveScreenTag::CreateWorldUpsell: openCreateWorldUpsell(ctx, gLastUpsellRealmsOnly); break;
	case ActiveScreenTag::PatchNotes: openPatchNotes(ctx, gLastFromPause); break;
	case ActiveScreenTag::Invite: openInvite(ctx); break;
	case ActiveScreenTag::SeedPicker: openSeedPicker(ctx); break;
	case ActiveScreenTag::XblSignIn: openXblSignIn(ctx, gLastXblContext, gLastXblReturnTarget); break;
	case ActiveScreenTag::Pause: openPause(ctx); break;
	case ActiveScreenTag::Progress: openProgress(ctx, gLastProgressTitle); break;
	case ActiveScreenTag::Chat: openChat(ctx, gLastChatInitial); break;
	case ActiveScreenTag::Death: openDeath(ctx); break;
	case ActiveScreenTag::InBed: openInBed(ctx); break;
	case ActiveScreenTag::Disconnect: openDisconnect(ctx, gLastDisconnectReason); break;
	case ActiveScreenTag::Inventory: openInventory(ctx); break;
	case ActiveScreenTag::Workbench: openWorkbench(ctx, gLastWorkbench2x2, gLastPos); break;
	case ActiveScreenTag::Chest: openChest(ctx, gLastPos, gLastChestDouble, gLastPos2); break;
	case ActiveScreenTag::EnderChest: openEnderChest(ctx, gLastPos, gLastPos2); break;
	case ActiveScreenTag::HorseChest: openHorseChest(ctx, gLastHorseMobId, gLastPos, gLastPos2); break;
	case ActiveScreenTag::Furnace: openFurnace(ctx, gLastPos); break;
	case ActiveScreenTag::Anvil: openAnvil(ctx, gLastPos); break;
	case ActiveScreenTag::Enchanting: openEnchanting(ctx, gLastPos); break;
	case ActiveScreenTag::BrewingStand: openBrewingStand(ctx, gLastPos); break;
	case ActiveScreenTag::Beacon: openBeacon(ctx, gLastPos); break;
	case ActiveScreenTag::RedstoneContainer: openRedstoneContainer(ctx, gLastPos, gLastContainerTitle, gLastContainerCols, gLastContainerRows, gLastDirectContainer); break;
	case ActiveScreenTag::Chalkboard: openChalkboard(ctx, gLastPos); break;
	case ActiveScreenTag::TextEdit: openTextEdit(ctx, gLastSign); break;
	default:
		ctx->currentScreen->init(ctx, ctx->guiWidth, ctx->guiHeight);
		break;
	}
}

} // namespace ScreenFactory
