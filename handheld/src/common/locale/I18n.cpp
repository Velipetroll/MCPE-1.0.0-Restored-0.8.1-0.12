/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/

#include "common_header.h"

#include "locale/I18n.h"
#include "locale/Localization.h"
#include <json/json.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

const Localization* I18n::mCurrentLanguage = nullptr;
std::vector<std::unique_ptr<Localization>> I18n::mLanguages;
std::unordered_map<std::string, std::vector<std::string>> I18n::mFormatDictionary;
bool I18n::mLanguageSupportsHypenSplitting = true;
bool I18n::mLoaded = false;

std::string I18n::_resolveTextAssetPath(const std::string& relativePath) {
	static const char* kPrefixes[] = {
		"",
		"resource_packs/vanilla/",
		"assets/resource_packs/vanilla/",
		"../assets/resource_packs/vanilla/",
		"../../assets/resource_packs/vanilla/"
	};
	std::error_code ec;
	for (const char* prefix : kPrefixes) {
		std::string cand = std::string(prefix) + relativePath;
		if (std::filesystem::exists(cand, ec) && std::filesystem::is_regular_file(cand, ec)) {
			return cand;
		}
	}
	return {};
}

void I18n::loadLanguages() {
	if (mLoaded) return;
	mLoaded = true;
	mLanguages.clear();
	mCurrentLanguage = nullptr;

	std::vector<std::string> languageCodes;
	std::string listPath = _resolveTextAssetPath("texts/languages.json");
	if (!listPath.empty()) {
		std::ifstream f(listPath, std::ios::binary);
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
			if (reader.parse(doc, root, false) && root.isArray()) {
				for (Json::ArrayIndex i = 0; i < root.size(); ++i) {
					std::string code = root[i].asString();
					if (!code.empty() && std::find(languageCodes.begin(), languageCodes.end(), code) == languageCodes.end()) {
						languageCodes.push_back(std::move(code));
					}
				}
			}
		}
	}
	if (languageCodes.empty()) {
		languageCodes.push_back("en_US");
	}

	const Localization* enUsFallback = nullptr;
	for (const auto& code : languageCodes) {
		auto loc = std::make_unique<Localization>(code);
		std::string langPath = _resolveTextAssetPath("texts/" + code + ".lang");
		if (!langPath.empty()) {
			loc->loadFromFile(langPath);
		}
		if (code == "en_US") {
			enUsFallback = loc.get();
		}
		mLanguages.push_back(std::move(loc));
	}
	if (!enUsFallback && !mLanguages.empty()) {
		enUsFallback = mLanguages[0].get();
	}
	for (auto& loc : mLanguages) {
		if (loc.get() != enUsFallback) {
			loc->setFallback(enUsFallback);
		}
	}
	if (!mLanguages.empty()) {
		chooseLanguage(*mLanguages[0]);
	}
}

void I18n::chooseLanguage(const Localization& chosen) {
	mCurrentLanguage = &chosen;
	_setLanguageSupportsHypenSplitting(chosen);
}

void I18n::chooseLanguage(const std::string& code) {
	if (!mLoaded) loadLanguages();
	const Localization* loc = getLocaleFor(code);
	if (loc) {
		chooseLanguage(*loc);
	}
}

const std::vector<std::unique_ptr<Localization>>& I18n::getSupportedLocales() {
	if (!mLoaded) loadLanguages();
	return mLanguages;
}

const Localization* I18n::getLocaleFor(const std::string& code) {
	if (!mLoaded) loadLanguages();
	for (const auto& lang : mLanguages) {
		if (lang->getFullLanguageCode() == code) {
			return lang.get();
		}
	}
	std::string shortCode = Localization::getLanguageCode(code);
	for (const auto& lang : mLanguages) {
		if (lang->getLanguageCode() == shortCode) {
			return lang.get();
		}
	}
	return mLanguages.empty() ? nullptr : mLanguages[0].get();
}

std::string I18n::get(const std::string& id, const std::vector<std::string>& params) {
	if (!mLoaded) loadLanguages();
	if (mCurrentLanguage) {
		std::string out;
		if (mCurrentLanguage->get(id, out, params)) {
			return out;
		}
	}
	return id;
}

std::string I18n::get(const std::string& langString) {
	std::vector<std::string> params;
	auto it = mFormatDictionary.find(langString);
	if (it != mFormatDictionary.end()) {
		params = it->second;
	}
	return get(langString, params);
}

bool I18n::exists(const std::string& id) {
	if (!mLoaded) loadLanguages();
	return mCurrentLanguage ? mCurrentLanguage->getStringIdExists(id) : false;
}

const Localization* I18n::getCurrentLanguage() {
	if (!mLoaded) loadLanguages();
	return mCurrentLanguage;
}

bool I18n::languageSupportsHypenSplitting() {
	return mLanguageSupportsHypenSplitting;
}

void I18n::_setLanguageSupportsHypenSplitting(const Localization& localization) {
	const std::string& code = localization.getFullLanguageCode();
	mLanguageSupportsHypenSplitting = !(code == "ja_JP" || code == "ko_KR" || code == "zh_CN" || code == "zh_TW");
}

std::string I18n::utf8ToCp437(const std::string& utf8) {
	std::string out;
	out.reserve(utf8.size());
	for (size_t i = 0; i < utf8.size(); ) {
		unsigned char c = static_cast<unsigned char>(utf8[i]);
		if (c < 0x80) {
			out.push_back(static_cast<char>(c));
			++i;
			continue;
		}
		uint32_t cp = 0;
		size_t step = 1;
		if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
			cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3F);
			step = 2;
		} else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
			cp = ((c & 0x0F) << 12) |
			     ((static_cast<unsigned char>(utf8[i + 1]) & 0x3F) << 6) |
			     (static_cast<unsigned char>(utf8[i + 2]) & 0x3F);
			step = 3;
		} else if ((c & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
			step = 4;
		}
		i += step;

		// Preserve section sign (§) as UTF-8 sequence (Font::draw parses 0xC2 0xA7)
		if (cp == 0x00A7) {
			out.push_back(static_cast<char>(0xC2));
			out.push_back(static_cast<char>(0xA7));
			continue;
		}

		// Map common Unicode Latin characters to MCPE default8.png CP437 slots
		unsigned char mapped = 0;
		switch (cp) {
		case 0x00C7: mapped = 0x80; break; // Ç
		case 0x00FC: mapped = 0x81; break; // ü
		case 0x00E9: mapped = 0x82; break; // é
		case 0x00E2: mapped = 0x83; break; // â
		case 0x00E4: mapped = 0x84; break; // ä
		case 0x00E0: mapped = 0x85; break; // à
		case 0x00E5: mapped = 0x86; break; // å
		case 0x00E7: mapped = 0x87; break; // ç
		case 0x00EA: mapped = 0x88; break; // ê
		case 0x00EB: mapped = 0x89; break; // ë
		case 0x00E8: mapped = 0x8A; break; // è
		case 0x00EF: mapped = 0x8B; break; // ï
		case 0x00EE: mapped = 0x8C; break; // î
		case 0x00EC: mapped = 0x8D; break; // ì
		case 0x00C4: mapped = 0x8E; break; // Ä
		case 0x00C5: mapped = 0x8F; break; // Å
		case 0x00C9: mapped = 0x90; break; // É
		case 0x00E6: mapped = 0x91; break; // æ
		case 0x00C6: mapped = 0x92; break; // Æ
		case 0x00F4: mapped = 0x93; break; // ô
		case 0x00F6: mapped = 0x94; break; // ö
		case 0x00F2: mapped = 0x95; break; // ò
		case 0x00FB: mapped = 0x96; break; // û
		case 0x00F9: mapped = 0x97; break; // ù
		case 0x00FF: mapped = 0x98; break; // ÿ
		case 0x00D6: mapped = 0x99; break; // Ö
		case 0x00DC: mapped = 0x9A; break; // Ü
		case 0x00A3: mapped = 0x9C; break; // £
		case 0x00E1: mapped = 0xA0; break; // á
		case 0x00ED: mapped = 0xA1; break; // í
		case 0x00F3: mapped = 0xA2; break; // ó
		case 0x00FA: mapped = 0xA3; break; // ú
		case 0x00F1: mapped = 0xA4; break; // ñ
		case 0x00D1: mapped = 0xA5; break; // Ñ
		case 0x00AA: mapped = 0xA6; break; // ª
		case 0x00BA: mapped = 0xA7; break; // º
		case 0x00BF: mapped = 0xA8; break; // ¿
		case 0x00A1: mapped = 0xAD; break; // ¡
		case 0x00AB: mapped = 0xAE; break; // «
		case 0x00BB: mapped = 0xAF; break; // »
		case 0x00DF: mapped = 0xE1; break; // ß
		case 0x00B0: mapped = 0xF8; break; // °
		// ASCII fallbacks for uppercase accented Latin letters not in CP437
		case 0x00C1: case 0x00C0: case 0x00C2: case 0x00C3: mapped = 'A'; break;
		case 0x00C8: case 0x00CA: case 0x00CB: mapped = 'E'; break;
		case 0x00CD: case 0x00CC: case 0x00CE: case 0x00CF: mapped = 'I'; break;
		case 0x00D3: case 0x00D2: case 0x00D4: case 0x00D5: mapped = 'O'; break;
		case 0x00DA: case 0x00D9: case 0x00DB: mapped = 'U'; break;
		case 0x00E3: mapped = 'a'; break;
		case 0x00F5: mapped = 'o'; break;
		case 0x00A9: mapped = 0x1A; break; // © (Mojang glyph in default8.png)
		case 0x2013: case 0x2014: mapped = '-'; break;
		case 0x2018: case 0x2019: mapped = '\''; break;
		case 0x201C: case 0x201D: mapped = '"'; break;
		case 0x2026: out += "..."; continue;
		default: mapped = '?'; break;
		}
		out.push_back(static_cast<char>(mapped));
	}
	return out;
}
