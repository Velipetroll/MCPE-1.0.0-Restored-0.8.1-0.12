#pragma once

#include "client/ui_1021/UIControl.h"
#include "client/gui/GuiComponent.h"
#include <vector>

struct GuiContext;
class Font;
class ItemInstance;

namespace ui1021 {

struct ScissorRect {
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
};

// Low-level OpenGL 2D/3D renderer for MCPE 1.0.2.1 JSON-UI controls and custom renderers.
class MinecraftUIRenderContext {
public:
	MinecraftUIRenderContext(GuiContext* ctx, Font* font, int guiW, int guiH);

	// Loads a texture from the dedicated 1.0.2.1 overlay pack (assets/resource_packs/vanilla_1021/)
	// first, falling back to vanilla/ only if absent. Uses a distinct cache key so PC & 0.8.1 are untouched.
	static GuiTextureInfo load1021Texture(const std::string& relativePath);
	static void invalidate1021Texture(const std::string& relativePath);

	void pushScissor(float guiX, float guiY, float guiW, float guiH);
	void popScissor();
	void clearScissors();
	ScissorRect computeScissorRect(float guiX, float guiY, float guiW, float guiH) const;
	static ScissorRect intersectScissor(const ScissorRect& a, const ScissorRect& b);
	void setScissorRect(bool enabled, const ScissorRect& r);

	void drawRectFilled(float x, float y, float w, float h, float r, float g, float b, float a) const;
	void drawGradient(float x, float y, float w, float h, uint32_t topArgb, uint32_t botArgb) const;
	void drawBorder(float x, float y, float w, float h, float thickness, float r, float g, float b, float a) const;

	void drawImageControl(const UIControl& ctrl) const;
	void drawLabelControl(const UIControl& ctrl) const;
	void drawTexturedQuad(
		const std::string& texPath,
		float x, float y, float w, float h,
		float u, float v, float uw, float vh,
		float r, float g, float b, float a,
		bool tiled = false,
		ClipDirection clipDir = ClipDirection::None,
		float clipRatio = 0.0f) const;
	void drawNineSlice(
		const std::string& texPath,
		float x, float y, float w, float h,
		float u, float v, float uw, float vh,
		float left, float top, float right, float bottom,
		float r, float g, float b, float a,
		ClipDirection clipDir = ClipDirection::None,
		float clipRatio = 0.0f) const;

	// Built-in 1.0.2.1 CustomRenderComponent implementations
	void renderPanorama(float timeSec, int guiW, int guiH) const;
	void renderSplashText(const std::string& splash, float cx, float cy, float timeSec) const;
	void renderHoverTooltip(const std::string& text, int mouseX, int mouseY) const;
	void renderItemInRect(const ItemInstance& item, const UIRect& rect, bool drawCount = true) const;
	void renderPaperDoll(
		const UIRect& rect,
		int mouseX,
		int mouseY,
		bool showArmor,
		float extraYawDeg = 0.0f,
		float timeSec = 0.0f,
		const std::string& skinTexPath = "",
		bool slimArms = false,
		bool trackCursor = true,
		const std::string& capeTexPath = "__OPTIONS__") const;
	void renderLiveHorse(const UIRect& rect, int mouseX, int mouseY) const;
	void renderEnchantingBook(const UIRect& rect, float timeSec) const;
	void renderProgressBar(const UIRect& rect, float progress, float r, float g, float b, float a) const;
	void renderNameTag(const UIRect& rect, const std::string& name) const;
	void renderVignette() const;

	GuiContext* getContext() const { return mCtx; }
	Font* getFont() const { return mFont; }
	int getGuiWidth() const { return mGuiW; }
	int getGuiHeight() const { return mGuiH; }

private:
	void applyTopScissor() const;
	void drawSubQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1) const;

	GuiContext* mCtx = nullptr;
	Font* mFont = nullptr;
	int mGuiW = 1;
	int mGuiH = 1;
	GuiComponent mGuiHelper;
	std::vector<ScissorRect> mScissorStack;
};

} // namespace ui1021
