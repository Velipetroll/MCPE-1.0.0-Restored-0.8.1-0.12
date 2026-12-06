#pragma once

#include "client/gui/Screen.h"
#include "client/gui/GuiContext.h"
#include <memory>
#include <string>

class Font;
class Options;

namespace ui1021 {

class UIScene;

// Persistent HUD overlay driving hud.hud_screen for both 1.0.2.1 Pocket and 1.0.2.1 Classic profiles.
class HudOverlay1021 {
public:
	static HudOverlay1021& instance();

	void invalidate();
	void render(float partialTicks, int guiW, int guiH, Options* options, Font* font, GuiContext* ctx);
	bool handleClick(int guiX, int guiY, int guiW, int guiH, GuiContext* ctx);

private:
	HudOverlay1021() = default;
	void ensureBuilt(int guiW, int guiH, Options* options, Font* font, GuiContext* ctx);

	std::unique_ptr<UIScene> mScene;
	int mLastProfile = -1;
	int mLastGuiW = -1;
	int mLastGuiH = -1;
};

// Phase 4 In-Game Utility UIScene factories
Screen* createDeathScene1021();
Screen* createChatScene1021(const std::string& initialText = "");
Screen* createInBedScene1021();
Screen* createProgressScene1021(const std::string& title = "Generating world");
Screen* createDisconnectScene1021(const std::string& reason = "Disconnected from server");
Screen* createChalkboardScene1021(const BlockCoordKey& pos);

} // namespace ui1021
