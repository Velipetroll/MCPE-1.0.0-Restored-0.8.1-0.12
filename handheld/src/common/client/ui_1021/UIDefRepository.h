#pragma once

#include <deque>
#include <json/json.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class Options;

namespace ui1021 {

// Lightweight parent-linked variable scope that avoids copying 60-100 ancestor
// variables on every control instantiation.
struct VarScope {
	const VarScope* parent = nullptr;
	std::unordered_map<std::string, Json::Value> local;

	const Json::Value* find(const std::string& key) const {
		for (const VarScope* cur = this; cur != nullptr; cur = cur->parent) {
			auto it = cur->local.find(key);
			if (it != cur->local.end()) return &it->second;
		}
		return nullptr;
	}

	bool has(const std::string& key) const {
		return find(key) != nullptr;
	}

	// Flattens the linked scope chain into a standalone owned VarScope (used once per dynamic Grid).
	std::shared_ptr<VarScope> flatten() const;
};

struct VarAssignment {
	std::string cleanKey;
	bool isDefault = false;
	bool isSelfPassthrough = false;
	bool hasDollar = false;
	const Json::Value* value = nullptr;
};

struct PropEntry {
	std::string key;
	const Json::Value* value = nullptr;
	bool isPropertyBag = false;
	bool isControls = false;
	bool hasDollar = false;
};

struct PreparsedChildControl;

struct PreparsedObject {
	std::string originNs;
	std::vector<VarAssignment> explicitVars;
	std::vector<VarAssignment> defaultVars;
	std::vector<PropEntry> props;
	bool hasConditionalVars = false;
	const Json::Value* conditionalVars = nullptr;
	bool hasPreparsedControls = false;
	std::vector<PreparsedChildControl> preparsedControls;
};

struct PreparsedChildControl {
	std::string childName;
	std::string templateRef;
	std::string originNs;
	bool nameHasDollar = false;
	bool tmplHasDollar = false;
	const Json::Value* rawBody = nullptr;
	PreparsedObject parsedBody;
};

struct RawDefEntry {
	std::string defName;
	std::string baseRef;
	bool baseHasDollar = false;
	Json::Value normalizedDef; // owns all Json::Value nodes referenced by parsed
	PreparsedObject parsed;
};

// Zero-copy resolved definition view: points directly into RawDefEntry::normalizedDef
// and only allocates into ownedStorage when merging property_bag or applying conditional vars.
struct ResolvedDef {
	std::unordered_map<std::string, const Json::Value*> props;
	std::deque<Json::Value> ownedStorage;
	const std::vector<PreparsedChildControl>* preparsedControls = nullptr;
	std::string controlsOriginNs;

	const Json::Value* get(const std::string& key) const {
		auto it = props.find(key);
		return (it != props.end()) ? it->second : nullptr;
	}

	const Json::Value* storeOwned(Json::Value&& v) {
		ownedStorage.push_back(std::move(v));
		return &ownedStorage.back();
	}
};

// Loads and resolves MCPE 1.0.2.1 JSON-UI definitions from assets/resource_packs/vanilla/ui/*.json.
// Mirrors UIDefRepository + UIResolvedDef + ScreenChooser::createGlobalVars() from libminecraftpe.so.
class UIDefRepository {
public:
	static UIDefRepository& instance();

	bool loadAll();
	bool isLoaded() const { return mLoaded; }

	// Resolves a relative asset path inside the dedicated MCPE 1.0.2.1 overlay pack
	// (assets/resource_packs/vanilla_1021/) first, falling back to vanilla/ only when absent.
	// Keeps PC and 0.8.1 assets in vanilla/ completely untouched. Results are cached.
	static std::string resolve1021AssetPath(const std::string& relativePath);

	bool hasNamespace(const std::string& ns) const;
	const Json::Value* findRawDef(const std::string& ns, const std::string& name) const;
	const RawDefEntry* findDefEntry(const std::string& ns, const std::string& name) const;

	// High-speed zero-copy definition resolution using pre-indexed RawDefEntry and parent-linked VarScope.
	bool resolveDefFast(
		const std::string& defRef,
		const std::string& currentNs,
		const VarScope& parentVars,
		ResolvedDef& outResolved,
		VarScope& outScopeVars,
		std::string& outDefNs,
		const PreparsedObject* inlineParsed = nullptr,
		const Json::Value* inlineRaw = nullptr,
		int depth = 0) const;

	// Legacy Json::Value overload preserved for compatibility.
	bool resolveDef(
		const std::string& defRef,
		const std::string& currentNs,
		const Json::Value& parentVars,
		Json::Value& outResolvedDef,
		Json::Value& outScopeVars,
		std::string& outDefNs,
		const Json::Value* inlineOverrides = nullptr,
		int depth = 0) const;

	// Fast variable substitution: returns &val directly without copying when no $var is present.
	static const Json::Value* substituteVarsFast(const Json::Value& val, const VarScope& scopeVars, Json::Value& scratchOut);
	static Json::Value substituteVars(const Json::Value& val, const VarScope& scopeVars);
	static Json::Value substituteVars(const Json::Value& val, const Json::Value& scopeVars);
	static std::string substituteStringFast(const std::string& s, const VarScope& scopeVars);

	// Evaluates a Bedrock 1.0.2.1 "requires" / "ignored" boolean expression.
	// Supports: $var, not, and, or, =, parentheses (...), true/false.
	static bool evaluateCondition(const Json::Value& exprVal, const VarScope& scopeVars);
	static bool evaluateCondition(const Json::Value& exprVal, const Json::Value& scopeVars);

	// Splits "childName@ns.template" -> (childName, "ns.template"), or "@ns.template" -> ("", "ns.template").
	static void splitControlKey(const std::string& key, std::string& outName, std::string& outTemplateRef);

	// Splits "ns.def" -> (ns, def), or "def" -> (fallbackNs, def).
	static void splitNamespaceDef(const std::string& ref, const std::string& fallbackNs, std::string& outNs, std::string& outDef);

	// Builds global screen variables matching ScreenChooser::createGlobalVars() (010656e4).
	static Json::Value createGlobalVars(const Options* opts, bool isPreGame);

private:
	UIDefRepository() = default;

	bool loadSingleFile(const std::string& relativePath);
	static void preparseObject(Json::Value& obj, const std::string& srcNs, PreparsedObject& out);
	static void applyConditionalVariablesFast(const Json::Value& varNode, const std::string& srcNs, VarScope& scopeVars, ResolvedDef& targetObj);
	static void mergePreparsedProps(ResolvedDef& dst, const PreparsedObject& src);
	static void mergeRawObjectProps(ResolvedDef& dst, const Json::Value& src, const std::string& srcNs);

	bool mLoaded = false;
	// namespace -> (bare defName -> pre-indexed RawDefEntry)
	std::unordered_map<std::string, std::unordered_map<std::string, std::unique_ptr<RawDefEntry>>> mNamespaces;
};

} // namespace ui1021
