/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/storage/loot/LootTable.h"
#include <string>
#include <unordered_map>

class LootTableManager {
public:
	static LootTableManager& getInstance();

	void init();
	bool isInitialized() const { return mInitialized; }
	size_t getTableCount() const { return mTables.size(); }

	const LootTable* getLootTable(const std::string& path) const;

private:
	LootTableManager() = default;

	bool _loadFile(const std::string& filePath, const std::string& key);
	static std::string _normalizeKey(const std::string& path);

	bool mInitialized = false;
	std::unordered_map<std::string, LootTable> mTables;
};
