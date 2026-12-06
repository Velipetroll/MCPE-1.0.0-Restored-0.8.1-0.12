/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/entity/EntityTypes.h"
#include "world/level/BlockPos.h"
#include "world/level/MobSpawnInfo.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"
#include <functional>
#include <string>
#include <vector>

class BlockSource;
class Dimension;
class Random;

class Spawner {
public:
	struct RingOffset {
		int dx = 0;
		int dz = 0;
	};

	struct ExistingMobInfo {
		EntityType type = EntityType::Undefined;
		Vec3 pos = Vec3::ZERO;
	};

	static const std::vector<RingOffset>& getSpawnRingOffsets();

	static bool popCapAllows(const Dimension& dim,
	                         int catID,
	                         bool isSurface,
	                         int currentCount,
	                         int ringChunkCount,
	                         Random& rng);

	static Vec3 getRingPosition(const Vec3& playerPos, float minR, float maxR, Random& rng);

	static bool isSpawnPositionOk(EntityType type, BlockSource& region, const BlockPos& pos);

	static bool checkSpawnRules(EntityType type,
	                            BlockSource& region,
	                            const BlockPos& pos,
	                            const AABB& bb,
	                            int difficulty,
	                            float sunFactor,
	                            bool fromSpawner,
	                            Random& rng);

	static void tickForMobManager(BlockSource& region,
	                              const Vec3& playerPos,
	                              float sunFactor,
	                              int difficulty,
	                              int chunkRadius,
	                              Random& rng,
	                              const std::vector<ExistingMobInfo>& existingMobs,
	                              const std::function<bool(EntityType)>& isSupported,
	                              const std::function<void(EntityType, const Vec3&, const std::string&)>& onSpawn);

private:
	static void _spawnMobCluster(EntityType category,
	                             bool isSurface,
	                             BlockSource& region,
	                             const BlockPos& basePos,
	                             int difficulty,
	                             float sunFactor,
	                             int ringChunkCount,
	                             int& inOutCategoryCount,
	                             Random& rng,
	                             const std::function<bool(EntityType)>& isSupported,
	                             const std::function<void(EntityType, const Vec3&, const std::string&)>& onSpawn);
};
