#include "client/ui_1021/UIControl.h"
#include "client/ui_1021/UIDefRepository.h"
#include "client/ui_1021/BedrockScreenController.h"
#include "client/ui_1021/MinecraftUIRenderContext.h"
#include "client/gui/Font.h"
#include "client/gui/GuiComponent.h"
#include "locale/I18n.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace ui1021 {

namespace {

bool parseHexColor(const std::string& hex, float out[4]) {
	if (hex.empty() || hex[0] != '#') return false;
	std::string h = hex.substr(1);
	if (h.size() != 6 && h.size() != 8) return false;
	unsigned long val = std::strtoul(h.c_str(), nullptr, 16);
	if (h.size() == 6) {
		out[0] = ((val >> 16) & 0xFF) / 255.0f;
		out[1] = ((val >> 8) & 0xFF) / 255.0f;
		out[2] = (val & 0xFF) / 255.0f;
		out[3] = 1.0f;
	} else {
		out[0] = ((val >> 24) & 0xFF) / 255.0f;
		out[1] = ((val >> 16) & 0xFF) / 255.0f;
		out[2] = ((val >> 8) & 0xFF) / 255.0f;
		out[3] = (val & 0xFF) / 255.0f;
	}
	return true;
}

} // namespace

UISizeAxis UISizeAxis::parse(const Json::Value& v, bool defaultFull) {
	UISizeAxis a;
	if (v.isNull()) {
		if (defaultFull) a.parentPct = 1.0f;
		else a.isDefault = true;
		return a;
	}
	if (v.isNumeric()) {
		a.px = v.asFloat();
		return a;
	}
	if (!v.isString()) {
		if (defaultFull) a.parentPct = 1.0f;
		return a;
	}

	std::string s = v.asString();
	// Handle vanilla play_screen.json typo "!00%"
	if (s == "!00%") {
		a.parentPct = 1.0f;
		return a;
	}
	if (s == "fill") {
		a.isFill = true;
		return a;
	}
	if (s == "default") {
		a.isDefault = true;
		return a;
	}

	// Tokenize signed terms: e.g. "100% - 177.78%y - 2px", "-25%+50%x", "100c%+3px", "default-4px"
	size_t i = 0;
	float sign = 1.0f;
	while (i < s.size()) {
		while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
		if (i >= s.size()) break;
		if (s[i] == '+') { sign = 1.0f; ++i; continue; }
		if (s[i] == '-') { sign = -1.0f; ++i; continue; }

		if (s.compare(i, 7, "default") == 0) {
			a.isDefault = true;
			i += 7;
			sign = 1.0f;
			continue;
		}
		if (s.compare(i, 4, "fill") == 0) {
			a.isFill = true;
			i += 4;
			sign = 1.0f;
			continue;
		}

		// Parse floating-point number
		char* endPtr = nullptr;
		float num = std::strtof(s.c_str() + i, &endPtr);
		if (endPtr == s.c_str() + i) {
			++i;
			continue;
		}
		num *= sign;
		sign = 1.0f;
		i = static_cast<size_t>(endPtr - s.c_str());

		// Parse unit suffix right after number
		size_t uStart = i;
		while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i])) && s[i] != '+' && s[i] != '-') {
			++i;
		}
		std::string unit = s.substr(uStart, i - uStart);
		if (unit.empty() || unit == "px") {
			a.px += num;
		} else if (unit == "%") {
			a.parentPct += num * 0.01f;
		} else if (unit == "%c" || unit == "c%") {
			a.childPct += num * 0.01f;
		} else if (unit == "%cm" || unit == "cm%") {
			a.childPct += num * 0.01f;
			a.isChildrenMax = true;
		} else if (unit == "%x" || unit == "x%") {
			a.selfXPct += num * 0.01f;
		} else if (unit == "%y" || unit == "y%") {
			a.selfYPct += num * 0.01f;
		} else {
			a.px += num;
		}
	}
	return a;
}

UIControl* UIControl::findChildByName(const std::string& childName, bool recursive) const {
	for (const auto& c : children) {
		if (c && c->name == childName) return c.get();
	}
	if (recursive) {
		for (const auto& c : children) {
			if (!c) continue;
			if (UIControl* found = c->findChildByName(childName, true)) return found;
		}
	}
	return nullptr;
}

std::string UIControl::getPrimaryClickAction() const {
	for (const auto& m : buttonMappings) {
		if (m.fromButtonId == "button.menu_select" || m.fromButtonId == "button.menu_ok") {
			if (!m.toButtonId.empty()) return m.toButtonId;
		}
	}
	if (!buttonMappings.empty() && !buttonMappings[0].toButtonId.empty()) {
		return buttonMappings[0].toButtonId;
	}
	return {};
}

std::string UIControl::getSecondaryClickAction() const {
	for (const auto& m : buttonMappings) {
		if (m.fromButtonId == "button.menu_secondary_select") {
			if (!m.toButtonId.empty()) return m.toButtonId;
		}
	}
	return {};
}

std::string UIControl::getAutoPlaceAction() const {
	for (const auto& m : buttonMappings) {
		if (m.fromButtonId == "button.menu_auto_place") {
			if (!m.toButtonId.empty()) return m.toButtonId;
		}
	}
	return {};
}

std::string UIControl::getDoubleClickAction() const {
	for (const auto& m : buttonMappings) {
		if (m.mappingType == "double_pressed" && !m.toButtonId.empty()) {
			return m.toButtonId;
		}
	}
	return {};
}

bool UIControl::isEffectivelyVisible() const {
	const UIControl* cur = this;
	while (cur) {
		if (!cur->visible) return false;
		cur = cur->parent;
	}
	return true;
}

bool UIControl::isEffectivelyEnabled() const {
	const UIControl* cur = this;
	while (cur) {
		if (!cur->enabled) return false;
		cur = cur->parent;
	}
	return true;
}

bool UIControl::updateVisualStateChildren() {
	bool changed = false;
	bool effEnabled = isEffectivelyEnabled();
	if (type == UIControlType::Button || type == UIControlType::EditBox || type == UIControlType::SliderBox) {
		bool isHovered = hovered;
		bool isPressed = pressed;
		if (type == UIControlType::EditBox && focused) {
			isPressed = true;
		} else if (type == UIControlType::SliderBox && parent && parent->type == UIControlType::Slider) {
			isHovered = hovered || parent->hovered || parent->sliderDragging;
			isPressed = pressed || parent->sliderDragging;
		}

		const std::string* activeName = &defaultControl;
		if (!effEnabled && !lockedControl.empty()) activeName = &lockedControl;
		else if (isPressed && !pressedControl.empty()) activeName = &pressedControl;
		else if (isPressed && !hoverControl.empty()) activeName = &hoverControl;
		else if (isHovered && !hoverControl.empty()) activeName = &hoverControl;

		auto isStateCtrl = [&](const std::string& n) {
			return (!defaultControl.empty() && n == defaultControl) ||
			       (!hoverControl.empty() && n == hoverControl) ||
			       (!pressedControl.empty() && n == pressedControl) ||
			       (!lockedControl.empty() && n == lockedControl);
		};
		for (auto& c : children) {
			if (c && isStateCtrl(c->name)) {
				bool nv = (c->name == *activeName);
				if (c->visible != nv) {
					c->visible = nv;
					changed = true;
				}
			}
		}
	} else if (type == UIControlType::Toggle || type == UIControlType::Tab || type == UIControlType::Dropdown) {
		bool stateOn = (type == UIControlType::Dropdown) ? dropdownExpanded : toggleState;
		const std::string* activeName = nullptr;
		if (!effEnabled) {
			if (hovered) {
				activeName = stateOn
					? (!checkedLockedHoverControl.empty() ? &checkedLockedHoverControl : (!checkedLockedControl.empty() ? &checkedLockedControl : &checkedControl))
					: (!uncheckedLockedHoverControl.empty() ? &uncheckedLockedHoverControl : (!uncheckedLockedControl.empty() ? &uncheckedLockedControl : &uncheckedControl));
			} else {
				activeName = stateOn
					? (!checkedLockedControl.empty() ? &checkedLockedControl : &checkedControl)
					: (!uncheckedLockedControl.empty() ? &uncheckedLockedControl : &uncheckedControl);
			}
		} else if (hovered) {
			activeName = stateOn
				? (!checkedHoverControl.empty() ? &checkedHoverControl : &checkedControl)
				: (!uncheckedHoverControl.empty() ? &uncheckedHoverControl : &uncheckedControl);
		} else {
			activeName = stateOn ? &checkedControl : &uncheckedControl;
		}
		auto isStateCtrl = [&](const std::string& n) {
			return (!uncheckedControl.empty() && n == uncheckedControl) ||
			       (!checkedControl.empty() && n == checkedControl) ||
			       (!uncheckedHoverControl.empty() && n == uncheckedHoverControl) ||
			       (!checkedHoverControl.empty() && n == checkedHoverControl) ||
			       (!uncheckedLockedControl.empty() && n == uncheckedLockedControl) ||
			       (!checkedLockedControl.empty() && n == checkedLockedControl) ||
			       (!uncheckedLockedHoverControl.empty() && n == uncheckedLockedHoverControl) ||
			       (!checkedLockedHoverControl.empty() && n == checkedLockedHoverControl);
		};
		for (auto& c : children) {
			if (c && isStateCtrl(c->name)) {
				bool nv = (activeName && c->name == *activeName);
				if (c->visible != nv) {
					c->visible = nv;
					changed = true;
				}
			}
		}
		if (type == UIControlType::Dropdown && !dropdownContentControl.empty()) {
			UIControl* content = findChildByName(dropdownContentControl, true);
			if (!content && parent) {
				content = parent->findChildByName(dropdownContentControl, false);
			}
			if (content && content->visible != dropdownExpanded) {
				content->visible = dropdownExpanded;
				changed = true;
			}
		}
	}
	return changed;
}

namespace {

std::shared_ptr<UIControl> cloneNodeRecursive(
	const UIControl& src,
	UIControl* newParent,
	const std::string* rootName,
	const std::string& colName,
	int colIndex,
	const std::unordered_map<std::string, int>* outerColIndices) {
	auto copy = std::make_shared<UIControl>(src);
	copy->parent = newParent;
	if (rootName) {
		copy->name = *rootName;
	}
	copy->gridItemPrototype.reset();
	if (outerColIndices && !outerColIndices->empty()) {
		for (const auto& kv : *outerColIndices) {
			copy->collectionIndices[kv.first] = kv.second;
		}
	}
	if (!colName.empty()) {
		copy->inheritedCollectionName = colName;
		copy->inheritedCollectionIndex = colIndex;
		copy->collectionIndices[colName] = colIndex;
	}
	copy->children.clear();
	if (!src.children.empty()) {
		copy->children.reserve(src.children.size());
		for (const auto& ch : src.children) {
			if (ch) {
				copy->children.push_back(cloneNodeRecursive(*ch, copy.get(), nullptr, colName, colIndex, outerColIndices));
			}
		}
	}
	return copy;
}

void resetEvaluatedOnceRecursive(UIControl* node) {
	if (!node) return;
	for (auto& b : node->bindings) {
		b.evaluatedOnce = false;
	}
	for (auto& ch : node->children) {
		if (ch) resetEvaluatedOnceRecursive(ch.get());
	}
}

} // namespace

std::shared_ptr<UIControl> UIControl::cloneSubtree(
	UIControl* newParent,
	const std::string& newName,
	const std::string& colName,
	int colIndex) const {
	const std::unordered_map<std::string, int>* outerCols = newParent ? &newParent->collectionIndices : nullptr;
	return cloneNodeRecursive(*this, newParent, &newName, colName, colIndex, outerCols);
}

UIControlType VisualTree::parseControlType(const std::string& s) {
	if (s == "screen") return UIControlType::Screen;
	if (s == "input_panel") return UIControlType::InputPanel;
	if (s == "stack_panel") return UIControlType::StackPanel;
	if (s == "grid") return UIControlType::Grid;
	if (s == "scroll_view") return UIControlType::ScrollView;
	if (s == "scrollbar_box") return UIControlType::ScrollbarBox;
	if (s == "scroll_track") return UIControlType::ScrollTrack;
	if (s == "image") return UIControlType::Image;
	if (s == "label") return UIControlType::Label;
	if (s == "carousel_label") return UIControlType::CarouselLabel;
	if (s == "button") return UIControlType::Button;
	if (s == "toggle") return UIControlType::Toggle;
	if (s == "slider") return UIControlType::Slider;
	if (s == "slider_box") return UIControlType::SliderBox;
	if (s == "edit_box") return UIControlType::EditBox;
	if (s == "dropdown") return UIControlType::Dropdown;
	if (s == "custom") return UIControlType::Custom;
	if (s == "factory") return UIControlType::Factory;
	if (s == "tab") return UIControlType::Tab;
	return UIControlType::Panel;
}

AnchorPoint VisualTree::parseAnchor(const std::string& s, AnchorPoint fallback) {
	if (s == "top_left") return AnchorPoint::TopLeft;
	if (s == "top_middle") return AnchorPoint::TopMiddle;
	if (s == "top_right") return AnchorPoint::TopRight;
	if (s == "left_middle") return AnchorPoint::LeftMiddle;
	if (s == "center") return AnchorPoint::Center;
	if (s == "right_middle") return AnchorPoint::RightMiddle;
	if (s == "bottom_left") return AnchorPoint::BottomLeft;
	if (s == "bottom_middle") return AnchorPoint::BottomMiddle;
	if (s == "bottom_right") return AnchorPoint::BottomRight;
	return fallback;
}

void VisualTree::anchorFractions(AnchorPoint ap, float& ax, float& ay) {
	switch (ap) {
	case AnchorPoint::TopLeft:      ax = 0.0f; ay = 0.0f; break;
	case AnchorPoint::TopMiddle:    ax = 0.5f; ay = 0.0f; break;
	case AnchorPoint::TopRight:     ax = 1.0f; ay = 0.0f; break;
	case AnchorPoint::LeftMiddle:   ax = 0.0f; ay = 0.5f; break;
	case AnchorPoint::Center:       ax = 0.5f; ay = 0.5f; break;
	case AnchorPoint::RightMiddle:  ax = 1.0f; ay = 0.5f; break;
	case AnchorPoint::BottomLeft:   ax = 0.0f; ay = 1.0f; break;
	case AnchorPoint::BottomMiddle: ax = 0.5f; ay = 1.0f; break;
	case AnchorPoint::BottomRight:  ax = 1.0f; ay = 1.0f; break;
	}
}

bool VisualTree::parseColor(const Json::Value& v, float out[4]) {
	if (v.isArray() && v.size() >= 3) {
		out[0] = v[0].asFloat();
		out[1] = v[1].asFloat();
		out[2] = v[2].asFloat();
		out[3] = (v.size() >= 4) ? v[3].asFloat() : 1.0f;
		return true;
	}
	if (v.isString()) {
		std::string s = v.asString();
		if (parseHexColor(s, out)) return true;
		if (s == "white")  { out[0] = 1.0f; out[1] = 1.0f; out[2] = 1.0f; out[3] = 1.0f; return true; }
		if (s == "black")  { out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; out[3] = 1.0f; return true; }
		if (s == "yellow") { out[0] = 1.0f; out[1] = 1.0f; out[2] = 0.0f; out[3] = 1.0f; return true; }
		if (s == "orange") { out[0] = 1.0f; out[1] = 0.65f; out[2] = 0.0f; out[3] = 1.0f; return true; }
		if (s == "green")  { out[0] = 0.0f; out[1] = 1.0f; out[2] = 0.0f; out[3] = 1.0f; return true; }
		if (s == "red")    { out[0] = 1.0f; out[1] = 0.2f; out[2] = 0.2f; out[3] = 1.0f; return true; }
	}
	return false;
}

bool VisualTree::build(
	const std::string& screenDefRef,
	const Json::Value& globalVars,
	const Json::Value& staticScreenVars) {
	UIDefRepository& repo = UIDefRepository::instance();
	if (!repo.isLoaded()) repo.loadAll();

	VarScope rootVars;
	if (globalVars.isObject()) {
		for (const auto& k : globalVars.getMemberNames()) {
			rootVars.local[k] = globalVars[k];
		}
	}
	if (staticScreenVars.isObject()) {
		for (const auto& k : staticScreenVars.getMemberNames()) {
			rootVars.local[k] = staticScreenVars[k];
		}
	}

	std::string ns, defName;
	UIDefRepository::splitNamespaceDef(screenDefRef, "", ns, defName);
	root = instantiateControl(defName, screenDefRef, ns, nullptr, nullptr, rootVars, nullptr, 0);
	rebuildControlIndex();
	mControlIndexDirty = false;
	return root != nullptr;
}

std::shared_ptr<UIControl> VisualTree::instantiateControl(
	const std::string& ctrlName,
	const std::string& templateRef,
	const std::string& currentNs,
	const PreparsedObject* inlineParsed,
	const Json::Value* inlineRaw,
	const VarScope& parentVars,
	UIControl* parent,
	int depth) {
	if (depth > 64) return nullptr;

	// If templateRef remained an unresolved $variable (e.g. undefined $unchecked_locked_control), skip ghost node
	if (!templateRef.empty() && templateRef[0] == '$') {
		bool hasInlineType = false;
		if (inlineParsed) {
			for (const auto& pe : inlineParsed->props) {
				if (pe.key == "type") { hasInlineType = true; break; }
			}
		} else if (inlineRaw && inlineRaw->isObject() && inlineRaw->isMember("type")) {
			hasInlineType = true;
		}
		if (!hasInlineType) return nullptr;
	}

	std::string originNs = currentNs;
	if (inlineParsed && !inlineParsed->originNs.empty()) {
		originNs = inlineParsed->originNs;
	} else if (inlineRaw && inlineRaw->isObject() && inlineRaw->isMember("__def_ns") && (*inlineRaw)["__def_ns"].isString()) {
		originNs = (*inlineRaw)["__def_ns"].asString();
	}

	ResolvedDef resolvedDef;
	VarScope scopeVars;
	std::string resolvedNs = originNs;

	bool ok = UIDefRepository::instance().resolveDefFast(
		templateRef, originNs, parentVars, resolvedDef, scopeVars, resolvedNs, inlineParsed, inlineRaw, 0);
	if (!ok && !templateRef.empty()) {
		bool hasInlineType = false;
		if (inlineParsed) {
			for (const auto& pe : inlineParsed->props) {
				if (pe.key == "type") { hasInlineType = true; break; }
			}
		} else if (inlineRaw && inlineRaw->isObject() && inlineRaw->isMember("type")) {
			hasInlineType = true;
		}
		if (!hasInlineType) {
			return nullptr;
		}
		scopeVars.parent = &parentVars;
		scopeVars.local.clear();
		resolvedDef.props.clear();
		resolvedDef.preparsedControls = nullptr;
		if (inlineParsed) {
			for (const auto& pe : inlineParsed->props) {
				resolvedDef.props[pe.key] = pe.value;
			}
			if (inlineParsed->hasPreparsedControls) {
				resolvedDef.preparsedControls = &inlineParsed->preparsedControls;
				resolvedDef.controlsOriginNs = inlineParsed->originNs;
			}
		} else if (inlineRaw && inlineRaw->isObject()) {
			for (const auto& k : inlineRaw->getMemberNames()) {
				resolvedDef.props[k] = &(*inlineRaw)[k];
			}
		}
	}

	const VarScope& activeVars = scopeVars.local.empty() ? parentVars : scopeVars;

	// Evaluate "ignored"
	if (const Json::Value* igRaw = resolvedDef.get("ignored")) {
		Json::Value scratch;
		const Json::Value* ig = UIDefRepository::substituteVarsFast(*igRaw, activeVars, scratch);
		if (UIDefRepository::evaluateCondition(*ig, activeVars)) {
			return nullptr;
		}
	}

	auto ctrl = std::make_shared<UIControl>();
	ctrl->name = ctrlName;
	ctrl->defNamespace = resolvedNs;
	ctrl->parent = parent;
	if (parent) {
		ctrl->inheritedCollectionName = !parent->collectionName.empty() ? parent->collectionName : parent->inheritedCollectionName;
		ctrl->inheritedCollectionIndex = parent->inheritedCollectionIndex;
	}

	parseControlProperties(*ctrl, resolvedDef, activeVars, resolvedNs);

	// Inside a dropdown popup ("dropdown_content"), prevent inheriting the outer option_dropdown's
	// $option_label so the inner option_radio_dropdown_group never duplicates the option title.
	VarScope dropdownContentVars;
	const VarScope* childScopePtr = &activeVars;
	if (ctrl->name == "dropdown_content") {
		dropdownContentVars.parent = &activeVars;
		dropdownContentVars.local["$show_option_label"] = Json::Value(false);
		dropdownContentVars.local["$option_label"] = Json::Value("");
		childScopePtr = &dropdownContentVars;
	}
	const VarScope& childVars = *childScopePtr;

	// Instantiate child controls (fast pre-parsed path in 99.9% of cases; JSON fallback for $var controls)
	if (resolvedDef.preparsedControls) {
		const auto& preChildren = *resolvedDef.preparsedControls;
		ctrl->children.reserve(preChildren.size());
		for (const auto& ch : preChildren) {
			std::string childName = ch.nameHasDollar
				? UIDefRepository::substituteStringFast(ch.childName, childVars)
				: ch.childName;
			std::string childTmpl = ch.tmplHasDollar
				? UIDefRepository::substituteStringFast(ch.templateRef, childVars)
				: ch.templateRef;
			const std::string& childOriginNs = !ch.originNs.empty() ? ch.originNs : resolvedNs;

			if (ch.tmplHasDollar && !childTmpl.empty() && childTmpl[0] != '$' && childTmpl.find('.') == std::string::npos) {
				if (!resolvedNs.empty() && UIDefRepository::instance().findDefEntry(resolvedNs, childTmpl)) {
					childTmpl = resolvedNs + "." + childTmpl;
				} else if (!childOriginNs.empty() && UIDefRepository::instance().findDefEntry(childOriginNs, childTmpl)) {
					childTmpl = childOriginNs + "." + childTmpl;
				}
			}
			if (childName.empty() && !childTmpl.empty()) {
				std::string dummyNs, defPart;
				UIDefRepository::splitNamespaceDef(childTmpl, childOriginNs, dummyNs, defPart);
				childName = std::move(defPart);
			}
			if (auto child = instantiateControl(childName, childTmpl, childOriginNs, &ch.parsedBody, ch.rawBody, childVars, ctrl.get(), depth + 1)) {
				ctrl->children.push_back(std::move(child));
			}
		}
	} else if (const Json::Value* dynControlsRaw = resolvedDef.get("controls")) {
		Json::Value scratch;
		const Json::Value* childrenPtr = dynControlsRaw->isString()
			? UIDefRepository::substituteVarsFast(*dynControlsRaw, childVars, scratch)
			: dynControlsRaw;
		if (childrenPtr && childrenPtr->isArray()) {
			const Json::Value& childrenArr = *childrenPtr;
			ctrl->children.reserve(childrenArr.size());
			for (Json::ArrayIndex i = 0; i < childrenArr.size(); ++i) {
				const Json::Value& item = childrenArr[i];
				if (!item.isObject()) continue;
				auto keys = item.getMemberNames();
				if (keys.empty()) continue;
				const std::string& rawKey = keys[0];
				const Json::Value& childBody = item[rawKey];
				std::string childOriginNs = resolvedNs;
				if (childBody.isObject() && childBody.isMember("__def_ns") && childBody["__def_ns"].isString()) {
					childOriginNs = childBody["__def_ns"].asString();
				}

				std::string childName, childTmpl;
				UIDefRepository::splitControlKey(rawKey, childName, childTmpl);
				if (childName.find('$') != std::string::npos) {
					childName = UIDefRepository::substituteStringFast(childName, childVars);
				}
				bool tmplFromVar = (childTmpl.find('$') != std::string::npos);
				if (tmplFromVar) {
					childTmpl = UIDefRepository::substituteStringFast(childTmpl, childVars);
					if (!childTmpl.empty() && childTmpl[0] != '$' && childTmpl.find('.') == std::string::npos) {
						if (!resolvedNs.empty() && UIDefRepository::instance().findDefEntry(resolvedNs, childTmpl)) {
							childTmpl = resolvedNs + "." + childTmpl;
						} else if (!childOriginNs.empty() && UIDefRepository::instance().findDefEntry(childOriginNs, childTmpl)) {
							childTmpl = childOriginNs + "." + childTmpl;
						}
					}
				}
				if (childName.empty() && !childTmpl.empty()) {
					std::string dummyNs, defPart;
					UIDefRepository::splitNamespaceDef(childTmpl, childOriginNs, dummyNs, defPart);
					childName = std::move(defPart);
				}
				if (auto child = instantiateControl(childName, childTmpl, childOriginNs, nullptr, &childBody, childVars, ctrl.get(), depth + 1)) {
					ctrl->children.push_back(std::move(child));
				}
			}
		}
	}

	// Expand static grid items if grid_item_template & fixed grid_dimensions exist
	if (ctrl->type == UIControlType::Grid) {
		ctrl->gridTemplateScopeVars = activeVars.flatten();
		ctrl->gridTemplateNamespace = resolvedNs;
		ensureDynamicGridItems(*ctrl);
	}

	ctrl->updateVisualStateChildren();
	// Re-sync Dropdown children now that all siblings (e.g. dropdown_content) exist under ctrl!
	for (auto& ch : ctrl->children) {
		if (ch && ch->type == UIControlType::Dropdown) {
			ch->updateVisualStateChildren();
		}
	}
	return ctrl;
}

void VisualTree::ensureDynamicGridItems(UIControl& grid) {
	if (grid.type != UIControlType::Grid) return;
	// Tag explicit static child items (e.g. armor_grid, enchanting dust_panel, brewing_output_slots)
	if (!grid.children.empty() && grid.lastInstantiatedGridCount < 0) {
		for (size_t i = 0; i < grid.children.size(); ++i) {
			auto& ch = grid.children[i];
			if (!ch) continue;
			int idx = static_cast<int>(i);
			if (ch->hasGridPosition && grid.gridCols > 0) {
				idx = ch->gridPosY * grid.gridCols + ch->gridPosX;
			}
			std::vector<UIControl*> stack = { ch.get() };
			while (!stack.empty()) {
				UIControl* n = stack.back(); stack.pop_back();
				if (!grid.collectionName.empty()) {
					n->inheritedCollectionName = grid.collectionName;
				}
				if (n->inheritedCollectionIndex < 0) {
					n->inheritedCollectionIndex = idx;
				}
				for (auto& sub : n->children) if (sub) stack.push_back(sub.get());
			}
		}
		return;
	}
	if (grid.gridItemTemplate.empty()) return;

	int count = 0;
	if (grid.maximumGridItems >= 0) {
		count = grid.maximumGridItems;
	} else if (grid.gridCols > 0 && grid.gridRows > 0) {
		count = grid.gridCols * grid.gridRows;
	}
	count = std::max(0, std::min(1024, count));
	if (count == grid.lastInstantiatedGridCount) return;
	grid.lastInstantiatedGridCount = count;
	mControlIndexDirty = true;

	if (count == 0) {
		grid.children.clear();
		return;
	}

	// Build pristine cell prototype ONCE via JSON, then fast C++ cloneSubtree() for all cells!
	if (!grid.gridItemPrototype) {
		static const VarScope kEmptyScope;
		const VarScope& tmplScope = grid.gridTemplateScopeVars ? *grid.gridTemplateScopeVars : kEmptyScope;
		grid.gridItemPrototype = instantiateControl(
			grid.name + "_proto",
			grid.gridItemTemplate,
			grid.gridTemplateNamespace,
			nullptr,
			nullptr,
			tmplScope,
			nullptr,
			1);
		if (!grid.gridItemPrototype) {
			grid.children.clear();
			return;
		}
	}

	const size_t targetCount = static_cast<size_t>(count);
	const size_t oldCount = grid.children.size();
	if (targetCount < oldCount) {
		grid.children.resize(targetCount);
	}
	// Reset "once" bindings on reused cells if grid resized (e.g. search results changed)
	const size_t reusedCount = std::min(oldCount, targetCount);
	for (size_t i = 0; i < reusedCount; ++i) {
		resetEvaluatedOnceRecursive(grid.children[i].get());
	}
	if (targetCount > oldCount) {
		grid.children.reserve(targetCount);
		for (size_t i = oldCount; i < targetCount; ++i) {
			std::string itemName = grid.name + "_item_" + std::to_string(i);
			auto item = grid.gridItemPrototype->cloneSubtree(&grid, itemName, grid.collectionName, static_cast<int>(i));
			grid.children.push_back(std::move(item));
		}
	}
}

namespace {

enum class PropId {
	Type, Layer, Visible, Enabled, ClipsChildren, PropagateAlpha, FollowsCursor, Alpha,
	Orientation, GridRescalingType, Size, Offset, MinSize, MaxSize, AnchorFrom, AnchorTo,
	Texture, Uv, UvSize, NinesliceSize, Tiled, KeepRatio, Color, LockedColor, LockedAlpha,
	ClipDirection, ClipRatio, Localize, Shadow, FontType, FontSize, FontScaleFactor, Text,
	DefaultControl, HoverControl, PressedControl, LockedControl, SoundName, ButtonMappings,
	ToggleName, TabContent, RadioToggleGroup, ToggleDefaultState, ToggleGroupForcedIndex,
	ToggleGroupDefaultSelected, UncheckedControl, CheckedControl, UncheckedHoverControl,
	CheckedHoverControl, UncheckedLockedControl, CheckedLockedControl, UncheckedLockedHoverControl,
	CheckedLockedHoverControl, SliderName, SliderBoxControl, SliderSteps,
	SliderBarBgColor, SliderBarProgressColor, SliderBarOutlineColor,
	SliderBarBgHoverColor, SliderBarProgressHoverColor, SliderBarOutlineHoverColor,
	TextBoxName, MaxLength, Selected, CanBeDeselected, EnabledNewline, PlaceHolderControl,
	TextControl, DropdownName, DropdownContentControl, GridDimensions, GridPosition,
	GridItemTemplate, CollectionName, GridDimensionBinding, MaximumGridItems,
	ScrollContent, ScrollViewPort, Renderer, Rotation, Factory, PropertyBag, Bindings
};

const std::unordered_map<std::string, PropId>& getPropIdTable() {
	static const std::unordered_map<std::string, PropId> kTable = {
		{ "type", PropId::Type }, { "layer", PropId::Layer }, { "visible", PropId::Visible },
		{ "enabled", PropId::Enabled }, { "clips_children", PropId::ClipsChildren },
		{ "propagate_alpha", PropId::PropagateAlpha }, { "follows_cursor", PropId::FollowsCursor },
		{ "alpha", PropId::Alpha }, { "orientation", PropId::Orientation },
		{ "grid_rescaling_type", PropId::GridRescalingType }, { "size", PropId::Size },
		{ "offset", PropId::Offset }, { "min_size", PropId::MinSize }, { "max_size", PropId::MaxSize },
		{ "anchor_from", PropId::AnchorFrom }, { "anchor_to", PropId::AnchorTo },
		{ "texture", PropId::Texture }, { "uv", PropId::Uv }, { "uv_size", PropId::UvSize },
		{ "nineslice_size", PropId::NinesliceSize }, { "tiled", PropId::Tiled },
		{ "keep_ratio", PropId::KeepRatio }, { "color", PropId::Color },
		{ "locked_color", PropId::LockedColor }, { "locked_alpha", PropId::LockedAlpha },
		{ "clip_direction", PropId::ClipDirection }, { "clip_ratio", PropId::ClipRatio },
		{ "localize", PropId::Localize }, { "shadow", PropId::Shadow },
		{ "font_type", PropId::FontType }, { "font_size", PropId::FontSize },
		{ "font_scale_factor", PropId::FontScaleFactor }, { "text", PropId::Text },
		{ "default_control", PropId::DefaultControl }, { "hover_control", PropId::HoverControl },
		{ "pressed_control", PropId::PressedControl }, { "locked_control", PropId::LockedControl },
		{ "sound_name", PropId::SoundName }, { "button_mappings", PropId::ButtonMappings },
		{ "toggle_name", PropId::ToggleName }, { "tab_content", PropId::TabContent },
		{ "radio_toggle_group", PropId::RadioToggleGroup }, { "toggle_default_state", PropId::ToggleDefaultState },
		{ "toggle_group_forced_index", PropId::ToggleGroupForcedIndex },
		{ "toggle_group_default_selected", PropId::ToggleGroupDefaultSelected },
		{ "unchecked_control", PropId::UncheckedControl }, { "checked_control", PropId::CheckedControl },
		{ "unchecked_hover_control", PropId::UncheckedHoverControl }, { "checked_hover_control", PropId::CheckedHoverControl },
		{ "unchecked_locked_control", PropId::UncheckedLockedControl }, { "checked_locked_control", PropId::CheckedLockedControl },
		{ "unchecked_locked_hover_control", PropId::UncheckedLockedHoverControl },
		{ "checked_locked_hover_control", PropId::CheckedLockedHoverControl },
		{ "slider_name", PropId::SliderName }, { "slider_box_control", PropId::SliderBoxControl },
		{ "slider_steps", PropId::SliderSteps },
		{ "slider_render_bar_background_color", PropId::SliderBarBgColor },
		{ "slider_render_bar_progress_color", PropId::SliderBarProgressColor },
		{ "slider_render_bar_outline_color", PropId::SliderBarOutlineColor },
		{ "slider_render_bar_background_hover_color", PropId::SliderBarBgHoverColor },
		{ "slider_render_bar_progress_hover_color", PropId::SliderBarProgressHoverColor },
		{ "slider_render_bar_outline_hover_color", PropId::SliderBarOutlineHoverColor },
		{ "text_box_name", PropId::TextBoxName }, { "max_length", PropId::MaxLength },
		{ "selected", PropId::Selected }, { "can_be_deselected", PropId::CanBeDeselected },
		{ "enabled_newline", PropId::EnabledNewline }, { "place_holder_control", PropId::PlaceHolderControl },
		{ "text_control", PropId::TextControl }, { "dropdown_name", PropId::DropdownName },
		{ "dropdown_content_control", PropId::DropdownContentControl },
		{ "grid_dimensions", PropId::GridDimensions }, { "grid_position", PropId::GridPosition },
		{ "grid_item_template", PropId::GridItemTemplate }, { "collection_name", PropId::CollectionName },
		{ "grid_dimension_binding", PropId::GridDimensionBinding }, { "maximum_grid_items", PropId::MaximumGridItems },
		{ "scroll_content", PropId::ScrollContent }, { "scroll_view_port", PropId::ScrollViewPort },
		{ "renderer", PropId::Renderer }, { "rotation", PropId::Rotation },
		{ "factory", PropId::Factory }, { "property_bag", PropId::PropertyBag }, { "bindings", PropId::Bindings }
	};
	return kTable;
}

inline UISizeAxis makeFullAxis() { UISizeAxis a; a.parentPct = 1.0f; return a; }
inline UISizeAxis makeChildFullAxis() { UISizeAxis a; a.childPct = 1.0f; return a; }
inline UISizeAxis makeDefaultAxis() { UISizeAxis a; a.isDefault = true; return a; }

} // namespace

void VisualTree::parseControlProperties(UIControl& ctrl, const ResolvedDef& def, const VarScope& scopeVars, const std::string& ns) {
	Json::Value scratch;
	// 1. Parse "type" first because default size & control-type-specific logic depend on it.
	if (const Json::Value* typeRaw = def.get("type")) {
		const Json::Value* tv = UIDefRepository::substituteVarsFast(*typeRaw, scopeVars, scratch);
		if (tv && tv->isString()) {
			ctrl.type = parseControlType(tv->asString());
		}
	}

	const bool defaultFull = (ctrl.type != UIControlType::Label && ctrl.type != UIControlType::CarouselLabel);
	const auto& propTable = getPropIdTable();

	// Order-dependent properties deferred until after the main loop
	const Json::Value* deferredText = nullptr;
	const Json::Value* deferredToggleDefSel = nullptr;
	const Json::Value* deferredFontScaleFactor = nullptr;

	for (const auto& kv : def.props) {
		auto pit = propTable.find(kv.first);
		if (pit == propTable.end()) continue;
		const PropId pid = pit->second;
		if (pid == PropId::Type) continue;
		if (pid == PropId::Text) { deferredText = kv.second; continue; }
		if (pid == PropId::ToggleGroupDefaultSelected) { deferredToggleDefSel = kv.second; continue; }
		if (pid == PropId::FontScaleFactor) { deferredFontScaleFactor = kv.second; continue; }

		const Json::Value* vPtr = UIDefRepository::substituteVarsFast(*kv.second, scopeVars, scratch);
		if (!vPtr) continue;
		const Json::Value& v = *vPtr;

		switch (pid) {
		case PropId::Layer:
			if (v.isNumeric()) ctrl.layer = v.asInt();
			break;
		case PropId::Visible:
			if (v.isBool()) {
				ctrl.visible = v.asBool();
			} else if (v.isString()) {
				const char* cs = v.asCString();
				if (cs && cs[0] == '#') {
					ctrl.visible = false;
				} else if (cs && cs[0] != '\0') {
					ctrl.visible = UIDefRepository::evaluateCondition(v, scopeVars);
				}
			}
			break;
		case PropId::Enabled:
			if (v.isBool()) {
				ctrl.enabled = v.asBool();
			} else if (v.isString()) {
				const char* cs = v.asCString();
				if (cs && cs[0] != '\0' && cs[0] != '#') {
					ctrl.enabled = UIDefRepository::evaluateCondition(v, scopeVars);
				}
			}
			break;
		case PropId::ClipsChildren:
			if (v.isBool()) ctrl.clipsChildren = v.asBool();
			break;
		case PropId::PropagateAlpha:
			if (v.isBool()) ctrl.propagateAlpha = v.asBool();
			break;
		case PropId::FollowsCursor:
			if (v.isBool()) ctrl.followsCursor = v.asBool();
			break;
		case PropId::Alpha:
			if (v.isNumeric()) ctrl.alpha = v.asFloat();
			break;
		case PropId::Orientation:
			if (v.isString()) {
				ctrl.orientation = (std::strcmp(v.asCString(), "horizontal") == 0) ? Orientation::Horizontal : Orientation::Vertical;
			}
			break;
		case PropId::GridRescalingType:
			if (v.isString()) ctrl.gridRescalingType = v.asString();
			break;
		case PropId::Size:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasExplicitSize = true;
				ctrl.sizeX = UISizeAxis::parse(v[0], defaultFull);
				ctrl.sizeY = UISizeAxis::parse(v[1], defaultFull);
			}
			break;
		case PropId::Offset:
			if (v.isArray() && v.size() >= 2) {
				ctrl.offsetX = UISizeAxis::parse(v[0], false);
				ctrl.offsetY = UISizeAxis::parse(v[1], false);
			}
			break;
		case PropId::MinSize:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasMinSize = true;
				ctrl.minSizeX = UISizeAxis::parse(v[0], false);
				ctrl.minSizeY = UISizeAxis::parse(v[1], false);
			}
			break;
		case PropId::MaxSize:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasMaxSize = true;
				ctrl.maxSizeX = UISizeAxis::parse(v[0], false);
				ctrl.maxSizeY = UISizeAxis::parse(v[1], false);
			}
			break;
		case PropId::AnchorFrom:
			if (v.isString()) ctrl.anchorFrom = parseAnchor(v.asString(), AnchorPoint::Center);
			break;
		case PropId::AnchorTo:
			if (v.isString()) ctrl.anchorTo = parseAnchor(v.asString(), AnchorPoint::Center);
			break;
		case PropId::Texture:
			if (v.isString()) {
				std::string tex = v.asString();
				if (!tex.empty() && tex[0] == '#') {
					ctrl.rawTextureTemplate = std::move(tex);
					ctrl.texture.clear();
				} else {
					ctrl.texture = std::move(tex);
				}
			}
			break;
		case PropId::Uv:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasUv = true;
				ctrl.uv[0] = v[0].asFloat();
				ctrl.uv[1] = v[1].asFloat();
			}
			break;
		case PropId::UvSize:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasUvSize = true;
				ctrl.uvSize[0] = v[0].asFloat();
				ctrl.uvSize[1] = v[1].asFloat();
			}
			break;
		case PropId::NinesliceSize:
			if (v.isNumeric()) {
				float nv = v.asFloat();
				if (nv > 0.0f) {
					ctrl.hasNineSlice = true;
					ctrl.nineslice[0] = ctrl.nineslice[1] = ctrl.nineslice[2] = ctrl.nineslice[3] = nv;
				}
			} else if (v.isArray() && v.size() >= 4) {
				ctrl.hasNineSlice = true;
				for (int i = 0; i < 4; ++i) ctrl.nineslice[i] = v[i].asFloat();
			}
			break;
		case PropId::Tiled:
			if (v.isBool()) ctrl.tiled = v.asBool();
			break;
		case PropId::KeepRatio:
			if (v.isBool()) {
				ctrl.keepRatio = v.asBool();
				ctrl.hasExplicitKeepRatio = true;
			}
			break;
		case PropId::Color:
			parseColor(v, ctrl.color);
			break;
		case PropId::LockedColor:
			parseColor(v, ctrl.lockedColor);
			break;
		case PropId::LockedAlpha:
			if (v.isNumeric()) ctrl.lockedAlpha = v.asFloat();
			break;
		case PropId::ClipDirection:
			if (v.isString()) {
				const char* cd = v.asCString();
				if (std::strcmp(cd, "left") == 0) ctrl.clipDirection = ClipDirection::Left;
				else if (std::strcmp(cd, "right") == 0) ctrl.clipDirection = ClipDirection::Right;
				else if (std::strcmp(cd, "up") == 0) ctrl.clipDirection = ClipDirection::Up;
				else if (std::strcmp(cd, "down") == 0) ctrl.clipDirection = ClipDirection::Down;
			}
			break;
		case PropId::ClipRatio:
			if (v.isNumeric()) ctrl.clipRatio = v.asFloat();
			break;
		case PropId::Localize:
			if (v.isBool()) ctrl.localize = v.asBool();
			break;
		case PropId::Shadow:
			if (v.isBool()) ctrl.shadow = v.asBool();
			break;
		case PropId::FontType:
			if (v.isString() && std::strcmp(v.asCString(), "rune") == 0) ctrl.useRuneFont = true;
			break;
		case PropId::FontSize:
			if (v.isString()) {
				const char* fs = v.asCString();
				if (std::strcmp(fs, "small") == 0) ctrl.fontScale = 0.75f;
				else if (std::strcmp(fs, "large") == 0) ctrl.fontScale = 1.5f;
				else ctrl.fontScale = 1.0f;
			}
			break;
		case PropId::DefaultControl:
			if (v.isString()) ctrl.defaultControl = v.asString();
			break;
		case PropId::HoverControl:
			if (v.isString()) ctrl.hoverControl = v.asString();
			break;
		case PropId::PressedControl:
			if (v.isString()) ctrl.pressedControl = v.asString();
			break;
		case PropId::LockedControl:
			if (v.isString()) ctrl.lockedControl = v.asString();
			break;
		case PropId::SoundName:
			if (v.isString()) ctrl.soundName = v.asString();
			break;
		case PropId::ButtonMappings:
			if (v.isArray()) {
				ctrl.buttonMappings.reserve(v.size());
				for (Json::ArrayIndex i = 0; i < v.size(); ++i) {
					const Json::Value& bm = v[i];
					if (!bm.isObject()) continue;
					UIButtonMapping m;
					m.fromButtonId = bm.get("from_button_id", "").asString();
					m.toButtonId = bm.get("to_button_id", "").asString();
					m.mappingType = bm.get("mapping_type", "pressed").asString();
					m.scope = bm.get("scope", "").asString();
					ctrl.buttonMappings.push_back(std::move(m));
				}
			}
			break;
		case PropId::ToggleName:
			if (v.isString()) ctrl.toggleName = v.asString();
			break;
		case PropId::TabContent:
			if (v.isString()) ctrl.tabContent = v.asString();
			break;
		case PropId::RadioToggleGroup:
			if (v.isBool()) ctrl.radioToggleGroup = v.asBool();
			break;
		case PropId::ToggleDefaultState:
			if (v.isBool()) {
				ctrl.toggleDefaultState = v.asBool();
				ctrl.toggleState = ctrl.toggleDefaultState;
			}
			break;
		case PropId::ToggleGroupForcedIndex:
			if (v.isNumeric()) ctrl.toggleGroupForcedIndex = v.asInt();
			break;
		case PropId::UncheckedControl:
			if (v.isString()) ctrl.uncheckedControl = v.asString();
			break;
		case PropId::CheckedControl:
			if (v.isString()) ctrl.checkedControl = v.asString();
			break;
		case PropId::UncheckedHoverControl:
			if (v.isString()) ctrl.uncheckedHoverControl = v.asString();
			break;
		case PropId::CheckedHoverControl:
			if (v.isString()) ctrl.checkedHoverControl = v.asString();
			break;
		case PropId::UncheckedLockedControl:
			if (v.isString()) ctrl.uncheckedLockedControl = v.asString();
			break;
		case PropId::CheckedLockedControl:
			if (v.isString()) ctrl.checkedLockedControl = v.asString();
			break;
		case PropId::UncheckedLockedHoverControl:
			if (v.isString()) ctrl.uncheckedLockedHoverControl = v.asString();
			break;
		case PropId::CheckedLockedHoverControl:
			if (v.isString()) ctrl.checkedLockedHoverControl = v.asString();
			break;
		case PropId::SliderName:
			if (v.isString()) ctrl.sliderName = v.asString();
			break;
		case PropId::SliderBoxControl:
			if (v.isString()) ctrl.sliderBoxControl = v.asString();
			break;
		case PropId::SliderSteps:
			if (v.isNumeric()) ctrl.sliderSteps = v.asInt();
			break;
		case PropId::SliderBarBgColor:
			parseColor(v, ctrl.sliderBarBgColor);
			break;
		case PropId::SliderBarProgressColor:
			parseColor(v, ctrl.sliderBarProgressColor);
			break;
		case PropId::SliderBarOutlineColor:
			parseColor(v, ctrl.sliderBarOutlineColor);
			break;
		case PropId::SliderBarBgHoverColor:
			parseColor(v, ctrl.sliderBarBgHoverColor);
			break;
		case PropId::SliderBarProgressHoverColor:
			parseColor(v, ctrl.sliderBarProgressHoverColor);
			break;
		case PropId::SliderBarOutlineHoverColor:
			parseColor(v, ctrl.sliderBarOutlineHoverColor);
			break;
		case PropId::TextBoxName:
			if (v.isString()) ctrl.textBoxName = v.asString();
			break;
		case PropId::MaxLength:
			if (v.isNumeric()) ctrl.maxLength = v.asInt();
			break;
		case PropId::Selected:
			if (v.isBool()) ctrl.autoFocus = v.asBool();
			break;
		case PropId::CanBeDeselected:
			if (v.isBool()) ctrl.canBeDeselected = v.asBool();
			break;
		case PropId::EnabledNewline:
			if (v.isBool()) ctrl.multiline = v.asBool();
			break;
		case PropId::PlaceHolderControl:
			if (v.isString()) ctrl.placeHolderControl = v.asString();
			break;
		case PropId::TextControl:
			if (v.isString()) ctrl.textControlName = v.asString();
			break;
		case PropId::DropdownName:
			if (v.isString()) ctrl.dropdownName = v.asString();
			break;
		case PropId::DropdownContentControl:
			if (v.isString()) ctrl.dropdownContentControl = v.asString();
			break;
		case PropId::GridDimensions:
			if (v.isArray() && v.size() >= 2) {
				ctrl.gridCols = v[0].asInt();
				ctrl.gridRows = v[1].asInt();
			}
			break;
		case PropId::GridPosition:
			if (v.isArray() && v.size() >= 2) {
				ctrl.hasGridPosition = true;
				ctrl.gridPosX = v[0].asInt();
				ctrl.gridPosY = v[1].asInt();
			}
			break;
		case PropId::GridItemTemplate:
			if (v.isString()) {
				ctrl.gridItemTemplate = v.asString();
				if (!ctrl.gridItemTemplate.empty() && ctrl.gridItemTemplate[0] == '@') {
					ctrl.gridItemTemplate.erase(0, 1);
				}
			}
			break;
		case PropId::CollectionName:
			if (v.isString()) ctrl.collectionName = v.asString();
			break;
		case PropId::GridDimensionBinding:
			if (v.isString()) ctrl.gridDimensionBinding = v.asString();
			break;
		case PropId::MaximumGridItems:
			if (v.isNumeric()) ctrl.maximumGridItems = v.asInt();
			break;
		case PropId::ScrollContent:
			if (v.isString()) ctrl.scrollContentName = v.asString();
			break;
		case PropId::ScrollViewPort:
			if (v.isString()) ctrl.scrollViewportName = v.asString();
			break;
		case PropId::Renderer:
			if (v.isString()) ctrl.rendererName = v.asString();
			break;
		case PropId::Rotation:
			if (v.isString() && std::strcmp(v.asCString(), "gesture_x") == 0) ctrl.paperDollRotatable = true;
			break;
		case PropId::Factory:
			if (v.isObject()) {
				ctrl.factoryName = v.get("name", "").asString();
				ctrl.factoryControlName = v.get("control_name", "").asString();
			}
			break;
		case PropId::PropertyBag:
			if (v.isObject()) {
				for (const auto& pk : v.getMemberNames()) {
					ctrl.propertyBag.set(pk, v[pk]);
				}
			}
			break;
		case PropId::Bindings:
			if (v.isArray()) {
				ctrl.bindings.reserve(v.size());
				for (Json::ArrayIndex i = 0; i < v.size(); ++i) {
					const Json::Value& b = v[i];
					if (!b.isObject()) continue;
					UIBindingDef bd;
					bd.bindingType = b.get("binding_type", "global").asString();
					bd.bindingName = b.get("binding_name", "").asString();
					bd.bindingNameOverride = b.get("binding_name_override", "").asString();
					bd.collectionName = b.get("binding_collection_name", "").asString();
					bd.collectionPrefix = b.get("binding_collection_prefix", "").asString();
					bd.sourceControlName = b.get("source_control_name", "").asString();
					bd.sourcePropertyName = b.get("source_property_name", "").asString();
					bd.targetPropertyName = b.get("target_property_name", "").asString();
					bd.condition = b.get("binding_condition", "always").asString();
					ctrl.bindings.push_back(std::move(bd));
				}
			}
			break;
		default:
			break;
		}
	}

	// Default sizing when "size" was omitted (zero string parsing / zero allocations)
	if (!ctrl.hasExplicitSize) {
		if (ctrl.type == UIControlType::StackPanel) {
			if (ctrl.orientation == Orientation::Horizontal) {
				ctrl.sizeX = makeChildFullAxis();
				ctrl.sizeY = makeFullAxis();
			} else {
				ctrl.sizeX = makeFullAxis();
				ctrl.sizeY = makeChildFullAxis();
			}
		} else if (ctrl.type == UIControlType::Grid) {
			if (ctrl.gridRescalingType == "horizontal") {
				ctrl.sizeX = makeFullAxis();
				ctrl.sizeY = makeDefaultAxis();
			} else {
				ctrl.sizeX = makeDefaultAxis();
				ctrl.sizeY = makeDefaultAxis();
			}
		} else {
			ctrl.sizeX = defaultFull ? makeFullAxis() : makeDefaultAxis();
			ctrl.sizeY = defaultFull ? makeFullAxis() : makeDefaultAxis();
		}
	}

	// Deferred order-dependent properties
	if (deferredFontScaleFactor) {
		const Json::Value* v = UIDefRepository::substituteVarsFast(*deferredFontScaleFactor, scopeVars, scratch);
		if (v && v->isNumeric()) ctrl.fontScale = v->asFloat();
	}
	if (deferredText) {
		const Json::Value* v = UIDefRepository::substituteVarsFast(*deferredText, scopeVars, scratch);
		if (v && v->isString()) {
			ctrl.rawTextTemplate = v->asString();
			if (!ctrl.rawTextTemplate.empty() && ctrl.rawTextTemplate[0] == '#') {
				ctrl.text.clear();
			} else {
				ctrl.text = (ctrl.localize && I18n::exists(ctrl.rawTextTemplate))
					? I18n::get(ctrl.rawTextTemplate)
					: ctrl.rawTextTemplate;
			}
		}
	}
	if (deferredToggleDefSel && ctrl.toggleGroupForcedIndex >= 0) {
		const Json::Value* v = UIDefRepository::substituteVarsFast(*deferredToggleDefSel, scopeVars, scratch);
		if (v && v->isNumeric() && ctrl.toggleGroupForcedIndex == v->asInt()) {
			ctrl.toggleDefaultState = true;
			ctrl.toggleState = true;
		}
	}

	// Scope-variable bindings only checked on relevant control types
	if (ctrl.type == UIControlType::Toggle || ctrl.type == UIControlType::Tab || ctrl.type == UIControlType::Dropdown) {
		if (const Json::Value* tsb = scopeVars.find("$toggle_state_binding_name")) {
			if (tsb->isString()) ctrl.toggleStateBinding = tsb->asString();
		}
	} else if (ctrl.type == UIControlType::EditBox) {
		if (const Json::Value* teb = scopeVars.find("$text_edit_binding_name")) {
			if (teb->isString()) ctrl.textEditBindingName = teb->asString();
		} else if (const Json::Value* tebc = scopeVars.find("$text_edit_box_content_binding_name")) {
			if (tebc->isString()) ctrl.textEditBindingName = tebc->asString();
		}
	}

	// Seed toggle state in propertyBag for view bindings (e.g. creative_inventory_screen tabs)
	if (ctrl.type == UIControlType::Toggle || ctrl.type == UIControlType::Tab) {
		ctrl.propertyBag.set("#toggle_state", Json::Value(ctrl.toggleState));
	}
	(void)ns;
}

void VisualTree::rebuildControlIndex() {
	controlIndex.clear();
	if (root) indexRecursive(root.get(), true);
}

void VisualTree::indexRecursive(UIControl* node, bool ancestorVisible) {
	if (!node) return;
	bool effVis = ancestorVisible && node->visible;
	auto tryIndex = [&](const std::string& key) {
		auto it = controlIndex.find(key);
		if (it == controlIndex.end()) {
			controlIndex[key] = node;
		} else if (effVis && !it->second->isEffectivelyVisible()) {
			// Prefer effectively visible controls over hidden duplicates from inactive tabs/sections
			it->second = node;
		}
	};
	if (!node->name.empty()) {
		tryIndex(node->name);
		if (!node->defNamespace.empty()) {
			tryIndex(node->defNamespace + "." + node->name);
		}
	}
	for (auto& ch : node->children) {
		indexRecursive(ch.get(), effVis);
	}
}

UIControl* VisualTree::findControl(const std::string& name) const {
	auto it = controlIndex.find(name);
	if (it != controlIndex.end()) return it->second;
	size_t dot = name.rfind('.');
	if (dot != std::string::npos) {
		auto it2 = controlIndex.find(name.substr(dot + 1));
		if (it2 != controlIndex.end()) return it2->second;
	}
	return nullptr;
}

void VisualTree::setRadioToggleSelected(UIControl& selectedToggle) {
	if (!root) return;
	std::vector<UIControl*> stack = { root.get() };
	while (!stack.empty()) {
		UIControl* n = stack.back();
		stack.pop_back();
		if ((n->type == UIControlType::Toggle || n->type == UIControlType::Tab) &&
		    !selectedToggle.toggleName.empty() && n->toggleName == selectedToggle.toggleName) {
			bool isSelf = (n == &selectedToggle);
			if (n->toggleState != isSelf) {
				n->toggleState = isSelf;
				mControlIndexDirty = true;
			}
			n->propertyBag.set("#toggle_state", Json::Value(isSelf));
			if (n->updateVisualStateChildren()) {
				mControlIndexDirty = true;
			}
		}
		for (auto& ch : n->children) if (ch) stack.push_back(ch.get());
	}
}

void VisualTree::applyBoundProperty(UIControl& ctrl, const std::string& propName, const Json::Value& val, std::vector<UIControl*>* newlyRevealed) {
	ctrl.propertyBag.set(propName, val);

	if (propName == "#visible") {
		bool nv = val.asBool();
		if (ctrl.visible != nv) {
			ctrl.visible = nv;
			mControlIndexDirty = true;
			if (nv && newlyRevealed) {
				newlyRevealed->push_back(&ctrl);
			}
		}
	} else if (propName == "#enabled") {
		ctrl.enabled = val.asBool();
		if (ctrl.updateVisualStateChildren()) mControlIndexDirty = true;
	} else if (propName == "#toggle_state") {
		ctrl.toggleState = val.asBool();
		if (ctrl.updateVisualStateChildren()) mControlIndexDirty = true;
	} else if (propName == "#text" || (!ctrl.rawTextTemplate.empty() && ctrl.rawTextTemplate == propName)) {
		std::string s = val.asString();
		ctrl.text = (ctrl.localize && I18n::exists(s)) ? I18n::get(s) : s;
	} else if (propName == "#texture" || (!ctrl.rawTextureTemplate.empty() && ctrl.rawTextureTemplate == propName)) {
		std::string t = val.asString();
		ctrl.texture = (!t.empty() && t[0] == '#') ? std::string() : t;
	} else if (propName == "#alpha" && val.isNumeric()) {
		ctrl.alpha = val.asFloat();
	} else if (propName == "#color") {
		parseColor(val, ctrl.color);
	} else if (propName == "#grayscale") {
		if (val.asBool()) {
			ctrl.color[0] = 0.55f;
			ctrl.color[1] = 0.55f;
			ctrl.color[2] = 0.55f;
		} else {
			ctrl.color[0] = 1.0f;
			ctrl.color[1] = 1.0f;
			ctrl.color[2] = 1.0f;
		}
	} else if (propName == "#clip_ratio" && val.isNumeric()) {
		ctrl.clipRatio = val.asFloat();
	} else if (propName == "#maximum_grid_items" && val.isNumeric()) {
		ctrl.maximumGridItems = val.asInt();
		ensureDynamicGridItems(ctrl);
	} else if (propName == "#slider_value" && val.isNumeric()) {
		if (!ctrl.sliderDragging) {
			ctrl.sliderValue = std::max(0.0f, std::min(1.0f, val.asFloat()));
		}
	} else if (propName == "#slider_steps" && val.isNumeric()) {
		ctrl.sliderSteps = val.asInt();
	} else if (!ctrl.textEditBindingName.empty() && propName == ctrl.textEditBindingName) {
		if (!ctrl.focused) {
			ctrl.editText = val.asString();
		}
	}
}

void VisualTree::applyBindingsRecursive(UIControl* node, BedrockScreenController& controller, bool viewPass, std::vector<UIControl*>& newlyRevealed) {
	if (!node) return;
	if (!viewPass) {
		// Pre-check view #visible bindings before descending so inactive tab panels
		// (e.g. Creative Inventory tabs, Settings sections) hide BEFORE instantiating heavy grids!
		for (const auto& b : node->bindings) {
			if (b.bindingType == "view") {
				const std::string& target = !b.targetPropertyName.empty() ? b.targetPropertyName : b.sourcePropertyName;
				if (target == "#visible") {
					if (UIControl* src = findControl(b.sourceControlName)) {
						if (const Json::Value* v = src->propertyBag.get(b.sourcePropertyName)) {
							applyBoundProperty(*node, target, *v, nullptr);
						}
					}
				}
			}
		}

		// Evaluate node's own bindings (always runs on direct children of visible parents so #visible can flip true!)
		for (auto& b : node->bindings) {
			if (b.bindingType == "view" || b.bindingType == "none" || b.bindingType.empty()) continue;
			if (b.bindingType == "collection_details") {
				if (!b.collectionName.empty()) {
					int idx = 0;
					auto cit = node->collectionIndices.find(b.collectionName);
					if (cit != node->collectionIndices.end()) {
						idx = cit->second;
					} else if (b.collectionName == node->inheritedCollectionName && node->inheritedCollectionIndex >= 0) {
						idx = node->inheritedCollectionIndex;
					}
					if (!b.collectionPrefix.empty()) {
						node->propertyBag.set("#" + b.collectionPrefix + "_collection_name", Json::Value(b.collectionName));
						node->propertyBag.set("#" + b.collectionPrefix + "_collection_index", Json::Value(idx));
					} else {
						if (node->inheritedCollectionName.empty()) {
							node->inheritedCollectionName = b.collectionName;
							node->inheritedCollectionIndex = idx;
						}
						node->propertyBag.set("#collection_name", Json::Value(b.collectionName));
						node->propertyBag.set("#collection_index", Json::Value(idx));
					}
				}
				continue;
			}
			if (b.condition == "once" && b.evaluatedOnce) continue;
			if ((b.condition == "always_when_visible" || b.condition == "visible") && !node->visible) continue;

			const std::string& targetProp = !b.bindingNameOverride.empty() ? b.bindingNameOverride : b.bindingName;
			// Skip heavy grid population if this grid itself is currently hidden
			if (!node->visible && targetProp != "#visible") continue;

			Json::Value val;
			bool got = false;
			if (b.bindingType == "collection") {
				const std::string& col = !b.collectionName.empty() ? b.collectionName : node->inheritedCollectionName;
				if (!col.empty()) {
					int idx = 0;
					auto cit = node->collectionIndices.find(col);
					if (cit != node->collectionIndices.end()) {
						idx = cit->second;
					} else if (col == node->inheritedCollectionName && node->inheritedCollectionIndex >= 0) {
						idx = node->inheritedCollectionIndex;
					}
					got = controller.getCollectionBinding(col, idx, b.bindingName, val, &node->collectionIndices);
				}
			} else {
				got = controller.getGlobalBinding(b.bindingName, val);
			}
			if (got) {
				b.evaluatedOnce = true;
				applyBoundProperty(*node, targetProp, val, nullptr);
			}
		}

		// Do NOT instantiate grids or recurse into hidden subtrees!
		if (!node->visible) return;

		// Grid dimension binding (only when grid is visible!)
		if (node->type == UIControlType::Grid && !node->gridDimensionBinding.empty()) {
			Json::Value dimVal;
			if (controller.getGlobalBinding(node->gridDimensionBinding, dimVal) && dimVal.isArray() && dimVal.size() >= 2) {
				node->gridCols = dimVal[0].asInt();
				node->gridRows = dimVal[1].asInt();
				ensureDynamicGridItems(*node);
			}
		}

		// Keep label bound via rawTextTemplate ("#something") synced even if binding_name_override wasn't set
		if ((node->type == UIControlType::Label || node->type == UIControlType::CarouselLabel) &&
		    !node->rawTextTemplate.empty() && node->rawTextTemplate[0] == '#') {
			if (const Json::Value* v = node->propertyBag.get(node->rawTextTemplate)) {
				std::string s = v->asString();
				node->text = (node->localize && I18n::exists(s)) ? I18n::get(s) : s;
			}
		}
		// Keep EditBox text synced from controller binding when not focused
		if (node->type == UIControlType::EditBox && !node->focused && !node->textEditBindingName.empty()) {
			Json::Value ev;
			if (controller.getGlobalBinding(node->textEditBindingName, ev)) {
				node->editText = ev.asString();
			}
		}
		// Keep button/editbox/sliderbox/toggle/dropdown visual state children in sync
		if (node->type == UIControlType::Button || node->type == UIControlType::EditBox || node->type == UIControlType::SliderBox) {
			if (node->updateVisualStateChildren()) mControlIndexDirty = true;
		} else if (node->type == UIControlType::Toggle || node->type == UIControlType::Tab || node->type == UIControlType::Dropdown) {
			if (!node->toggleStateBinding.empty() && node->toggleStateBinding != "#toggle_state") {
				Json::Value tv;
				bool got = false;
				if (!node->inheritedCollectionName.empty() && node->inheritedCollectionIndex >= 0) {
					got = controller.getCollectionBinding(node->inheritedCollectionName, node->inheritedCollectionIndex, node->toggleStateBinding, tv);
				}
				if (!got) {
					got = controller.getGlobalBinding(node->toggleStateBinding, tv);
				}
				if (got) {
					node->toggleState = tv.asBool();
				}
			}
			if (node->type == UIControlType::Dropdown) {
				node->propertyBag.set("#toggle_state", Json::Value(node->dropdownExpanded));
			} else {
				node->propertyBag.set("#toggle_state", Json::Value(node->toggleState));
			}
			if (node->updateVisualStateChildren()) mControlIndexDirty = true;
		}
	} else {
		for (auto& b : node->bindings) {
			if (b.bindingType != "view") continue;
			UIControl* src = findControl(b.sourceControlName);
			if (!src) continue;
			const Json::Value* val = src->propertyBag.get(b.sourcePropertyName);
			if (val) {
				const std::string& target = !b.targetPropertyName.empty() ? b.targetPropertyName : b.sourcePropertyName;
				applyBoundProperty(*node, target, *val, &newlyRevealed);
			}
		}
		if (!node->visible) return;
	}

	if (!viewPass && (!node->collectionIndices.empty() || (!node->inheritedCollectionName.empty() && node->inheritedCollectionIndex >= 0))) {
		for (auto& ch : node->children) {
			if (!ch) continue;
			if (!node->inheritedCollectionName.empty() && node->inheritedCollectionIndex >= 0) {
				if (ch->inheritedCollectionName.empty()) {
					ch->inheritedCollectionName = node->inheritedCollectionName;
				}
				if (ch->inheritedCollectionIndex < 0 && ch->inheritedCollectionName == node->inheritedCollectionName) {
					ch->inheritedCollectionIndex = node->inheritedCollectionIndex;
				}
			}
			for (const auto& kv : node->collectionIndices) {
				if (ch->collectionIndices.find(kv.first) == ch->collectionIndices.end()) {
					ch->collectionIndices[kv.first] = kv.second;
				}
			}
		}
	}

	for (auto& ch : node->children) {
		applyBindingsRecursive(ch.get(), controller, viewPass, newlyRevealed);
	}
}

void VisualTree::refreshSubtreeBindings(UIControl* node, BedrockScreenController& controller) {
	if (!node) return;
	if (mControlIndexDirty) {
		rebuildControlIndex();
		mControlIndexDirty = false;
	}
	std::vector<UIControl*> revealed;
	applyBindingsRecursive(node, controller, false, revealed);
	if (mControlIndexDirty) {
		rebuildControlIndex();
		mControlIndexDirty = false;
	}
	applyBindingsRecursive(node, controller, true, revealed);
	for (int guard = 0; !revealed.empty() && guard < 4; ++guard) {
		std::vector<UIControl*> batch;
		batch.swap(revealed);
		for (UIControl* n : batch) {
			if (n && n->visible) applyBindingsRecursive(n, controller, false, revealed);
		}
		if (mControlIndexDirty) {
			rebuildControlIndex();
			mControlIndexDirty = false;
		}
		for (UIControl* n : batch) {
			if (n && n->visible) applyBindingsRecursive(n, controller, true, revealed);
		}
	}
}

void VisualTree::updateBindings(BedrockScreenController& controller) {
	if (!root) return;
	refreshSubtreeBindings(root.get(), controller);
}

float VisualTree::evalAxis(const UISizeAxis& axis, float parentDim, float childDim, float selfW, float selfH) {
	return axis.px +
	       axis.parentPct * parentDim +
	       axis.childPct * childDim +
	       axis.selfXPct * selfW +
	       axis.selfYPct * selfH;
}

void VisualTree::measureChildrenRecursive(UIControl* node, Font* font) {
	if (!node || !node->visible) return;
	for (auto& ch : node->children) {
		if (ch && ch->visible) {
			measureChildrenRecursive(ch.get(), font);
		}
	}

	if (node->type == UIControlType::Label || node->type == UIControlType::CarouselLabel) {
		if (font) {
			std::string cpText = I18n::utf8ToCp437(node->text);
			float maxW = 0.0f;
			int lines = 1;
			size_t start = 0;
			while (start <= cpText.size()) {
				size_t nl = cpText.find('\n', start);
				std::string seg = (nl == std::string::npos) ? cpText.substr(start) : cpText.substr(start, nl - start);
				maxW = std::max(maxW, static_cast<float>(font->width(seg)) * node->fontScale);
				if (nl == std::string::npos) break;
				start = nl + 1;
				++lines;
			}
			node->rect.w = maxW;
			node->rect.h = static_cast<float>(lines * 10) * node->fontScale;
		} else {
			node->rect.w = static_cast<float>(node->text.size() * 6) * node->fontScale;
			node->rect.h = 10.0f * node->fontScale;
		}
		return;
	}

	auto measureChildDim = [](const UIControl& ch, bool isX) -> float {
		const UISizeAxis& ax = isX ? ch.sizeX : ch.sizeY;
		float childIntrinsic = isX ? ch.rect.w : ch.rect.h;
		float val = 0.0f;
		if (ax.isDefault) {
			val = childIntrinsic;
		} else if (ax.childPct != 0.0f) {
			val = ax.px + ax.childPct * childIntrinsic;
		} else if (ax.parentPct == 0.0f && !ax.isFill) {
			val = ax.px;
		} else if (ch.type == UIControlType::Image && ch.hasNineSlice && ax.parentPct > 0.0f) {
			// 9-slice images with % sizing (e.g. focusBorder hover outlines) fill their parent
			// and must never inject their raw uv_size back up into parent intrinsic sizing.
			val = 0.0f;
		} else {
			val = childIntrinsic;
		}
		if (ch.hasMinSize) {
			const UISizeAxis& mn = isX ? ch.minSizeX : ch.minSizeY;
			if (mn.parentPct == 0.0f && mn.px > 0.0f) val = std::max(val, mn.px);
		}
		if (ch.hasMaxSize) {
			const UISizeAxis& mx = isX ? ch.maxSizeX : ch.maxSizeY;
			if (mx.parentPct == 0.0f && mx.px > 0.0f) val = std::min(val, mx.px);
		}
		return std::max(0.0f, val);
	};

	if (node->type == UIControlType::StackPanel) {
		float sumMain = 0.0f;
		float maxCross = 0.0f;
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			float cw = measureChildDim(*ch, true);
			float chh = measureChildDim(*ch, false);
			if (node->orientation == Orientation::Vertical) {
				sumMain += chh;
				maxCross = std::max(maxCross, cw);
			} else {
				sumMain += cw;
				maxCross = std::max(maxCross, chh);
			}
		}
		if (node->orientation == Orientation::Vertical) {
			node->rect.w = maxCross;
			node->rect.h = sumMain;
		} else {
			node->rect.w = sumMain;
			node->rect.h = maxCross;
		}
	} else if (node->type == UIControlType::Grid) {
		int cols = std::max(1, node->gridCols);
		int rows = node->gridRows;
		if (rows <= 0) {
			rows = std::max(1, (static_cast<int>(node->children.size()) + cols - 1) / cols);
		}
		float cellW = 0.0f, cellH = 0.0f;
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			cellW = std::max(cellW, measureChildDim(*ch, true));
			cellH = std::max(cellH, measureChildDim(*ch, false));
		}
		if (node->children.empty()) {
			node->rect.w = 0.0f;
			node->rect.h = 0.0f;
		} else {
			node->rect.w = static_cast<float>(cols) * cellW;
			node->rect.h = static_cast<float>(rows) * cellH;
		}
	} else {
		float maxW = 0.0f, maxH = 0.0f;
		float sumH = 0.0f;
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			float cw = measureChildDim(*ch, true);
			float chh = measureChildDim(*ch, false);
			maxW = std::max(maxW, cw);
			maxH = std::max(maxH, chh);
			sumH += chh;
		}
		if (node->type == UIControlType::Image && node->children.empty()) {
			if (node->hasUvSize) {
				maxW = std::max(maxW, node->uvSize[0]);
				maxH = std::max(maxH, node->uvSize[1]);
			} else if (!node->texture.empty()) {
				GuiTextureInfo info = MinecraftUIRenderContext::load1021Texture(node->texture);
				if (info.width > 0 && info.height > 0) {
					maxW = std::max(maxW, static_cast<float>(info.width));
					maxH = std::max(maxH, static_cast<float>(info.height));
				}
			}
		}
		node->rect.w = maxW;
		node->rect.h = (node->sizeY.childPct > 0.0f && node->sizeY.px < 0.0f) ? sumH : maxH;
	}
}

void VisualTree::layoutRecursive(UIControl* node, float parentX, float parentY, float parentW, float parentH, Font* font, int parentLayer, float parentAlpha, float overrideW, float overrideH) {
	if (!node) return;
	node->effectiveLayer = parentLayer + node->layer;
	node->effectiveAlpha = (node->parent && node->parent->propagateAlpha) ? (parentAlpha * node->alpha) : node->alpha;

	float intrinsicW = node->rect.w;
	float intrinsicH = node->rect.h;

	float w = 0.0f;
	if (overrideW >= 0.0f) {
		w = overrideW;
	} else if (node->sizeX.isFill) {
		w = parentW;
	} else if (node->sizeX.isDefault) {
		w = intrinsicW;
	} else {
		w = evalAxis(node->sizeX, parentW, intrinsicW, 0.0f, 0.0f);
	}

	float h = 0.0f;
	if (overrideH >= 0.0f) {
		h = overrideH;
	} else if (node->sizeY.isFill) {
		h = parentH;
	} else if (node->sizeY.isDefault) {
		h = intrinsicH;
	} else {
		h = evalAxis(node->sizeY, parentH, intrinsicH, w, 0.0f);
	}

	if (overrideW < 0.0f && node->sizeX.selfYPct != 0.0f) {
		w = evalAxis(node->sizeX, parentW, intrinsicW, w, h);
	}
	if (overrideH < 0.0f && node->sizeY.selfXPct != 0.0f) {
		h = evalAxis(node->sizeY, parentH, intrinsicH, w, h);
	}

	if (overrideH < 0.0f && (node->type == UIControlType::Label || node->type == UIControlType::CarouselLabel) &&
	    node->sizeY.isDefault && font && w > 12.0f && !node->text.empty()) {
		std::string cpText = I18n::utf8ToCp437(node->text);
		float scale = std::max(0.25f, node->fontScale);
		int lines = 0;
		size_t paraStart = 0;
		while (paraStart <= cpText.size()) {
			size_t nl = cpText.find('\n', paraStart);
			std::string para = (nl == std::string::npos) ? cpText.substr(paraStart) : cpText.substr(paraStart, nl - paraStart);
			if (static_cast<float>(font->width(para)) * scale <= w + 1.0f) {
				++lines;
			} else {
				std::string cur;
				size_t i = 0;
				while (i < para.size()) {
					size_t sp = para.find(' ', i);
					std::string word = (sp == std::string::npos) ? para.substr(i) : para.substr(i, sp - i);
					std::string cand = cur.empty() ? word : (cur + " " + word);
					if (!cur.empty() && static_cast<float>(font->width(cand)) * scale > w + 1.0f) {
						++lines;
						cur = word;
					} else {
						cur = cand;
					}
					if (sp == std::string::npos) break;
					i = sp + 1;
				}
				++lines;
			}
			if (nl == std::string::npos) break;
			paraStart = nl + 1;
		}
		h = static_cast<float>(std::max(1, lines) * 10) * scale;
	}

	if (node->hasMinSize) {
		float minW = evalAxis(node->minSizeX, parentW, intrinsicW, w, h);
		float minH = evalAxis(node->minSizeY, parentH, intrinsicH, w, h);
		if (minW > 0.0f) w = std::max(w, minW);
		if (minH > 0.0f) h = std::max(h, minH);
	}
	if (node->hasMaxSize) {
		float oldW = w;
		float maxW = evalAxis(node->maxSizeX, parentW, intrinsicW, w, h);
		if (maxW > 0.0f) w = std::min(w, maxW);
		if (overrideH < 0.0f && node->sizeY.selfXPct != 0.0f && std::fabs(w - oldW) > 0.01f) {
			h = evalAxis(node->sizeY, parentH, intrinsicH, w, h);
		}
		float maxH = evalAxis(node->maxSizeY, parentH, intrinsicH, w, h);
		if (maxH > 0.0f) h = std::min(h, maxH);
	}

	float pAx = 0.5f, pAy = 0.5f, sAx = 0.5f, sAy = 0.5f;
	anchorFractions(node->anchorFrom, pAx, pAy);
	anchorFractions(node->anchorTo, sAx, sAy);

	float offX = evalAxis(node->offsetX, parentW, intrinsicW, w, h);
	float offY = evalAxis(node->offsetY, parentH, intrinsicH, w, h);

	node->rect.w = std::max(0.0f, w);
	node->rect.h = std::max(0.0f, h);
	node->rect.x = parentX + parentW * pAx - node->rect.w * sAx + offX;
	node->rect.y = parentY + parentH * pAy - node->rect.h * sAy + offY;

	if (node->children.empty()) return;

	if (node->type == UIControlType::StackPanel) {
		const bool horiz = (node->orientation == Orientation::Horizontal);
		const float availMain = horiz ? node->rect.w : node->rect.h;
		const float availCross = horiz ? node->rect.h : node->rect.w;

		auto evalChildMain = [&](const UIControl& ch) -> float {
			const UISizeAxis& mainAxis = horiz ? ch.sizeX : ch.sizeY;
			const UISizeAxis& crossAxis = horiz ? ch.sizeY : ch.sizeX;
			float chCross = crossAxis.isFill ? availCross
				: (crossAxis.isDefault ? (horiz ? ch.rect.h : ch.rect.w)
					: evalAxis(crossAxis, availCross, horiz ? ch.rect.h : ch.rect.w, 0.0f, 0.0f));
			float dim = mainAxis.isDefault
				? (horiz ? ch.rect.w : ch.rect.h)
				: evalAxis(mainAxis, availMain, horiz ? ch.rect.w : ch.rect.h, horiz ? 0.0f : chCross, horiz ? chCross : 0.0f);
			if (ch.hasMinSize) {
				const UISizeAxis& mn = horiz ? ch.minSizeX : ch.minSizeY;
				float mnV = evalAxis(mn, availMain, horiz ? ch.rect.w : ch.rect.h, horiz ? dim : chCross, horiz ? chCross : dim);
				if (mnV > 0.0f) dim = std::max(dim, mnV);
			}
			if (ch.hasMaxSize) {
				const UISizeAxis& mx = horiz ? ch.maxSizeX : ch.maxSizeY;
				float mxV = evalAxis(mx, availMain, horiz ? ch.rect.w : ch.rect.h, horiz ? dim : chCross, horiz ? chCross : dim);
				if (mxV > 0.0f) dim = std::min(dim, mxV);
			}
			return std::max(0.0f, dim);
		};

		float fixedTotal = 0.0f;
		int fillCount = 0;
		bool hasDynamicNonFill = false;
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			const UISizeAxis& mainAxis = horiz ? ch->sizeX : ch->sizeY;
			if (mainAxis.isFill) {
				++fillCount;
			} else {
				if (mainAxis.isDefault || mainAxis.childPct > 0.0f) hasDynamicNonFill = true;
				fixedTotal += evalChildMain(*ch);
			}
		}

		// Two-pass fixed measurement when a StackPanel mixes dynamic %c/%y children with fill siblings
		// (e.g. play_screen local_world_content_panel, xbl_optional_signin title_image_panel).
		if (fillCount > 0 && hasDynamicNonFill) {
			float actualFixed = 0.0f;
			for (auto& ch : node->children) {
				if (!ch || !ch->visible) continue;
				const UISizeAxis& mainAxis = horiz ? ch->sizeX : ch->sizeY;
				if (mainAxis.isFill) continue;
				bool isDyn = mainAxis.isDefault || mainAxis.childPct > 0.0f;
				float slotMain = evalChildMain(*ch);
				if (isDyn) {
					if (horiz) {
						layoutRecursive(ch.get(), node->rect.x, node->rect.y, availMain, node->rect.h, font,
						                node->effectiveLayer, node->effectiveAlpha, -1.0f, -1.0f);
						actualFixed += std::max(0.0f, ch->rect.w);
					} else {
						layoutRecursive(ch.get(), node->rect.x, node->rect.y, node->rect.w, availMain, font,
						                node->effectiveLayer, node->effectiveAlpha, -1.0f, -1.0f);
						actualFixed += std::max(0.0f, ch->rect.h);
					}
				} else {
					actualFixed += slotMain;
				}
			}
			fixedTotal = actualFixed;
		}

		float fillEach = (fillCount > 0) ? std::max(0.0f, (availMain - fixedTotal) / static_cast<float>(fillCount)) : 0.0f;

		auto runStackPass = [&]() {
			float cursor = horiz ? node->rect.x : node->rect.y;
			for (auto& ch : node->children) {
				if (!ch || !ch->visible) continue;
				const UISizeAxis& mainAxis = horiz ? ch->sizeX : ch->sizeY;
				bool isDynamicContent = !mainAxis.isFill && (mainAxis.isDefault || mainAxis.childPct > 0.0f);
				float slotMain = mainAxis.isFill ? fillEach : evalChildMain(*ch);
				if (horiz) {
					layoutRecursive(ch.get(), cursor, node->rect.y, slotMain, node->rect.h, font,
					                node->effectiveLayer, node->effectiveAlpha,
					                isDynamicContent ? -1.0f : slotMain, -1.0f);
					cursor += std::max(0.0f, ch->rect.w);
				} else {
					layoutRecursive(ch.get(), node->rect.x, cursor, node->rect.w, slotMain, font,
					                node->effectiveLayer, node->effectiveAlpha,
					                -1.0f, isDynamicContent ? -1.0f : slotMain);
					cursor += std::max(0.0f, ch->rect.h);
				}
			}
			return cursor;
		};

		float cursor = runStackPass();

		if (horiz && overrideW < 0.0f && (node->sizeX.isDefault || node->sizeX.childPct > 0.0f)) {
			node->rect.w = std::max(0.0f, cursor - node->rect.x);
		} else if (!horiz && overrideH < 0.0f && (node->sizeY.isDefault || node->sizeY.childPct > 0.0f)) {
			node->rect.h = std::max(0.0f, cursor - node->rect.y);
		}

		// Propagate grown cross-axis height on horizontal StackPanels with %c/default height
		// (e.g. patch_notes_header_content_with_offer "50%c", create_new_world_or_realm_content "50%c + 4px").
		if (horiz && overrideH < 0.0f && (node->sizeY.isDefault || node->sizeY.childPct > 0.0f)) {
			float maxChildH = 0.0f;
			for (auto& ch : node->children) {
				if (!ch || !ch->visible) continue;
				maxChildH = std::max(maxChildH, ch->rect.h);
			}
			float desiredH = maxChildH + (node->sizeY.isDefault ? 0.0f : std::max(0.0f, node->sizeY.px));
			if (std::fabs(desiredH - node->rect.h) > 0.5f) {
				node->rect.h = std::max(0.0f, desiredH);
				bool inVertStack = (node->parent && node->parent->type == UIControlType::StackPanel && node->parent->orientation == Orientation::Vertical);
				if (!inVertStack) {
					node->rect.y = parentY + parentH * pAy - node->rect.h * sAy + offY;
				}
				runStackPass();
			}
		}
		return;
	}

	if (node->type == UIControlType::Grid) {
		if (node->children.empty()) {
			if (node->gridRescalingType == "horizontal" && node->sizeY.isDefault) node->rect.h = 0.0f;
			return;
		}
		int cols = node->gridCols;
		int rows = node->gridRows;
		float childPxW = node->children[0]->sizeX.px;
		float childPxH = node->children[0]->sizeY.px;

		if (node->gridRescalingType == "horizontal") {
			float cellW = childPxW;
			if (cellW <= 0.0f && node->children[0]->sizeX.parentPct > 0.0f) {
				cellW = node->rect.w * node->children[0]->sizeX.parentPct;
			}
			if (cellW > 0.5f) {
				cols = std::max(1, static_cast<int>(std::floor((std::max(cellW, node->rect.w) + 0.5f) / cellW)));
				if (childPxW <= 0.0f && node->children[0]->sizeX.parentPct > 0.0f) {
					cellW = node->rect.w / static_cast<float>(cols);
				}
				float cellH = childPxH;
				if (node->children[0]->sizeY.selfXPct != 0.0f || node->children[0]->sizeY.parentPct != 0.0f) {
					cellH = evalAxis(node->children[0]->sizeY, node->rect.h, node->children[0]->rect.h, cellW, 0.0f);
				}
				if (cellH <= 0.5f) cellH = cellW;
				rows = std::max(1, (static_cast<int>(node->children.size()) + cols - 1) / cols);
				if (node->sizeY.isDefault) {
					node->rect.h = static_cast<float>(rows) * cellH;
				}
				for (size_t i = 0; i < node->children.size(); ++i) {
					auto& ch = node->children[i];
					if (!ch) continue;
					int gx = static_cast<int>(i) % cols;
					int gy = static_cast<int>(i) / cols;
					layoutRecursive(ch.get(), node->rect.x + static_cast<float>(gx) * cellW,
					                node->rect.y + static_cast<float>(gy) * cellH,
					                cellW, cellH, font, node->effectiveLayer, node->effectiveAlpha,
					                cellW, cellH);
				}
				return;
			}
		}

		if (cols <= 0 && rows <= 0) {
			cols = 1;
			rows = static_cast<int>(node->children.size());
		} else if (cols <= 0) {
			cols = std::max(1, (static_cast<int>(node->children.size()) + rows - 1) / rows);
		} else if (rows <= 0) {
			rows = std::max(1, (static_cast<int>(node->children.size()) + cols - 1) / cols);
		}

		// Auto-size grid when size was omitted and children have fixed px sizes (e.g. redstone, horse, hotbar)
		if (!node->hasExplicitSize && childPxW > 0.0f && childPxH > 0.0f) {
			node->rect.w = static_cast<float>(cols) * childPxW;
			node->rect.h = static_cast<float>(rows) * childPxH;
			float pAx = 0.5f, pAy = 0.5f, sAx = 0.5f, sAy = 0.5f;
			anchorFractions(node->anchorFrom, pAx, pAy);
			anchorFractions(node->anchorTo, sAx, sAy);
			float offX = evalAxis(node->offsetX, parentW, intrinsicW, node->rect.w, node->rect.h);
			float offY = evalAxis(node->offsetY, parentH, intrinsicH, node->rect.w, node->rect.h);
			node->rect.x = parentX + parentW * pAx - node->rect.w * sAx + offX;
			node->rect.y = parentY + parentH * pAy - node->rect.h * sAy + offY;
		}

		float cellW = (cols > 0) ? (node->rect.w / static_cast<float>(cols)) : node->rect.w;
		float cellH = (rows > 0) ? (node->rect.h / static_cast<float>(rows)) : node->rect.h;
		if (node->sizeY.isDefault && rows > 0 && !node->children.empty() && node->children[0]) {
			const UIControl& ch0 = *node->children[0];
			float dynH = ch0.sizeY.isDefault
				? ch0.rect.h
				: evalAxis(ch0.sizeY, node->rect.h, ch0.rect.h, cellW, 0.0f);
			if (dynH > 0.5f) {
				cellH = dynH;
				node->rect.h = static_cast<float>(rows) * cellH;
			}
		}
		if (node->gridRescalingType == "vertical" && childPxH > 0.0f) {
			cellH = childPxH;
		}
		for (size_t i = 0; i < node->children.size(); ++i) {
			auto& ch = node->children[i];
			if (!ch) continue;
			int gx = ch->hasGridPosition ? ch->gridPosX : static_cast<int>(i) % cols;
			int gy = ch->hasGridPosition ? ch->gridPosY : static_cast<int>(i) / cols;
			float cx = node->rect.x + static_cast<float>(gx) * cellW;
			float cy = node->rect.y + static_cast<float>(gy) * cellH;
			float ovW = ch->sizeX.isDefault ? cellW : -1.0f;
			float ovH = ch->sizeY.isDefault ? cellH : -1.0f;
			layoutRecursive(ch.get(), cx, cy, cellW, cellH, font, node->effectiveLayer, node->effectiveAlpha, ovW, ovH);
		}
		return;
	}

	if (node->type == UIControlType::ScrollView) {
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			layoutRecursive(ch.get(), node->rect.x, node->rect.y, node->rect.w, node->rect.h, font, node->effectiveLayer, node->effectiveAlpha);
		}

		UIControl* vp = !node->scrollViewportName.empty() ? node->findChildByName(node->scrollViewportName, true) : nullptr;
		if (!vp) vp = node;
		UIControl* content = !node->scrollContentName.empty() ? node->findChildByName(node->scrollContentName, true) : nullptr;

		// Compute true scrollable content height (accounting for dynamically expanded horizontal grids)
		auto subtreeMaxBottom = [](UIControl* rootN) {
			float maxB = rootN->rect.y + rootN->rect.h;
			std::vector<UIControl*> st = { rootN };
			while (!st.empty()) {
				UIControl* cur = st.back(); st.pop_back();
				if (!cur || !cur->visible) continue;
				maxB = std::max(maxB, cur->rect.y + cur->rect.h);
				for (auto& c : cur->children) if (c && c->visible) st.push_back(c.get());
			}
			return maxB;
		};

		float contentH = content ? std::max(content->rect.h, subtreeMaxBottom(content) - content->rect.y) : 0.0f;
		node->maxScrollY = std::max(0.0f, contentH - vp->rect.h);
		node->scrollY = std::max(0.0f, std::min(node->scrollY, node->maxScrollY));

		if (content && node->scrollY > 0.001f) {
			std::vector<UIControl*> st = { content };
			while (!st.empty()) {
				UIControl* cur = st.back(); st.pop_back();
				if (!cur) continue;
				cur->rect.y -= node->scrollY;
				for (auto& c : cur->children) if (c) st.push_back(c.get());
			}
		}

		// Position scrollbar box proportionally inside its track if present
		if (UIControl* sb = node->findChildByName("box", true)) {
			if (sb->parent && sb->parent->rect.h > 4.0f) {
				float trackH = sb->parent->rect.h;
				float thumbH = (contentH > 1.0f && node->maxScrollY > 0.0f)
					? std::max(12.0f, std::min(trackH, trackH * (vp->rect.h / contentH)))
					: trackH;
				float frac = (node->maxScrollY > 0.0f) ? (node->scrollY / node->maxScrollY) : 0.0f;
				float newY = sb->parent->rect.y + (trackH - thumbH) * frac;
				sb->rect.y = newY;
				sb->rect.h = thumbH;
				std::vector<UIControl*> sbStack;
				for (auto& sub : sb->children) if (sub) sbStack.push_back(sub.get());
				while (!sbStack.empty()) {
					UIControl* c = sbStack.back(); sbStack.pop_back();
					c->rect.y = sb->rect.y;
					c->rect.h = sb->rect.h;
					for (auto& gch : c->children) if (gch) sbStack.push_back(gch.get());
				}
			}
		}
		return;
	}

	for (auto& ch : node->children) {
		if (!ch || !ch->visible) continue;
		layoutRecursive(ch.get(), node->rect.x, node->rect.y, node->rect.w, node->rect.h, font, node->effectiveLayer, node->effectiveAlpha);
	}

	// Position SliderBox knob at layout time so hit-testing and rendering always agree
	if (node->type == UIControlType::Slider) {
		if (UIControl* box = !node->sliderBoxControl.empty() ? node->findChildByName(node->sliderBoxControl, true) : nullptr) {
			float trackW = std::max(1.0f, node->rect.w - box->rect.w);
			float newX = node->rect.x + trackW * std::max(0.0f, std::min(1.0f, node->sliderValue));
			float newY = node->rect.y + (node->rect.h - box->rect.h) * 0.5f;
			float dx = newX - box->rect.x;
			float dy = newY - box->rect.y;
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

	// Propagate actual post-layout child content sizes back up through %c panels (e.g. wrapped settings labels & %x thumbnails!)
	if ((overrideW < 0.0f && node->sizeX.childPct > 0.0f) || (overrideH < 0.0f && node->sizeY.childPct > 0.0f)) {
		float oldW = node->rect.w;
		float oldH = node->rect.h;
		float maxW = 0.0f, maxH = 0.0f, sumH = 0.0f;
		for (auto& ch : node->children) {
			if (!ch || !ch->visible) continue;
			maxW = std::max(maxW, ch->rect.w);
			maxH = std::max(maxH, ch->rect.h);
			sumH += ch->rect.h;
		}
		if (overrideW < 0.0f && node->sizeX.childPct > 0.0f) {
			float nw = evalAxis(node->sizeX, parentW, maxW, node->rect.w, node->rect.h);
			if (node->hasMinSize) {
				float mnW = evalAxis(node->minSizeX, parentW, maxW, nw, node->rect.h);
				if (mnW > 0.0f) nw = std::max(nw, mnW);
			}
			if (node->hasMaxSize) {
				float mxW = evalAxis(node->maxSizeX, parentW, maxW, nw, node->rect.h);
				if (mxW > 0.0f) nw = std::min(nw, mxW);
			}
			node->rect.w = std::max(0.0f, nw);
		}
		if (overrideH < 0.0f && node->sizeY.childPct > 0.0f) {
			float childBasis = (node->sizeY.px < 0.0f) ? sumH : maxH;
			float nh = evalAxis(node->sizeY, parentH, childBasis, node->rect.w, node->rect.h);
			if (node->hasMinSize) {
				float mnH = evalAxis(node->minSizeY, parentH, childBasis, node->rect.w, nh);
				if (mnH > 0.0f) nh = std::max(nh, mnH);
			}
			if (node->hasMaxSize) {
				float mxH = evalAxis(node->maxSizeY, parentH, childBasis, node->rect.w, nh);
				if (mxH > 0.0f) nh = std::min(nh, mxH);
			}
			node->rect.h = std::max(0.0f, nh);
		}
		if (std::fabs(node->rect.w - oldW) > 0.5f || std::fabs(node->rect.h - oldH) > 0.5f) {
			bool inVertStack = (node->parent && node->parent->type == UIControlType::StackPanel && node->parent->orientation == Orientation::Vertical);
			bool inHorizStack = (node->parent && node->parent->type == UIControlType::StackPanel && node->parent->orientation == Orientation::Horizontal);
			if (!inHorizStack) {
				node->rect.x = parentX + parentW * pAx - node->rect.w * sAx + offX;
			}
			if (!inVertStack) {
				node->rect.y = parentY + parentH * pAy - node->rect.h * sAy + offY;
			}
			for (auto& ch : node->children) {
				if (!ch || !ch->visible) continue;
				layoutRecursive(ch.get(), node->rect.x, node->rect.y, node->rect.w, node->rect.h, font, node->effectiveLayer, node->effectiveAlpha);
			}
		}
	}
}

void VisualTree::positionExpandedDropdowns(UIControl* node, float viewportW, float viewportH, Font* font) {
	if (!node || !node->visible) return;
	if (node->type == UIControlType::Dropdown && node->dropdownExpanded && !node->dropdownContentControl.empty()) {
		UIControl* content = node->findChildByName(node->dropdownContentControl, true);
		if (!content && node->parent) {
			content = node->parent->findChildByName(node->dropdownContentControl, false);
		}
		if (content && content->visible) {
			// Measure actual inner radio list height so popup wraps cleanly with no dead space
			float innerH = 0.0f;
			if (UIControl* sc = content->findChildByName("scrolling_content", true)) {
				innerH = sc->rect.h;
				float maxBottom = sc->rect.y + sc->rect.h;
				std::vector<UIControl*> st = { sc };
				while (!st.empty()) {
					UIControl* c = st.back(); st.pop_back();
					if (!c || !c->visible) continue;
					maxBottom = std::max(maxBottom, c->rect.y + c->rect.h);
					for (auto& gch : c->children) if (gch && gch->visible) st.push_back(gch.get());
				}
				innerH = std::max(innerH, maxBottom - sc->rect.y);
			}
			float maxCapH = std::max(48.0f, viewportH * 0.65f);
			float desiredH = (innerH > 4.0f) ? std::min(maxCapH, innerH + 10.0f) : std::max(36.0f, content->rect.h);

			float belowY = node->rect.y + node->rect.h - 1.0f;
			float spaceBelow = std::max(0.0f, viewportH - 6.0f - belowY);
			float spaceAbove = std::max(0.0f, node->rect.y - 6.0f);
			float chosenY = belowY;
			float chosenH = desiredH;
			if (desiredH <= spaceBelow) {
				chosenY = belowY;
				chosenH = desiredH;
			} else if (desiredH <= spaceAbove) {
				chosenH = desiredH;
				chosenY = node->rect.y - chosenH + 1.0f;
			} else if (spaceAbove > spaceBelow) {
				chosenH = std::max(28.0f, spaceAbove);
				chosenY = node->rect.y - chosenH + 1.0f;
			} else {
				chosenH = std::max(28.0f, spaceBelow);
				chosenY = belowY;
			}

			int pLayer = content->parent ? content->parent->effectiveLayer : node->effectiveLayer;
			float pAlpha = content->parent ? content->parent->effectiveAlpha : 1.0f;
			measureChildrenRecursive(content, font);
			layoutRecursive(content, node->rect.x, chosenY, node->rect.w, chosenH, font, pLayer, pAlpha, node->rect.w, chosenH);
		}
		return;
	}
	for (auto& ch : node->children) {
		if (ch && ch->visible) {
			positionExpandedDropdowns(ch.get(), viewportW, viewportH, font);
		}
	}
}

void VisualTree::layout(float viewportW, float viewportH, Font* font) {
	if (!root) return;
	measureChildrenRecursive(root.get(), font);
	layoutRecursive(root.get(), 0.0f, 0.0f, viewportW, viewportH, font, 0, 1.0f);
	positionExpandedDropdowns(root.get(), viewportW, viewportH, font);
}

} // namespace ui1021
