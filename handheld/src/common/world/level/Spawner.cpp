/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/Spawner.h"
#include "world/entity/data/EntityDefinitionRegistry.h"
#include "world/level/BlockSource.h"
#include "world/level/ChunkPos.h"
#include "world/level/LightLayer.h"
#include "world/level/biome/Biome.h"
#include "world/level/biome/MobSpawnerData.h"
#include "world/level/block/Block.h"
#include "world/level/block/SlabBlock.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include "util/Random.h"
#include "util/WeighedRandom.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kTwoPi = 6.28318530718f;

bool isSlimeChunk(int cx, int cz) {
	uint32_t seed = static_cast<uint32_t>(cx * 0x1f1f1f1f) ^ static_cast<uint32_t>(cz);
	Random chunkRng(seed);
	return chunkRng.nextInt(10) == 0;
}

AABB defaultSpawnBB(EntityType type, const Vec3& feetPos) {
	float hw = 0.3f;
	float h = 1.8f;
	if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(type)) {
		if (def->baseComponents.hasCollisionBox) {
			hw = def->baseComponents.width * 0.5f;
			h = def->baseComponents.height;
		}
	} else if (EntityClassTree::isTypeInstanceOf(type, EntityType::Animal)) {
		hw = 0.45f;
		h = 0.9f;
	}
	return AABB(feetPos.x - hw, feetPos.y, feetPos.z - hw, feetPos.x + hw, feetPos.y + h, feetPos.z + hw);
}
} // namespace

const std::vector<Spawner::RingOffset>& Spawner::getSpawnRingOffsets() {
	static const std::vector<RingOffset> sOffsets = []() {
		std::vector<RingOffset> list;
		for (int dx = -6; dx <= 6; ++dx) {
			for (int dz = -6; dz <= 6; ++dz) {
				int d2 = dx * dx + dz * dz;
				if (d2 > 0 && d2 <= 36) {
					list.push_back({ dx, dz });
				}
			}
		}
		return list;
	}();
	return sOffsets;
}

bool Spawner::popCapAllows(const Dimension& dim,
                           int catID,
                           bool isSurface,
                           int currentCount,
                           int ringChunkCount,
                           Random& rng) {
	float capF = dim.getPopCap(catID, isSurface) * (1.0f / 150.0f) * static_cast<float>(ringChunkCount);
	int effectiveCap = static_cast<int>(capF);
	if (effectiveCap <= 0 || currentCount >= effectiveCap) {
		return false;
	}
	return static_cast<int>(rng.nextInt(effectiveCap)) >= currentCount;
}

Vec3 Spawner::getRingPosition(const Vec3& playerPos, float minR, float maxR, Random& rng) {
	float angle = rng.nextFloat() * kTwoPi;
	float u = rng.nextFloat();
	float rSq = minR * minR + u * (maxR * maxR - minR * minR);
	float r = std::sqrt(std::max(0.0f, rSq));
	return Vec3(playerPos.x + std::cos(angle) * r, playerPos.y, playerPos.z + std::sin(angle) * r);
}

bool Spawner::isSpawnPositionOk(EntityType type, BlockSource& region, const BlockPos& pos) {
	if (type == EntityType::Squid || EntityClassTree::isTypeInstanceOf(type, EntityType::WaterAnimal) ||
	    type == EntityType::Guardian || type == EntityType::ElderGuardian) {
		return region.getMaterial(pos).isLiquid() && !region.isSolidBlockingBlock(pos.above());
	}

	const BlockPos belowPos = pos.below();
	const Block& below = region.getBlock(belowPos);
	if (&below == Block::mAir || (Block::mBedrock && &below == Block::mBedrock)) {
		return false;
	}
	if (below.getMaterial().isLiquid() || !below.isSolid()) {
		return false;
	}
	if (dynamic_cast<const SlabBlock*>(&below) != nullptr) {
		if (SlabBlock::isBottomSlab(region.getData(belowPos))) {
			return false;
		}
	}

	if (region.isSolidBlockingBlock(pos) || region.getMaterial(pos).isLiquid()) {
		return false;
	}
	if (region.isSolidBlockingBlock(pos.above()) || region.getMaterial(pos.above()).isLiquid()) {
		return false;
	}
	return true;
}

bool Spawner::checkSpawnRules(EntityType type,
                              BlockSource& region,
                              const BlockPos& pos,
                              const AABB& bb,
                              int difficulty,
                              float sunFactor,
                              bool fromSpawner,
                              Random& rng) {
	const bool isWaterMob = (type == EntityType::Squid ||
	                         EntityClassTree::isTypeInstanceOf(type, EntityType::WaterAnimal) ||
	                         type == EntityType::Guardian ||
	                         type == EntityType::ElderGuardian);

	if (!isWaterMob) {
		if (region.containsAnySolidBlocking(bb) || region.containsAnyLiquid(bb)) {
			return false;
		}
	}

	const int seaLevel = static_cast<int>(region.getDimension().getSeaLevel());
	BrightnessPair lp = region.getLightColor(pos);
	int effSky = static_cast<int>(std::round(static_cast<float>(lp.sky) * sunFactor));
	int rawBrightness = std::max(static_cast<int>(lp.block), effSky);

	if (type == EntityType::Squid) {
		return pos.y <= seaLevel && pos.y > (seaLevel - 20);
	}
	if (type == EntityType::Bat) {
		return pos.y < seaLevel && rawBrightness <= rng.nextInt(4);
	}
	if (type == EntityType::Slime) {
		if (difficulty <= 0) return false;
		Biome& biome = region.getBiome(pos);
		bool inSwamp = (Biome::swampland && biome.mId == Biome::swampland->mId) ||
		               (Biome::swamplandMutated && biome.mId == Biome::swamplandMutated->mId);
		if (inSwamp && pos.y > 50 && pos.y < 70) {
			if (rng.nextFloat() < 0.5f && rng.nextFloat() < region.getDimension().getMoonBrightness() && rawBrightness <= rng.nextInt(8)) {
				return true;
			}
		}
		if (pos.y < 40 && isSlimeChunk(pos.x >> 4, pos.z >> 4) && rng.nextInt(10) == 0) {
			return true;
		}
		return false;
	}
	if (type == EntityType::Ghast) {
		return difficulty > 0 && rng.nextInt(20) == 0;
	}
	if (type == EntityType::LavaSlime || type == EntityType::PigZombie) {
		return difficulty > 0;
	}
	if (type == EntityType::Blaze || type == EntityType::Silverfish) {
		return difficulty > 0;
	}
	if (type == EntityType::Guardian || type == EntityType::ElderGuardian) {
		return difficulty > 0 && region.getMaterial(pos).isLiquid() && (rng.nextInt(5) == 0 || region.canSeeSky(pos));
	}
	if (type == EntityType::EnderMan && region.getDimension().getId() == DimensionId::TheEnd) {
		return difficulty > 0;
	}

	if (EntityClassTree::isTypeInstanceOf(type, EntityType::Monster)) {
		if (difficulty <= 0) return false;
		if (!fromSpawner && rawBrightness >= 8) return false;
		if (!fromSpawner && effSky > rng.nextInt(32)) return false;
		return true;
	}

	if (EntityClassTree::isTypeInstanceOf(type, EntityType::Animal)) {
		if (sunFactor < 0.45f) return false;
		const Block& below = region.getBlock(pos.below());
		if (type == EntityType::MushroomCow) {
			return Block::mMycelium && &below == Block::mMycelium;
		}
		if (type == EntityType::Rabbit) {
			return (Block::mGrass && &below == Block::mGrass) ||
			       (Block::mSand && &below == Block::mSand) ||
			       (Block::mSnow && &below == Block::mSnow);
		}
		if (type == EntityType::PolarBear) {
			return (Block::mSnow && &below == Block::mSnow) ||
			       (Block::mIce && &below == Block::mIce) ||
			       (Block::mPackedIce && &below == Block::mPackedIce);
		}
		return Block::mGrass && &below == Block::mGrass;
	}

	return true;
}

void Spawner::_spawnMobCluster(EntityType category,
                               bool isSurface,
                               BlockSource& region,
                               const BlockPos& basePos,
                               int difficulty,
                               float sunFactor,
                               int ringChunkCount,
                               int& inOutCategoryCount,
                               Random& rng,
                               const std::function<bool(EntityType)>& isSupported,
                               const std::function<void(EntityType, const Vec3&, const std::string&)>& onSpawn) {
	int catID = MobSpawnInfo::categoryID(category);
	if (!popCapAllows(region.getDimension(), catID, isSurface, inOutCategoryCount, ringChunkCount, rng)) {
		return;
	}

	Biome& biome = region.getBiome(basePos);
	MobList& list = biome.getMobs(category);
	if (list.empty()) {
		return;
	}

	std::vector<const MobSpawnerData*> eligible;
	int totalWeight = 0;
	for (const MobSpawnerData& entry : list) {
		if (entry.getWeight() <= 0) continue;
		if (isSupported && !isSupported(entry.mobClassId)) continue;
		eligible.push_back(&entry);
		totalWeight += entry.getWeight();
	}
	if (eligible.empty() || totalWeight <= 0) {
		return;
	}

	int pick = rng.nextInt(totalWeight);
	const MobSpawnerData* chosen = nullptr;
	for (const MobSpawnerData* e : eligible) {
		pick -= e->getWeight();
		if (pick < 0) {
			chosen = e;
			break;
		}
	}
	if (!chosen) return;

	EntityType chosenType = chosen->mobClassId;
	std::string defName = chosen->mIdentifier.getFullName();
	if (chosen->mOnSelectEntity) {
		EntityDefinitionIdentifier ident = chosen->mOnSelectEntity(rng);
		if (!ident.getFullName().empty()) {
			defName = ident.getFullName();
			EntityType resolved = EntityDefinitionRegistry::entityTypeForCanonicalId(defName);
			if (resolved != EntityType::Undefined) {
				chosenType = resolved;
			}
		}
	}
	if (isSupported && !isSupported(chosenType)) {
		chosenType = chosen->mobClassId;
	}

	int minC = std::max(1, chosen->minCount);
	int maxC = std::max(minC, chosen->maxCount);
	int count = minC + rng.nextInt(maxC - minC + 1);

	for (int k = 0; k < count; ++k) {
		if (!popCapAllows(region.getDimension(), catID, isSurface, inOutCategoryCount, ringChunkCount, rng)) {
			break;
		}
		int px = basePos.x + (k == 0 ? 0 : (rng.nextInt(7) - 3));
		int pz = basePos.z + (k == 0 ? 0 : (rng.nextInt(7) - 3));
		int py = basePos.y;
		if (category == EntityType::WaterAnimal) {
			const int seaLevel = static_cast<int>(region.getDimension().getSeaLevel());
			int waterTop = static_cast<int>(region.getAboveTopSolidBlock(px, pz, true, false)) - 1;
			if (waterTop >= 2 && waterTop < region.getMaxHeight() - 2 && region.getMaterial(px, waterTop, pz).isLiquid()) {
				int minY = std::max(2, seaLevel - 19);
				int maxY = std::min(waterTop, seaLevel);
				if (minY <= maxY) {
					int candY = maxY - rng.nextInt(maxY - minY + 1);
					while (candY < waterTop && !region.getMaterial(px, candY, pz).isLiquid()) {
						++candY;
					}
					if (region.getMaterial(px, candY, pz).isLiquid()) {
						py = candY;
					}
				}
			}
		} else if (isSurface) {
			py = static_cast<int>(region.getAboveTopSolidBlock(px, pz, true, false));
		}
		if (py < 2 || py >= region.getMaxHeight() - 2) continue;

		BlockPos spawnPos(px, py, pz);
		if (!region.hasChunksAt(spawnPos, 1)) continue;
		if (!isSpawnPositionOk(chosenType, region, spawnPos)) continue;

		Vec3 feet(static_cast<float>(px) + 0.5f, static_cast<float>(py), static_cast<float>(pz) + 0.5f);
		AABB bb = defaultSpawnBB(chosenType, feet);
		if (!checkSpawnRules(chosenType, region, spawnPos, bb, difficulty, sunFactor, false, rng)) continue;

		if (onSpawn) {
			onSpawn(chosenType, feet, defName);
			++inOutCategoryCount;
		}
	}
}

void Spawner::tickForMobManager(BlockSource& region,
                                const Vec3& playerPos,
                                float sunFactor,
                                int difficulty,
                                int chunkRadius,
                                Random& rng,
                                const std::vector<ExistingMobInfo>& existingMobs,
                                const std::function<bool(EntityType)>& isSupported,
                                const std::function<void(EntityType, const Vec3&, const std::string&)>& onSpawn) {
	int counts[MobSpawnInfo::MOBCATEGORY_COUNT][2] = {};
	for (const auto& mob : existingMobs) {
		EntityType cat = MobSpawnInfo::baseCategoryFor(mob.type);
		int cid = MobSpawnInfo::categoryID(cat);
		if (cid < 0 || cid >= MobSpawnInfo::MOBCATEGORY_COUNT) continue;
		BlockPos bp(Math::floor(mob.pos.x), Math::floor(mob.pos.y + 0.5f), Math::floor(mob.pos.z));
		bool surf = region.canSeeSky(bp);
		++counts[cid][surf ? 1 : 0];
	}

	const int pcx = Math::floor(playerPos.x) >> 4;
	const int pcz = Math::floor(playerPos.z) >> 4;
	int ringChunkCount = 0;
	for (const RingOffset& off : getSpawnRingOffsets()) {
		if (std::abs(off.dx) > chunkRadius || std::abs(off.dz) > chunkRadius) continue;
		LevelChunk* lc = region.getChunk(ChunkPos(pcx + off.dx, pcz + off.dz));
		if (lc && lc->getState() == ChunkState::Loaded) {
			++ringChunkCount;
		}
	}
	if (ringChunkCount <= 0) {
		ringChunkCount = 1;
	}

	static const EntityType kCategories[] = {
		EntityType::Animal,
		EntityType::Monster,
		EntityType::WaterAnimal,
		EntityType::Ambient
	};

	const float outerMax = std::max(64.0f, static_cast<float>(chunkRadius) * 16.0f);
	for (int ringPass = 0; ringPass < 2; ++ringPass) {
		float minR = (ringPass == 0) ? 24.0f : 54.0f;
		float maxR = (ringPass == 0) ? 54.0f : outerMax;
		if (ringPass == 1 && outerMax <= 56.0f) continue;

		Vec3 candidate = getRingPosition(playerPos, minR, maxR, rng);
		int wx = Math::floor(candidate.x);
		int wz = Math::floor(candidate.z);
		if (!region.hasChunksAt(BlockPos(wx, 64, wz), 1)) continue;

		// Surface pass
		int topY = static_cast<int>(region.getAboveTopSolidBlock(wx, wz, true, false));
		if (topY >= 2 && topY < region.getMaxHeight() - 2) {
			BlockPos surfPos(wx, topY, wz);
			for (EntityType cat : kCategories) {
				if (cat == EntityType::Ambient) continue;
				if (cat == EntityType::Monster && difficulty <= 0) continue;
				int cid = MobSpawnInfo::categoryID(cat);
				_spawnMobCluster(cat, true, region, surfPos, difficulty, sunFactor, ringChunkCount, counts[cid][1], rng, isSupported, onSpawn);
			}
		}

		// Underground / cave pass using findNextSpawnBlockUnder
		if (topY > 6) {
			BlockPos cavePos(wx, topY - 2, wz);
			if (region.findNextSpawnBlockUnder(cavePos) && cavePos.y >= 2 && !region.canSeeSky(cavePos)) {
				for (EntityType cat : kCategories) {
					if (cat == EntityType::WaterAnimal) continue;
					if (cat == EntityType::Monster && difficulty <= 0) continue;
					int cid = MobSpawnInfo::categoryID(cat);
					_spawnMobCluster(cat, false, region, cavePos, difficulty, sunFactor, ringChunkCount, counts[cid][0], rng, isSupported, onSpawn);
				}
			}
		}
	}
}
