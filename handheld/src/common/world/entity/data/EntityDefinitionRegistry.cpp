/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/data/EntityDefinitionRegistry.h"
#include "Core/Debug/Log.h"
#include "util/Random.h"
#include "util/StringUtils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {
void readStringList(const Json::Value& arr, std::vector<std::string>& out) {
	if (arr.isString()) {
		out.push_back(arr.asString());
		return;
	}
	if (!arr.isArray()) return;
	for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
		if (arr[i].isString()) {
			out.push_back(arr[i].asString());
		}
	}
}

void mergeComponentSet(EntityComponentSet& dst, const EntityComponentSet& src) {
	if (!src.identifier.empty()) dst.identifier = src.identifier;
	if (!src.typeFamilies.empty()) dst.typeFamilies = src.typeFamilies;
	if (src.hasHealth) {
		dst.hasHealth = true;
		dst.healthValue = src.healthValue;
		dst.healthMax = src.healthMax;
	}
	if (src.hasMovement) {
		dst.hasMovement = true;
		dst.movementSpeed = src.movementSpeed;
		dst.movementMax = src.movementMax;
	}
	if (src.hasAttack) {
		dst.hasAttack = true;
		dst.attackDamage = src.attackDamage;
		dst.attackDamageMin = src.attackDamageMin;
		dst.attackDamageMax = src.attackDamageMax;
	}
	if (src.hasCollisionBox) {
		dst.hasCollisionBox = true;
		dst.width = src.width;
		dst.height = src.height;
	}
	if (src.hasScale) {
		dst.hasScale = true;
		dst.scale = src.scale;
	}
	if (src.isBaby) dst.isBaby = true;
	if (src.isSaddled) dst.isSaddled = true;
	if (src.isCharged) dst.isCharged = true;
	if (src.isTamed) dst.isTamed = true;
	if (src.isSheared) dst.isSheared = true;
	if (src.burnsInDaylight) dst.burnsInDaylight = true;
	if (src.hasBreathable) {
		dst.hasBreathable = true;
		dst.totalSupply = src.totalSupply;
		dst.suffocateTime = src.suffocateTime;
		dst.breathesWater = src.breathesWater;
		dst.breathesAir = src.breathesAir;
	}
	if (!src.lootTable.empty()) dst.lootTable = src.lootTable;
	if (!src.equipmentTable.empty()) dst.equipmentTable = src.equipmentTable;
	if (!src.breedItems.empty()) dst.breedItems = src.breedItems;
	if (!src.tameItems.empty()) dst.tameItems = src.tameItems;
	if (src.tameProbability != 0.33f) dst.tameProbability = src.tameProbability;
	if (src.ageableDuration != 1200) dst.ageableDuration = src.ageableDuration;
	if (!src.ageableFeedItems.empty()) dst.ageableFeedItems = src.ageableFeedItems;
	if (src.hasExplode) {
		dst.hasExplode = true;
		dst.fuseLength = src.fuseLength;
		dst.explodePower = src.explodePower;
		dst.causesFire = src.causesFire;
	}
	if (src.hasLeashable) {
		dst.hasLeashable = true;
		dst.leashSoftDist = src.leashSoftDist;
		dst.leashHardDist = src.leashHardDist;
		dst.leashMaxDist = src.leashMaxDist;
	}
	if (src.hasRideable) {
		dst.hasRideable = true;
		dst.seatCount = src.seatCount;
		dst.seatOffset = src.seatOffset;
	}
	for (const EnvironmentSensorRule& es : src.environmentSensors) {
		dst.environmentSensors.push_back(es);
	}
	if (!src.onTargetAcquiredEvent.empty()) dst.onTargetAcquiredEvent = src.onTargetAcquiredEvent;
	if (!src.onTargetEscapeEvent.empty()) dst.onTargetEscapeEvent = src.onTargetEscapeEvent;
	if (!src.onHurtByPlayerEvent.empty()) dst.onHurtByPlayerEvent = src.onHurtByPlayerEvent;
	if (!src.onFriendlyAngerEvent.empty()) dst.onFriendlyAngerEvent = src.onFriendlyAngerEvent;
	if (src.hasAngry) {
		dst.hasAngry = true;
		dst.angryDuration = src.angryDuration;
		dst.broadcastAnger = src.broadcastAnger;
		dst.broadcastRange = src.broadcastRange;
		dst.calmEvent = src.calmEvent;
	}
	for (const GoalDefinition& g : src.goals) {
		dst.goals.push_back(g);
	}
}
} // namespace

EntityDefinitionRegistry& EntityDefinitionRegistry::getInstance() {
	static EntityDefinitionRegistry instance;
	return instance;
}

std::string EntityDefinitionRegistry::sanitizeJsonString(const std::string& raw) {
	std::string noComments;
	noComments.reserve(raw.size());
	bool inString = false;
	bool escape = false;
	const size_t n = raw.size();
	for (size_t i = 0; i < n; ++i) {
		char c = raw[i];
		if (inString) {
			noComments.push_back(c);
			if (escape) {
				escape = false;
			} else if (c == '\\') {
				escape = true;
			} else if (c == '"') {
				inString = false;
			}
			continue;
		}
		if (c == '"') {
			inString = true;
			noComments.push_back(c);
			continue;
		}
		if (c == '/' && i + 1 < n && raw[i + 1] == '/') {
			i += 2;
			while (i < n && raw[i] != '\n') ++i;
			if (i < n) noComments.push_back('\n');
			continue;
		}
		if (c == '/' && i + 1 < n && raw[i + 1] == '*') {
			i += 2;
			while (i + 1 < n && !(raw[i] == '*' && raw[i + 1] == '/')) {
				if (raw[i] == '\n') noComments.push_back('\n');
				++i;
			}
			++i;
			continue;
		}
		noComments.push_back(c);
	}

	std::string out;
	out.reserve(noComments.size());
	inString = false;
	escape = false;
	for (size_t i = 0; i < noComments.size(); ++i) {
		char c = noComments[i];
		if (inString) {
			out.push_back(c);
			if (escape) {
				escape = false;
			} else if (c == '\\') {
				escape = true;
			} else if (c == '"') {
				inString = false;
			}
			continue;
		}
		if (c == '"') {
			inString = true;
			out.push_back(c);
			continue;
		}
		if (c == ',') {
			size_t j = i + 1;
			while (j < noComments.size() &&
			       (noComments[j] == ' ' || noComments[j] == '\t' || noComments[j] == '\r' || noComments[j] == '\n')) {
				++j;
			}
			if (j < noComments.size() && (noComments[j] == '}' || noComments[j] == ']')) {
				continue;
			}
		}
		out.push_back(c);
	}
	return out;
}

std::string EntityDefinitionRegistry::resolveBehaviorPackRoot() {
	static const char* kCandidates[] = {
		"./behavior_packs/vanilla/",
		"../assets/behavior_packs/vanilla/",
		"assets/behavior_packs/vanilla/"
	};
	for (const char* path : kCandidates) {
		std::error_code ec;
		if (fs::exists(path, ec) && fs::is_directory(path, ec)) {
			return path;
		}
	}
	return {};
}

std::string EntityDefinitionRegistry::canonicalIdForType(EntityType type) {
	switch (type) {
	case EntityType::PigZombie:      return "minecraft:pig_zombie";
	case EntityType::MushroomCow:    return "minecraft:mushroomcow";
	case EntityType::LavaSlime:      return "minecraft:magmacube";
	case EntityType::SnowGolem:      return "minecraft:snowgolem";
	case EntityType::IronGolem:      return "minecraft:irongolem";
	case EntityType::CaveSpider:     return "minecraft:cavespider";
	case EntityType::WitherSkeleton: return "minecraft:skeleton.wither";
	case EntityType::Stray:          return "minecraft:skeleton.stray";
	case EntityType::ZombieVillager: return "minecraft:zombie_villager";
	case EntityType::PolarBear:      return "minecraft:polarbear";
	case EntityType::SkeletonHorse:  return "minecraft:skeletonhorse";
	case EntityType::ZombieHorse:    return "minecraft:zombiehorse";
	case EntityType::EnderMan:       return "minecraft:enderman";
	case EntityType::ElderGuardian:  return "minecraft:guardian.elder";
	case EntityType::WitherBoss:     return "minecraft:wither.boss";
	case EntityType::Dragon:         return "minecraft:dragon";
	default:
		break;
	}
	std::string s = EntityTypeToString(type, EntityTypeNamespaceRules::ReturnWithNamespace);
	return Util::toLower(s);
}

EntityType EntityDefinitionRegistry::entityTypeForCanonicalId(const std::string& id) {
	std::string lower = Util::toLower(id);
	if (lower == "minecraft:pig_zombie" || lower == "pig_zombie" || lower == "minecraft:zombie_pigman" || lower == "zombie_pigman") return EntityType::PigZombie;
	if (lower == "minecraft:mushroomcow" || lower == "mushroomcow" || lower == "minecraft:mooshroom" || lower == "mooshroom") return EntityType::MushroomCow;
	if (lower == "minecraft:magmacube" || lower == "magmacube" || lower == "minecraft:magma_cube" || lower == "magma_cube") return EntityType::LavaSlime;
	if (lower == "minecraft:snowgolem" || lower == "snowgolem" || lower == "minecraft:snow_golem" || lower == "snow_golem") return EntityType::SnowGolem;
	if (lower == "minecraft:irongolem" || lower == "irongolem" || lower == "minecraft:iron_golem" || lower == "iron_golem") return EntityType::IronGolem;
	if (lower == "minecraft:cavespider" || lower == "cavespider" || lower == "minecraft:cave_spider" || lower == "cave_spider") return EntityType::CaveSpider;
	if (lower == "minecraft:skeleton.wither" || lower == "minecraft:wither_skeleton" || lower == "wither_skeleton") return EntityType::WitherSkeleton;
	if (lower == "minecraft:skeleton.stray" || lower == "minecraft:stray" || lower == "stray") return EntityType::Stray;
	if (lower == "minecraft:zombie_villager" || lower == "zombie_villager") return EntityType::ZombieVillager;
	if (lower == "minecraft:polarbear" || lower == "polarbear" || lower == "minecraft:polar_bear" || lower == "polar_bear") return EntityType::PolarBear;
	if (lower == "minecraft:skeletonhorse" || lower == "skeletonhorse" || lower == "minecraft:skeleton_horse" || lower == "skeleton_horse") return EntityType::SkeletonHorse;
	if (lower == "minecraft:zombiehorse" || lower == "zombiehorse" || lower == "minecraft:zombie_horse" || lower == "zombie_horse") return EntityType::ZombieHorse;
	if (lower == "minecraft:enderman" || lower == "enderman") return EntityType::EnderMan;
	if (lower == "minecraft:guardian.elder" || lower == "minecraft:elder_guardian" || lower == "elder_guardian") return EntityType::ElderGuardian;
	if (lower == "minecraft:wither.boss" || lower == "minecraft:wither" || lower == "wither") return EntityType::WitherBoss;
	if (lower == "minecraft:dragon" || lower == "minecraft:ender_dragon" || lower == "ender_dragon") return EntityType::Dragon;
	return EntityTypeFromString(lower);
}

void EntityDefinitionRegistry::init() {
	if (mInitialized) return;
	mInitialized = true;
	mDefinitions.clear();

	std::string root = resolveBehaviorPackRoot();
	if (root.empty()) {
		LOGI("[EntityDefinitionRegistry] behavior_packs/vanilla not found, 0 entity definitions loaded\n");
		return;
	}

	fs::path entitiesDir = fs::path(root) / "entities";
	std::error_code ec;
	if (!fs::exists(entitiesDir, ec) || !fs::is_directory(entitiesDir, ec)) {
		LOGI("[EntityDefinitionRegistry] entities dir missing, 0 loaded\n");
		return;
	}

	std::vector<fs::path> files;
	for (const auto& entry : fs::directory_iterator(entitiesDir, ec)) {
		if (entry.is_regular_file() && entry.path().extension() == ".json") {
			files.push_back(entry.path());
		}
	}
	std::sort(files.begin(), files.end());

	for (const auto& p : files) {
		_loadFile(p.string());
	}
	LOGI("[EntityDefinitionRegistry] Loaded %zu vanilla entity definitions from %s\n", mDefinitions.size(), entitiesDir.string().c_str());
}

void EntityDefinitionRegistry::_parseComponentSet(const Json::Value& obj, EntityComponentSet& out) {
	if (!obj.isObject()) return;

	if (obj.isMember("minecraft:identifier") && obj["minecraft:identifier"].isObject()) {
		out.identifier = obj["minecraft:identifier"].get("id", "").asString();
	}
	if (obj.isMember("minecraft:type_family") && obj["minecraft:type_family"].isObject()) {
		readStringList(obj["minecraft:type_family"]["family"], out.typeFamilies);
	}
	if (obj.isMember("minecraft:health") && obj["minecraft:health"].isObject()) {
		const Json::Value& h = obj["minecraft:health"];
		out.hasHealth = true;
		if (h["value"].isNumeric()) {
			out.healthValue = h["value"].asFloat();
		} else if (h["value"].isObject()) {
			out.healthValue = h["value"].get("range_max", h["value"].get("max", 20.0f)).asFloat();
		}
		out.healthMax = h.get("max", out.healthValue).asFloat();
	}
	if (obj.isMember("minecraft:movement") && obj["minecraft:movement"].isObject()) {
		const Json::Value& mv = obj["minecraft:movement"];
		out.hasMovement = true;
		if (mv["value"].isNumeric()) {
			out.movementSpeed = mv["value"].asFloat();
		} else if (mv["value"].isObject()) {
			float mn = mv["value"].get("range_min", 0.2f).asFloat();
			float mx = mv["value"].get("range_max", mn).asFloat();
			out.movementSpeed = (mn + mx) * 0.5f;
		}
		out.movementMax = mv.get("max", out.movementSpeed).asFloat();
	}
	if (obj.isMember("minecraft:attack") && obj["minecraft:attack"].isObject()) {
		const Json::Value& atk = obj["minecraft:attack"];
		out.hasAttack = true;
		if (atk["damage"].isNumeric()) {
			out.attackDamage = atk["damage"].asInt();
			out.attackDamageMin = out.attackDamageMax = out.attackDamage;
		} else if (atk["damage"].isObject()) {
			out.attackDamageMin = atk["damage"].get("range_min", 2).asInt();
			out.attackDamageMax = atk["damage"].get("range_max", out.attackDamageMin).asInt();
			out.attackDamage = out.attackDamageMin;
		}
	}
	if (obj.isMember("minecraft:collision_box") && obj["minecraft:collision_box"].isObject()) {
		const Json::Value& cb = obj["minecraft:collision_box"];
		out.hasCollisionBox = true;
		out.width = cb.get("width", out.width).asFloat();
		out.height = cb.get("height", out.height).asFloat();
	}
	if (obj.isMember("minecraft:scale") && obj["minecraft:scale"].isObject()) {
		out.hasScale = true;
		out.scale = obj["minecraft:scale"].get("value", 1.0f).asFloat();
	}
	if (obj.isMember("minecraft:is_baby")) out.isBaby = true;
	if (obj.isMember("minecraft:is_saddled")) out.isSaddled = true;
	if (obj.isMember("minecraft:is_charged")) out.isCharged = true;
	if (obj.isMember("minecraft:is_tamed")) out.isTamed = true;
	if (obj.isMember("minecraft:is_sheared")) out.isSheared = true;
	if (obj.isMember("minecraft:burns_in_daylight")) out.burnsInDaylight = true;

	if (obj.isMember("minecraft:breathable") && obj["minecraft:breathable"].isObject()) {
		const Json::Value& br = obj["minecraft:breathable"];
		out.hasBreathable = true;
		out.totalSupply = br.get("totalSupply", 15).asInt();
		out.suffocateTime = br.get("suffocateTime", 0).asInt();
		out.breathesWater = br.get("breathesWater", false).asBool();
		out.breathesAir = br.get("breathesAir", true).asBool();
	}
	if (obj.isMember("minecraft:loot") && obj["minecraft:loot"].isObject()) {
		out.lootTable = obj["minecraft:loot"].get("table", "").asString();
	}
	if (obj.isMember("minecraft:equipment") && obj["minecraft:equipment"].isObject()) {
		out.equipmentTable = obj["minecraft:equipment"].get("table", "").asString();
	}
	if (obj.isMember("minecraft:breedable") && obj["minecraft:breedable"].isObject()) {
		readStringList(obj["minecraft:breedable"]["breedItems"], out.breedItems);
	}
	if (obj.isMember("minecraft:tameable") && obj["minecraft:tameable"].isObject()) {
		const Json::Value& tm = obj["minecraft:tameable"];
		out.tameProbability = tm.get("probability", 0.33f).asFloat();
		readStringList(tm["tameItems"], out.tameItems);
	}
	if (obj.isMember("minecraft:ageable") && obj["minecraft:ageable"].isObject()) {
		const Json::Value& ag = obj["minecraft:ageable"];
		out.ageableDuration = ag.get("duration", ag.get("threshold", 1200)).asInt();
		readStringList(ag["feedItems"], out.ageableFeedItems);
	}
	if (obj.isMember("minecraft:explode") && obj["minecraft:explode"].isObject()) {
		const Json::Value& ex = obj["minecraft:explode"];
		out.hasExplode = true;
		out.fuseLength = ex.get("fuseLength", 1.5f).asFloat();
		out.explodePower = ex.get("power", 3.0f).asFloat();
		out.causesFire = ex.get("causesFire", false).asBool();
	}
	if (obj.isMember("minecraft:leashable") && obj["minecraft:leashable"].isObject()) {
		const Json::Value& le = obj["minecraft:leashable"];
		out.hasLeashable = true;
		out.leashSoftDist = le.get("soft_distance", 4.0f).asFloat();
		out.leashHardDist = le.get("hard_distance", 6.0f).asFloat();
		out.leashMaxDist = le.get("max_distance", 10.0f).asFloat();
	}
	if (obj.isMember("minecraft:rideable") && obj["minecraft:rideable"].isObject()) {
		const Json::Value& rd = obj["minecraft:rideable"];
		out.hasRideable = true;
		out.seatCount = rd.get("seat_count", 1).asInt();
		if (rd.isMember("seats") && rd["seats"].isObject() && rd["seats"]["position"].isArray() && rd["seats"]["position"].size() >= 3) {
			const Json::Value& pos = rd["seats"]["position"];
			out.seatOffset = Vec3(pos[0].asFloat(), pos[1].asFloat(), pos[2].asFloat());
		}
	}
	if (obj.isMember("minecraft:environment_sensor") && obj["minecraft:environment_sensor"].isObject()) {
		const Json::Value& es = obj["minecraft:environment_sensor"];
		auto parseOnEnv = [&](const Json::Value& entry) {
			if (!entry.isObject()) return;
			EnvironmentSensorRule rule;
			rule.eventName = entry.get("event", "").asString();
			if (entry.isMember("filters") && entry["filters"].isObject()) {
				std::vector<std::string> envs;
				readStringList(entry["filters"]["with_environment_any"], envs);
				for (const std::string& rawTok : envs) {
					std::string tok = Util::toLower(rawTok);
					if (tok.rfind("brightness_less:", 0) == 0) {
						rule.hasBrightnessLess = true;
						rule.brightnessLess = static_cast<float>(std::atof(tok.substr(16).c_str()));
					} else if (tok.rfind("brightness_greater:", 0) == 0) {
						rule.hasBrightnessGreater = true;
						rule.brightnessGreater = static_cast<float>(std::atof(tok.substr(19).c_str()));
					} else if (tok == "night") {
						rule.hasBrightnessLess = true;
						rule.brightnessLess = 0.5f;
					} else if (tok == "day") {
						rule.hasBrightnessGreater = true;
						rule.brightnessGreater = 0.5f;
					}
				}
			}
			if (!rule.eventName.empty() && (rule.hasBrightnessLess || rule.hasBrightnessGreater)) {
				out.environmentSensors.push_back(std::move(rule));
			}
		};
		if (es.isMember("on_environment")) {
			if (es["on_environment"].isArray()) {
				for (Json::ArrayIndex i = 0; i < es["on_environment"].size(); ++i) {
					parseOnEnv(es["on_environment"][i]);
				}
			} else {
				parseOnEnv(es["on_environment"]);
			}
		}
	}
	auto readEventTrigger = [](const Json::Value& node, std::string& dst) {
		if (node.isObject()) {
			std::string ev = node.get("event", "").asString();
			if (!ev.empty()) dst = ev;
		} else if (node.isString()) {
			dst = node.asString();
		}
	};
	if (obj.isMember("minecraft:on_target_acquired")) readEventTrigger(obj["minecraft:on_target_acquired"], out.onTargetAcquiredEvent);
	if (obj.isMember("minecraft:on_target_escape")) readEventTrigger(obj["minecraft:on_target_escape"], out.onTargetEscapeEvent);
	if (obj.isMember("minecraft:on_hurt_by_player")) readEventTrigger(obj["minecraft:on_hurt_by_player"], out.onHurtByPlayerEvent);
	if (obj.isMember("minecraft:on_friendly_anger")) readEventTrigger(obj["minecraft:on_friendly_anger"], out.onFriendlyAngerEvent);
	if (obj.isMember("minecraft:angry") && obj["minecraft:angry"].isObject()) {
		const Json::Value& ang = obj["minecraft:angry"];
		out.hasAngry = true;
		out.angryDuration = ang.get("duration", 25.0f).asFloat();
		out.broadcastAnger = ang.get("broadcastAnger", false).asBool();
		out.broadcastRange = ang.get("broadcastRange", 20.0f).asFloat();
		readEventTrigger(ang["calm_event"], out.calmEvent);
	}

	const std::string behaviorPrefix = "minecraft:behavior.";
	for (const std::string& key : obj.getMemberNames()) {
		if (key.rfind(behaviorPrefix, 0) == 0 && obj[key].isObject()) {
			GoalDefinition gd;
			gd.name = key.substr(behaviorPrefix.size());
			gd.priority = obj[key].get("priority", 0).asInt();
			gd.params = obj[key];
			out.goals.push_back(std::move(gd));
		}
	}
	std::stable_sort(out.goals.begin(), out.goals.end(), [](const GoalDefinition& a, const GoalDefinition& b) {
		return a.priority < b.priority;
	});
}

namespace {
bool jsonContainsString(const Json::Value& val, const std::string& target) {
	if (val.isString()) {
		return Util::toLower(val.asString()) == target;
	}
	if (val.isArray()) {
		for (Json::ArrayIndex i = 0; i < val.size(); ++i) {
			if (val[i].isString() && Util::toLower(val[i].asString()) == target) {
				return true;
			}
		}
	}
	return false;
}
} // namespace

void EntityDefinitionRegistry::_parseEventAction(const Json::Value& obj, EntityEventAction& out) {
	if (!obj.isObject()) return;
	if (obj.isMember("filters") && obj["filters"].isObject()) {
		const Json::Value& f = obj["filters"];
		if (f.isMember("with_environment_any") || f.isMember("other_with_components") || f.isMember("other_with_families")) {
			out.skipByDefault = true;
		}
		if (f.isMember("without_components") && jsonContainsString(f["without_components"], "minecraft:is_baby")) {
			out.requireNotBaby = true;
		}
		if (f.isMember("with_components") && jsonContainsString(f["with_components"], "minecraft:is_charged")) {
			out.requireCharged = true;
		}
		if (f.isMember("without_components") && jsonContainsString(f["without_components"], "minecraft:is_charged")) {
			out.requireNotCharged = true;
		}
	}
	if (obj.isMember("add") && obj["add"].isObject()) {
		readStringList(obj["add"]["component_groups"], out.addGroups);
	}
	if (obj.isMember("remove") && obj["remove"].isObject()) {
		readStringList(obj["remove"]["component_groups"], out.removeGroups);
	}
	if (obj.isMember("randomize") && obj["randomize"].isArray()) {
		const Json::Value& arr = obj["randomize"];
		for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
			if (!arr[i].isObject()) continue;
			EntityEventAction::WeightedBranch branch;
			branch.weight = std::max(1, arr[i].get("weight", 1).asInt());
			if (arr[i].isMember("add") && arr[i]["add"].isObject()) {
				readStringList(arr[i]["add"]["component_groups"], branch.addGroups);
			}
			if (arr[i].isMember("remove") && arr[i]["remove"].isObject()) {
				readStringList(arr[i]["remove"]["component_groups"], branch.removeGroups);
			}
			out.randomize.push_back(std::move(branch));
		}
	}
	if (obj.isMember("sequence") && obj["sequence"].isArray()) {
		const Json::Value& seq = obj["sequence"];
		for (Json::ArrayIndex i = 0; i < seq.size(); ++i) {
			if (!seq[i].isObject()) continue;
			EntityEventAction step;
			_parseEventAction(seq[i], step);
			out.sequence.push_back(std::move(step));
		}
	}
}

bool EntityDefinitionRegistry::_loadFile(const std::string& filePath) {
	std::ifstream ifs(filePath);
	if (!ifs.is_open()) return false;
	std::ostringstream ss;
	ss << ifs.rdbuf();

	std::string clean = sanitizeJsonString(ss.str());
	Json::Reader reader;
	Json::Value root;
	if (!reader.parse(clean, root) || !root.isObject()) {
		return false;
	}

	const Json::Value& entityObj = root["minecraft:entity"];
	if (!entityObj.isObject()) return false;

	EntityDefinitionData def;
	if (entityObj.isMember("components")) {
		_parseComponentSet(entityObj["components"], def.baseComponents);
	}
	def.id = Util::toLower(def.baseComponents.identifier);
	if (def.id.empty()) {
		std::string stem = fs::path(filePath).stem().string();
		def.id = "minecraft:" + Util::toLower(stem);
	}
	def.entityType = entityTypeForCanonicalId(def.id);

	if (entityObj.isMember("component_groups") && entityObj["component_groups"].isObject()) {
		const Json::Value& groups = entityObj["component_groups"];
		for (const std::string& groupName : groups.getMemberNames()) {
			EntityComponentSet grp;
			_parseComponentSet(groups[groupName], grp);
			def.componentGroups[groupName] = std::move(grp);
		}
	}

	if (entityObj.isMember("events") && entityObj["events"].isObject()) {
		const Json::Value& events = entityObj["events"];
		for (const std::string& eventName : events.getMemberNames()) {
			EntityEventAction act;
			_parseEventAction(events[eventName], act);
			def.events[eventName] = std::move(act);
		}
	}

	mDefinitions[def.id] = std::move(def);
	return true;
}

const EntityDefinitionData* EntityDefinitionRegistry::getDefinition(const std::string& canonicalId) const {
	std::string key = Util::toLower(canonicalId);
	if (key.find(':') == std::string::npos) {
		key = "minecraft:" + key;
	}
	auto it = mDefinitions.find(key);
	return (it != mDefinitions.end()) ? &it->second : nullptr;
}

const EntityDefinitionData* EntityDefinitionRegistry::getDefinition(EntityType type) const {
	return getDefinition(canonicalIdForType(type));
}

void EntityDefinitionRegistry::_applyGroups(const std::vector<std::string>& toRemove,
                                            const std::vector<std::string>& toAdd,
                                            std::vector<std::string>& activeGroups) {
	for (const std::string& rem : toRemove) {
		activeGroups.erase(std::remove(activeGroups.begin(), activeGroups.end(), rem), activeGroups.end());
	}
	for (const std::string& add : toAdd) {
		if (std::find(activeGroups.begin(), activeGroups.end(), add) == activeGroups.end()) {
			activeGroups.push_back(add);
		}
	}
}

void EntityDefinitionRegistry::_executeAction(const EntityDefinitionData& def,
                                              const EntityEventAction& act,
                                              std::vector<std::string>& activeGroups,
                                              Random& rng) {
	if (act.skipByDefault) {
		return;
	}
	if (act.requireNotBaby || act.requireCharged || act.requireNotCharged) {
		bool currentlyBaby = def.baseComponents.isBaby;
		bool currentlyCharged = def.baseComponents.isCharged;
		for (const std::string& grpName : activeGroups) {
			auto git = def.componentGroups.find(grpName);
			if (git != def.componentGroups.end()) {
				if (git->second.isBaby) currentlyBaby = true;
				if (git->second.isCharged) currentlyCharged = true;
			}
		}
		if (act.requireNotBaby && currentlyBaby) return;
		if (act.requireCharged && !currentlyCharged) return;
		if (act.requireNotCharged && currentlyCharged) return;
	}

	_applyGroups(act.removeGroups, act.addGroups, activeGroups);

	if (!act.randomize.empty()) {
		int totalWeight = 0;
		for (const auto& br : act.randomize) {
			totalWeight += std::max(1, br.weight);
		}
		if (totalWeight > 0) {
			int pick = rng.nextInt(totalWeight);
			for (const auto& br : act.randomize) {
				pick -= std::max(1, br.weight);
				if (pick < 0) {
					_applyGroups(br.removeGroups, br.addGroups, activeGroups);
					break;
				}
			}
		}
	}

	for (const auto& step : act.sequence) {
		_executeAction(def, step, activeGroups, rng);
	}
}

void EntityDefinitionRegistry::executeEvent(const EntityDefinitionData& def,
                                            const std::string& eventName,
                                            std::vector<std::string>& activeGroups,
                                            Random& rng) const {
	auto it = def.events.find(eventName);
	if (it == def.events.end()) return;
	_executeAction(def, it->second, activeGroups, rng);
}

EntityComponentSet EntityDefinitionRegistry::buildEffectiveComponents(const EntityDefinitionData& def,
                                                                      const std::vector<std::string>& activeGroups) const {
	EntityComponentSet result = def.baseComponents;
	for (const std::string& grpName : activeGroups) {
		auto it = def.componentGroups.find(grpName);
		if (it != def.componentGroups.end()) {
			mergeComponentSet(result, it->second);
		}
	}
	std::stable_sort(result.goals.begin(), result.goals.end(), [](const GoalDefinition& a, const GoalDefinition& b) {
		return a.priority < b.priority;
	});
	return result;
}
