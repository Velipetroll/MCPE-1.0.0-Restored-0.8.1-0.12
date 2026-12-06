#include "common_header.h"
#include "world/level/dimension/end/EndDragonFight.h"
#include "util/Random.h"
#include "world/level/BlockSource.h"
#include "world/level/ChunkPos.h"
#include "world/level/Level.h"
#include "world/level/biome/TheEndBiomeDecorator.h"
#include "world/level/block/Block.h"
#include "world/level/block/entity/EndGatewayBlockEntity.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/levelgen/feature/EndPodiumFeature.h"
#include "nbt/CompoundTag.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kDragonFightPi = 3.14159265358979323846f;

bool hasCrystalNear(const std::vector<Vec3>& crystals, const Vec3& target, float maxDist) {
	const float r2 = maxDist * maxDist;
	for (const Vec3& c : crystals) {
		const float dx = c.x - target.x;
		const float dy = c.y - target.y;
		const float dz = c.z - target.z;
		if (dx * dx + dy * dy + dz * dz <= r2) {
			return true;
		}
	}
	return false;
}
} // namespace

void EndDragonFight::saveData(CompoundTag& root) const {
	CompoundTag fight;
	fight.putBoolean("ArenaInitialized", arenaInitialized);
	fight.putBoolean("DragonKilled", dragonKilled);
	fight.putBoolean("PreviouslyKilled", previouslyKilled);
	fight.putInt("GatewaysSpawned", gatewaysSpawned);
	fight.putBoolean("Respawning", respawning);
	fight.putInt("RespawnTicks", respawnTicks);
	fight.putBoolean("HasLastGateway", hasLastGateway);
	fight.putInt("PodiumX", podiumPos.x);
	fight.putInt("PodiumY", podiumPos.y);
	fight.putInt("PodiumZ", podiumPos.z);
	fight.putInt("LastGatewayX", lastGatewayPos.x);
	fight.putInt("LastGatewayY", lastGatewayPos.y);
	fight.putInt("LastGatewayZ", lastGatewayPos.z);
	root.put("DragonFight", fight.clone());
}

void EndDragonFight::loadData(const CompoundTag& root) {
	if (!root.contains("DragonFight")) {
		return;
	}
	const CompoundTag* fight = root.getCompound("DragonFight");
	if (!fight) {
		return;
	}
	dragonKilled = fight->getBoolean("DragonKilled");
	arenaInitialized = fight->getBoolean("ArenaInitialized");
	previouslyKilled = fight->getBoolean("PreviouslyKilled");
	gatewaysSpawned = fight->getInt("GatewaysSpawned");
	respawning = fight->getBoolean("Respawning");
	respawnTicks = fight->getInt("RespawnTicks");
	hasLastGateway = fight->getBoolean("HasLastGateway");
	if (fight->contains("PodiumY")) {
		podiumPos = BlockPos(fight->getInt("PodiumX"), fight->getInt("PodiumY"), fight->getInt("PodiumZ"));
	}
	lastGatewayPos = BlockPos(fight->getInt("LastGatewayX"), fight->getInt("LastGatewayY"), fight->getInt("LastGatewayZ"));
}

void EndDragonFight::reset() {
	arenaInitialized = false;
	dragonKilled = false;
	previouslyKilled = false;
	gatewaysSpawned = 0;
	respawnTicks = 0;
	respawning = false;
	podiumPos = BlockPos(0, 64, 0);
	lastGatewayPos = BlockPos::ZERO;
	hasLastGateway = false;
	spikes.clear();
}

BlockPos EndDragonFight::peekNextGatewayPos() const {
	const float ang = static_cast<float>(gatewaysSpawned) * (2.0f * kDragonFightPi / 20.0f);
	const int gx = static_cast<int>(std::round(std::cos(ang) * 96.0f));
	const int gz = static_cast<int>(std::round(std::sin(ang) * 96.0f));
	return BlockPos(gx, 75, gz);
}

void EndDragonFight::ensureEndArena(BlockSource& region,
                                    Level& level,
                                    const std::vector<Vec3>& existingCrystals,
                                    bool hasActiveDragon,
                                    const std::function<void(const Vec3&)>& onSpawnCrystal,
                                    const std::function<void()>& onSpawnDragon) {
	if (arenaInitialized) {
		if (spikes.empty()) {
			spikes = TheEndBiomeDecorator::getSpikesForLevel(level);
		}
		return;
	}

	LevelChunk* centerLc = region.getChunk(ChunkPos(0, 0));
	if (!centerLc || centerLc->getState() != ChunkState::Loaded) {
		return;
	}

	int existingPodiumY = -1;
	if (Block::mBedrock) {
		for (int y = 32; y <= 120; ++y) {
			if (region.getBlockID(BlockPos(0, y, 0)) == Block::mBedrock->mID &&
			    region.getBlockID(BlockPos(3, y, 0)) == Block::mBedrock->mID &&
			    region.getBlockID(BlockPos(-3, y, 0)) == Block::mBedrock->mID) {
				existingPodiumY = y;
				break;
			}
		}
	}

	if (existingPodiumY >= 0) {
		podiumPos = BlockPos(0, existingPodiumY, 0);
		if (Block::mEndPortal && region.getBlockID(BlockPos(1, existingPodiumY, 0)) == Block::mEndPortal->mID) {
			dragonKilled = true;
			previouslyKilled = true;
		}
	}

	spikes = TheEndBiomeDecorator::getSpikesForLevel(level);
	Random rng(level.getSeed());

	for (const SpikeFeature::EndSpike& spike : spikes) {
		const BlockPos sc(spike.getCenterX(), 45, spike.getCenterZ());
		LevelChunk* lc = region.getChunk(ChunkPos(sc.x >> 4, sc.z >> 4));
		if (lc && lc->getState() == ChunkState::Loaded) {
			SpikeFeature sf(spike);
			sf.place(region, sc, rng);
		}
		const Vec3 cPos(static_cast<float>(spike.getCenterX()) + 0.5f,
		                static_cast<float>(spike.getHeight()) + 1.0f,
		                static_cast<float>(spike.getCenterZ()) + 0.5f);
		if (!dragonKilled && onSpawnCrystal && !hasCrystalNear(existingCrystals, cPos, 2.5f)) {
			onSpawnCrystal(cPos);
		}
	}

	if (existingPodiumY < 0) {
		Height topY = region.getAboveTopSolidBlock(0, 0, true, false);
		int py = (topY > 1) ? std::clamp(static_cast<int>(topY), 55, 80) : 64;
		podiumPos = BlockPos(0, py, 0);
		EndPodiumFeature podium(dragonKilled);
		podium.place(region, podiumPos, rng);
	}

	if (!dragonKilled && !hasActiveDragon && onSpawnDragon) {
		onSpawnDragon();
	}
	arenaInitialized = true;
}

void EndDragonFight::onDragonKilled(BlockSource& region) {
	Random rng;
	EndPodiumFeature podium(true);
	podium.place(region, podiumPos, rng);

	if (!previouslyKilled && Block::mDragonEgg) {
		region.setBlockAndData(podiumPos.above(4), FullBlock(Block::mDragonEgg->mID, 0), Block::UPDATE_ALL);
	}

	const float ang = static_cast<float>(gatewaysSpawned) * (2.0f * kDragonFightPi / 20.0f);
	const BlockPos gwCenter = peekNextGatewayPos();
	lastGatewayPos = gwCenter;
	hasLastGateway = true;

	if (Block::mBedrock && Block::mEndGateway) {
		for (int ox = -1; ox <= 1; ++ox) {
			for (int oz = -1; oz <= 1; ++oz) {
				for (int oy = -2; oy <= 2; ++oy) {
					const BlockPos bp(gwCenter.x + ox, gwCenter.y + oy, gwCenter.z + oz);
					const bool edge = (std::abs(ox) == 1 && std::abs(oz) == 1);
					if (oy == -2 || oy == 2) {
						if (ox == 0 && oz == 0) {
							region.setBlockAndData(bp, FullBlock(Block::mBedrock->mID, 0), Block::UPDATE_ALL);
						} else if (std::abs(ox) + std::abs(oz) <= 1) {
							region.setBlockAndData(bp, FullBlock(Block::mBedrock->mID, 0), Block::UPDATE_ALL);
						}
					} else if (oy == -1 || oy == 1) {
						if (edge || (ox == 0 && oz == 0)) {
							region.setBlockAndData(bp, FullBlock(Block::mBedrock->mID, 0), Block::UPDATE_ALL);
						} else {
							region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
						}
					} else if (ox == 0 && oz == 0) {
						region.setBlockAndData(bp, FullBlock(Block::mEndGateway->mID, 0), Block::UPDATE_ALL);
						if (BlockEntity* be = region.getBlockEntity(bp)) {
							if (auto* gw = dynamic_cast<EndGatewayBlockEntity*>(be)) {
								gw->setExitPosition(BlockPos(static_cast<int>(std::round(std::cos(ang) * 1024.0f)), 75,
								                             static_cast<int>(std::round(std::sin(ang) * 1024.0f))), false);
							}
						}
					} else {
						region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
					}
				}
			}
		}
	}

	++gatewaysSpawned;
	dragonKilled = true;
	previouslyKilled = true;
}

bool EndDragonFight::tryStartRespawn(const std::vector<Vec3>& existingCrystals) {
	if (!dragonKilled || respawning) return false;

	auto hasCrystalOnSide = [&](float cx, float cz, bool xAxis) -> bool {
		const float cy = static_cast<float>(podiumPos.y) + 1.0f;
		for (const Vec3& c : existingCrystals) {
			const float dx = std::abs(c.x - cx);
			const float dz = std::abs(c.z - cz);
			const float dy = std::abs(c.y - cy);
			const bool inPlane = xAxis ? (dx <= 1.25f && dz <= 1.75f)
			                           : (dz <= 1.25f && dx <= 1.75f);
			if (inPlane && dy <= 1.5f) return true;
		}
		return false;
	};

	const float px = static_cast<float>(podiumPos.x) + 0.5f;
	const float pz = static_cast<float>(podiumPos.z) + 0.5f;
	if (hasCrystalOnSide(px + 3.0f, pz, true) &&
	    hasCrystalOnSide(px - 3.0f, pz, true) &&
	    hasCrystalOnSide(px, pz + 3.0f, false) &&
	    hasCrystalOnSide(px, pz - 3.0f, false)) {
		respawning = true;
		respawnTicks = 100;
		return true;
	}
	return false;
}

void EndDragonFight::tickRespawn(BlockSource& region,
                                 Level& level,
                                 const std::vector<Vec3>& existingCrystals,
                                 const std::function<void(const Vec3&)>& onSpawnCrystal,
                                 const std::function<void(const Vec3&, float)>& onRemoveCrystalsNear,
                                 const std::function<void()>& onSpawnDragon) {
	if (!respawning) return;
	--respawnTicks;
	if (respawnTicks > 0) return;

	respawning = false;
	dragonKilled = false;

	if (onRemoveCrystalsNear) {
		onRemoveCrystalsNear(Vec3(static_cast<float>(podiumPos.x) + 0.5f,
		                          static_cast<float>(podiumPos.y) + 1.0f,
		                          static_cast<float>(podiumPos.z) + 0.5f), 4.8f);
	}

	Random rng(level.getSeed());
	EndPodiumFeature podium(false);
	podium.place(region, podiumPos, rng);

	if (spikes.empty()) {
		spikes = TheEndBiomeDecorator::getSpikesForLevel(level);
	}
	for (const SpikeFeature::EndSpike& spike : spikes) {
		const BlockPos sc(spike.getCenterX(), 45, spike.getCenterZ());
		LevelChunk* lc = region.getChunk(ChunkPos(sc.x >> 4, sc.z >> 4));
		if (lc && lc->getState() == ChunkState::Loaded) {
			SpikeFeature sf(spike);
			sf.place(region, sc, rng);
		}
		const Vec3 cPos(static_cast<float>(spike.getCenterX()) + 0.5f,
		                static_cast<float>(spike.getHeight()) + 1.0f,
		                static_cast<float>(spike.getCenterZ()) + 0.5f);
		if (!dragonKilled && onSpawnCrystal && !hasCrystalNear(existingCrystals, cPos, 2.5f)) {
			onSpawnCrystal(cPos);
		}
	}

	if (onSpawnDragon) {
		onSpawnDragon();
	}
}
