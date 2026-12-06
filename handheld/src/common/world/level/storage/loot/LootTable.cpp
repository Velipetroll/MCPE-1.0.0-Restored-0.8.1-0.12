/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/storage/loot/LootTable.h"
#include "world/level/storage/loot/LootTableManager.h"
#include "world/item/Item.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Random.h"
#include <algorithm>
#include <cmath>

namespace {
LootIntRange parseIntRange(const Json::Value& val, int defaultVal) {
	LootIntRange r;
	if (val.isNumeric()) {
		r.minVal = r.maxVal = val.asInt();
	} else if (val.isObject()) {
		r.minVal = val.get("min", defaultVal).asInt();
		r.maxVal = val.get("max", r.minVal).asInt();
	} else {
		r.minVal = r.maxVal = defaultVal;
	}
	if (r.maxVal < r.minVal) std::swap(r.minVal, r.maxVal);
	return r;
}

const Item* getSmeltedEquivalent(const Item* raw) {
	if (!raw) return nullptr;
	if (raw == Item::mBeef_raw) return Item::mBeef_cooked;
	if (raw == Item::mChicken_raw) return Item::mChicken_cooked;
	if (raw == Item::mMutton_raw) return Item::mMutton_cooked;
	if (raw == Item::mPorkChop_raw) return Item::mPorkChop_cooked;
	if (raw == Item::mRabbitRaw) return Item::mRabbitCooked;
	if (raw == Item::mFish_raw_cod) return Item::mFish_cooked_cod;
	if (raw == Item::mFish_raw_salmon) return Item::mFish_cooked_salmon;
	if (raw == Item::mPotato) return Item::mPotatoBaked;
	return nullptr;
}
} // namespace

int LootIntRange::roll(Random& rng) const {
	if (maxVal <= minVal) return minVal;
	return minVal + rng.nextInt(maxVal - minVal + 1);
}

LootCondition LootCondition::parse(const Json::Value& obj) {
	LootCondition c;
	if (!obj.isObject()) return c;
	std::string cond = obj.get("condition", "").asString();
	if (cond == "killed_by_player" || cond == "minecraft:killed_by_player") {
		c.type = Type::KilledByPlayer;
	} else if (cond == "random_chance_with_looting" || cond == "minecraft:random_chance_with_looting") {
		c.type = Type::RandomChanceWithLooting;
		c.chance = obj.get("chance", 1.0f).asFloat();
		c.lootingMultiplier = obj.get("looting_multiplier", 0.0f).asFloat();
	} else if (cond == "entity_properties" || cond == "minecraft:entity_properties") {
		c.type = Type::EntityPropertiesOnFire;
		if (obj.isMember("properties") && obj["properties"].isObject()) {
			c.requireOnFire = obj["properties"].get("on_fire", false).asBool();
		}
	} else if (cond == "random_difficulty_chance" || cond == "minecraft:random_difficulty_chance") {
		c.type = Type::RandomDifficultyChance;
		c.defaultChance = obj.get("default_chance", 1.0f).asFloat();
		c.difficultyChances[0] = obj.get("peaceful", c.defaultChance).asFloat();
		c.difficultyChances[1] = obj.get("easy", c.defaultChance).asFloat();
		c.difficultyChances[2] = obj.get("normal", c.defaultChance).asFloat();
		c.difficultyChances[3] = obj.get("hard", c.defaultChance).asFloat();
	} else if (cond == "random_regional_difficulty_chance" || cond == "minecraft:random_regional_difficulty_chance") {
		c.type = Type::RandomRegionalDifficultyChance;
		c.maxChance = obj.get("max_chance", 1.0f).asFloat();
	}
	return c;
}

bool LootCondition::passes(Random& rng, const LootTableContext& ctx) const {
	switch (type) {
	case Type::KilledByPlayer:
		return ctx.killedByPlayer;
	case Type::RandomChanceWithLooting: {
		float prob = chance + lootingMultiplier * static_cast<float>(ctx.lootingLevel);
		return rng.nextFloat() < prob;
	}
	case Type::EntityPropertiesOnFire:
		return !requireOnFire || ctx.onFire;
	case Type::RandomDifficultyChance: {
		int d = std::clamp(ctx.difficulty, 0, 3);
		return rng.nextFloat() < difficultyChances[d];
	}
	case Type::RandomRegionalDifficultyChance:
		return rng.nextFloat() < (maxChance * ctx.regionalDifficulty);
	case Type::Unknown:
	default:
		return true;
	}
}

LootFunction LootFunction::parse(const Json::Value& obj) {
	LootFunction fn;
	if (!obj.isObject()) return fn;
	std::string fname = obj.get("function", "").asString();
	if (fname == "set_count" || fname == "minecraft:set_count") {
		fn.type = Type::SetCount;
		fn.range = parseIntRange(obj["count"], 1);
	} else if (fname == "set_data" || fname == "minecraft:set_data") {
		fn.type = Type::SetData;
		fn.range = parseIntRange(obj["data"], 0);
	} else if (fname == "minecraft:set_data_from_color_index" || fname == "set_data_from_color_index") {
		fn.type = Type::SetDataFromColorIndex;
	} else if (fname == "looting_enchant" || fname == "minecraft:looting_enchant") {
		fn.type = Type::LootingEnchant;
		fn.range = parseIntRange(obj["count"], 0);
		if (obj.isMember("limit") && obj["limit"].isNumeric()) {
			fn.limit = obj["limit"].asInt();
		}
	} else if (fname == "furnace_smelt" || fname == "minecraft:furnace_smelt") {
		fn.type = Type::FurnaceSmelt;
	} else if (fname == "enchant_random_gear" || fname == "minecraft:enchant_random_gear") {
		fn.type = Type::EnchantRandomGear;
		fn.chance = obj.get("chance", 0.25f).asFloat();
	}

	if (obj.isMember("conditions") && obj["conditions"].isArray()) {
		for (Json::ArrayIndex i = 0; i < obj["conditions"].size(); ++i) {
			fn.conditions.push_back(LootCondition::parse(obj["conditions"][i]));
		}
	}
	return fn;
}

void LootFunction::apply(ItemInstance& item, Random& rng, const LootTableContext& ctx) const {
	for (const LootCondition& cond : conditions) {
		if (!cond.passes(rng, ctx)) {
			return;
		}
	}

	switch (type) {
	case Type::SetCount: {
		int cnt = std::max(0, range.roll(rng));
		item.forceSetCount(static_cast<byte>(std::min(cnt, static_cast<int>(item.getMaxStackSize()))));
		break;
	}
	case Type::SetData:
		item.setAuxValue(static_cast<short>(range.roll(rng)));
		break;
	case Type::SetDataFromColorIndex:
		item.setAuxValue(static_cast<short>(ctx.colorIndex));
		break;
	case Type::LootingEnchant: {
		if (ctx.lootingLevel > 0) {
			int addPerLvl = range.roll(rng);
			int total = static_cast<int>(item.getStackSize()) + addPerLvl * ctx.lootingLevel;
			if (limit >= 0) {
				total = std::min(total, limit);
			}
			total = std::clamp(total, 0, static_cast<int>(item.getMaxStackSize()));
			item.forceSetCount(static_cast<byte>(total));
		}
		break;
	}
	case Type::FurnaceSmelt: {
		if (const Item* cooked = getSmeltedEquivalent(item.getItem())) {
			item = ItemInstance(cooked, item.getStackSize(), item.getAuxValue());
		}
		break;
	}
	case Type::EnchantRandomGear: {
		if (rng.nextFloat() < chance && !item.isNull()) {
			Unique<CompoundTag> ud = item.hasUserData() ? item.getUserData()->clone() : make_unique<CompoundTag>();
			auto enchList = make_unique<ListTag>();
			auto enchTag = make_unique<CompoundTag>();
			enchTag->putShort("id", 0);
			enchTag->putShort("lvl", 1);
			enchList->add(std::move(enchTag));
			ud->put(ItemInstance::TAG_ENCHANTS, std::move(enchList));
			item.setUserData(std::move(ud));
		}
		break;
	}
	case Type::Unknown:
	default:
		break;
	}
}

LootEntry LootEntry::parse(const Json::Value& obj) {
	LootEntry e;
	if (!obj.isObject()) return e;
	std::string typeStr = obj.get("type", "empty").asString();
	if (typeStr == "item") e.type = Type::Item;
	else if (typeStr == "loot_table") e.type = Type::LootTableRef;
	else e.type = Type::Empty;

	e.name = obj.get("name", "").asString();
	e.weight = std::max(1, obj.get("weight", 1).asInt());
	e.quality = obj.get("quality", 0).asInt();

	if (obj.isMember("conditions") && obj["conditions"].isArray()) {
		for (Json::ArrayIndex i = 0; i < obj["conditions"].size(); ++i) {
			e.conditions.push_back(LootCondition::parse(obj["conditions"][i]));
		}
	}
	if (obj.isMember("functions") && obj["functions"].isArray()) {
		for (Json::ArrayIndex i = 0; i < obj["functions"].size(); ++i) {
			e.functions.push_back(LootFunction::parse(obj["functions"][i]));
		}
	}
	return e;
}

LootPool LootPool::parse(const Json::Value& obj) {
	LootPool p;
	if (!obj.isObject()) return p;
	p.rolls = parseIntRange(obj["rolls"], 1);

	if (obj.isMember("tiers") && obj["tiers"].isObject()) {
		const Json::Value& t = obj["tiers"];
		p.hasTiers = true;
		p.tierInitialRange = std::max(1, t.get("initial_range", 1).asInt());
		p.tierBonusRolls = std::max(0, t.get("bonus_rolls", 0).asInt());
		p.tierBonusChance = t.get("bonus_chance", 0.0f).asFloat();
	}

	if (obj.isMember("conditions") && obj["conditions"].isArray()) {
		for (Json::ArrayIndex i = 0; i < obj["conditions"].size(); ++i) {
			p.conditions.push_back(LootCondition::parse(obj["conditions"][i]));
		}
	}
	if (obj.isMember("entries") && obj["entries"].isArray()) {
		for (Json::ArrayIndex i = 0; i < obj["entries"].size(); ++i) {
			p.entries.push_back(LootEntry::parse(obj["entries"][i]));
		}
	}
	return p;
}

bool LootTable::loadFromJson(const Json::Value& root) {
	mPools.clear();
	if (!root.isObject()) {
		return false;
	}
	if (!root.isMember("pools")) {
		return true;
	}
	if (!root["pools"].isArray()) {
		return false;
	}
	for (Json::ArrayIndex i = 0; i < root["pools"].size(); ++i) {
		mPools.push_back(LootPool::parse(root["pools"][i]));
	}
	return true;
}

void LootTable::_generateEntry(const LootEntry& entry,
                               Random& rng,
                               const LootTableContext& ctx,
                               LootTableManager& manager,
                               int depth,
                               std::vector<ItemInstance>& out) const {
	if (entry.type == LootEntry::Type::Empty) {
		return;
	}
	if (entry.type == LootEntry::Type::LootTableRef) {
		if (depth >= 8) return;
		if (const LootTable* sub = manager.getLootTable(entry.name)) {
			std::vector<ItemInstance> subItems = sub->getRandomItems(rng, ctx, manager, depth + 1);
			for (auto& it : subItems) {
				for (const LootFunction& fn : entry.functions) {
					fn.apply(it, rng, ctx);
				}
				if (!it.isNull() && it.getStackSize() > 0) {
					out.push_back(std::move(it));
				}
			}
		}
		return;
	}

	Item* item = Item::lookupByName(entry.name, true);
	if (!item) {
		return;
	}
	ItemInstance inst(item, 1, 0);
	for (const LootFunction& fn : entry.functions) {
		fn.apply(inst, rng, ctx);
	}
	if (!inst.isNull() && inst.getStackSize() > 0) {
		out.push_back(std::move(inst));
	}
}

std::vector<ItemInstance> LootTable::getRandomItems(Random& rng,
                                                    const LootTableContext& ctx,
                                                    LootTableManager& manager,
                                                    int depth) const {
	std::vector<ItemInstance> result;
	if (depth > 8) return result;

	for (const LootPool& pool : mPools) {
		bool poolOk = true;
		for (const LootCondition& cond : pool.conditions) {
			if (!cond.passes(rng, ctx)) {
				poolOk = false;
				break;
			}
		}
		if (!poolOk || pool.entries.empty()) {
			continue;
		}

		if (pool.hasTiers) {
			int idx = rng.nextInt(std::min(pool.tierInitialRange, static_cast<int>(pool.entries.size())));
			for (int b = 0; b < pool.tierBonusRolls; ++b) {
				if (rng.nextFloat() < pool.tierBonusChance) {
					idx = std::min(idx + 1, static_cast<int>(pool.entries.size()) - 1);
				}
			}
			const LootEntry& chosen = pool.entries[static_cast<size_t>(idx)];
			bool entryOk = true;
			for (const LootCondition& cond : chosen.conditions) {
				if (!cond.passes(rng, ctx)) {
					entryOk = false;
					break;
				}
			}
			if (entryOk) {
				_generateEntry(chosen, rng, ctx, manager, depth, result);
			}
			continue;
		}

		int rollCount = std::max(0, pool.rolls.roll(rng));
		for (int r = 0; r < rollCount; ++r) {
			std::vector<const LootEntry*> eligible;
			int totalWeight = 0;
			for (const LootEntry& entry : pool.entries) {
				bool ok = true;
				for (const LootCondition& cond : entry.conditions) {
					if (!cond.passes(rng, ctx)) {
						ok = false;
						break;
					}
				}
				if (ok && entry.weight > 0) {
					eligible.push_back(&entry);
					totalWeight += entry.weight;
				}
			}
			if (eligible.empty() || totalWeight <= 0) {
				continue;
			}
			int pick = rng.nextInt(totalWeight);
			for (const LootEntry* entry : eligible) {
				pick -= entry->weight;
				if (pick < 0) {
					_generateEntry(*entry, rng, ctx, manager, depth, result);
					break;
				}
			}
		}
	}

	return result;
}
