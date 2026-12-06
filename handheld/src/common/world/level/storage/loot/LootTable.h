/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/item/ItemInstance.h"
#include <json/json.h>
#include <string>
#include <vector>

class Random;
class LootTableManager;

struct LootTableContext {
	bool killedByPlayer = false;
	bool onFire = false;
	int lootingLevel = 0;
	int difficulty = 2;
	float regionalDifficulty = 0.5f;
	int colorIndex = 0;
};

struct LootIntRange {
	int minVal = 1;
	int maxVal = 1;

	int roll(Random& rng) const;
};

struct LootCondition {
	enum class Type {
		KilledByPlayer,
		RandomChanceWithLooting,
		EntityPropertiesOnFire,
		RandomDifficultyChance,
		RandomRegionalDifficultyChance,
		Unknown
	};

	Type type = Type::Unknown;
	float chance = 1.0f;
	float lootingMultiplier = 0.0f;
	float difficultyChances[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	float defaultChance = 1.0f;
	float maxChance = 1.0f;
	bool requireOnFire = false;

	bool passes(Random& rng, const LootTableContext& ctx) const;
	static LootCondition parse(const Json::Value& obj);
};

struct LootFunction {
	enum class Type {
		SetCount,
		SetData,
		SetDataFromColorIndex,
		LootingEnchant,
		FurnaceSmelt,
		EnchantRandomGear,
		Unknown
	};

	Type type = Type::Unknown;
	LootIntRange range;
	float chance = 0.25f;
	int limit = -1;
	std::vector<LootCondition> conditions;

	void apply(ItemInstance& item, Random& rng, const LootTableContext& ctx) const;
	static LootFunction parse(const Json::Value& obj);
};

struct LootEntry {
	enum class Type {
		Item,
		LootTableRef,
		Empty
	};

	Type type = Type::Empty;
	std::string name;
	int weight = 1;
	int quality = 0;
	std::vector<LootCondition> conditions;
	std::vector<LootFunction> functions;

	static LootEntry parse(const Json::Value& obj);
};

struct LootPool {
	LootIntRange rolls;
	bool hasTiers = false;
	int tierInitialRange = 1;
	int tierBonusRolls = 0;
	float tierBonusChance = 0.0f;
	std::vector<LootCondition> conditions;
	std::vector<LootEntry> entries;

	static LootPool parse(const Json::Value& obj);
};

class LootTable {
public:
	bool loadFromJson(const Json::Value& root);
	std::vector<ItemInstance> getRandomItems(Random& rng, const LootTableContext& ctx, LootTableManager& manager, int depth = 0) const;

private:
	void _generateEntry(const LootEntry& entry,
	                    Random& rng,
	                    const LootTableContext& ctx,
	                    LootTableManager& manager,
	                    int depth,
	                    std::vector<ItemInstance>& out) const;

	std::vector<LootPool> mPools;
};
