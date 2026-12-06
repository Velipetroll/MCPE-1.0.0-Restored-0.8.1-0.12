#include "locale/Localization.h"
#include <fstream>
#include <sstream>

Localization::Localization(const std::string& fullCode)
	: mCode(fullCode) {}

std::string Localization::getLanguageCode(const std::string& fullCode) {
	size_t us = fullCode.find('_');
	return (us == std::string::npos) ? fullCode : fullCode.substr(0, us);
}

std::string Localization::getRegionCode(const std::string& fullCode) {
	size_t us = fullCode.find('_');
	return (us == std::string::npos) ? std::string() : fullCode.substr(us + 1);
}

std::string Localization::getDisplayName() const {
	auto it = mStrings.find("language.name");
	if (it != mStrings.end() && !it->second.empty()) {
		return it->second;
	}
	return mCode;
}

bool Localization::loadFromFile(const std::string& filePath) {
	std::ifstream f(filePath, std::ios::binary);
	if (!f.is_open()) return false;

	std::string line;
	bool firstLine = true;
	while (std::getline(f, line)) {
		if (firstLine) {
			firstLine = false;
			if (line.size() >= 3 &&
			    static_cast<unsigned char>(line[0]) == 0xEF &&
			    static_cast<unsigned char>(line[1]) == 0xBB &&
			    static_cast<unsigned char>(line[2]) == 0xBF) {
				line.erase(0, 3);
			}
		}
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty() || line[0] == '#') continue;

		// Strip inline comments: first "##" or "\t#"
		size_t c1 = line.find("##");
		size_t c2 = line.find("\t#");
		size_t cut = std::string::npos;
		if (c1 != std::string::npos && c2 != std::string::npos) cut = std::min(c1, c2);
		else if (c1 != std::string::npos) cut = c1;
		else if (c2 != std::string::npos) cut = c2;
		if (cut != std::string::npos) {
			line.resize(cut);
		}
		while (!line.empty() && line.back() == '\t') {
			line.pop_back();
		}
		if (line.empty()) continue;

		size_t eq = line.find('=');
		if (eq == std::string::npos || eq == 0) continue;

		std::string key = line.substr(0, eq);
		std::string val = line.substr(eq + 1);

		// Unescape literal \n if present
		size_t nl = 0;
		while ((nl = val.find("\\n", nl)) != std::string::npos) {
			val.replace(nl, 2, "\n");
			++nl;
		}
		mStrings[std::move(key)] = std::move(val);
	}

	mLoaded = true;
	return true;
}

bool Localization::getStringIdExists(const std::string& id) const {
	if (mStrings.find(id) != mStrings.end()) return true;
	return mFallback ? mFallback->getStringIdExists(id) : false;
}

std::string Localization::replaceTokens(const std::string& pattern, const std::vector<std::string>& params) {
	if (pattern.find('%') == std::string::npos) return pattern;
	std::string out;
	out.reserve(pattern.size() + params.size() * 8);
	size_t seqIdx = 0;
	for (size_t i = 0; i < pattern.size(); ++i) {
		if (pattern[i] != '%' || i + 1 >= pattern.size()) {
			out.push_back(pattern[i]);
			continue;
		}
		char next = pattern[i + 1];
		if (next == '%') {
			out.push_back('%');
			++i;
			continue;
		}
		if (next == 's' || next == 'd') {
			if (seqIdx < params.size()) {
				out += params[seqIdx++];
			} else {
				out.push_back('%');
				out.push_back(next);
			}
			++i;
			continue;
		}
		if (next >= '1' && next <= '9' && i + 3 < pattern.size() &&
		    pattern[i + 2] == '$' && (pattern[i + 3] == 's' || pattern[i + 3] == 'd')) {
			size_t posIdx = static_cast<size_t>(next - '1');
			if (posIdx < params.size()) {
				out += params[posIdx];
			} else {
				out.append(pattern, i, 4);
			}
			i += 3;
			continue;
		}
		out.push_back(pattern[i]);
	}
	return out;
}

bool Localization::get(const std::string& id, std::string& out, const std::vector<std::string>& params) const {
	auto it = mStrings.find(id);
	if (it != mStrings.end()) {
		out = params.empty() ? replaceTokens(it->second, params) : replaceTokens(it->second, params);
		return true;
	}
	if (mFallback) {
		return mFallback->get(id, out, params);
	}
	return false;
}
