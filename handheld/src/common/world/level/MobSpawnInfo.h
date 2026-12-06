/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/EntityTypes.h"
#include "world/entity/EntityClassTree.h"

class MobSpawnInfo {
public:
	static constexpr int MOBCATEGORY_COUNT = 5;

	static int categoryID(EntityType category) {
		switch (category) {
		case EntityType::Animal:      return 0; // 0x1300
		case EntityType::Monster:     return 1; // 0x0b00
		case EntityType::WaterAnimal: return 2; // 0x2300
		case EntityType::Villager:    return 3; // 0x030f
		case EntityType::Ambient:     return 4; // 0x8100
		default:                      return -1;
		}
	}

	static EntityType baseCategoryFor(EntityType type) {
		if (type == EntityType::Villager) return EntityType::Villager;
		if (EntityClassTree::isTypeInstanceOf(type, EntityType::Monster)) return EntityType::Monster;
		if (EntityClassTree::isTypeInstanceOf(type, EntityType::WaterAnimal)) return EntityType::WaterAnimal;
		if (EntityClassTree::isTypeInstanceOf(type, EntityType::Ambient)) return EntityType::Ambient;
		if (EntityClassTree::isTypeInstanceOf(type, EntityType::Animal)) return EntityType::Animal;
		return EntityType::Undefined;
	}
};
