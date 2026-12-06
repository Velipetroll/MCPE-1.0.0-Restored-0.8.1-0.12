/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/level/PortalForcer.h"
#include "world/level/BlockSource.h"
#include "world/level/ChunkBlockPos.h"
#include "world/level/ChunkPos.h"
#include "world/level/block/Block.h"
#include "world/level/block/PortalBlock.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include <algorithm>
#include <cmath>
#include <limits>

PortalForcer& PortalForcer::getInstance() {
	static PortalForcer instance;
	return instance;
}

void PortalForcer::clear() {
	mPortalRecords.clear();
}

void PortalForcer::addPortalRecord(DimensionId dimId, const BlockPos& pos, int spanX, int spanZ) {
	for (const auto& rec : mPortalRecords) {
		if (rec.dimId == dimId && rec.pos == pos) return;
	}
	mPortalRecords.push_back(PortalRecord{ dimId, pos, spanX, spanZ });
}

void PortalForcer::removePortalRecord(DimensionId dimId, const BlockPos& pos) {
	mPortalRecords.erase(
		std::remove_if(mPortalRecords.begin(), mPortalRecords.end(), [&](const PortalRecord& r) {
			return r.dimId == dimId && r.pos == pos;
		}),
		mPortalRecords.end());
}

bool PortalForcer::findPortal(BlockSource& region, DimensionId dimId, const BlockPos& targetPos, int radius, BlockPos& outPos) {
	if (!Block::mPortal) return false;

	const BlockID portalId = Block::mPortal->mID;
	const int r2 = radius * radius;
	int bestDistSq = std::numeric_limits<int>::max();
	BlockPos bestPos;
	bool found = false;

	// 1. Check cached records first
	for (size_t i = 0; i < mPortalRecords.size(); ) {
		const PortalRecord& rec = mPortalRecords[i];
		if (rec.dimId != dimId) {
			++i;
			continue;
		}
		int dx = rec.pos.x - targetPos.x;
		int dz = rec.pos.z - targetPos.z;
		int d2 = dx * dx + dz * dz;
		if (d2 <= r2) {
			if (region.getChunk(ChunkPos(rec.pos.x >> 4, rec.pos.z >> 4)) != nullptr) {
				if (region.getBlockID(rec.pos) != portalId) {
					mPortalRecords.erase(mPortalRecords.begin() + static_cast<ptrdiff_t>(i));
					continue;
				}
				if (d2 < bestDistSq) {
					bestDistSq = d2;
					bestPos = rec.pos;
					found = true;
				}
			}
		}
		++i;
	}

	if (!found) {
		const int dimH = static_cast<int>(region.getDimension().getHeight());
		const int maxScanY = std::min(dimH - 1, (dimId == DimensionId::Nether) ? 127 : (dimH - 1));
		const int minX = targetPos.x - radius;
		const int maxX = targetPos.x + radius;
		const int minZ = targetPos.z - radius;
		const int maxZ = targetPos.z + radius;
		const int cx0 = minX >> 4;
		const int cx1 = maxX >> 4;
		const int cz0 = minZ >> 4;
		const int cz1 = maxZ >> 4;

		for (int cx = cx0; cx <= cx1; ++cx) {
			for (int cz = cz0; cz <= cz1; ++cz) {
				LevelChunk* lc = region.getChunk(ChunkPos(cx, cz));
				if (!lc || lc->getState() != ChunkState::Loaded) continue;

				const int xStart = std::max(minX, cx * 16);
				const int xEnd = std::min(maxX, cx * 16 + 15);
				const int zStart = std::max(minZ, cz * 16);
				const int zEnd = std::min(maxZ, cz * 16 + 15);
				for (int wx = xStart; wx <= xEnd; ++wx) {
					int dx = wx - targetPos.x;
					for (int wz = zStart; wz <= zEnd; ++wz) {
						int dz = wz - targetPos.z;
						int horizSq = dx * dx + dz * dz;
						if (horizSq > r2 || horizSq >= bestDistSq) continue;
						int lx = wx & 15;
						int lz = wz & 15;
						for (int wy = maxScanY; wy >= 1; --wy) {
							if (lc->getBlock(ChunkBlockPos(lx, wy, lz)) == portalId) {
								// Walk down to lowest portal block in column
								while (wy > 1 && lc->getBlock(ChunkBlockPos(lx, wy - 1, lz)) == portalId) {
									--wy;
								}
								int dy = wy - targetPos.y;
								int distSq = horizSq + dy * dy;
								if (distSq < bestDistSq) {
									bestDistSq = distSq;
									bestPos = BlockPos(wx, wy, wz);
									found = true;
								}
								break;
							}
						}
					}
				}
			}
		}
		if (found) {
			addPortalRecord(dimId, bestPos);
		}
	}

	if (found) {
		while (bestPos.y > 1 && region.getBlockID(bestPos.below()) == portalId) {
			--bestPos.y;
		}
		outPos = bestPos;
		return true;
	}
	return false;
}

bool PortalForcer::createPortal(BlockSource& region, const BlockPos& targetPos, DimensionId dimId, BlockPos& outExitPos) {
	if (!Block::mObsidian || !Block::mPortal) return false;

	const int dimH = static_cast<int>(region.getDimension().getHeight());
	const int topSafeY = std::min(dimH, (dimId == DimensionId::Nether) ? 128 : dimH) - 10;
	const int minSafeY = 10;

	double bestDistSq = -1.0;
	BlockPos bestPos = targetPos;
	int bestAxis = PortalBlock::AXIS_X;

	auto isFreeForPortal = [&](int x, int y, int z) -> bool {
		BlockID id = region.getBlockID(x, y, z);
		if (id == BlockID::AIR) return true;
		const Block* b = Block::mBlocks[id];
		if (!b) return false;
		if (b->getMaterial().isLiquid()) return false;
		return b->getMaterial().isReplaceable();
	};

	for (int pass = 0; pass < 2 && bestDistSq < 0.0; ++pass) {
		const int depthReq = (pass == 0) ? 3 : 1;
		for (int dx = -PORTAL_CREATION_RADIUS; dx <= PORTAL_CREATION_RADIUS; ++dx) {
			int wx = targetPos.x + dx;
			for (int dz = -PORTAL_CREATION_RADIUS; dz <= PORTAL_CREATION_RADIUS; ++dz) {
				int wz = targetPos.z + dz;
				if (!region.getChunk(ChunkPos(wx >> 4, wz >> 4))) continue;

				for (int wy = topSafeY; wy >= minSafeY; --wy) {
					if (!region.isEmptyBlock(wx, wy, wz)) continue;
					if (region.isEmptyBlock(wx, wy - 1, wz)) continue;
					if (!region.isSolidBlockingBlock(wx, wy - 1, wz)) continue;

					for (int axisIdx = 0; axisIdx < 2; ++axisIdx) {
						int axis = (axisIdx == 0) ? PortalBlock::AXIS_X : PortalBlock::AXIS_Z;
						int ax = (axis == PortalBlock::AXIS_X) ? 1 : 0;
						int az = (axis == PortalBlock::AXIS_X) ? 0 : 1;
						int px = -az;
						int pz = ax;

						bool ok = true;
						for (int w = 0; w < 4 && ok; ++w) {
							for (int d = -1; d <= depthReq - 2 && ok; ++d) {
								int cx = wx + ax * w + px * d;
								int cz = wz + az * w + pz * d;
								if (!region.isSolidBlockingBlock(cx, wy - 1, cz)) {
									ok = false;
									break;
								}
								for (int h = 0; h < 4; ++h) {
									if (!isFreeForPortal(cx, wy + h, cz)) {
										ok = false;
										break;
									}
								}
							}
						}
						if (ok) {
							double d2 = static_cast<double>(dx * dx + (wy - targetPos.y) * (wy - targetPos.y) + dz * dz);
							if (bestDistSq < 0.0 || d2 < bestDistSq) {
								bestDistSq = d2;
								bestPos = BlockPos(wx, wy, wz);
								bestAxis = axis;
							}
							break;
						}
					}
				}
			}
		}
	}

	bool needsPlatform = (bestDistSq < 0.0);
	if (needsPlatform) {
		bestPos = BlockPos(targetPos.x, std::clamp(targetPos.y, 70, topSafeY), targetPos.z);
		bestAxis = PortalBlock::AXIS_X;
	}

	const int ax = (bestAxis == PortalBlock::AXIS_X) ? 1 : 0;
	const int az = (bestAxis == PortalBlock::AXIS_X) ? 0 : 1;
	const int px = -az;
	const int pz = ax;

	if (needsPlatform) {
		// Obsidian landing platform 4x3 + 4x3x3 air clearance so player never drops into lava/void
		for (int w = 0; w < 4; ++w) {
			for (int d = -1; d <= 1; ++d) {
				int cx = bestPos.x + ax * w + px * d;
				int cz = bestPos.z + az * w + pz * d;
				region.setBlockAndData(cx, bestPos.y - 1, cz, FullBlock(Block::mObsidian->mID, 0), Block::UPDATE_ALL);
				for (int h = 0; h < 3; ++h) {
					region.setBlock(cx, bestPos.y + h, cz, BlockID::AIR, Block::UPDATE_ALL);
				}
			}
		}
	}

	// Build 4x5 obsidian frame first (UPDATE_ALL), then place 2x3 portal interior
	// with UPDATE_CLIENTS so neighborChanged does not break incomplete portal panes.
	for (int w = 0; w < 4; ++w) {
		for (int h = -1; h < 4; ++h) {
			bool isFrame = (w == 0 || w == 3 || h == -1 || h == 3);
			if (!isFrame) continue;
			int cx = bestPos.x + ax * w;
			int cz = bestPos.z + az * w;
			region.setBlockAndData(cx, bestPos.y + h, cz, FullBlock(Block::mObsidian->mID, 0), Block::UPDATE_ALL);
		}
	}
	for (int w = 1; w <= 2; ++w) {
		for (int h = 0; h <= 2; ++h) {
			int cx = bestPos.x + ax * w;
			int cz = bestPos.z + az * w;
			region.setBlockAndData(cx, bestPos.y + h, cz, FullBlock(Block::mPortal->mID, static_cast<DataID>(bestAxis)), Block::UPDATE_CLIENTS);
		}
	}

	outExitPos = BlockPos(bestPos.x + ax, bestPos.y, bestPos.z + az);
	addPortalRecord(dimId, outExitPos, ax, az);
	return true;
}

void PortalForcer::createEndSpawnPlatform(BlockSource& region, BlockPos& outSpawnPos) {
	if (!Block::mObsidian) {
		outSpawnPos = BlockPos(100, 49, 0);
		return;
	}
	for (int x = 98; x <= 102; ++x) {
		for (int z = -2; z <= 2; ++z) {
			region.setBlockAndData(x, 48, z, FullBlock(Block::mObsidian->mID, 0), Block::UPDATE_ALL);
			for (int y = 49; y <= 51; ++y) {
				region.setBlock(x, y, z, BlockID::AIR, Block::UPDATE_ALL);
			}
		}
	}
	outSpawnPos = BlockPos(100, 49, 0);
}
