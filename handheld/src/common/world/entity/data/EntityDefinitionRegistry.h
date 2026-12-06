/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/EntityTypes.h"
#include "world/phys/Vec3.h"
#include <json/json.h>
#include <string>
#include <unordered_map>
#include <vector>

class Random;

struct GoalDefinition {
	std::string name;
	int priority = 0;
	Json::Value params;
};

struct EnvironmentSensorRule {
	bool hasBrightnessLess = false;
	float brightnessLess = 0.49f;
	bool hasBrightnessGreater = false;
	float brightnessGreater = 0.49f;
	std::string eventName;
};

struct EntityComponentSet {
	std::string identifier;
	std::vector<std::string> typeFamilies;
	bool hasHealth = false;
	float healthValue = 20.0f;
	float healthMax = 20.0f;
	bool hasMovement = false;
	float movementSpeed = 0.25f;
	float movementMax = 0.5f;
	bool hasAttack = false;
	int attackDamage = 2;
	int attackDamageMin = 2;
	int attackDamageMax = 2;
	bool hasCollisionBox = false;
	float width = 0.6f;
	float height = 1.8f;
	bool hasScale = false;
	float scale = 1.0f;
	bool isBaby = false;
	bool isSaddled = false;
	bool isCharged = false;
	bool isTamed = false;
	bool isSheared = false;
	bool burnsInDaylight = false;
	bool hasBreathable = false;
	int totalSupply = 15;
	int suffocateTime = 0;
	bool breathesWater = false;
	bool breathesAir = true;
	std::string lootTable;
	std::string equipmentTable;
	std::vector<std::string> breedItems;
	std::vector<std::string> tameItems;
	float tameProbability = 0.33f;
	int ageableDuration = 1200;
	std::vector<std::string> ageableFeedItems;
	bool hasExplode = false;
	float fuseLength = 1.5f;
	float explodePower = 3.0f;
	bool causesFire = false;
	bool hasLeashable = false;
	float leashSoftDist = 4.0f;
	float leashHardDist = 6.0f;
	float leashMaxDist = 10.0f;
	bool hasRideable = false;
	int seatCount = 0;
	Vec3 seatOffset = Vec3::ZERO;
	std::vector<EnvironmentSensorRule> environmentSensors;
	std::string onTargetAcquiredEvent;
	std::string onTargetEscapeEvent;
	std::string onHurtByPlayerEvent;
	std::string onFriendlyAngerEvent;
	bool hasAngry = false;
	float angryDuration = 0.0f;
	bool broadcastAnger = false;
	float broadcastRange = 20.0f;
	std::string calmEvent;
	std::vector<GoalDefinition> goals;
};

struct EntityEventAction {
	struct WeightedBranch {
		int weight = 1;
		std::vector<std::string> addGroups;
		std::vector<std::string> removeGroups;
	};
	bool skipByDefault = false;
	bool requireNotBaby = false;
	bool requireCharged = false;
	bool requireNotCharged = false;
	std::vector<std::string> addGroups;
	std::vector<std::string> removeGroups;
	std::vector<WeightedBranch> randomize;
	std::vector<EntityEventAction> sequence;
};

struct EntityDefinitionData {
	std::string id;
	EntityType entityType = EntityType::Undefined;
	EntityComponentSet baseComponents;
	std::unordered_map<std::string, EntityComponentSet> componentGroups;
	std::unordered_map<std::string, EntityEventAction> events;
};

class EntityDefinitionRegistry {
public:
	static EntityDefinitionRegistry& getInstance();

	static std::string sanitizeJsonString(const std::string& raw);
	static std::string resolveBehaviorPackRoot();
	static std::string canonicalIdForType(EntityType type);
	static EntityType entityTypeForCanonicalId(const std::string& id);

	void init();
	bool isInitialized() const { return mInitialized; }
	size_t getDefinitionCount() const { return mDefinitions.size(); }

	const EntityDefinitionData* getDefinition(const std::string& canonicalId) const;
	const EntityDefinitionData* getDefinition(EntityType type) const;

	void executeEvent(const EntityDefinitionData& def,
	                  const std::string& eventName,
	                  std::vector<std::string>& activeGroups,
	                  Random& rng) const;

	EntityComponentSet buildEffectiveComponents(const EntityDefinitionData& def,
	                                            const std::vector<std::string>& activeGroups) const;

private:
	EntityDefinitionRegistry() = default;

	bool _loadFile(const std::string& filePath);
	static void _parseComponentSet(const Json::Value& obj, EntityComponentSet& out);
	static void _parseEventAction(const Json::Value& obj, EntityEventAction& out);
	static void _executeAction(const EntityDefinitionData& def,
	                           const EntityEventAction& act,
	                           std::vector<std::string>& activeGroups,
	                           Random& rng);
	static void _applyGroups(const std::vector<std::string>& toRemove,
	                         const std::vector<std::string>& toAdd,
	                         std::vector<std::string>& activeGroups);

	bool mInitialized = false;
	std::unordered_map<std::string, EntityDefinitionData> mDefinitions;
};
