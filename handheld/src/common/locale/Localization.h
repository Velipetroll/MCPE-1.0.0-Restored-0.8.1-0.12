#pragma once

#include <string>
#include <unordered_map>
#include <vector>

class Localization {
public:
	explicit Localization(const std::string& fullCode);

	static std::string getLanguageCode(const std::string& fullCode);
	static std::string getRegionCode(const std::string& fullCode);

	const std::string& getFullLanguageCode() const { return mCode; }
	std::string getLanguageCode() const { return getLanguageCode(mCode); }
	std::string getRegionCode() const { return getRegionCode(mCode); }
	std::string getCommaSeperator() const { return ","; }
	std::string getDisplayName() const;

	void setFallback(const Localization* fallback) { mFallback = fallback; }
	bool isLoaded() const { return mLoaded; }
	bool loadFromFile(const std::string& filePath);

	bool getStringIdExists(const std::string& id) const;
	bool get(const std::string& id, std::string& out, const std::vector<std::string>& params) const;

private:
	static std::string replaceTokens(const std::string& pattern, const std::vector<std::string>& params);

	std::string mCode;
	bool mLoaded = false;
	const Localization* mFallback = nullptr;
	std::unordered_map<std::string, std::string> mStrings;
};
