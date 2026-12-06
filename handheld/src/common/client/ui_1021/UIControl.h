#pragma once

#include <json/json.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class GuiElement;
class Font;

namespace ui1021 {

class BedrockScreenController;
struct VarScope;
struct PreparsedObject;
struct ResolvedDef;

enum class UIControlType {
	Panel,
	Screen,
	InputPanel,
	StackPanel,
	Grid,
	ScrollView,
	ScrollbarBox,
	ScrollTrack,
	Image,
	Label,
	CarouselLabel,
	Button,
	Toggle,
	Slider,
	SliderBox,
	EditBox,
	Dropdown,
	Custom,
	Factory,
	Tab
};

enum class AnchorPoint {
	TopLeft,
	TopMiddle,
	TopRight,
	LeftMiddle,
	Center,
	RightMiddle,
	BottomLeft,
	BottomMiddle,
	BottomRight
};

enum class Orientation {
	Vertical,
	Horizontal
};

enum class ClipDirection {
	None,
	Left,
	Right,
	Up,
	Down
};

struct UIRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
	float h = 0.0f;

	bool contains(float px, float py) const {
		return px >= x && py >= y && px < x + w && py < y + h;
	}
};

struct UISizeAxis {
	float px = 0.0f;
	float parentPct = 0.0f;   // % of parent axis
	float childPct = 0.0f;    // %c or c% of children bounds
	float selfXPct = 0.0f;    // %x of own width
	float selfYPct = 0.0f;    // %y of own height
	bool isFill = false;
	bool isDefault = false;
	bool isChildrenMax = false; // %cm

	static UISizeAxis parse(const Json::Value& v, bool defaultFull = false);
};

struct UIBindingDef {
	std::string bindingType; // global, collection, collection_details, view
	std::string bindingName;
	std::string bindingNameOverride;
	std::string collectionName;
	std::string collectionPrefix;
	std::string sourceControlName;
	std::string sourcePropertyName;
	std::string targetPropertyName;
	std::string condition;
	bool evaluatedOnce = false;
};

struct UIButtonMapping {
	std::string fromButtonId;
	std::string toButtonId;
	std::string mappingType; // global, pressed, focused, double_pressed
	std::string scope;
};

struct UIPropertyBag {
	std::unordered_map<std::string, Json::Value> values;

	void set(const std::string& k, const Json::Value& v) { values[k] = v; }
	bool has(const std::string& k) const { return values.find(k) != values.end(); }
	const Json::Value* get(const std::string& k) const {
		auto it = values.find(k);
		return (it != values.end()) ? &it->second : nullptr;
	}
	bool getBool(const std::string& k, bool def = false) const {
		auto* v = get(k);
		return v ? v->asBool() : def;
	}
	int getInt(const std::string& k, int def = 0) const {
		auto* v = get(k);
		return v ? v->asInt() : def;
	}
	float getFloat(const std::string& k, float def = 0.0f) const {
		auto* v = get(k);
		return v ? v->asFloat() : def;
	}
	std::string getString(const std::string& k, const std::string& def = "") const {
		auto* v = get(k);
		return v ? v->asString() : def;
	}
};

struct UIControl {
	std::string name;
	std::string defNamespace;
	UIControlType type = UIControlType::Panel;
	UIControl* parent = nullptr;
	std::vector<std::shared_ptr<UIControl>> children;

	// Core visual / layout state
	int layer = 0;
	int effectiveLayer = 0;
	bool visible = true;
	bool enabled = true;
	bool clipsChildren = false;
	bool propagateAlpha = false;
	bool hasExplicitSize = false;
	bool followsCursor = false;
	float alpha = 1.0f;
	float effectiveAlpha = 1.0f;

	UISizeAxis sizeX;
	UISizeAxis sizeY;
	UISizeAxis offsetX;
	UISizeAxis offsetY;
	bool hasMinSize = false;
	UISizeAxis minSizeX;
	UISizeAxis minSizeY;
	bool hasMaxSize = false;
	UISizeAxis maxSizeX;
	UISizeAxis maxSizeY;
	AnchorPoint anchorFrom = AnchorPoint::Center;
	AnchorPoint anchorTo = AnchorPoint::Center;
	Orientation orientation = Orientation::Vertical;
	UIRect rect;

	// Collection ancestry (populated when inside a Grid, including nested grids)
	std::string inheritedCollectionName;
	int inheritedCollectionIndex = -1;
	std::unordered_map<std::string, int> collectionIndices;

	// Image properties
	std::string texture;
	std::string rawTextureTemplate;
	bool hasUv = false;
	float uv[2] = { 0.0f, 0.0f };
	bool hasUvSize = false;
	float uvSize[2] = { 0.0f, 0.0f };
	bool hasNineSlice = false;
	float nineslice[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; // left, top, right, bottom
	bool tiled = false;
	bool keepRatio = true;
	bool hasExplicitKeepRatio = false;
	float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	ClipDirection clipDirection = ClipDirection::None;
	float clipRatio = 0.0f;

	// Label properties
	std::string text;
	std::string rawTextTemplate;
	bool localize = true;
	bool shadow = false;
	bool useRuneFont = false;
	float fontScale = 1.0f;
	float lockedColor[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
	float lockedAlpha = 1.0f;

	// Button properties
	std::string defaultControl;
	std::string hoverControl;
	std::string pressedControl;
	std::string lockedControl;
	std::string soundName = "random.click";
	std::vector<UIButtonMapping> buttonMappings;
	bool hovered = false;
	bool pressed = false;

	// Toggle properties
	std::string toggleName;
	std::string toggleStateBinding;
	std::string tabContent;
	int toggleGroupForcedIndex = -1;
	bool radioToggleGroup = false;
	bool toggleDefaultState = false;
	bool toggleState = false;
	std::string uncheckedControl;
	std::string checkedControl;
	std::string uncheckedHoverControl;
	std::string checkedHoverControl;
	std::string uncheckedLockedControl;
	std::string checkedLockedControl;
	std::string uncheckedLockedHoverControl;
	std::string checkedLockedHoverControl;

	// Slider properties
	std::string sliderName;
	std::string sliderBoxControl;
	int sliderSteps = 0; // 0 = continuous
	float sliderValue = 0.0f;
	bool sliderDragging = false;
	float sliderBarBgColor[4] = { 0.25f, 0.25f, 0.25f, 1.0f };
	float sliderBarProgressColor[4] = { 0.50f, 0.50f, 0.50f, 1.0f };
	float sliderBarOutlineColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	float sliderBarBgHoverColor[4] = { 0.29f, 0.31f, 0.50f, 1.0f };
	float sliderBarProgressHoverColor[4] = { 0.51f, 0.55f, 0.80f, 1.0f };
	float sliderBarOutlineHoverColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

	// EditBox properties
	std::string textBoxName;
	std::string textEditBindingName;
	std::string placeHolderControl;
	std::string textControlName;
	int maxLength = 32;
	bool focused = false;
	bool autoFocus = false;
	bool canBeDeselected = true;
	bool multiline = false;
	std::string editText;

	// Dropdown properties
	std::string dropdownName;
	std::string dropdownContentControl;
	bool dropdownExpanded = false;

	// Grid properties
	int gridCols = 0;
	int gridRows = 0;
	bool hasGridPosition = false;
	int gridPosX = 0;
	int gridPosY = 0;
	std::string gridItemTemplate;
	std::string gridRescalingType; // "horizontal" or "vertical"
	std::string collectionName;
	std::string gridDimensionBinding;
	int maximumGridItems = -1;
	int lastInstantiatedGridCount = -1;
	std::shared_ptr<const VarScope> gridTemplateScopeVars;
	std::shared_ptr<UIControl> gridItemPrototype;
	std::string gridTemplateNamespace;

	// ScrollView properties
	float scrollY = 0.0f;
	float maxScrollY = 0.0f;
	std::string scrollContentName;
	std::string scrollViewportName;
	bool scrollbarDragging = false;
	float scrollbarDragStartY = 0.0f;
	float scrollbarDragStartScroll = 0.0f;

	// Custom renderer / Factory
	std::string rendererName;
	bool paperDollRotatable = false;
	std::string factoryName;
	std::string factoryControlName;
	GuiElement* embeddedGuiElement = nullptr; // non-owning or owned by controller

	// Bindings & property bag
	std::vector<UIBindingDef> bindings;
	UIPropertyBag propertyBag;

	UIControl* findChildByName(const std::string& childName, bool recursive = true) const;
	std::string getPrimaryClickAction() const;
	std::string getSecondaryClickAction() const;
	std::string getAutoPlaceAction() const;
	std::string getDoubleClickAction() const;
	bool isEffectivelyVisible() const;
	bool isEffectivelyEnabled() const;
	bool updateVisualStateChildren();
	std::shared_ptr<UIControl> cloneSubtree(
		UIControl* newParent,
		const std::string& newName,
		const std::string& colName,
		int colIndex) const;
};

class VisualTree {
public:
	std::shared_ptr<UIControl> root;
	std::unordered_map<std::string, UIControl*> controlIndex; // name & ns.name -> control
	bool mControlIndexDirty = true;

	bool build(
		const std::string& screenDefRef,
		const Json::Value& globalVars,
		const Json::Value& staticScreenVars);

	void rebuildControlIndex();
	UIControl* findControl(const std::string& name) const;

	void updateBindings(BedrockScreenController& controller);
	void refreshSubtreeBindings(UIControl* node, BedrockScreenController& controller);
	void layout(float viewportW, float viewportH, Font* font);

	// Populates dynamic grid children based on gridCols*gridRows / maximumGridItems.
	void ensureDynamicGridItems(UIControl& grid);

	// Finds all controls in radio group sharing toggleName under nearest common ancestor or tree.
	void setRadioToggleSelected(UIControl& selectedToggle);

private:
	std::shared_ptr<UIControl> instantiateControl(
		const std::string& ctrlName,
		const std::string& templateRef,
		const std::string& currentNs,
		const PreparsedObject* inlineParsed,
		const Json::Value* inlineRaw,
		const VarScope& parentVars,
		UIControl* parent,
		int depth);

	void parseControlProperties(UIControl& ctrl, const ResolvedDef& def, const VarScope& scopeVars, const std::string& ns);
	void indexRecursive(UIControl* node, bool ancestorVisible);
	void applyBindingsRecursive(UIControl* node, BedrockScreenController& controller, bool viewPass, std::vector<UIControl*>& newlyRevealed);
	void applyBoundProperty(UIControl& ctrl, const std::string& propName, const Json::Value& val, std::vector<UIControl*>* newlyRevealed = nullptr);

	void measureChildrenRecursive(UIControl* node, Font* font);
	void layoutRecursive(UIControl* node, float parentX, float parentY, float parentW, float parentH, Font* font, int parentLayer, float parentAlpha, float overrideW = -1.0f, float overrideH = -1.0f);
	void positionExpandedDropdowns(UIControl* node, float viewportW, float viewportH, Font* font);
	static float evalAxis(const UISizeAxis& axis, float parentDim, float childDim, float selfW, float selfH);
	static void anchorFractions(AnchorPoint ap, float& ax, float& ay);
	static bool parseColor(const Json::Value& v, float out[4]);
	static AnchorPoint parseAnchor(const std::string& s, AnchorPoint fallback);
	static UIControlType parseControlType(const std::string& s);
};

} // namespace ui1021
