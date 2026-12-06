/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/BlockPos.h"
#include "CommonTypes.h"
#include <vector>

class BlockSource;

class PortalForcer {
public:
	static constexpr int PORTAL_SEARCH_RADIUS = 128;
	static constexpr int PORTAL_CREATION_RADIUS = 16;

	struct PortalRecord {
		DimensionId dimId = DimensionId::Overworld;
		BlockPos pos = BlockPos::ZERO;
		int spanX = 1;
		int spanZ = 0;
	};

	static PortalForcer& getInstance();

	void clear();
	void addPortalRecord(DimensionId dimId, const BlockPos& pos, int spanX = 1, int spanZ = 0);
	void removePortalRecord(DimensionId dimId, const BlockPos& pos);

	bool findPortal(BlockSource& region, DimensionId dimId, const BlockPos& targetPos, int radius, BlockPos& outPos);
	bool createPortal(BlockSource& region, const BlockPos& targetPos, DimensionId dimId, BlockPos& outExitPos);
	void createEndSpawnPlatform(BlockSource& region, BlockPos& outSpawnPos);

private:
	std::vector<PortalRecord> mPortalRecords;
};
