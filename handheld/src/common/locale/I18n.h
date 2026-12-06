/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/

#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class Localization;

class I18n {
public:
	static void loadLanguages();
	static void chooseLanguage(const std::string& code);
	static void chooseLanguage(const Localization& chosen);

	static std::string get(const std::string& id, const std::vector<std::string>& params);
	static std::string get(const std::string& langString);
	static bool exists(const std::string& id);

	static const std::vector<std::unique_ptr<Localization>>& getSupportedLocales();
	static const Localization* getLocaleFor(const std::string& code);
	static const Localization* getCurrentLanguage();
	static bool languageSupportsHypenSplitting();

	// Converts common UTF-8 Latin characters into CP437 bytes for default8.png font rendering.
	static std::string utf8ToCp437(const std::string& utf8);

private:
	static void _setLanguageSupportsHypenSplitting(const Localization& localization);
	static std::string _resolveTextAssetPath(const std::string& relativePath);

	static const Localization* mCurrentLanguage;
	static std::vector<std::unique_ptr<Localization>> mLanguages;
	static std::unordered_map<std::string, std::vector<std::string>> mFormatDictionary;
	static bool mLanguageSupportsHypenSplitting;
	static bool mLoaded;
};
