/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/storage/loot/LootTableManager.h"
#include "world/entity/data/EntityDefinitionRegistry.h"
#include "Core/Debug/Log.h"
#include "util/StringUtils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

LootTableManager& LootTableManager::getInstance() {
	static LootTableManager instance;
	return instance;
}

std::string LootTableManager::_normalizeKey(const std::string& path) {
	std::string norm = path;
	std::replace(norm.begin(), norm.end(), '\\', '/');
	norm = Util::toLower(norm);
	const std::string prefix = "loot_tables/";
	if (norm.rfind(prefix, 0) != 0) {
		if (norm.rfind("entities/", 0) == 0) {
			norm = prefix + norm;
		}
	}
	return norm;
}

void LootTableManager::init() {
	if (mInitialized) return;
	mInitialized = true;
	mTables.clear();

	std::string root = EntityDefinitionRegistry::resolveBehaviorPackRoot();
	if (root.empty()) {
		LOGI("[LootTableManager] behavior_packs/vanilla not found, 0 loot tables loaded\n");
		return;
	}

	fs::path lootDir = fs::path(root) / "loot_tables" / "entities";
	std::error_code ec;
	if (!fs::exists(lootDir, ec) || !fs::is_directory(lootDir, ec)) {
		LOGI("[LootTableManager] loot_tables/entities dir missing, 0 loaded\n");
		return;
	}

	std::vector<fs::path> files;
	for (const auto& entry : fs::directory_iterator(lootDir, ec)) {
		if (entry.is_regular_file() && entry.path().extension() == ".json") {
			files.push_back(entry.path());
		}
	}
	std::sort(files.begin(), files.end());

	for (const auto& p : files) {
		std::string key = _normalizeKey("loot_tables/entities/" + p.filename().string());
		_loadFile(p.string(), key);
	}
	LOGI("[LootTableManager] Loaded %zu vanilla entity loot tables from %s\n", mTables.size(), lootDir.string().c_str());
}

bool LootTableManager::_loadFile(const std::string& filePath, const std::string& key) {
	std::ifstream ifs(filePath);
	if (!ifs.is_open()) return false;
	std::ostringstream ss;
	ss << ifs.rdbuf();

	std::string clean = EntityDefinitionRegistry::sanitizeJsonString(ss.str());
	Json::Reader reader;
	Json::Value root;
	if (!reader.parse(clean, root) || !root.isObject()) {
		return false;
	}

	LootTable table;
	if (!table.loadFromJson(root)) {
		return false;
	}
	mTables[key] = std::move(table);
	return true;
}

const LootTable* LootTableManager::getLootTable(const std::string& path) const {
	std::string key = _normalizeKey(path);
	auto it = mTables.find(key);
	return (it != mTables.end()) ? &it->second : nullptr;
}
