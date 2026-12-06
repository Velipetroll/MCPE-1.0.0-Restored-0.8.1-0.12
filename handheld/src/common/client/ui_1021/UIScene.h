#pragma once

#include "client/gui/Screen.h"
#include "client/ui_1021/UIControl.h"
#include "client/ui_1021/BedrockScreenController.h"
#include <memory>
#include <string>

namespace ui1021 {

// Screen adapter connecting a resolved 1.0.2.1 VisualTree and BedrockScreenController
// to MCPE-1.0.0-Restored's Screen loop.
class UIScene : public Screen {
public:
	UIScene(const std::string& screenDefRef, std::shared_ptr<BedrockScreenController> controller, bool isPreGame = false);
	~UIScene() override;

	using Screen::init;
	void init() override;
	void setupPositions() override;
	void tick() override;
	void render(int mouseX, int mouseY, float partialTicks) override;
	void mouseClicked(int x, int y, int button) override;
	void mouseReleased(int x, int y, int button) override;
	void mouseScrolled(double yoffset) override;
	void keyPressed(int key) override;
	void charTyped(unsigned int codepoint) override;
	bool handleBackEvent(bool isDown = false) override;
	bool renderGameBehind() const override;
	bool isPauseScreen() const override;

	VisualTree& getVisualTree() { return mTree; }
	const std::shared_ptr<BedrockScreenController>& getController() const { return mController; }

private:
	void drawSingleNode(UIControl* node, MinecraftUIRenderContext& rctx, int mouseX, int mouseY);
	UIControl* hitTestInteractive(UIControl* node, float mx, float my, bool wantScrollView = false);
	void updateHoverAndDrag(int mouseX, int mouseY);
	void updateSliderFromMouse(UIControl& slider, int mouseX);
	void updateScrollbarFromMouse(UIControl& scrollView, int mouseY);
	static UIControl* findAncestorScrollView(UIControl* node);
	void clearFocus();

	std::string mScreenDefRef;
	std::shared_ptr<BedrockScreenController> mController;
	bool mIsPreGame = false;
	VisualTree mTree;

	UIControl* mHoveredControl = nullptr;
	UIControl* mPressedControl = nullptr;
	UIControl* mFocusedEditBox = nullptr;
	UIControl* mDraggingSlider = nullptr;
	UIControl* mDraggingScrollbar = nullptr;
	UIControl* mDraggingPaperDoll = nullptr;
	float mPaperDollYaw = 0.0f;
	int mPaperDollDragStartX = 0;
	float mPaperDollDragStartYaw = 0.0f;
	UIControl* mLastClickControl = nullptr;
	float mLastClickTime = -10.0f;
	std::vector<UIControl*> mCursorOverlayNodes;
	int mLastMouseX = 0;
	int mLastMouseY = 0;
	float mElapsedSec = 0.0f;
	std::string mSplashText;
};

} // namespace ui1021
