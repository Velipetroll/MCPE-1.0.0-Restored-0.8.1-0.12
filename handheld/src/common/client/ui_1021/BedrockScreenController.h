#pragma once

#include "client/ui_1021/UIControl.h"
#include <json/json.h>
#include <cstdlib>
#include <functional>
#include <string>
#include <unordered_map>

struct GuiContext;
class ItemInstance;

namespace ui1021 {

class MinecraftUIRenderContext;
class VisualTree;

// Base MVVM ScreenController mirroring MCPE 1.0.2.1 ScreenController / MinecraftScreenController.
class BedrockScreenController {
public:
	using GlobalBindingFn = std::function<Json::Value()>;
	using CollectionBindingFn = std::function<Json::Value(int index)>;
	using NestedCollectionBindingFn = std::function<Json::Value(int index, const std::unordered_map<std::string, int>& ancestry)>;
	using ButtonEventFn = std::function<void(UIControl&, UIPropertyBag&)>;
	using ToggleChangeFn = std::function<void(UIControl&, bool state)>;
	using SliderChangeFn = std::function<void(UIControl&, float value, int step)>;
	using TextEditFn = std::function<void(UIControl&, const std::string& text, bool finished)>;

	virtual ~BedrockScreenController() = default;

	virtual void onOpen(GuiContext* ctx) {
		mCtx = ctx;
		// Suppress gamepad/VR helper glyphs on PC mouse+keyboard by default unless a controller overrides
		if (mGlobalBindings.find("#gamepad_helper_visible") == mGlobalBindings.end()) {
			bindBool("#gamepad_helper_visible", []() { return false; });
		}
		if (mGlobalBindings.find("#keyboard_helper_visible") == mGlobalBindings.end()) {
			bindBool("#keyboard_helper_visible", []() { return false; });
		}
		if (mButtonClickHandlers.find("button.menu_open_uri") == mButtonClickHandlers.end()) {
			registerButtonClickHandler("button.menu_open_uri", [](UIControl&, UIPropertyBag& bag) {
				std::string url = bag.getString("#hyperlink", "");
				if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return;
				for (char c : url) {
					if (c == '\'' || c == '"' || c == ';' || c == '&' || c == '|' || c == '`' || c == '$' || c == '\n' || c == '\r' || c == ' ') {
						return;
					}
				}
				if (std::getenv("MCPE_HEADLESS") || std::getenv("MCPE_TEST_HEADLESS") || !std::getenv("DISPLAY")) {
					return;
				}
				std::string cmd = "xdg-open '" + url + "' >/dev/null 2>&1 &";
				(void)std::system(cmd.c_str());
			});
		}
	}
	virtual void onLeave() {}
	virtual void tick(GuiContext* ctx) { mCtx = ctx; }
	virtual void onTreeBuilt(VisualTree& /*tree*/) {}
	virtual void addStaticScreenVars(Json::Value& /*vars*/) {}

	virtual bool renderGameBehind() const { return false; }
	virtual bool isPauseScreen() const { return false; }

	// Optional custom-control rendering & pointer/item hooks for specialized controllers
	virtual bool renderCustomControl(UIControl& /*ctrl*/, MinecraftUIRenderContext& /*rctx*/, int /*mouseX*/, int /*mouseY*/) { return false; }
	virtual void renderOverlay(MinecraftUIRenderContext& /*rctx*/, int /*mouseX*/, int /*mouseY*/) {}
	virtual const ItemInstance* resolveItemForControl(const UIControl& /*ctrl*/) const { return nullptr; }
	virtual std::string getHoverTooltipText() const { return {}; }
	virtual bool handleMouseDown(UIControl* /*hit*/, int /*mouseX*/, int /*mouseY*/, int /*button*/) { return false; }
	virtual bool handleMouseUp(UIControl* /*hit*/, int /*mouseX*/, int /*mouseY*/, int /*button*/) { return false; }
	virtual bool handleMouseHover(UIControl* /*hit*/, int /*mouseX*/, int /*mouseY*/) { return false; }
	virtual bool handleKeyPressed(int /*key*/) { return false; }
	virtual bool handleBackPressed() { return false; }

	// Binding registration API
	void bindBool(const std::string& name, std::function<bool()> fn) {
		mGlobalBindings[name] = [fn = std::move(fn)]() { return Json::Value(fn()); };
	}
	void bindInt(const std::string& name, std::function<int()> fn) {
		mGlobalBindings[name] = [fn = std::move(fn)]() { return Json::Value(fn()); };
	}
	void bindFloat(const std::string& name, std::function<float()> fn) {
		mGlobalBindings[name] = [fn = std::move(fn)]() { return Json::Value(fn()); };
	}
	void bindString(const std::string& name, std::function<std::string()> fn) {
		mGlobalBindings[name] = [fn = std::move(fn)]() { return Json::Value(fn()); };
	}
	void bindJson(const std::string& name, GlobalBindingFn fn) {
		mGlobalBindings[name] = std::move(fn);
	}

	void bindBoolForCollection(const std::string& col, const std::string& name, std::function<bool(int)> fn) {
		mCollectionBindings[col + "|" + name] = [fn = std::move(fn)](int idx) { return Json::Value(fn(idx)); };
	}
	void bindIntForCollection(const std::string& col, const std::string& name, std::function<int(int)> fn) {
		mCollectionBindings[col + "|" + name] = [fn = std::move(fn)](int idx) { return Json::Value(fn(idx)); };
	}
	void bindFloatForCollection(const std::string& col, const std::string& name, std::function<float(int)> fn) {
		mCollectionBindings[col + "|" + name] = [fn = std::move(fn)](int idx) { return Json::Value(fn(idx)); };
	}
	void bindStringForCollection(const std::string& col, const std::string& name, std::function<std::string(int)> fn) {
		mCollectionBindings[col + "|" + name] = [fn = std::move(fn)](int idx) { return Json::Value(fn(idx)); };
	}
	void bindJsonForCollection(const std::string& col, const std::string& name, CollectionBindingFn fn) {
		mCollectionBindings[col + "|" + name] = std::move(fn);
	}
	void bindNestedForCollection(const std::string& col, const std::string& name, NestedCollectionBindingFn fn) {
		mNestedCollectionBindings[col + "|" + name] = std::move(fn);
	}

	// Event registration API
	void registerButtonClickHandler(const std::string& buttonId, ButtonEventFn fn) {
		mButtonClickHandlers[buttonId] = std::move(fn);
	}
	void registerSecondaryClickHandler(const std::string& buttonId, ButtonEventFn fn) {
		mSecondaryClickHandlers[buttonId] = std::move(fn);
	}
	void registerToggleChangeHandler(const std::string& toggleNameOrBinding, ToggleChangeFn fn) {
		mToggleHandlers[toggleNameOrBinding] = std::move(fn);
	}
	void registerSliderChangeHandler(const std::string& sliderName, SliderChangeFn fn) {
		mSliderHandlers[sliderName] = std::move(fn);
	}
	void registerTextEditHandler(const std::string& textBoxName, TextEditFn fn) {
		mTextEditHandlers[textBoxName] = std::move(fn);
	}

	// Binding lookup
	bool getGlobalBinding(const std::string& name, Json::Value& out) const {
		auto it = mGlobalBindings.find(name);
		if (it == mGlobalBindings.end()) return false;
		out = it->second();
		return true;
	}
	bool getCollectionBinding(
		const std::string& col,
		int idx,
		const std::string& name,
		Json::Value& out,
		const std::unordered_map<std::string, int>* ancestry = nullptr) const {
		static const std::unordered_map<std::string, int> kEmpty;
		auto nit = mNestedCollectionBindings.find(col + "|" + name);
		if (nit != mNestedCollectionBindings.end()) {
			out = nit->second(idx, ancestry ? *ancestry : kEmpty);
			return true;
		}
		auto it = mCollectionBindings.find(col + "|" + name);
		if (it == mCollectionBindings.end()) {
			auto anyIt = mCollectionBindings.find("*|" + name);
			if (anyIt == mCollectionBindings.end()) return false;
			out = anyIt->second(idx);
			return true;
		}
		out = it->second(idx);
		return true;
	}

	// Event dispatch
	bool dispatchButtonClick(const std::string& buttonId, UIControl& ctrl) {
		auto it = mButtonClickHandlers.find(buttonId);
		if (it == mButtonClickHandlers.end()) return false;
		it->second(ctrl, ctrl.propertyBag);
		return true;
	}
	bool dispatchSecondaryClick(const std::string& buttonId, UIControl& ctrl) {
		auto it = mSecondaryClickHandlers.find(buttonId);
		if (it == mSecondaryClickHandlers.end()) return false;
		it->second(ctrl, ctrl.propertyBag);
		return true;
	}
	bool dispatchToggleChange(UIControl& ctrl, bool state) {
		bool handled = false;
		if (!ctrl.toggleStateBinding.empty()) {
			auto it = mToggleHandlers.find(ctrl.toggleStateBinding);
			if (it != mToggleHandlers.end()) { it->second(ctrl, state); handled = true; }
		}
		if (!ctrl.toggleName.empty()) {
			auto it = mToggleHandlers.find(ctrl.toggleName);
			if (it != mToggleHandlers.end()) { it->second(ctrl, state); handled = true; }
		}
		if (!ctrl.name.empty()) {
			auto it = mToggleHandlers.find(ctrl.name);
			if (it != mToggleHandlers.end()) { it->second(ctrl, state); handled = true; }
		}
		return handled;
	}
	bool dispatchSliderChange(UIControl& ctrl, float value, int step) {
		auto it = mSliderHandlers.find(ctrl.sliderName);
		if (it != mSliderHandlers.end()) {
			it->second(ctrl, value, step);
			return true;
		}
		auto it2 = mSliderHandlers.find(ctrl.name);
		if (it2 != mSliderHandlers.end()) {
			it2->second(ctrl, value, step);
			return true;
		}
		return false;
	}
	bool dispatchTextEdit(UIControl& ctrl, const std::string& text, bool finished) {
		if (!ctrl.textBoxName.empty()) {
			auto it = mTextEditHandlers.find(ctrl.textBoxName);
			if (it != mTextEditHandlers.end()) { it->second(ctrl, text, finished); return true; }
		}
		if (!ctrl.textEditBindingName.empty()) {
			auto it = mTextEditHandlers.find(ctrl.textEditBindingName);
			if (it != mTextEditHandlers.end()) { it->second(ctrl, text, finished); return true; }
		}
		auto it = mTextEditHandlers.find(ctrl.name);
		if (it != mTextEditHandlers.end()) { it->second(ctrl, text, finished); return true; }
		return false;
	}

	// Deferred UI action (safe screen transition executed right after input loop finishes)
	void scheduleDeferredAction(std::function<void()> fn) {
		mDeferredActions.push_back(std::move(fn));
	}
	void flushDeferredActions() {
		if (mDeferredActions.empty()) return;
		auto actions = std::move(mDeferredActions);
		mDeferredActions.clear();
		for (auto& fn : actions) {
			if (fn) fn();
		}
	}

	GuiContext* getContext() const { return mCtx; }

protected:
	GuiContext* mCtx = nullptr;
	std::unordered_map<std::string, GlobalBindingFn> mGlobalBindings;
	std::unordered_map<std::string, CollectionBindingFn> mCollectionBindings;
	std::unordered_map<std::string, NestedCollectionBindingFn> mNestedCollectionBindings;
	std::unordered_map<std::string, ButtonEventFn> mButtonClickHandlers;
	std::unordered_map<std::string, ButtonEventFn> mSecondaryClickHandlers;
	std::unordered_map<std::string, ToggleChangeFn> mToggleHandlers;
	std::unordered_map<std::string, SliderChangeFn> mSliderHandlers;
	std::unordered_map<std::string, TextEditFn> mTextEditHandlers;
	std::vector<std::function<void()>> mDeferredActions;
};

} // namespace ui1021
