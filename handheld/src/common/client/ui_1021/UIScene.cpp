#include "client/ui_1021/UIScene.h"
#include "client/ui_1021/UIDefRepository.h"
#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/gui/GuiContext.h"
#include "client/gui/GuiElement.h"
#include "client/gui/Options.h"
#include "client/gui/Font.h"
#include "world/item/ItemInstance.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <vector>

namespace ui1021 {

namespace {

const std::vector<std::string>& getAuthentic1021Splashes() {
	static std::vector<std::string> sSplashes;
	static bool sLoaded = false;
	if (!sLoaded) {
		sLoaded = true;
		std::string path = UIDefRepository::resolve1021AssetPath("splashes.json");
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
			if (reader.parse(doc, root, false) && root.isObject() && root["splashes"].isArray()) {
				const Json::Value& arr = root["splashes"];
				sSplashes.reserve(arr.size());
				for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
					if (arr[i].isString() && !arr[i].asString().empty()) {
						sSplashes.push_back(arr[i].asString());
					}
				}
			}
		}
		if (sSplashes.empty()) {
			sSplashes = {
				"100% pure!", "Pocket!", "Made by Mojang!", "Cubism!",
				"Awesome!", "Mostly harmless!", "Dramatic lighting!", "As seen on TV!"
			};
		}
	}
	return sSplashes;
}

// Persistent continuous panorama clock across pre-game menu transitions (Start -> Play -> Settings -> Progress)
float& sharedPanoramaClock() {
	static float sPanoramaSec = 0.0f;
	return sPanoramaSec;
}

} // namespace

UIScene::UIScene(const std::string& screenDefRef, std::shared_ptr<BedrockScreenController> controller, bool isPreGame)
	: mScreenDefRef(screenDefRef)
	, mController(std::move(controller))
	, mIsPreGame(isPreGame) {
	const auto& splashes = getAuthentic1021Splashes();
	static std::mt19937 sRng(
		static_cast<unsigned int>(std::random_device{}() ^
		static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count()))
	);
	std::uniform_int_distribution<size_t> dist(0, splashes.size() - 1);
	mSplashText = splashes[dist(sRng)];
}

UIScene::~UIScene() {
	if (mController) {
		mController->onLeave();
	}
}

void UIScene::init() {
	mHoveredControl = nullptr;
	mPressedControl = nullptr;
	mFocusedEditBox = nullptr;
	mDraggingSlider = nullptr;
	mDraggingScrollbar = nullptr;
	mDraggingPaperDoll = nullptr;

	UIDefRepository::instance().loadAll();
	Options* opts = context ? context->options : nullptr;
	Json::Value globalVars = UIDefRepository::createGlobalVars(opts, mIsPreGame);
	Json::Value staticVars(Json::objectValue);

	if (mController) {
		mController->onOpen(context);
		mController->addStaticScreenVars(staticVars);
	}

	mTree.build(mScreenDefRef, globalVars, staticVars);
	if (mController) {
		mController->onTreeBuilt(mTree);
		mTree.updateBindings(*mController);
	}
	mTree.layout(static_cast<float>(width), static_cast<float>(height), font);

	// Auto-focus any EditBox marked with "selected": true (e.g. chat_screen & chalkboard_screen)
	if (mTree.root) {
		std::vector<UIControl*> stack = { mTree.root.get() };
		while (!stack.empty()) {
			UIControl* n = stack.back();
			stack.pop_back();
			if (!n || !n->visible) continue;
			if (n->type == UIControlType::EditBox && n->autoFocus) {
				mFocusedEditBox = n;
				mFocusedEditBox->focused = true;
				break;
			}
			for (auto it = n->children.rbegin(); it != n->children.rend(); ++it) {
				if (*it) stack.push_back(it->get());
			}
		}
	}
}

void UIScene::setupPositions() {
	mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
}

void UIScene::tick() {
	float dt = context ? std::max(0.0f, std::min(0.1f, context->deltaTime)) : (1.0f / 60.0f);
	mElapsedSec += dt;
	if (mIsPreGame && !renderGameBehind()) {
		sharedPanoramaClock() += dt;
	}
	if (mController) {
		mController->tick(context);
		mTree.updateBindings(*mController);
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
		mController->flushDeferredActions();
	}
}

UIControl* UIScene::findAncestorScrollView(UIControl* node) {
	UIControl* cur = node;
	while (cur) {
		if (cur->type == UIControlType::ScrollView) return cur;
		cur = cur->parent;
	}
	return nullptr;
}

void UIScene::updateScrollbarFromMouse(UIControl& scrollView, int mouseY) {
	if (scrollView.maxScrollY <= 0.0f) return;
	UIControl* sb = scrollView.findChildByName("box", true);
	if (!sb || !sb->parent || sb->parent->rect.h <= 4.0f) return;
	float trackH = sb->parent->rect.h;
	float thumbH = sb->rect.h;
	float travel = std::max(1.0f, trackH - thumbH);
	float dy = static_cast<float>(mouseY) - scrollView.scrollbarDragStartY;
	float nextScroll = scrollView.scrollbarDragStartScroll + (dy / travel) * scrollView.maxScrollY;
	scrollView.scrollY = std::max(0.0f, std::min(scrollView.maxScrollY, nextScroll));
	mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
}

void UIScene::updateSliderFromMouse(UIControl& slider, int mouseX) {
	if (slider.rect.w <= 1.0f) return;
	float boxW = 10.0f;
	if (UIControl* box = !slider.sliderBoxControl.empty() ? slider.findChildByName(slider.sliderBoxControl, true) : nullptr) {
		if (box->rect.w > 1.0f) boxW = box->rect.w;
	}
	float usableW = std::max(1.0f, slider.rect.w - boxW);
	float t = (static_cast<float>(mouseX) - (slider.rect.x + boxW * 0.5f)) / usableW;
	t = std::max(0.0f, std::min(1.0f, t));
	int step = 0;
	if (slider.sliderSteps > 1) {
		step = static_cast<int>(std::round(t * static_cast<float>(slider.sliderSteps - 1)));
		step = std::max(0, std::min(slider.sliderSteps - 1, step));
		t = static_cast<float>(step) / static_cast<float>(slider.sliderSteps - 1);
	}
	if (std::fabs(t - slider.sliderValue) > 0.0005f || slider.sliderSteps > 1) {
		slider.sliderValue = t;
		if (mController) {
			mController->dispatchSliderChange(slider, t, step);
			mTree.updateBindings(*mController);
		}
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
	}
}

void UIScene::updateHoverAndDrag(int mouseX, int mouseY) {
	mLastMouseX = mouseX;
	mLastMouseY = mouseY;

	if (mDraggingPaperDoll) {
		float dx = static_cast<float>(mouseX - mPaperDollDragStartX);
		mPaperDollYaw = mPaperDollDragStartYaw - dx * 1.4f;
	}

	if (mDraggingScrollbar) {
		updateScrollbarFromMouse(*mDraggingScrollbar, mouseY);
	}

	if (mDraggingSlider) {
		updateSliderFromMouse(*mDraggingSlider, mouseX);
	}

	UIControl* newHover = hitTestInteractive(mTree.root.get(), static_cast<float>(mouseX), static_cast<float>(mouseY), false);
	if (newHover && newHover->type == UIControlType::SliderBox && newHover->parent && newHover->parent->type == UIControlType::Slider) {
		newHover = newHover->parent;
	}
	if (mHoveredControl != newHover) {
		if (mHoveredControl) {
			mHoveredControl->hovered = false;
			mHoveredControl->updateVisualStateChildren();
			if (mHoveredControl->type == UIControlType::Slider && !mHoveredControl->sliderBoxControl.empty()) {
				if (UIControl* box = mHoveredControl->findChildByName(mHoveredControl->sliderBoxControl, true)) {
					box->hovered = false;
					box->updateVisualStateChildren();
				}
			}
		}
		mHoveredControl = newHover;
		if (mHoveredControl) {
			mHoveredControl->hovered = true;
			bool stateChanged = mHoveredControl->updateVisualStateChildren();
			if (mHoveredControl->type == UIControlType::Slider && !mHoveredControl->sliderBoxControl.empty()) {
				if (UIControl* box = mHoveredControl->findChildByName(mHoveredControl->sliderBoxControl, true)) {
					box->hovered = true;
					stateChanged = box->updateVisualStateChildren() || stateChanged;
				}
			}
			if (stateChanged && mController) {
				mTree.refreshSubtreeBindings(mHoveredControl, *mController);
			}
		}
		// Immediately lay out newly revealed hover/default state children to prevent 1-frame flicker
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
	}
	if (mController) {
		mController->handleMouseHover(mHoveredControl, mouseX, mouseY);
	}
}

namespace {

struct DrawCmd {
	UIControl* node = nullptr;
	int effectiveLayer = 0;
	bool hasClip = false;
	ScissorRect clip;
};

inline bool rectsOverlapGui(const UIRect& a, const UIRect& b, float pad = 0.0f) {
	return (a.x + a.w + pad) > b.x && (b.x + b.w + pad) > a.x &&
	       (a.y + a.h + pad) > b.y && (b.y + b.h + pad) > a.y;
}

inline UIRect intersectRectGui(const UIRect& a, const UIRect& b) {
	float x0 = std::max(a.x, b.x);
	float y0 = std::max(a.y, b.y);
	float x1 = std::min(a.x + a.w, b.x + b.w);
	float y1 = std::min(a.y + a.h, b.y + b.h);
	return UIRect{ x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0) };
}

bool findOpenDropdown(UIControl* node, UIControl*& outDd, UIControl*& outContent) {
	if (!node || !node->visible) return false;
	if (node->type == UIControlType::Dropdown && node->dropdownExpanded && !node->dropdownContentControl.empty()) {
		UIControl* content = node->findChildByName(node->dropdownContentControl, true);
		if (!content && node->parent) {
			content = node->parent->findChildByName(node->dropdownContentControl, false);
		}
		if (content && content->visible) {
			outDd = node;
			outContent = content;
			return true;
		}
	}
	for (auto& ch : node->children) {
		if (ch && ch->visible && findOpenDropdown(ch.get(), outDd, outContent)) return true;
	}
	return false;
}

bool collapseAllDropdowns(UIControl* node, UIControl* exceptDd = nullptr) {
	if (!node) return false;
	bool changed = false;
	if (node->type == UIControlType::Dropdown && node->dropdownExpanded && node != exceptDd) {
		node->dropdownExpanded = false;
		node->toggleState = false;
		node->propertyBag.set("#toggle_state", Json::Value(false));
		node->updateVisualStateChildren();
		changed = true;
	}
	for (auto& ch : node->children) {
		if (ch && collapseAllDropdowns(ch.get(), exceptDd)) changed = true;
	}
	return changed;
}

void collectDrawCmdsRecursive(
	UIControl* node,
	const MinecraftUIRenderContext& rctx,
	float elapsedSec,
	bool hasClip,
	const ScissorRect& clip,
	const UIRect& clipGui,
	std::vector<DrawCmd>& outCmds,
	std::vector<UIControl*>& outCursorOverlays,
	bool includeFollowsCursor) {
	if (!node || !node->visible) return;
	if (!includeFollowsCursor && node->followsCursor) {
		outCursorOverlays.push_back(node);
		return;
	}

	// Modal dropdown popups (layer >= 40) render above outer scroll viewports without being clipped by them.
	if (node->name == "dropdown_content" && node->layer >= 40) {
		hasClip = false;
	}

	if (node->type == UIControlType::EditBox) {
		if (UIControl* txtCtrl = !node->textControlName.empty() ? node->findChildByName(node->textControlName, true) : nullptr) {
			std::string display = node->editText;
			if (node->focused && (static_cast<int>(elapsedSec * 2.0f) % 2 == 0)) {
				display.push_back('_');
			}
			txtCtrl->text = display;
		}
		if (UIControl* phCtrl = !node->placeHolderControl.empty() ? node->findChildByName(node->placeHolderControl, true) : nullptr) {
			phCtrl->visible = node->editText.empty() && !node->focused;
		}
	} else if (node->type == UIControlType::Slider) {
		if (UIControl* box = !node->sliderBoxControl.empty() ? node->findChildByName(node->sliderBoxControl, true) : nullptr) {
			box->hovered = node->hovered || node->sliderDragging;
			box->updateVisualStateChildren();
			float trackW = std::max(1.0f, node->rect.w - box->rect.w);
			float oldX = box->rect.x;
			float oldY = box->rect.y;
			float newX = node->rect.x + trackW * std::max(0.0f, std::min(1.0f, node->sliderValue));
			float newY = node->rect.y + (node->rect.h - box->rect.h) * 0.5f;
			float dx = newX - oldX;
			float dy = newY - oldY;
			if (std::fabs(dx) > 0.001f || std::fabs(dy) > 0.001f) {
				std::vector<UIControl*> st = { box };
				while (!st.empty()) {
					UIControl* c = st.back(); st.pop_back();
					c->rect.x += dx; c->rect.y += dy;
					for (auto& ch : c->children) if (ch) st.push_back(ch.get());
				}
			}
		}
	}

	if (node->type == UIControlType::Image ||
	    node->type == UIControlType::Label ||
	    node->type == UIControlType::CarouselLabel ||
	    node->type == UIControlType::Slider ||
	    node->type == UIControlType::Custom) {
		bool visibleInClip = true;
		if (hasClip) {
			UIRect bounds = node->rect;
			if (node->type == UIControlType::Custom && node->rendererName == "live_player_renderer" && node->parent) {
				bounds = node->parent->rect;
			}
			visibleInClip = rectsOverlapGui(bounds, clipGui, 2.0f);
		}
		if (visibleInClip) {
			outCmds.push_back(DrawCmd{ node, node->effectiveLayer, hasClip, clip });
		}
	}

	bool childHasClip = hasClip;
	ScissorRect childClip = clip;
	UIRect childClipGui = clipGui;
	if (node->clipsChildren) {
		ScissorRect own = rctx.computeScissorRect(node->rect.x, node->rect.y, node->rect.w, node->rect.h);
		childClip = hasClip ? MinecraftUIRenderContext::intersectScissor(clip, own) : own;
		childClipGui = hasClip ? intersectRectGui(clipGui, node->rect) : node->rect;
		childHasClip = true;
		if (childClip.w <= 0 || childClip.h <= 0 || childClipGui.w <= 0.0f || childClipGui.h <= 0.0f) {
			return;
		}
	}

	const bool isGridClipCull = (childHasClip && node->type == UIControlType::Grid);
	for (auto& ch : node->children) {
		if (!ch || !ch->visible) continue;
		if (isGridClipCull && ch->rect.w > 0.0f && ch->rect.h > 0.0f &&
		    !rectsOverlapGui(ch->rect, childClipGui, 8.0f)) {
			continue;
		}
		collectDrawCmdsRecursive(ch.get(), rctx, elapsedSec, childHasClip, childClip, childClipGui, outCmds, outCursorOverlays, includeFollowsCursor);
	}
}

void collectHitsRecursive(
	UIControl* node,
	float mx,
	float my,
	bool wantScrollView,
	int& visitCounter,
	UIControl*& bestHit,
	int& bestLayer,
	int& bestOrder) {
	if (!node || !node->visible || node->followsCursor) return;
	if (node->clipsChildren && !node->rect.contains(mx, my)) return;

	int myOrder = ++visitCounter;
	if (node->rect.contains(mx, my)) {
		bool match = false;
		if (wantScrollView) {
			match = (node->type == UIControlType::ScrollView);
		} else if (node->type == UIControlType::Custom && (node->embeddedGuiElement || (node->rendererName == "paper_doll_renderer" && node->paperDollRotatable))) {
			match = true;
		} else if (node->isEffectivelyEnabled()) {
			switch (node->type) {
			case UIControlType::Button:
			case UIControlType::Toggle:
			case UIControlType::Tab:
			case UIControlType::Slider:
			case UIControlType::SliderBox:
			case UIControlType::ScrollbarBox:
			case UIControlType::ScrollTrack:
			case UIControlType::EditBox:
			case UIControlType::Dropdown:
				match = true;
				break;
			default:
				break;
			}
		}
		if (match) {
			const bool nodeIsDoll = (node->type == UIControlType::Custom && !node->embeddedGuiElement && node->rendererName == "paper_doll_renderer");
			const bool bestIsDoll = (bestHit && bestHit->type == UIControlType::Custom && !bestHit->embeddedGuiElement && bestHit->rendererName == "paper_doll_renderer");
			bool take = false;
			if (!bestHit) {
				take = true;
			} else if (bestIsDoll && !nodeIsDoll) {
				// Interactive controls (e.g. custom_skin_button) always take click priority over
				// the gesture-rotatable paper_doll_renderer even when the doll sits on a higher visual layer.
				take = true;
			} else if (!bestIsDoll && nodeIsDoll) {
				take = false;
			} else if (node->effectiveLayer > bestLayer ||
			           (node->effectiveLayer == bestLayer && myOrder > bestOrder)) {
				take = true;
			}
			if (take) {
				bestHit = node;
				bestLayer = node->effectiveLayer;
				bestOrder = myOrder;
			}
		}
	}

	for (auto& ch : node->children) {
		if (ch && ch->visible) {
			collectHitsRecursive(ch.get(), mx, my, wantScrollView, visitCounter, bestHit, bestLayer, bestOrder);
		}
	}
}

} // namespace

void UIScene::drawSingleNode(UIControl* node, MinecraftUIRenderContext& rctx, int mouseX, int mouseY) {
	if (!node || !node->visible) return;

	switch (node->type) {
	case UIControlType::Image:
		rctx.drawImageControl(*node);
		break;
	case UIControlType::Label:
	case UIControlType::CarouselLabel:
		rctx.drawLabelControl(*node);
		break;
	case UIControlType::Slider: {
		// Native MCPE 1.0.2.1 SliderComponent track bar using parsed JSON colors & knob-aligned step notches
		bool hi = node->hovered || node->sliderDragging;
		float a = node->effectiveAlpha * (node->isEffectivelyEnabled() ? 1.0f : 0.5f);
		float boxW = 10.0f;
		if (UIControl* box = !node->sliderBoxControl.empty() ? node->findChildByName(node->sliderBoxControl, true) : nullptr) {
			if (box->rect.w > 1.0f) boxW = box->rect.w;
		}
		float usableW = std::max(1.0f, node->rect.w - boxW);
		float bx = node->rect.x;
		float bh = 6.0f;
		float by = node->rect.y + (node->rect.h - bh) * 0.5f;
		float bw = node->rect.w;
		float val = std::max(0.0f, std::min(1.0f, node->sliderValue));
		float fillW = std::max(0.0f, std::min(bw, boxW * 0.5f + usableW * val));

		const float* bgC = hi ? node->sliderBarBgHoverColor : node->sliderBarBgColor;
		const float* progC = hi ? node->sliderBarProgressHoverColor : node->sliderBarProgressColor;
		const float* outC = hi ? node->sliderBarOutlineHoverColor : node->sliderBarOutlineColor;

		// Background track
		rctx.drawRectFilled(bx, by, bw, bh, bgC[0], bgC[1], bgC[2], bgC[3] * a);
		// Progress fill up to knob center
		if (val > 0.001f) {
			rctx.drawRectFilled(bx, by, fillW, bh, progC[0], progC[1], progC[2], progC[3] * a);
		}
		// Discrete step notches aligned to exact knob snap centers
		if (node->sliderSteps > 2) {
			for (int s = 1; s < node->sliderSteps - 1; ++s) {
				float nx = std::floor(bx + boxW * 0.5f + usableW * (static_cast<float>(s) / static_cast<float>(node->sliderSteps - 1)));
				rctx.drawRectFilled(nx, by - 1.0f, 1.0f, bh + 2.0f, outC[0], outC[1], outC[2], 0.85f * a);
			}
		}
		// Track outline
		rctx.drawBorder(bx, by, bw, bh, 1.0f, outC[0], outC[1], outC[2], outC[3] * a);
		break;
	}
	case UIControlType::Custom: {
		if (node->embeddedGuiElement) {
			node->embeddedGuiElement->posX = static_cast<int>(std::floor(node->rect.x));
			node->embeddedGuiElement->posY = static_cast<int>(std::floor(node->rect.y));
			node->embeddedGuiElement->width = static_cast<int>(std::ceil(node->rect.w));
			node->embeddedGuiElement->height = static_cast<int>(std::ceil(node->rect.h));
			node->embeddedGuiElement->render(context, mouseX, mouseY);
		} else {
			if (node->rendererName == "paper_doll_renderer" && node->paperDollRotatable) {
				node->propertyBag.set("#gesture_yaw", Json::Value(mPaperDollYaw));
			}
			if (!mController || !mController->renderCustomControl(*node, rctx, mouseX, mouseY)) {
				if (node->rendererName == "panorama_renderer") {
					rctx.renderPanorama(sharedPanoramaClock(), width, height);
				} else if (node->rendererName == "splash_text_renderer") {
					rctx.renderSplashText(mSplashText, node->rect.x + node->rect.w * 0.5f, node->rect.y + node->rect.h * 0.5f, mElapsedSec);
				} else if (node->rendererName == "paper_doll_renderer") {
					// In MCPE 1.0.2.1 PaperDollRenderer::render, the model's neck (y=0, 24px above feet)
					// is centered in paper_doll's rect, which sits 14px lower than waist-centering so
					// paper_doll_name_tag floats cleanly above Steve's head.
					UIRect dollRect = node->rect;
					dollRect.y += 14.0f;
					rctx.renderPaperDoll(dollRect, mouseX, mouseY, false, mPaperDollYaw, mElapsedSec);
				} else if (node->rendererName == "live_player_renderer") {
					// Bedrock's inventory_screen.json puts offset:[15,0] size:[30,30] on player_renderer
					// inside player_bg (54x72). Use player_bg's rect so 3D Steve stands centered at full scale!
					UIRect dollRect = node->rect;
					if (node->parent && node->parent->rect.w >= 36.0f && node->parent->rect.h >= 48.0f) {
						dollRect = node->parent->rect;
					}
					rctx.renderPaperDoll(dollRect, mouseX, mouseY, true, 0.0f, mElapsedSec);
				} else if (node->rendererName == "live_horse_renderer") {
					rctx.renderLiveHorse(node->rect, mouseX, mouseY);
				} else if (node->rendererName == "enchanting_book_renderer") {
					rctx.renderEnchantingBook(node->rect, mElapsedSec);
				} else if (node->rendererName == "vignette_renderer") {
					rctx.renderVignette();
				} else if (node->rendererName == "gradient_renderer") {
					rctx.drawGradient(node->rect.x, node->rect.y, node->rect.w, node->rect.h, 0x60500000, 0xA0803030);
				} else if (node->rendererName == "name_tag_renderer") {
					std::string uname = (context && context->options) ? context->options->username : "Steve";
					rctx.renderNameTag(node->rect, uname);
				} else if (node->rendererName == "inventory_item_renderer") {
					// Compensate Bedrock JSON's +1.5px/+1px right offset used by its native 3D isometric renderer
					// so 16x16 items sit dead-center inside every slot!
					UIRect itemRect = node->rect;
					if (node->name != "selected_item_icon" &&
					    node->offsetX.px > 0.0f && node->offsetX.px <= 2.0f && node->offsetX.parentPct == 0.0f) {
						itemRect.x -= node->offsetX.px;
					}
					const ItemInstance* item = mController ? mController->resolveItemForControl(*node) : nullptr;
					if (item && !item->isNull() && item->getStackSize() > 0) {
						rctx.renderItemInRect(*item, itemRect, false);
						if (node->propertyBag.getBool("#disabled_filter_visible", false)) {
							rctx.drawRectFilled(itemRect.x, itemRect.y, itemRect.w, itemRect.h, 0.0f, 0.0f, 0.0f, 0.5f);
						}
					} else {
						int idAux = node->propertyBag.getInt("#item_id_aux", 0);
						if (idAux > 0) {
							int itemId = (idAux >> 16) & 0xFFFF;
							int auxVal = idAux & 0xFFFF;
							if (itemId > 0) {
								ItemInstance staticItem(itemId, 1, auxVal);
								rctx.renderItemInRect(staticItem, itemRect, false);
							}
						}
					}
				} else if (node->rendererName == "progress_bar_renderer") {
					// Skip duplicate item durability bar because GuiComponent::drawItemInSlot already renders it cleanly
					if (!node->propertyBag.getBool("is_durability", false) &&
					    node->propertyBag.getBool("#progress_bar_visible", false)) {
						float total = std::max(1.0f, node->propertyBag.getFloat("#progress_bar_total_amount", 1.0f));
						float cur = node->propertyBag.getFloat("#progress_bar_current_amount", 0.0f);
						rctx.renderProgressBar(node->rect, cur / total, 0.25f, 0.85f, 0.25f, 1.0f);
					}
				}
			}
		}
		break;
	}
	default:
		break;
	}
}

void UIScene::render(int mouseX, int mouseY, float /*partialTicks*/) {
	updateHoverAndDrag(mouseX, mouseY);

	// Sanitize 2D GL state so prior 3D world/item rendering never corrupts JSON-UI quads
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_LIGHTING);
	glDisable(GL_ALPHA_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	MinecraftUIRenderContext rctx(context, font, width, height);
	if (mIsPreGame && !renderGameBehind()) {
		rctx.renderPanorama(sharedPanoramaClock(), width, height);
	}

	mCursorOverlayNodes.clear();
	std::vector<DrawCmd> cmds;
	cmds.reserve(256);
	collectDrawCmdsRecursive(mTree.root.get(), rctx, mElapsedSec, false, ScissorRect{}, UIRect{}, cmds, mCursorOverlayNodes, false);
	std::stable_sort(cmds.begin(), cmds.end(), [](const DrawCmd& a, const DrawCmd& b) {
		return a.effectiveLayer < b.effectiveLayer;
	});
	for (const DrawCmd& cmd : cmds) {
		rctx.setScissorRect(cmd.hasClip, cmd.clip);
		drawSingleNode(cmd.node, rctx, mouseX, mouseY);
	}
	rctx.clearScissors();

	// Render follows_cursor controls (e.g. inventory_selected_icon_button) centered on cursor
	for (UIControl* ov : mCursorOverlayNodes) {
		if (!ov || !ov->visible) continue;
		float dx = static_cast<float>(mouseX) - (ov->rect.x + ov->rect.w * 0.5f);
		float dy = static_cast<float>(mouseY) - (ov->rect.y + ov->rect.h * 0.5f);
		std::vector<UIControl*> st = { ov };
		while (!st.empty()) {
			UIControl* c = st.back(); st.pop_back();
			c->rect.x += dx; c->rect.y += dy;
			for (auto& ch : c->children) if (ch) st.push_back(ch.get());
		}
		std::vector<DrawCmd> ovCmds;
		std::vector<UIControl*> dummy;
		collectDrawCmdsRecursive(ov, rctx, mElapsedSec, false, ScissorRect{}, UIRect{}, ovCmds, dummy, true);
		std::stable_sort(ovCmds.begin(), ovCmds.end(), [](const DrawCmd& a, const DrawCmd& b) {
			return a.effectiveLayer < b.effectiveLayer;
		});
		for (const DrawCmd& cmd : ovCmds) {
			drawSingleNode(cmd.node, rctx, mouseX, mouseY);
		}
		st.push_back(ov);
		while (!st.empty()) {
			UIControl* c = st.back(); st.pop_back();
			c->rect.x -= dx; c->rect.y -= dy;
			for (auto& ch : c->children) if (ch) st.push_back(ch.get());
		}
	}
	mCursorOverlayNodes.clear();

	if (mController) {
		mController->renderOverlay(rctx, mouseX, mouseY);
		std::string tip = mController->getHoverTooltipText();
		if (!tip.empty()) {
			rctx.renderHoverTooltip(tip, mouseX, mouseY);
		}
	}
}

UIControl* UIScene::hitTestInteractive(UIControl* node, float mx, float my, bool wantScrollView) {
	// Test any expanded modal dropdown_content first so items extending beyond an outer ScrollView are always clickable
	if (node == mTree.root.get()) {
		UIControl* openDd = nullptr;
		UIControl* openContent = nullptr;
		if (findOpenDropdown(node, openDd, openContent) && openContent->rect.contains(mx, my)) {
			int vc = 0;
			UIControl* ddHit = nullptr;
			int bestL = -1000000;
			int bestO = -1;
			collectHitsRecursive(openContent, mx, my, wantScrollView, vc, ddHit, bestL, bestO);
			if (ddHit) return ddHit;
		}
	}
	int visitCounter = 0;
	UIControl* bestHit = nullptr;
	int bestLayer = -1000000;
	int bestOrder = -1;
	collectHitsRecursive(node, mx, my, wantScrollView, visitCounter, bestHit, bestLayer, bestOrder);
	return bestHit;
}

void UIScene::clearFocus() {
	if (mFocusedEditBox) {
		mFocusedEditBox->focused = false;
		mFocusedEditBox->updateVisualStateChildren();
		if (mController) {
			mController->dispatchTextEdit(*mFocusedEditBox, mFocusedEditBox->editText, true);
		}
		mFocusedEditBox = nullptr;
	}
}

void UIScene::mouseClicked(int x, int y, int button) {
	mLastMouseX = x;
	mLastMouseY = y;

	// If a modal dropdown is open and user clicks outside both its popup and its toggle button, dismiss it
	if (button == 0 && mTree.root) {
		UIControl* openDd = nullptr;
		UIControl* openContent = nullptr;
		if (findOpenDropdown(mTree.root.get(), openDd, openContent)) {
			float fx = static_cast<float>(x);
			float fy = static_cast<float>(y);
			if (!openContent->rect.contains(fx, fy) && !openDd->rect.contains(fx, fy)) {
				collapseAllDropdowns(mTree.root.get());
				mTree.mControlIndexDirty = true;
				if (mController) mTree.updateBindings(*mController);
				mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
				return;
			}
		}
	}

	UIControl* hit = hitTestInteractive(mTree.root.get(), static_cast<float>(x), static_cast<float>(y), false);
	if (hit && hit->type == UIControlType::SliderBox && hit->parent && hit->parent->type == UIControlType::Slider) {
		hit = hit->parent;
	}

	if (hit && hit->type == UIControlType::Custom && hit->embeddedGuiElement) {
		hit->embeddedGuiElement->mouseClicked(context, x, y, button);
		mPressedControl = hit;
		return;
	}

	if (hit && hit->type == UIControlType::Custom && hit->rendererName == "paper_doll_renderer" && hit->paperDollRotatable && button == 0) {
		mDraggingPaperDoll = hit;
		mPaperDollDragStartX = x;
		mPaperDollDragStartYaw = mPaperDollYaw;
		return;
	}

	if (hit != mFocusedEditBox) {
		clearFocus();
	}

	if (mController && mController->handleMouseDown(hit, x, y, button)) {
		mController->flushDeferredActions();
		return;
	}

	if (!hit) return;

	if (button == 0) {
		if (hit->type == UIControlType::ScrollbarBox || hit->type == UIControlType::ScrollTrack) {
			if (UIControl* sv = findAncestorScrollView(hit)) {
				if (sv->maxScrollY > 0.0f) {
					if (hit->type == UIControlType::ScrollTrack) {
						UIControl* sb = sv->findChildByName("box", true);
						float trackY = hit->rect.y;
						float trackH = std::max(1.0f, hit->rect.h);
						float thumbH = sb ? sb->rect.h : 16.0f;
						float travel = std::max(1.0f, trackH - thumbH);
						float frac = (static_cast<float>(y) - (trackY + thumbH * 0.5f)) / travel;
						sv->scrollY = std::max(0.0f, std::min(sv->maxScrollY, frac * sv->maxScrollY));
						mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
					}
					mDraggingScrollbar = sv;
					sv->scrollbarDragging = true;
					sv->scrollbarDragStartY = static_cast<float>(y);
					sv->scrollbarDragStartScroll = sv->scrollY;
				}
			}
			return;
		}
		if (hit->type == UIControlType::EditBox) {
			mFocusedEditBox = hit;
			mFocusedEditBox->focused = true;
			mFocusedEditBox->updateVisualStateChildren();
			mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
			return;
		}
		if (hit->type == UIControlType::Slider) {
			mDraggingSlider = hit;
			hit->sliderDragging = true;
			if (!hit->sliderBoxControl.empty()) {
				if (UIControl* box = hit->findChildByName(hit->sliderBoxControl, true)) {
					box->hovered = true;
					box->updateVisualStateChildren();
				}
			}
			updateSliderFromMouse(*hit, x);
			return;
		}
		mPressedControl = hit;
		hit->pressed = true;
		hit->updateVisualStateChildren();
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
	} else if (button == 1 && hit->type == UIControlType::Button) {
		std::string act = hit->getSecondaryClickAction();
		if (mController && !act.empty()) {
			mController->dispatchSecondaryClick(act, *hit);
			mController->flushDeferredActions();
		}
	}
}

void UIScene::mouseReleased(int x, int y, int button) {
	mLastMouseX = x;
	mLastMouseY = y;

	if (mDraggingPaperDoll && button == 0) {
		mDraggingPaperDoll = nullptr;
		return;
	}

	if (mDraggingScrollbar && button == 0) {
		updateScrollbarFromMouse(*mDraggingScrollbar, y);
		mDraggingScrollbar->scrollbarDragging = false;
		mDraggingScrollbar = nullptr;
		return;
	}

	if (mDraggingSlider && button == 0) {
		updateSliderFromMouse(*mDraggingSlider, x);
		mDraggingSlider->sliderDragging = false;
		if (!mDraggingSlider->sliderBoxControl.empty()) {
			if (UIControl* box = mDraggingSlider->findChildByName(mDraggingSlider->sliderBoxControl, true)) {
				box->hovered = mDraggingSlider->hovered;
				box->updateVisualStateChildren();
			}
		}
		mDraggingSlider = nullptr;
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
		if (mController) mController->flushDeferredActions();
		return;
	}

	UIControl* hit = hitTestInteractive(mTree.root.get(), static_cast<float>(x), static_cast<float>(y), false);
	if (hit && hit->type == UIControlType::SliderBox && hit->parent && hit->parent->type == UIControlType::Slider) {
		hit = hit->parent;
	}

	if (mPressedControl && mPressedControl->type == UIControlType::Custom && mPressedControl->embeddedGuiElement) {
		mPressedControl->embeddedGuiElement->mouseReleased(context, x, y, button);
		mPressedControl = nullptr;
		return;
	}

	if (mController && mController->handleMouseUp(hit, x, y, button)) {
		if (mPressedControl) {
			mPressedControl->pressed = false;
			mPressedControl->updateVisualStateChildren();
			mPressedControl = nullptr;
		}
		mController->flushDeferredActions();
		return;
	}

	if (button == 0 && mPressedControl) {
		UIControl* released = mPressedControl;
		mPressedControl = nullptr;
		released->pressed = false;
		released->updateVisualStateChildren();

		if (released == hit && released->enabled) {
			if (context && !released->soundName.empty()) {
				context->playUISound(released->soundName, 1.0f, 1.0f);
			}
			if (released->type == UIControlType::Toggle || released->type == UIControlType::Tab) {
				if (released->radioToggleGroup || released->toggleGroupForcedIndex >= 0 || released->type == UIControlType::Tab) {
					mTree.setRadioToggleSelected(*released);
				} else {
					released->toggleState = !released->toggleState;
					released->propertyBag.set("#toggle_state", Json::Value(released->toggleState));
					released->updateVisualStateChildren();
				}
				if (mController) {
					mController->dispatchToggleChange(*released, released->toggleState);
					if (released->type == UIControlType::Tab) {
						std::string tabAct = released->getPrimaryClickAction();
						if (!tabAct.empty()) {
							mController->dispatchButtonClick(tabAct, *released);
						}
					}
					// Collapse any open dropdown if a radio option inside its content was clicked
					if (released->radioToggleGroup && released->toggleState && released->parent) {
						UIControl* cur = released->parent;
						for (int depth = 0; cur && depth < 24; ++depth, cur = cur->parent) {
							for (auto& sib : cur->children) {
								if (sib && sib->type == UIControlType::Dropdown && sib->dropdownExpanded) {
									sib->dropdownExpanded = false;
									sib->toggleState = false;
									sib->propertyBag.set("#toggle_state", Json::Value(false));
									sib->updateVisualStateChildren();
									mTree.mControlIndexDirty = true;
								}
							}
						}
					}
					mTree.updateBindings(*mController);
					mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
				}
			} else if (released->type == UIControlType::Dropdown) {
				bool opening = !released->dropdownExpanded;
				if (opening && mTree.root) {
					collapseAllDropdowns(mTree.root.get(), released);
				}
				released->dropdownExpanded = opening;
				released->toggleState = released->dropdownExpanded;
				released->propertyBag.set("#toggle_state", Json::Value(released->dropdownExpanded));
				released->updateVisualStateChildren();
				mTree.mControlIndexDirty = true;
				if (mController) {
					mTree.updateBindings(*mController);
				}
				mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
			} else if (released->type == UIControlType::Button) {
				bool isDouble = (released == mLastClickControl && (mElapsedSec - mLastClickTime) < 0.35f);
				mLastClickControl = released;
				mLastClickTime = mElapsedSec;

				std::string action;
				if (context && context->shiftDown) {
					action = released->getAutoPlaceAction();
				}
				if (action.empty() && isDouble) {
					action = released->getDoubleClickAction();
				}
				if (action.empty()) {
					action = released->getPrimaryClickAction();
				}
				if (mController && !action.empty()) {
					mController->dispatchButtonClick(action, *released);
				}
			}
			if (mController) {
				mController->flushDeferredActions();
			}
		}
	}
}

void UIScene::mouseScrolled(double yoffset) {
	UIControl* sv = hitTestInteractive(mTree.root.get(), static_cast<float>(mLastMouseX), static_cast<float>(mLastMouseY), true);
	if (!sv && mTree.root) {
		// Fallback to first visible scroll view in tree
		std::vector<UIControl*> stack = { mTree.root.get() };
		while (!stack.empty()) {
			UIControl* n = stack.back(); stack.pop_back();
			if (!n->visible) continue;
			if (n->type == UIControlType::ScrollView && n->maxScrollY > 0.0f) { sv = n; break; }
			for (auto& ch : n->children) if (ch) stack.push_back(ch.get());
		}
	}
	if (sv && sv->maxScrollY > 0.0f) {
		sv->scrollY -= static_cast<float>(yoffset) * 18.0f;
		sv->scrollY = std::max(0.0f, std::min(sv->scrollY, sv->maxScrollY));
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
	}
}

void UIScene::keyPressed(int key) {
	if (mFocusedEditBox) {
		if (key == GLFW_KEY_BACKSPACE) {
			if (!mFocusedEditBox->editText.empty()) {
				mFocusedEditBox->editText.pop_back();
				if (mController) {
					mController->dispatchTextEdit(*mFocusedEditBox, mFocusedEditBox->editText, false);
					mTree.updateBindings(*mController);
					mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
				}
			}
			return;
		}
		if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
			UIControl* box = mFocusedEditBox;
			if (box->multiline) {
				if (static_cast<int>(box->editText.size()) < box->maxLength) {
					box->editText.push_back('\n');
					if (mController) {
						mController->dispatchTextEdit(*box, box->editText, false);
					}
				}
				return;
			}
			if (box->canBeDeselected) {
				mFocusedEditBox->focused = false;
				mFocusedEditBox = nullptr;
			}
			if (mController) {
				mController->dispatchTextEdit(*box, box->editText, true);
				mController->flushDeferredActions();
			}
			return;
		}
		if (key == GLFW_KEY_ESCAPE) {
			if (mFocusedEditBox->canBeDeselected) {
				clearFocus();
				return;
			}
		}
	}

	if (mController && mController->handleKeyPressed(key)) {
		mController->flushDeferredActions();
	}
}

void UIScene::charTyped(unsigned int codepoint) {
	if (!mFocusedEditBox) return;
	if (codepoint < 32 || codepoint == 127) return;
	if (static_cast<int>(mFocusedEditBox->editText.size()) >= mFocusedEditBox->maxLength) return;

	// Encode UTF-8 codepoint
	if (codepoint < 0x80) {
		mFocusedEditBox->editText.push_back(static_cast<char>(codepoint));
	} else if (codepoint < 0x800) {
		mFocusedEditBox->editText.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
		mFocusedEditBox->editText.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
	} else if (codepoint < 0x10000) {
		mFocusedEditBox->editText.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
		mFocusedEditBox->editText.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
		mFocusedEditBox->editText.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
	}
	if (mController) {
		mController->dispatchTextEdit(*mFocusedEditBox, mFocusedEditBox->editText, false);
		mTree.updateBindings(*mController);
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
	}
}

bool UIScene::handleBackEvent(bool /*isDown*/) {
	if (mTree.root && collapseAllDropdowns(mTree.root.get())) {
		mTree.mControlIndexDirty = true;
		if (mController) mTree.updateBindings(*mController);
		mTree.layout(static_cast<float>(width), static_cast<float>(height), font);
		return true;
	}
	if (mFocusedEditBox && mFocusedEditBox->canBeDeselected) {
		clearFocus();
		return true;
	}
	if (mController && mController->handleBackPressed()) {
		mController->flushDeferredActions();
		return true;
	}
	return false;
}

bool UIScene::renderGameBehind() const {
	return mController ? mController->renderGameBehind() : false;
}

bool UIScene::isPauseScreen() const {
	return mController ? mController->isPauseScreen() : false;
}

} // namespace ui1021
