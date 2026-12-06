#include "client/ui_1021/UIDefRepository.h"
#include "client/gui/GuiComponent.h"
#include "client/gui/Options.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

namespace ui1021 {

std::shared_ptr<VarScope> VarScope::flatten() const {
	auto flat = std::make_shared<VarScope>();
	std::vector<const VarScope*> chain;
	chain.reserve(8);
	for (const VarScope* cur = this; cur != nullptr; cur = cur->parent) {
		if (!cur->local.empty()) {
			chain.push_back(cur);
		}
	}
	size_t approx = 0;
	for (const VarScope* sc : chain) approx += sc->local.size();
	flat->local.reserve(approx);
	for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
		for (const auto& kv : (*it)->local) {
			flat->local[kv.first] = kv.second;
		}
	}
	return flat;
}

namespace {

std::string readFileStrippingBom(const std::string& path) {
	std::ifstream f(path, std::ios::binary);
	if (!f.is_open()) return {};
	std::ostringstream ss;
	ss << f.rdbuf();
	std::string doc = ss.str();
	if (doc.size() >= 3 &&
	    static_cast<unsigned char>(doc[0]) == 0xEF &&
	    static_cast<unsigned char>(doc[1]) == 0xBB &&
	    static_cast<unsigned char>(doc[2]) == 0xBF) {
		doc.erase(0, 3);
	}
	return doc;
}

inline bool isVarIdentChar(unsigned char c) {
	return std::isalnum(c) != 0 || c == '_';
}

// True ONLY if the entire string is a single pure variable reference like "$foo_bar".
// Compound strings like "$a + 2px" or "name@$tmpl" return false so inline substitution handles them.
bool isPureVarName(const char* s, size_t len) {
	if (len < 2 || s[0] != '$') return false;
	for (size_t i = 1; i < len; ++i) {
		if (!isVarIdentChar(static_cast<unsigned char>(s[i]))) return false;
	}
	return true;
}

bool isPureVarName(const std::string& s) {
	return isPureVarName(s.data(), s.size());
}

bool jsonContainsDollar(const Json::Value& v) {
	if (v.isString()) {
		const char* cs = v.asCString();
		return cs && std::strchr(cs, '$') != nullptr;
	}
	if (v.isArray()) {
		for (Json::ArrayIndex i = 0; i < v.size(); ++i) {
			if (jsonContainsDollar(v[i])) return true;
		}
		return false;
	}
	if (v.isObject()) {
		for (auto it = v.begin(); it != v.end(); ++it) {
			if (jsonContainsDollar(*it)) return true;
		}
		return false;
	}
	return false;
}

std::string stripDefaultSuffix(const std::string& key, bool& isDefault) {
	static constexpr size_t kSuffixLen = 8; // "|default"
	if (key.size() > kSuffixLen &&
	    key.compare(key.size() - kSuffixLen, kSuffixLen, "|default") == 0) {
		isDefault = true;
		return key.substr(0, key.size() - kSuffixLen);
	}
	isDefault = false;
	return key;
}

bool valueAsTruthy(const Json::Value& v) {
	if (v.isNull()) return false;
	if (v.isBool()) return v.asBool();
	if (v.isIntegral()) return v.asInt64() != 0;
	if (v.isDouble()) return v.asDouble() != 0.0;
	if (v.isString()) {
		const char* cs = v.asCString();
		if (!cs || cs[0] == '\0') return false;
		return std::strcmp(cs, "false") != 0 && std::strcmp(cs, "0") != 0;
	}
	return true;
}

// Recursive-descent parser for Bedrock 1.0.2.1 boolean expressions:
//   expr   := orExpr
//   orExpr := andExpr ('or' andExpr)*
//   andExpr:= notExpr ('and' notExpr)*
//   notExpr:= 'not' notExpr | cmpExpr
//   cmpExpr:= atom ('=' atom)?
//   atom   := '(' expr ')' | $var | literal
struct ExprParser {
	std::vector<std::string> tokens;
	size_t pos = 0;
	const VarScope& vars;

	ExprParser(const std::string& src, const VarScope& v) : vars(v) {
		tokens.reserve(8);
		size_t i = 0;
		while (i < src.size()) {
			unsigned char c = static_cast<unsigned char>(src[i]);
			if (std::isspace(c)) { ++i; continue; }
			if (c == '(' || c == ')' || c == '=') {
				tokens.emplace_back(1, static_cast<char>(c));
				++i;
				continue;
			}
			size_t start = i;
			while (i < src.size()) {
				unsigned char ch = static_cast<unsigned char>(src[i]);
				if (std::isspace(ch) || ch == '(' || ch == ')' || ch == '=') break;
				++i;
			}
			tokens.push_back(src.substr(start, i - start));
		}
	}

	bool match(const char* kw) {
		if (pos < tokens.size() && tokens[pos] == kw) {
			++pos;
			return true;
		}
		return false;
	}

	Json::Value resolveAtomValue(const std::string& tok) const {
		if (isPureVarName(tok)) {
			std::string curKey = tok;
			for (int hop = 0; hop < 8; ++hop) {
				const Json::Value* val = vars.find(curKey);
				if (!val) return Json::Value(false);
				if (val->isString()) {
					std::string s = val->asString();
					if (isPureVarName(s) && s != curKey) {
						curKey = std::move(s);
						continue;
					}
					if (s.size() >= 2 && s.front() == '(' && s.back() == ')') {
						ExprParser nested(s, vars);
						return Json::Value(nested.parseOr());
					}
				}
				return *val;
			}
			return Json::Value(false);
		}
		if (tok == "true") return Json::Value(true);
		if (tok == "false") return Json::Value(false);
		return Json::Value(tok);
	}

	bool parseOr() {
		bool lhs = parseAnd();
		while (match("or")) {
			bool rhs = parseAnd();
			lhs = lhs || rhs;
		}
		return lhs;
	}

	bool parseAnd() {
		bool lhs = parseNot();
		while (match("and")) {
			bool rhs = parseNot();
			lhs = lhs && rhs;
		}
		return lhs;
	}

	bool parseNot() {
		if (match("not")) {
			return !parseNot();
		}
		return parseCmp();
	}

	bool parseCmp() {
		if (match("(")) {
			bool res = parseOr();
			match(")");
			return res;
		}
		if (pos >= tokens.size()) return false;
		const std::string& lhsTok = tokens[pos++];
		Json::Value lhsVal = resolveAtomValue(lhsTok);
		if (match("=")) {
			if (pos >= tokens.size()) return false;
			const std::string& rhsTok = tokens[pos++];
			Json::Value rhsVal = resolveAtomValue(rhsTok);
			if (lhsVal.isString() && rhsVal.isString()) {
				return lhsVal.asString() == rhsVal.asString();
			}
			if (lhsVal.isBool() && rhsVal.isBool()) {
				return lhsVal.asBool() == rhsVal.asBool();
			}
			if (lhsVal.isNumeric() && rhsVal.isNumeric()) {
				return lhsVal.asDouble() == rhsVal.asDouble();
			}
			return lhsVal.asString() == rhsVal.asString();
		}
		return valueAsTruthy(lhsVal);
	}
};

Json::Value qualifyControlsArray(const Json::Value& arr, const std::string& srcNs) {
	if (!arr.isArray()) return arr;
	Json::Value out(Json::arrayValue);
	for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
		const Json::Value& entry = arr[i];
		if (!entry.isObject()) {
			out.append(entry);
			continue;
		}
		auto keys = entry.getMemberNames();
		if (keys.empty()) continue;
		const std::string& rawKey = keys[0];
		std::string newKey = rawKey;
		Json::Value childBody = entry[rawKey];
		if (!childBody.isObject()) {
			childBody = Json::Value(Json::objectValue);
		}
		if (!srcNs.empty() && !childBody.isMember("__def_ns")) {
			childBody["__def_ns"] = srcNs;
		}
		size_t at = rawKey.find('@');
		if (at != std::string::npos && !srcNs.empty()) {
			std::string namePart = rawKey.substr(0, at);
			std::string tmplPart = rawKey.substr(at + 1);
			if (!tmplPart.empty() &&
			    tmplPart.find('.') == std::string::npos &&
			    tmplPart.find('$') == std::string::npos) {
				newKey = namePart + "@" + srcNs + "." + tmplPart;
			}
		}
		Json::Value newEntry(Json::objectValue);
		newEntry[newKey] = childBody;
		out.append(newEntry);
	}
	return out;
}

Json::Value substituteVarsInternal(const Json::Value& val, const VarScope& scopeVars, int depth) {
	if (depth > 12) return val;
	if (val.isString()) {
		const char* cs = val.asCString();
		if (!cs || std::strchr(cs, '$') == nullptr) return val;
		size_t len = std::strlen(cs);
		if (isPureVarName(cs, len)) {
			std::string s(cs, len);
			if (const Json::Value* resolved = scopeVars.find(s)) {
				if (!resolved->isString() || std::strcmp(resolved->asCString(), cs) != 0) {
					return substituteVarsInternal(*resolved, scopeVars, depth + 1);
				}
			}
			return val;
		}
		// Substitute inline $var tokens inside compound strings (e.g. "screen@$visible_screen", "$a + 2px")
		std::string out;
		out.reserve(len);
		bool changed = false;
		for (size_t i = 0; i < len; ) {
			if (cs[i] == '$') {
				size_t end = i + 1;
				while (end < len && isVarIdentChar(static_cast<unsigned char>(cs[end]))) {
					++end;
				}
				std::string varTok(cs + i, end - i);
				if (varTok.size() > 1) {
					if (const Json::Value* found = scopeVars.find(varTok)) {
						Json::Value rv = substituteVarsInternal(*found, scopeVars, depth + 1);
						if (rv.isString()) { out += rv.asString(); changed = true; }
						else if (rv.isBool()) { out += rv.asBool() ? "true" : "false"; changed = true; }
						else if (rv.isIntegral()) { out += std::to_string(rv.asInt64()); changed = true; }
						else if (rv.isDouble()) { out += std::to_string(rv.asDouble()); changed = true; }
						else out += varTok;
					} else {
						out += varTok;
					}
				} else {
					out += varTok;
				}
				i = end;
			} else {
				out.push_back(cs[i++]);
			}
		}
		return changed ? Json::Value(out) : val;
	}
	if (val.isArray()) {
		if (!jsonContainsDollar(val)) return val;
		Json::Value arr(Json::arrayValue);
		for (Json::ArrayIndex i = 0; i < val.size(); ++i) {
			arr.append(substituteVarsInternal(val[i], scopeVars, depth + 1));
		}
		return arr;
	}
	if (val.isObject()) {
		if (!jsonContainsDollar(val)) return val;
		Json::Value obj(Json::objectValue);
		for (const auto& k : val.getMemberNames()) {
			if (k == "controls") {
				if (val[k].isString()) {
					obj[k] = substituteVarsInternal(val[k], scopeVars, depth + 1);
				} else {
					obj[k] = val[k];
				}
			} else {
				obj[k] = substituteVarsInternal(val[k], scopeVars, depth + 1);
			}
		}
		return obj;
	}
	return val;
}

void resolveLocalVarChains(VarScope& scope) {
	if (scope.local.empty()) return;
	for (int pass = 0; pass < 3; ++pass) {
		bool anyChanged = false;
		for (auto& kv : scope.local) {
			Json::Value& cur = kv.second;
			if (cur.isString()) {
				const char* cs = cur.asCString();
				if (cs && std::strchr(cs, '$') != nullptr) {
					Json::Value next = substituteVarsInternal(cur, scope, 0);
					if (next != cur) {
						cur = std::move(next);
						anyChanged = true;
					}
				}
			} else if (cur.isArray() && jsonContainsDollar(cur)) {
				Json::Value next = substituteVarsInternal(cur, scope, 0);
				if (next != cur) {
					cur = std::move(next);
					anyChanged = true;
				}
			}
		}
		if (!anyChanged) break;
	}
}

void collectRawVarsToScope(const Json::Value& obj, VarScope& scope, bool overrideExisting, bool& anyDollar) {
	if (!obj.isObject()) return;
	for (const auto& key : obj.getMemberNames()) {
		if (key.empty() || key[0] != '$') continue;
		bool isDefault = false;
		std::string cleanKey = stripDefaultSuffix(key, isDefault);
		const Json::Value& v = obj[key];
		if (!isDefault && overrideExisting) {
			scope.local[cleanKey] = v;
			if (jsonContainsDollar(v)) anyDollar = true;
		} else if (!scope.has(cleanKey)) {
			scope.local[cleanKey] = v;
			if (jsonContainsDollar(v)) anyDollar = true;
		}
	}
}

void collectPreparsedVarsForLookup(const PreparsedObject& obj, VarScope& scope, bool overrideExisting, bool& anyDollar) {
	for (const auto& va : obj.explicitVars) {
		if (overrideExisting || !scope.has(va.cleanKey)) {
			scope.local[va.cleanKey] = *va.value;
			if (va.hasDollar) anyDollar = true;
		}
	}
	for (const auto& va : obj.defaultVars) {
		if (!scope.has(va.cleanKey)) {
			scope.local[va.cleanKey] = *va.value;
			if (va.hasDollar) anyDollar = true;
		}
	}
}

VarScope jsonToVarScope(const Json::Value& varsObj) {
	VarScope sc;
	if (varsObj.isObject()) {
		for (const auto& k : varsObj.getMemberNames()) {
			sc.local[k] = varsObj[k];
		}
	}
	return sc;
}

} // namespace

UIDefRepository& UIDefRepository::instance() {
	static UIDefRepository repo;
	return repo;
}

std::string UIDefRepository::resolve1021AssetPath(const std::string& relativePath) {
	if (relativePath.empty()) return {};

	static std::unordered_map<std::string, std::string> sResolveCache;
	auto cacheIt = sResolveCache.find(relativePath);
	if (cacheIt != sResolveCache.end()) {
		return cacheIt->second;
	}

	namespace fs = std::filesystem;
	static const char* kPrefixes1021[] = {
		"resource_packs/vanilla_1021/",
		"assets/resource_packs/vanilla_1021/",
		"../assets/resource_packs/vanilla_1021/",
		"../../assets/resource_packs/vanilla_1021/"
	};
	static const char* kExtsWithDot[] = { "" };
	static const char* kExtsNoDot[] = { "", ".png", ".jpg", ".tga" };

	std::error_code ec;
	std::string result;
	if (fs::is_regular_file(relativePath, ec)) {
		result = relativePath;
	} else {
		const bool hasDot = (relativePath.find('.') != std::string::npos);
		const char* const* exts = hasDot ? kExtsWithDot : kExtsNoDot;
		const size_t extCount = hasDot ? 1 : 4;
		for (size_t ei = 0; ei < extCount && result.empty(); ++ei) {
			std::string rel = relativePath + exts[ei];
			for (const char* prefix : kPrefixes1021) {
				std::string candidate = std::string(prefix) + rel;
				if (fs::exists(candidate, ec)) {
					result = std::move(candidate);
					break;
				}
			}
		}
		if (result.empty()) {
			result = GuiComponent::resolveAssetPath(relativePath);
		}
	}

	// Avoid permanently caching a miss for an external absolute path (e.g. newly picked custom skin)
	if (!result.empty() || relativePath[0] != '/') {
		sResolveCache.emplace(relativePath, result);
	}
	return result;
}

void UIDefRepository::preparseObject(Json::Value& obj, const std::string& srcNs, PreparsedObject& out) {
	out.originNs = srcNs;
	if (!obj.isObject()) return;

	// Phase 1: Normalize in-place before taking pointers into obj
	if (obj.isMember("grid_item_template") && obj["grid_item_template"].isString()) {
		std::string tmpl = obj["grid_item_template"].asString();
		if (!tmpl.empty() && tmpl[0] == '@') tmpl.erase(0, 1);
		if (!srcNs.empty() && !tmpl.empty() &&
		    tmpl.find('.') == std::string::npos &&
		    tmpl.find('$') == std::string::npos) {
			obj["grid_item_template"] = srcNs + "." + tmpl;
		} else {
			obj["grid_item_template"] = tmpl;
		}
	}

	// Ensure every child entry in "controls" array has an object body
	if (obj.isMember("controls") && obj["controls"].isArray()) {
		Json::Value& arr = obj["controls"];
		for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
			Json::Value& entry = arr[i];
			if (!entry.isObject()) continue;
			auto keys = entry.getMemberNames();
			if (keys.empty()) continue;
			Json::Value& body = entry[keys[0]];
			if (!body.isObject()) {
				body = Json::Value(Json::objectValue);
			}
		}
	}

	// Phase 2: Split members into fast pre-parsed vectors with stable pointers into obj
	for (const auto& key : obj.getMemberNames()) {
		if (key == "__def_ns") continue;
		if (key == "variables") {
			out.hasConditionalVars = true;
			out.conditionalVars = &obj[key];
			continue;
		}
		if (!key.empty() && key[0] == '$') {
			bool isDefault = false;
			std::string cleanKey = stripDefaultSuffix(key, isDefault);
			const Json::Value& v = obj[key];
			VarAssignment va;
			va.cleanKey = std::move(cleanKey);
			va.isDefault = isDefault;
			va.isSelfPassthrough = (v.isString() && v.asString() == va.cleanKey);
			va.hasDollar = jsonContainsDollar(v);
			va.value = &v;
			if (isDefault) {
				out.defaultVars.push_back(std::move(va));
			} else {
				out.explicitVars.push_back(std::move(va));
			}
			continue;
		}
		if (key == "controls" && obj[key].isArray()) {
			out.hasPreparsedControls = true;
			Json::Value& arr = obj[key];
			out.preparsedControls.reserve(arr.size());
			for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
				Json::Value& entry = arr[i];
				if (!entry.isObject()) continue;
				auto ckeys = entry.getMemberNames();
				if (ckeys.empty()) continue;
				const std::string& rawKey = ckeys[0];
				Json::Value& childBody = entry[rawKey];

				std::string cName, cTmpl;
				splitControlKey(rawKey, cName, cTmpl);
				if (!cTmpl.empty() && !srcNs.empty() &&
				    cTmpl.find('.') == std::string::npos &&
				    cTmpl.find('$') == std::string::npos) {
					cTmpl = srcNs + "." + cTmpl;
				}
				std::string cOriginNs = srcNs;
				if (childBody.isMember("__def_ns") && childBody["__def_ns"].isString()) {
					cOriginNs = childBody["__def_ns"].asString();
				}

				PreparsedChildControl child;
				child.nameHasDollar = (cName.find('$') != std::string::npos);
				child.tmplHasDollar = (cTmpl.find('$') != std::string::npos);
				child.childName = std::move(cName);
				child.templateRef = std::move(cTmpl);
				child.originNs = cOriginNs;
				child.rawBody = &childBody;
				preparseObject(childBody, cOriginNs, child.parsedBody);
				out.preparsedControls.push_back(std::move(child));
			}
			continue;
		}
		PropEntry pe;
		pe.key = key;
		pe.value = &obj[key];
		pe.isPropertyBag = (key == "property_bag");
		pe.isControls = (key == "controls");
		pe.hasDollar = jsonContainsDollar(obj[key]);
		out.props.push_back(std::move(pe));
	}
}

bool UIDefRepository::loadSingleFile(const std::string& relativePath) {
	std::string fullPath = resolve1021AssetPath(relativePath);
	if (fullPath.empty()) return false;
	std::string doc = readFileStrippingBom(fullPath);
	if (doc.empty()) return false;

	Json::Value root;
	Json::Reader reader(Json::Features::all());
	if (!reader.parse(doc, root, false) || !root.isObject()) {
		return false;
	}

	std::string ns = root.isMember("namespace") ? root["namespace"].asString() : "";
	auto& nsMap = mNamespaces[ns];
	for (const auto& member : root.getMemberNames()) {
		if (member == "namespace") continue;
		const Json::Value& rawVal = root[member];
		if (!rawVal.isObject()) continue;

		std::string bareName, baseRef;
		splitControlKey(member, bareName, baseRef);

		auto entry = std::make_unique<RawDefEntry>();
		entry->defName = bareName;
		entry->baseRef = std::move(baseRef);
		entry->baseHasDollar = (entry->baseRef.find('$') != std::string::npos);
		entry->normalizedDef = rawVal;
		preparseObject(entry->normalizedDef, ns, entry->parsed);
		nsMap[bareName] = std::move(entry);
	}
	return true;
}

bool UIDefRepository::loadAll() {
	if (mLoaded) return true;
	mLoaded = true;
	mNamespaces.clear();

	std::string defsPath = resolve1021AssetPath("ui/_ui_defs.json");
	if (defsPath.empty()) return false;
	std::string doc = readFileStrippingBom(defsPath);
	if (doc.empty()) return false;

	Json::Value root;
	Json::Reader reader(Json::Features::all());
	if (!reader.parse(doc, root, false) || !root.isObject() || !root["ui_defs"].isArray()) {
		return false;
	}

	const Json::Value& list = root["ui_defs"];
	for (Json::ArrayIndex i = 0; i < list.size(); ++i) {
		std::string rel = list[i].asString();
		if (!rel.empty()) {
			loadSingleFile(rel);
		}
	}
	return !mNamespaces.empty();
}

bool UIDefRepository::hasNamespace(const std::string& ns) const {
	return mNamespaces.find(ns) != mNamespaces.end();
}

const RawDefEntry* UIDefRepository::findDefEntry(const std::string& ns, const std::string& name) const {
	auto nsIt = mNamespaces.find(ns);
	if (nsIt == mNamespaces.end()) return nullptr;
	auto it = nsIt->second.find(name);
	return (it != nsIt->second.end()) ? it->second.get() : nullptr;
}

const Json::Value* UIDefRepository::findRawDef(const std::string& ns, const std::string& name) const {
	const RawDefEntry* entry = findDefEntry(ns, name);
	return entry ? &entry->normalizedDef : nullptr;
}

void UIDefRepository::splitControlKey(const std::string& key, std::string& outName, std::string& outTemplateRef) {
	size_t at = key.find('@');
	if (at == std::string::npos) {
		outName = key;
		outTemplateRef.clear();
	} else {
		outName = key.substr(0, at);
		outTemplateRef = key.substr(at + 1);
	}
}

void UIDefRepository::splitNamespaceDef(const std::string& ref, const std::string& fallbackNs, std::string& outNs, std::string& outDef) {
	size_t dot = ref.find('.');
	if (dot == std::string::npos) {
		outNs = fallbackNs;
		outDef = ref;
	} else {
		outNs = ref.substr(0, dot);
		outDef = ref.substr(dot + 1);
	}
}

void UIDefRepository::mergePreparsedProps(ResolvedDef& dst, const PreparsedObject& src) {
	for (const auto& pe : src.props) {
		if (pe.isPropertyBag) {
			auto existing = dst.props.find("property_bag");
			if (existing != dst.props.end() && existing->second->isObject() && pe.value->isObject()) {
				Json::Value mergedBag = *existing->second;
				for (const auto& pk : pe.value->getMemberNames()) {
					mergedBag[pk] = (*pe.value)[pk];
				}
				dst.props["property_bag"] = dst.storeOwned(std::move(mergedBag));
			} else {
				dst.props["property_bag"] = pe.value;
			}
		} else if (pe.isControls) {
			dst.preparsedControls = nullptr;
			dst.props["controls"] = pe.value;
		} else {
			dst.props[pe.key] = pe.value;
		}
	}
	if (src.hasPreparsedControls) {
		dst.preparsedControls = &src.preparsedControls;
		dst.controlsOriginNs = src.originNs;
		dst.props.erase("controls");
	}
}

void UIDefRepository::mergeRawObjectProps(ResolvedDef& dst, const Json::Value& src, const std::string& srcNs) {
	if (!src.isObject()) return;
	for (const auto& key : src.getMemberNames()) {
		if (key == "variables" || key == "__def_ns") continue;
		if (!key.empty() && key[0] == '$') continue;
		const Json::Value& val = src[key];
		if (key == "property_bag") {
			auto existing = dst.props.find("property_bag");
			if (existing != dst.props.end() && existing->second->isObject() && val.isObject()) {
				Json::Value mergedBag = *existing->second;
				for (const auto& pk : val.getMemberNames()) {
					mergedBag[pk] = val[pk];
				}
				dst.props["property_bag"] = dst.storeOwned(std::move(mergedBag));
			} else {
				dst.props["property_bag"] = &val;
			}
		} else if (key == "controls" && val.isArray()) {
			dst.preparsedControls = nullptr;
			dst.props["controls"] = dst.storeOwned(qualifyControlsArray(val, srcNs));
		} else if (key == "grid_item_template" && val.isString()) {
			std::string tmpl = val.asString();
			if (!tmpl.empty() && tmpl[0] == '@') tmpl.erase(0, 1);
			if (!srcNs.empty() && !tmpl.empty() &&
			    tmpl.find('.') == std::string::npos &&
			    tmpl.find('$') == std::string::npos) {
				dst.props["grid_item_template"] = dst.storeOwned(Json::Value(srcNs + "." + tmpl));
			} else {
				dst.props["grid_item_template"] = &val;
			}
		} else {
			dst.props[key] = &val;
		}
	}
}

void UIDefRepository::applyConditionalVariablesFast(
	const Json::Value& varNode,
	const std::string& srcNs,
	VarScope& scopeVars,
	ResolvedDef& targetObj) {
	auto applyEntry = [&](const Json::Value& entry) {
		if (!entry.isObject()) return;
		if (entry.isMember("requires") && !evaluateCondition(entry["requires"], scopeVars)) {
			return;
		}
		for (const auto& key : entry.getMemberNames()) {
			if (key == "requires") continue;
			if (!key.empty() && key[0] == '$') {
				bool isDefault = false;
				std::string cleanKey = stripDefaultSuffix(key, isDefault);
				if (!isDefault || !scopeVars.has(cleanKey)) {
					scopeVars.local[cleanKey] = substituteVars(entry[key], scopeVars);
				}
			} else if (key == "controls" && entry[key].isArray()) {
				targetObj.preparsedControls = nullptr;
				targetObj.props["controls"] = targetObj.storeOwned(qualifyControlsArray(entry[key], srcNs));
			} else {
				Json::Value sub = substituteVars(entry[key], scopeVars);
				targetObj.props[key] = targetObj.storeOwned(std::move(sub));
			}
		}
	};
	if (varNode.isArray()) {
		for (Json::ArrayIndex i = 0; i < varNode.size(); ++i) applyEntry(varNode[i]);
	} else if (varNode.isObject()) {
		applyEntry(varNode);
	}
}

const Json::Value* UIDefRepository::substituteVarsFast(const Json::Value& val, const VarScope& scopeVars, Json::Value& scratchOut) {
	if (val.isString()) {
		const char* cs = val.asCString();
		if (!cs || std::strchr(cs, '$') == nullptr) return &val;
		scratchOut = substituteVarsInternal(val, scopeVars, 0);
		return &scratchOut;
	}
	if (val.isArray() || val.isObject()) {
		if (!jsonContainsDollar(val)) return &val;
		scratchOut = substituteVarsInternal(val, scopeVars, 0);
		return &scratchOut;
	}
	return &val;
}

Json::Value UIDefRepository::substituteVars(const Json::Value& val, const VarScope& scopeVars) {
	return substituteVarsInternal(val, scopeVars, 0);
}

Json::Value UIDefRepository::substituteVars(const Json::Value& val, const Json::Value& scopeVars) {
	if (!scopeVars.isObject()) return val;
	if (!jsonContainsDollar(val)) return val;
	VarScope sc = jsonToVarScope(scopeVars);
	return substituteVarsInternal(val, sc, 0);
}

std::string UIDefRepository::substituteStringFast(const std::string& s, const VarScope& scopeVars) {
	if (s.find('$') == std::string::npos) return s;
	Json::Value sub = substituteVarsInternal(Json::Value(s), scopeVars, 0);
	return sub.isString() ? sub.asString() : s;
}

bool UIDefRepository::evaluateCondition(const Json::Value& exprVal, const VarScope& scopeVars) {
	if (exprVal.isBool()) return exprVal.asBool();
	if (exprVal.isNumeric()) return exprVal.asDouble() != 0.0;
	if (!exprVal.isString()) return false;
	const char* cs = exprVal.asCString();
	if (!cs || cs[0] == '\0') return false;
	// Ultra-fast path for single pure "$var" condition (most common case!)
	size_t len = std::strlen(cs);
	if (isPureVarName(cs, len)) {
		std::string curKey(cs, len);
		for (int hop = 0; hop < 8; ++hop) {
			const Json::Value* val = scopeVars.find(curKey);
			if (!val) return false;
			if (val->isBool()) return val->asBool();
			if (val->isString()) {
				const char* vcs = val->asCString();
				size_t vlen = vcs ? std::strlen(vcs) : 0;
				if (isPureVarName(vcs, vlen) && std::strcmp(vcs, curKey.c_str()) != 0) {
					curKey.assign(vcs, vlen);
					continue;
				}
				if (vlen >= 2 && vcs[0] == '(' && vcs[vlen - 1] == ')') {
					ExprParser nested(std::string(vcs, vlen), scopeVars);
					return nested.parseOr();
				}
			}
			return valueAsTruthy(*val);
		}
		return false;
	}
	ExprParser parser(std::string(cs, len), scopeVars);
	return parser.parseOr();
}

bool UIDefRepository::evaluateCondition(const Json::Value& exprVal, const Json::Value& scopeVars) {
	if (exprVal.isBool()) return exprVal.asBool();
	if (exprVal.isNumeric()) return exprVal.asDouble() != 0.0;
	if (!exprVal.isString()) return false;
	VarScope sc = jsonToVarScope(scopeVars);
	return evaluateCondition(exprVal, sc);
}

bool UIDefRepository::resolveDefFast(
	const std::string& defRef,
	const std::string& currentNs,
	const VarScope& parentVars,
	ResolvedDef& outResolved,
	VarScope& outScopeVars,
	std::string& outDefNs,
	const PreparsedObject* inlineParsed,
	const Json::Value* inlineRaw,
	int depth) const {
	if (depth > 24) return false;

	// Lazy lookup scope: only materialized if defRef or any inherited baseRef contains '$'!
	bool lookupInit = false;
	VarScope lookupVars;
	lookupVars.parent = &parentVars;
	auto initLookupVars = [&](const std::vector<std::pair<std::string, const RawDefEntry*>>& soFar) {
		if (lookupInit) return;
		lookupInit = true;
		bool anyDollar = false;
		if (inlineParsed) {
			collectPreparsedVarsForLookup(*inlineParsed, lookupVars, true, anyDollar);
		} else if (inlineRaw && inlineRaw->isObject()) {
			collectRawVarsToScope(*inlineRaw, lookupVars, true, anyDollar);
		}
		if (anyDollar) resolveLocalVarChains(lookupVars);
		for (const auto& item : soFar) {
			bool hopDollar = false;
			collectPreparsedVarsForLookup(item.second->parsed, lookupVars, false, hopDollar);
			if (hopDollar) resolveLocalVarChains(lookupVars);
		}
	};

	std::vector<std::pair<std::string, const RawDefEntry*>> chain;
	chain.reserve(6);

	std::string curRef = defRef;
	std::string curNs = currentNs;
	int hop = 0;
	while (!curRef.empty() && hop < 24) {
		++hop;
		if (curRef.find('$') != std::string::npos) {
			initLookupVars(chain);
			curRef = substituteStringFast(curRef, lookupVars);
		}
		if (!curRef.empty() && curRef[0] == '@') curRef.erase(0, 1);

		std::string ns, defName;
		splitNamespaceDef(curRef, curNs, ns, defName);
		const RawDefEntry* entry = findDefEntry(ns, defName);
		if (!entry) break;

		chain.emplace_back(ns, entry);
		if (entry->baseHasDollar && !lookupInit) {
			initLookupVars(chain);
		} else if (lookupInit) {
			bool hopDollar = false;
			collectPreparsedVarsForLookup(entry->parsed, lookupVars, false, hopDollar);
			if (hopDollar) resolveLocalVarChains(lookupVars);
		}
		curNs = ns;
		curRef = entry->baseRef;
	}

	if (!defRef.empty() && chain.empty()) {
		return false;
	}

	std::reverse(chain.begin(), chain.end()); // baseMost -> ... -> mostDerived

	// Step 1: Build parent-linked variable scope (ZERO copies of parentVars!)
	outScopeVars.parent = &parentVars;
	outScopeVars.local.clear();
	bool anyLocalDollar = false;

	// 1a. Explicit non-default vars from base -> derived -> inlineOverrides
	for (const auto& node : chain) {
		for (const auto& va : node.second->parsed.explicitVars) {
			if (va.isSelfPassthrough) continue;
			outScopeVars.local[va.cleanKey] = *va.value;
			if (va.hasDollar) anyLocalDollar = true;
		}
	}
	if (inlineParsed) {
		for (const auto& va : inlineParsed->explicitVars) {
			if (va.isSelfPassthrough) continue;
			outScopeVars.local[va.cleanKey] = *va.value;
			if (va.hasDollar) anyLocalDollar = true;
		}
	} else if (inlineRaw && inlineRaw->isObject()) {
		for (const auto& key : inlineRaw->getMemberNames()) {
			if (key.empty() || key[0] != '$') continue;
			bool isDefault = false;
			std::string cleanKey = stripDefaultSuffix(key, isDefault);
			if (!isDefault) {
				const Json::Value& v = (*inlineRaw)[key];
				if (v.isString() && v.asString() == cleanKey) continue;
				outScopeVars.local[cleanKey] = v;
				if (jsonContainsDollar(v)) anyLocalDollar = true;
			}
		}
	}

	// 1b. |default vars from inlineOverrides -> derived -> base (only if not yet defined)
	if (inlineParsed) {
		for (const auto& va : inlineParsed->defaultVars) {
			if (!outScopeVars.has(va.cleanKey)) {
				outScopeVars.local[va.cleanKey] = *va.value;
				if (va.hasDollar) anyLocalDollar = true;
			}
		}
	} else if (inlineRaw && inlineRaw->isObject()) {
		for (const auto& key : inlineRaw->getMemberNames()) {
			if (key.empty() || key[0] != '$') continue;
			bool isDefault = false;
			std::string cleanKey = stripDefaultSuffix(key, isDefault);
			if (isDefault && !outScopeVars.has(cleanKey)) {
				const Json::Value& v = (*inlineRaw)[key];
				outScopeVars.local[cleanKey] = v;
				if (jsonContainsDollar(v)) anyLocalDollar = true;
			}
		}
	}
	for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
		for (const auto& va : it->second->parsed.defaultVars) {
			if (!outScopeVars.has(va.cleanKey)) {
				outScopeVars.local[va.cleanKey] = *va.value;
				if (va.hasDollar) anyLocalDollar = true;
			}
		}
	}

	if (anyLocalDollar) {
		resolveLocalVarChains(outScopeVars);
	}

	// Step 2: Zero-copy property merge & conditional "variables[]" evaluation
	outResolved.props.clear();
	outResolved.ownedStorage.clear();
	outResolved.preparsedControls = nullptr;
	outResolved.controlsOriginNs.clear();

	bool anyCondVarsApplied = false;
	for (const auto& node : chain) {
		const PreparsedObject& po = node.second->parsed;
		mergePreparsedProps(outResolved, po);
		if (po.hasConditionalVars && po.conditionalVars) {
			applyConditionalVariablesFast(*po.conditionalVars, node.first, outScopeVars, outResolved);
			anyCondVarsApplied = true;
		}
	}
	if (inlineParsed) {
		mergePreparsedProps(outResolved, *inlineParsed);
		if (inlineParsed->hasConditionalVars && inlineParsed->conditionalVars) {
			applyConditionalVariablesFast(*inlineParsed->conditionalVars, inlineParsed->originNs, outScopeVars, outResolved);
			anyCondVarsApplied = true;
		}
	} else if (inlineRaw && inlineRaw->isObject()) {
		std::string inlineNs = currentNs;
		if (inlineRaw->isMember("__def_ns") && (*inlineRaw)["__def_ns"].isString()) {
			inlineNs = (*inlineRaw)["__def_ns"].asString();
		}
		mergeRawObjectProps(outResolved, *inlineRaw, inlineNs);
		if (inlineRaw->isMember("variables")) {
			applyConditionalVariablesFast((*inlineRaw)["variables"], inlineNs, outScopeVars, outResolved);
			anyCondVarsApplied = true;
		}
	}

	if (anyCondVarsApplied && !outScopeVars.local.empty()) {
		resolveLocalVarChains(outScopeVars);
	}

	outDefNs = !chain.empty() ? chain.back().first : currentNs;
	return true;
}

bool UIDefRepository::resolveDef(
	const std::string& defRef,
	const std::string& currentNs,
	const Json::Value& parentVars,
	Json::Value& outResolvedDef,
	Json::Value& outScopeVars,
	std::string& outDefNs,
	const Json::Value* inlineOverrides,
	int depth) const {
	VarScope pScope = jsonToVarScope(parentVars);
	ResolvedDef res;
	VarScope outSc;
	if (!resolveDefFast(defRef, currentNs, pScope, res, outSc, outDefNs, nullptr, inlineOverrides, depth)) {
		return false;
	}
	outResolvedDef = Json::Value(Json::objectValue);
	for (const auto& kv : res.props) {
		outResolvedDef[kv.first] = *kv.second;
	}
	if (res.preparsedControls) {
		Json::Value arr(Json::arrayValue);
		for (const auto& ch : *res.preparsedControls) {
			Json::Value entry(Json::objectValue);
			std::string key = ch.templateRef.empty() ? ch.childName : (ch.childName + "@" + ch.templateRef);
			Json::Value body = ch.rawBody ? *ch.rawBody : Json::Value(Json::objectValue);
			if (!ch.originNs.empty() && !body.isMember("__def_ns")) {
				body["__def_ns"] = ch.originNs;
			}
			entry[key] = std::move(body);
			arr.append(std::move(entry));
		}
		outResolvedDef["controls"] = std::move(arr);
	}
	outScopeVars = Json::Value(Json::objectValue);
	auto flat = outSc.flatten();
	for (const auto& kv : flat->local) {
		outScopeVars[kv.first] = kv.second;
	}
	return true;
}

Json::Value UIDefRepository::createGlobalVars(const Options* opts, bool isPreGame) {
	// Matches ScreenChooser::createGlobalVars() (010656e4) in reference/1.0.2.1/libminecraftpe.so
	const bool isDesktop = opts ? (opts->getUIProfile() == 0) : false;
	const bool isPocket = !isDesktop;

	Json::Value g(Json::objectValue);
	g["$game_pad"] = false;
	g["$mouse"] = true;
	g["$touch"] = false; // Unified PC mouse+keyboard UX requested by user
	g["$trial"] = false;
	g["$win10_edition"] = false;
	g["$osx_edition"] = false;
	g["$pocket_edition"] = true;
	g["$education_edition"] = false;
	g["$world_archive_support"] = false;
	g["$desktop_screen"] = isDesktop;
	g["$pocket_screen"] = isPocket;
	g["$is_holographic"] = false;
	g["$gear_vr"] = false;
	g["$is_living_room_mode"] = false;
	g["$is_reality_mode"] = false;
	g["$realms_beta"] = false;
	g["$fire_tv"] = false;
	g["$image_picking_not_supported"] = false;
	g["$pre_release"] = false;
	g["$is_mobile_vr"] = false;
	g["$is_xboxlive_enabled"] = true;
	g["$device_must_be_removed_for_xbl_signin"] = false;
	g["$is_publish"] = true;
	g["$is_pregame"] = isPreGame;
	g["$use_mouse"] = true;
	return g;
}

} // namespace ui1021
