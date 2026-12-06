#pragma once

#include "world/level/BlockPos.h"
#include "world/level/levelgen/feature/SpikeFeature.h"
#include "world/phys/Vec3.h"
#include <functional>
#include <vector>

class BlockSource;
class Level;
class CompoundTag;

class EndDragonFight {
public:
	bool arenaInitialized = false;
	bool dragonKilled = false;
	bool previouslyKilled = false;
	int gatewaysSpawned = 0;
	int respawnTicks = 0;
	bool respawning = false;
	BlockPos podiumPos = BlockPos(0, 64, 0);
	BlockPos lastGatewayPos = BlockPos::ZERO;
	bool hasLastGateway = false;
	std::vector<SpikeFeature::EndSpike> spikes;

	void reset();
	void saveData(CompoundTag& tag) const;
	void loadData(const CompoundTag& tag);
	BlockPos peekNextGatewayPos() const;

	void ensureEndArena(BlockSource& region,
	                    Level& level,
	                    const std::vector<Vec3>& existingCrystals,
	                    bool hasActiveDragon,
	                    const std::function<void(const Vec3&)>& onSpawnCrystal,
	                    const std::function<void()>& onSpawnDragon);

	void onDragonKilled(BlockSource& region);

	bool tryStartRespawn(const std::vector<Vec3>& existingCrystals);

	void tickRespawn(BlockSource& region,
	                 Level& level,
	                 const std::vector<Vec3>& existingCrystals,
	                 const std::function<void(const Vec3&)>& onSpawnCrystal,
	                 const std::function<void(const Vec3&, float)>& onRemoveCrystalsNear,
	                 const std::function<void()>& onSpawnDragon);
};
