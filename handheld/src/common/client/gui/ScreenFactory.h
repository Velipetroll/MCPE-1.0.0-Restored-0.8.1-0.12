#pragma once

#include "GuiContext.h"
#include <string>

class Screen;
class SignBlockEntity;
class Container;

namespace ScreenFactory {

enum class ActiveScreenTag {
	None,
	StartMenu,
	Play,
	CreateWorld,
	EditWorld,
	DeleteWorld,
	AddExternalServer,
	OptionsFromStart,
	OptionsFromPause,
	SkinPicker,
	Store,
	Achievements,
	WorldTemplates,
	CreateWorldUpsell,
	PatchNotes,
	Invite,
	SeedPicker,
	XblSignIn,
	Pause,
	Progress,
	Chat,
	Death,
	InBed,
	Disconnect,
	Inventory,
	Workbench,
	Chest,
	EnderChest,
	HorseChest,
	Furnace,
	Anvil,
	Enchanting,
	BrewingStand,
	Beacon,
	RedstoneContainer,
	Chalkboard,
	TextEdit
};

void openStartMenu(GuiContext* ctx);
void openPlay(GuiContext* ctx, bool localWorlds = true);
void openCreateWorld(GuiContext* ctx);
void openEditWorld(GuiContext* ctx, const std::string& worldPath);
void openDeleteWorld(GuiContext* ctx, const std::string& worldName, const std::string& worldPath);
void openAddExternalServer(GuiContext* ctx);
void openOptions(GuiContext* ctx, bool fromPause = false);
void openSkinPicker(GuiContext* ctx);
void openStore(GuiContext* ctx);
void openAchievements(GuiContext* ctx, bool fromPause = false);
void openWorldTemplates(GuiContext* ctx);
void openCreateWorldUpsell(GuiContext* ctx, bool realmsOnly = false);
void openPatchNotes(GuiContext* ctx, bool fromPause = false);
void openInvite(GuiContext* ctx);
void openSeedPicker(GuiContext* ctx);
void openXblSignIn(GuiContext* ctx, int contextId = 0, int returnTargetId = 0);
void openPause(GuiContext* ctx);
void openProgress(GuiContext* ctx, const std::string& title = "Generating world");
void openChat(GuiContext* ctx, const std::string& initialText = "");
void openDeath(GuiContext* ctx);
void openInBed(GuiContext* ctx);
void openDisconnect(GuiContext* ctx, const std::string& reason = "Disconnected from server");

void openInventory(GuiContext* ctx);
void openWorkbench(GuiContext* ctx, bool is2x2 = false, const BlockCoordKey& pos = BlockCoordKey{});
void openChest(GuiContext* ctx, const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos = BlockCoordKey{});
void openEnderChest(GuiContext* ctx, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos);
void openHorseChest(GuiContext* ctx, int mobId, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos);
void openFurnace(GuiContext* ctx, const BlockCoordKey& pos);
void openAnvil(GuiContext* ctx, const BlockCoordKey& pos);
void openEnchanting(GuiContext* ctx, const BlockCoordKey& pos);
void openBrewingStand(GuiContext* ctx, const BlockCoordKey& pos);
void openBeacon(GuiContext* ctx, const BlockCoordKey& pos);
void openRedstoneContainer(GuiContext* ctx, const BlockCoordKey& pos, const std::string& title, int cols, int rows, Container* directContainer = nullptr);
void openChalkboard(GuiContext* ctx, const BlockCoordKey& pos);
void openTextEdit(GuiContext* ctx, SignBlockEntity* sign);

ActiveScreenTag getLastOpenedTag();
void refreshActiveScreenForUIMode(GuiContext* ctx);

} // namespace ScreenFactory
