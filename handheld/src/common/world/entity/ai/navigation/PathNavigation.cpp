/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/navigation/PathNavigation.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/block/DoorBlock.h"
#include "world/level/material/Material.h"
#include "util/Math.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace {
bool isDoorBlock(const Block* b) {
	return b && (b == Block::mWoodenDoor || b == Block::mWoodenDoorSpruce || b == Block::mWoodenDoorBirch ||
	             b == Block::mWoodenDoorJungle || b == Block::mWoodenDoorAcacia || b == Block::mWoodenDoorDarkOak ||
	             b == Block::mIronDoor);
}
} // namespace

void PathNavigation::stop() {
	mPath.clear();
	mPathIndex = 0;
	mSpeedMultiplier = 1.0f;
}

bool PathNavigation::_isCellPassable(BlockSource& region, const BlockPos& pos, float mobHeight, bool& outOpenDoor) const {
	outOpenDoor = false;
	const Block& floorBlk = region.getBlock(pos.below());
	if (!floorBlk.getMaterial().isSolidBlocking() && !floorBlk.getMaterial().isLiquid()) {
		return false;
	}
	if (mAvoidWater && floorBlk.getMaterial().isLiquid()) {
		return false;
	}
	if (mAvoidPortals && floorBlk.getMaterial().isType(MaterialType::Portal)) {
		return false;
	}
	if (mAvoidSun && region.canSeeSky(pos)) {
		return false;
	}

	int neededY = std::max(1, static_cast<int>(std::ceil(mobHeight)));
	for (int dy = 0; dy < neededY; ++dy) {
		BlockPos bp(pos.x, pos.y + dy, pos.z);
		const Block& blk = region.getBlock(bp);
		if (mAvoidWater && blk.getMaterial().isLiquid()) {
			return false;
		}
		if (mAvoidPortals && blk.getMaterial().isType(MaterialType::Portal)) {
			return false;
		}
		if (blk.getMaterial().getBlocksMotion()) {
			if ((mCanPassDoors || mCanOpenDoors) && isDoorBlock(&blk) && &blk != Block::mIronDoor) {
				outOpenDoor = true;
			} else {
				return false;
			}
		}
	}
	return true;
}

bool PathNavigation::_hasDirectWalkableLine(BlockSource& region, const Vec3& from, const Vec3& to, float mobHeight) const {
	float dx = to.x - from.x;
	float dz = to.z - from.z;
	float dist = std::sqrt(dx * dx + dz * dz);
	if (dist < 0.05f) return true;
	if (dist > mMaxDist) return false;
	if (std::abs(to.y - from.y) > 1.25f) return false;

	int steps = std::max(1, static_cast<int>(std::ceil(dist * 2.0f)));
	for (int s = 1; s <= steps; ++s) {
		float t = static_cast<float>(s) / static_cast<float>(steps);
		BlockPos cell(Math::floor(from.x + dx * t), Math::floor(from.y + 0.5f), Math::floor(from.z + dz * t));
		bool needDoor = false;
		if (!_isCellPassable(region, cell, mobHeight, needDoor)) {
			return false;
		}
	}
	return true;
}

void PathNavigation::_computeAStarPath(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight) {
	mPath.clear();
	mPathIndex = 0;

	BlockPos start(Math::floor(from.x), Math::floor(from.y + 0.5f), Math::floor(from.z));
	BlockPos goal(Math::floor(target.x), Math::floor(target.y + 0.5f), Math::floor(target.z));
	int maxR = static_cast<int>(mMaxDist);

	auto pack = [](int x, int y, int z) -> int64_t {
		return (static_cast<int64_t>(x & 0xFFFFF) << 40) |
		       (static_cast<int64_t>(y & 0xFFFFF) << 20) |
		       static_cast<int64_t>(z & 0xFFFFF);
	};

	struct Node {
		BlockPos pos;
		float g = 0.0f;
		float f = 0.0f;
		bool operator>(const Node& o) const { return f > o.f; }
	};

	auto heuristic = [&](const BlockPos& a, const BlockPos& b) -> float {
		return static_cast<float>(std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z));
	};

	std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
	std::unordered_map<int64_t, float> bestG;
	std::unordered_map<int64_t, BlockPos> parent;

	int64_t startKey = pack(start.x, start.y, start.z);
	bestG[startKey] = 0.0f;
	open.push({ start, 0.0f, heuristic(start, goal) });

	BlockPos bestReached = start;
	float bestDist = heuristic(start, goal);
	int expanded = 0;
	static const int kDirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };

	while (!open.empty() && expanded < 180) {
		Node cur = open.top();
		open.pop();
		++expanded;

		float dGoal = heuristic(cur.pos, goal);
		if (dGoal < bestDist) {
			bestDist = dGoal;
			bestReached = cur.pos;
		}
		if (cur.pos == goal || dGoal <= 1.0f) {
			bestReached = cur.pos;
			break;
		}

		for (int d = 0; d < 4; ++d) {
			int nx = cur.pos.x + kDirs[d][0];
			int nz = cur.pos.z + kDirs[d][1];
			if (std::abs(nx - start.x) > maxR || std::abs(nz - start.z) > maxR) continue;

			for (int dy : { 0, 1, -1 }) {
				int ny = cur.pos.y + dy;
				if (ny <= 1 || ny >= region.getMaxHeight() - 2) continue;
				BlockPos np(nx, ny, nz);
				bool needDoor = false;
				if (!_isCellPassable(region, np, mobHeight, needDoor)) continue;

				float stepCost = (dy != 0) ? 1.5f : 1.0f;
				if (needDoor) stepCost += 0.5f;
				float ng = cur.g + stepCost;
				int64_t nk = pack(np.x, np.y, np.z);
				auto it = bestG.find(nk);
				if (it == bestG.end() || ng < it->second) {
					bestG[nk] = ng;
					parent[nk] = cur.pos;
					open.push({ np, ng, ng + heuristic(np, goal) });
				}
				break;
			}
		}
	}

	BlockPos trace = bestReached;
	while (!(trace == start)) {
		mPath.emplace_back(static_cast<float>(trace.x) + 0.5f, static_cast<float>(trace.y), static_cast<float>(trace.z) + 0.5f);
		auto it = parent.find(pack(trace.x, trace.y, trace.z));
		if (it == parent.end()) break;
		trace = it->second;
	}
	std::reverse(mPath.begin(), mPath.end());
}

bool PathNavigation::moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier) {
	mTargetPos = target;
	mSpeedMultiplier = speedMultiplier;

	if (_hasDirectWalkableLine(region, from, target, mobHeight)) {
		mPath.clear();
		mPath.push_back(target);
		mPathIndex = 0;
		return true;
	}

	if (mRecomputeCooldown <= 0.0f || isDone()) {
		_computeAStarPath(region, from, target, mobHeight);
		mRecomputeCooldown = 0.75f;
	}
	return !mPath.empty();
}

void PathNavigation::tick(BlockSource& region,
                          Vec3& outMoveDir,
                          bool& outWantsJump,
                          float& outSpeed,
                          const Vec3& curPos,
                          float mobHeight,
                          float dt) {
	UNUSED_PARAMETER(mobHeight);
	if (mRecomputeCooldown > 0.0f) {
		mRecomputeCooldown = std::max(0.0f, mRecomputeCooldown - dt);
	}

	while (mPathIndex < mPath.size()) {
		const Vec3& wp = mPath[mPathIndex];
		float wx = wp.x - curPos.x;
		float wz = wp.z - curPos.z;
		if (wx * wx + wz * wz < 0.45f * 0.45f && std::abs(wp.y - curPos.y) < 1.25f) {
			++mPathIndex;
		} else {
			break;
		}
	}

	if (mPathIndex >= mPath.size()) {
		outMoveDir = Vec3::ZERO;
		outSpeed = 0.0f;
		return;
	}

	const Vec3& wp = mPath[mPathIndex];
	float wx = wp.x - curPos.x;
	float wz = wp.z - curPos.z;
	float wLen = std::sqrt(wx * wx + wz * wz);
	if (wLen > 0.001f) {
		outMoveDir = Vec3(wx / wLen, 0.0f, wz / wLen);
		outSpeed = mSpeedMultiplier;
		if ((wp.y - curPos.y) > 0.35f && (wx * wx + wz * wz) < 1.2f) {
			outWantsJump = true;
		}
		if (mCanOpenDoors) {
			BlockPos frontPos(Math::floor(curPos.x + outMoveDir.x * 0.8f), Math::floor(curPos.y + 0.5f), Math::floor(curPos.z + outMoveDir.z * 0.8f));
			const Block& blk = region.getBlock(frontPos);
			if (isDoorBlock(&blk) && &blk != Block::mIronDoor) {
				static_cast<const DoorBlock*>(&blk)->setOpen(region, frontPos, true, nullptr);
			}
		}
	} else {
		outMoveDir = Vec3::ZERO;
		outSpeed = 0.0f;
	}
}
