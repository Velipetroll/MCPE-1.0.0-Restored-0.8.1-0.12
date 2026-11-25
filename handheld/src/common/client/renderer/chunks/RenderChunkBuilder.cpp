/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"

#include "client/renderer/chunks/RenderChunkBuilder.h"

#include "world/level/chunk/ChunkSource.h"
#include "client/renderer/renderer/Tessellator.h"
// #include "world/level/LightLayer.h"
#include "world/level/BlockSource.h"
#include "client/renderer/chunks/RenderChunk.h"
#include "world/level/block/Block.h"
#include "client/renderer/chunks/VisibilityExtimator.h"
#include "world/level/chunk/ChunkViewSource.h"
#include "world/level/block/LeafBlock.h"
#include "world/level/block/OldLeafBlock.h"
#include "client/renderer/block/BlockGraphics.h"
#include "client/renderer/block/BlockTessellator.h"
#include "client/renderer/chunks/BlockQueue.h"
// #include "Renderer/GlobalConstantBufferManager.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/biome/Biome.h"
#include "world/level/FoliageColor.h"
#include "world/level/block/GrassBlock.h"
#include "world/level/block/LiquidBlock.h"
#include "world/level/block/RotatedPillarBlock.h"
#include "world/level/block/SlabBlock.h"
#include "world/level/material/Material.h"

typedef std::array<BlockQueue, BlockRenderLayer::_RENDERLAYER_COUNT> QueuePool;


 static ThreadLocal<QueuePool> queuePool([] (){
 	return make_unique<QueuePool>();
 } );

RenderChunkBuilder::RenderChunkBuilder(ChunkSource& mainSource, Tessellator* t, MemoryTracker* tracker){
	//make a new chunkSource grabbing chunks from the main source
	localSource = make_unique<ChunkViewSource>(mainSource, ChunkSource::LoadMode::None);

	if (!t) {
		ownedTessellator = make_unique<Tessellator>(tracker);
		t = ownedTessellator.get();
	}

	renderer = make_unique<BlockTessellator>(*t);
}

RenderChunkBuilder::~RenderChunkBuilder() {

}

void RenderChunkBuilder::trim() {
	if (ownedTessellator) {
		ownedTessellator->trim();
	}
}

void RenderChunkBuilder::_checkAllDark(BlockSource& region, const BlockPos& p) {
	if (allDark) {
		if (auto lc = region.getChunkAt(p)) {
			if (lc->getRawBrightness(ChunkBlockPos(p.above()), Brightness::MIN) > 2) {
				allDark = false;
			}
		}
	}
}

Index RenderChunkBuilder::_setRange(TerrainLayer r, Index start, Index count) {
	return mTerrainLayerRange[static_cast<int>(r)].set(start, count);
}

Index RenderChunkBuilder::_setRenderLayerRange(BlockRenderLayer r, Index start, Index count) {
	return mRenderLayerRange[(int)r].set(start, count);
}

void RenderChunkBuilder::_checkPropagatedBrightness(BlockSource& source, const BlockPos& p) {
 	if (!skyLit || allDark) {
 		auto br = source.getBrightness(source.getDimension().getSkyLightLayer(), p);
 
 		if (br) {
 			skyLit = true;
 		}
 
 		if (allDark) {
 			br += source.getBrightness(LightLayer::BLOCK, p);
 			if (br > 2) {
 				allDark = false;
 			}
 		}
 	}
}

bool RenderChunkBuilder::_seesSkyDirectly(RenderChunk& rc, BlockSource& region) {
	BlockPos min = rc.getPosition();
	BlockPos max = min + RENDERCHUNK_SIDE;
	LevelChunk* lc = region.getChunk(min);
	if (!lc) return false;

	for (int lx = 0; lx < RENDERCHUNK_SIDE; ++lx) {
		for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
			int y = static_cast<int>(lc->getHeightmap(ChunkBlockPos(lx, 0, lz)));
			if (y < min.y) continue;
			while (y >= min.y && Block::mTranslucency[lc->getBlock(ChunkBlockPos(lx, y, lz))] > 0) {
				--y;
			}
			if (y >= min.y && y <= max.y) {
				return true;
			}
		}
	}
	return false;
}

namespace {
	struct GreedyBlockTable {
		bool isFullOpaqueCube[256]{};
		bool isFullAndOpaqueStatic[256]{};
		bool canGreedyCube[256]{};
		bool isGlassOrIce[256]{};
		bool isLeaf[256]{};
		bool isEmissive[256]{};
		bool useAO[256]{};
		bool isHalfSlab[256]{};
		bool isTranslucent[256]{};
		uint16_t aoBlockFlags[256]{};
		uint8_t lightEmission[256]{};
		float flatShadeLut[2][256][6]{};
		float aoLut[2][256][6][5]{};
	};

	const GreedyBlockTable& getGreedyBlockTable() {
		static std::once_flag sTableOnce;
		static GreedyBlockTable sTbl;
		std::call_once(sTableOnce, []() {
			static const float kFaceShadeNormal[6] = { 0.5f, 1.0f, 0.8f, 0.8f, 0.6f, 0.6f };
			static const float kFaceShadeUpsideDown[6] = { 0.95f, 0.7f, 0.8f, 0.8f, 0.6f, 0.6f };
			static const float kEmissiveFaceShade[6] = { 0.875f, 1.0f, 0.95f, 0.95f, 0.9f, 0.9f };
			AABB dummyShape;
			for (int bid = 0; bid < 256; ++bid) {
				const Block* blk = Block::mBlocks[bid];
				const BlockGraphics* bg = BlockGraphics::mBlocks[bid];
				const bool leaf = blk ? blk->hasProperty(BlockProperty::Leaf) : false;
				sTbl.lightEmission[bid] = Block::mLightEmission[bid];
				sTbl.aoBlockFlags[bid] =
					(Block::mSolid[bid] ? 0x100u : 0u) |
					((Block::mSolid[bid] || leaf) ? 0x200u : 0u) |
					(Block::mTranslucency[bid] > 0.5f ? 0x400u : 0u);

				if (bid == 0 || !blk || !bg) {
					for (int ud = 0; ud < 2; ++ud) {
						const float* faceShades = ud ? kFaceShadeUpsideDown : kFaceShadeNormal;
						for (int face = 0; face < 6; ++face) {
							const float fShade = faceShades[face];
							sTbl.flatShadeLut[ud][bid][face] = fShade;
							for (int occ = 0; occ < 5; ++occ) {
								sTbl.aoLut[ud][bid][face][occ] = fShade * (1.0f - 0.2f * static_cast<float>(occ));
							}
						}
					}
					continue;
				}
				const BlockShape shape = bg->getBlockShape();
				const BlockRenderLayer rl = blk->getRenderLayer();
				const bool cubeShape = (shape == BlockShape::BLOCK || shape == BlockShape::TREE);
				const AABB& sh = blk->getVisualShape(0, dummyShape, false);
				const bool fullAABB = (sh.min.x <= 0.001f && sh.min.y <= 0.001f && sh.min.z <= 0.001f &&
				                       sh.max.x >= 0.999f && sh.max.y >= 0.999f && sh.max.z >= 0.999f);
				sTbl.isLeaf[bid] = leaf;
				sTbl.isGlassOrIce[bid] = (Block::mGlass && bid == Block::mGlass->mID) || (Block::mIce && bid == Block::mIce->mID);
				sTbl.isEmissive[bid] = (Block::mLightEmission[bid] > 0);
				sTbl.useAO[bid] = (Block::mLightEmission[bid] == 0) && (Block::mTranslucency[bid] < 0.9f);
				sTbl.isHalfSlab[bid] = blk->hasProperty(BlockProperty::HalfSlab);
				sTbl.isTranslucent[bid] = (blk->getMaterial().getTranslucency() != 0.0f);
				sTbl.isFullAndOpaqueStatic[bid] = cubeShape && (rl == BlockRenderLayer::RENDERLAYER_OPAQUE || rl == BlockRenderLayer::RENDERLAYER_SEASONS_OPAQUE);

				const float gamma = blk->getBrightnessGamma();
				const bool emissive = sTbl.isEmissive[bid];
				for (int ud = 0; ud < 2; ++ud) {
					const float* faceShades = ud ? kFaceShadeUpsideDown : kFaceShadeNormal;
					for (int face = 0; face < 6; ++face) {
						const float shFace = emissive ? kEmissiveFaceShade[face] : faceShades[face];
						sTbl.flatShadeLut[ud][bid][face] = (gamma == 1.0f || face == Facing::UP) ? shFace : std::pow(shFace, gamma);
						const float fShade = faceShades[face];
						for (int occ = 0; occ < 5; ++occ) {
							const float baseAo = fShade * (1.0f - 0.2f * static_cast<float>(occ));
							sTbl.aoLut[ud][bid][face][occ] = (gamma == 1.0f) ? baseAo : std::pow(baseAo, gamma);
						}
					}
				}

				if (Block::mSolid[bid] && blk->isSolidBlockingBlock() &&
				    Block::mLightBlock[bid] >= Brightness::MAX &&
				    rl == BlockRenderLayer::RENDERLAYER_OPAQUE &&
				    cubeShape && fullAABB &&
				    !blk->canHaveExtraData() && !leaf &&
				    !blk->hasProperty(BlockProperty::TopSnow)) {
					sTbl.isFullOpaqueCube[bid] = true;
				}

				const bool isLiquid = (bid == 8 || bid == 9 || bid == 10 || bid == 11);
				if (!isLiquid && bid != 36 && cubeShape && fullAABB &&
				    !blk->canHaveExtraData() &&
				    !blk->hasProperty(BlockProperty::TopSnow) &&
				    !blk->hasProperty(BlockProperty::Portal) &&
				    blk->getExtraRenderLayers() == 0) {
					sTbl.canGreedyCube[bid] = true;
				}
			}
		});
		return sTbl;
	}

	inline bool isFullAndOpaqueAt(BlockID id, bool transparentLeaves, const GreedyBlockTable& tbl) {
		if (tbl.isLeaf[id]) return !transparentLeaves;
		return tbl.isFullAndOpaqueStatic[id];
	}

	inline bool isLeafTransparentNeighbor(BlockID nid, const GreedyBlockTable& tbl) {
		return !tbl.isLeaf[nid] && Block::mTranslucency[nid] > 0.f;
	}

	inline bool isDeepLeafFromNeighbors(BlockID nDown, BlockID nUp, BlockID nNorth, BlockID nSouth, BlockID nWest, BlockID nEast, const GreedyBlockTable& tbl) {
		if (isLeafTransparentNeighbor(nDown, tbl) ||
		    isLeafTransparentNeighbor(nNorth, tbl) ||
		    isLeafTransparentNeighbor(nSouth, tbl) ||
		    isLeafTransparentNeighbor(nWest, tbl) ||
		    isLeafTransparentNeighbor(nEast, tbl)) {
			return false;
		}
		if (Block::mTranslucency[nUp] > 0.f) {
			const Block* upBlk = Block::mBlocks[nUp];
			if (!upBlk || !upBlk->hasProperty(BlockProperty::TopSnow | BlockProperty::Leaf)) {
				return false;
			}
		}
		return true;
	}

	inline bool isDeepLeafOccluderFromNeighbors(BlockID nDown, BlockID nUp, BlockID nNorth, BlockID nSouth, BlockID nWest, BlockID nEast, const GreedyBlockTable& tbl) {
		if (!isFullAndOpaqueAt(nDown, true, tbl) ||
		    !isFullAndOpaqueAt(nNorth, true, tbl) ||
		    !isFullAndOpaqueAt(nSouth, true, tbl) ||
		    !isFullAndOpaqueAt(nWest, true, tbl) ||
		    !isFullAndOpaqueAt(nEast, true, tbl)) {
			return false;
		}
		if (nUp == BlockID::AIR) return false;
		if (Block::mTranslucency[nUp] > 0.f) {
			const Block* upBlk = Block::mBlocks[nUp];
			if (!upBlk || !upBlk->hasProperty(BlockProperty::Leaf | BlockProperty::TopSnow)) {
				return false;
			}
		}
		return true;
	}

	inline DataID normalizeBlockDataForLod(BlockID id, DataID data, uint8_t lodLevel) {
		if (lodLevel < 2) return data;
		// Ignore orientation metadata on logs, hay, quartz pillars, furnaces, pumpkins, dispensers
		if (id == 17 || id == 162) return static_cast<DataID>(data & 3);
		if (id == 170) return 0;
		if (id == 155 && data >= 2) return 2;
		if (id == 61 || id == 62 || id == 86 || id == 91 || id == 23 || id == 158) return 0;
		return data;
	}

	inline bool isSmallClutterShape(BlockShape shape) {
		return shape == BlockShape::CROSS_TEXTURE ||
		       shape == BlockShape::CROSS_TEXTURE_POLY ||
		       shape == BlockShape::DOUBLE_PLANT ||
		       shape == BlockShape::DOUBLE_PLANT_POLY ||
		       shape == BlockShape::TORCH ||
		       shape == BlockShape::STEM ||
		       shape == BlockShape::ROWS;
	}

	inline bool isClusterCompleteAt(BlockSource& region, int clusterX, int clusterZ) {
		for (int dx = 0; dx < 2; ++dx) {
			for (int dz = 0; dz < 2; ++dz) {
				LevelChunk* lc = region.getChunk(ChunkPos(clusterX + dx, clusterZ + dz));
				if (!lc || lc->getState() < ChunkState::Loaded) {
					return false;
				}
			}
		}
		return true;
	}

	inline float findWaterDepth(BlockSource& region, const BlockPos& p, float baseDepth) {
		float depth = 0.0f;
		const float maxDepth = 20.0f;
		for (BlockPos pp = p; pp.y > 0 && depth <= maxDepth; --pp.y) {
			const Material& material = region.getBlock(pp).getMaterial();
			if (material.isType(MaterialType::Air)) {
				depth += 1.0f;
			} else if (!material.isType(MaterialType::Water)) {
				break;
			}
		}
		return std::min(1.0f, (depth / maxDepth) + baseDepth);
	}

	inline float getWaterCornerHeight(BlockSource& region, const BlockPos& p, const Material& waterMat) {
		int count = 0;
		float h = 0.0f;
		for (int i = 0; i < 4; ++i) {
			const BlockPos n(p.x - (i & 1), p.y, p.z - ((i >> 1) & 1));
			if (region.getMaterial(n.above()) == waterMat) {
				return 1.0f;
			}
			const Material& tm = region.getMaterial(n);
			if (tm == waterMat) {
				const int d = region.getData(n);
				if (d >= 8 || d == 0) {
					h += LiquidBlock::getHeightFromData(d) * 10.0f;
					count += 10;
				}
				h += LiquidBlock::getHeightFromData(d);
				++count;
			} else if (!tm.isSolid()) {
				h += 1.0f;
				++count;
			}
		}
		return 1.0f - h / static_cast<float>(count);
	}

	inline bool isWaterOccluded(BlockID nid, bool transparentLeaves, const GreedyBlockTable& tbl) {
		return nid == 8 || nid == 9 || nid == 79 || isFullAndOpaqueAt(nid, transparentLeaves, tbl);
	}

	inline bool isFlatStillWater(BlockSource& region, const BlockPos& wp, BlockID id, DataID data,
	                             BlockID nUp, BlockID nNorth, BlockID nSouth, BlockID nWest, BlockID nEast,
	                             const GreedyBlockTable& tbl, bool transparentLeaves) {
		if ((id != 8 && id != 9) || (data & 7) != 0) {
			return false;
		}
		if (isWaterOccluded(nUp, transparentLeaves, tbl) ||
		    !isWaterOccluded(nNorth, transparentLeaves, tbl) ||
		    !isWaterOccluded(nSouth, transparentLeaves, tbl) ||
		    !isWaterOccluded(nWest, transparentLeaves, tbl) ||
		    !isWaterOccluded(nEast, transparentLeaves, tbl)) {
			return false;
		}
		const Material& waterMat = Material::getMaterial(MaterialType::Water);
		const float h0 = getWaterCornerHeight(region, wp, waterMat);
		const float h1 = getWaterCornerHeight(region, wp.south(), waterMat);
		const float h2 = getWaterCornerHeight(region, BlockPos(wp.x + 1, wp.y, wp.z + 1), waterMat);
		const float h3 = getWaterCornerHeight(region, wp.east(), waterMat);
		const float expected = 8.0f / 9.0f;
		if (std::abs(h0 - expected) > 1e-4f || std::abs(h1 - expected) > 1e-4f ||
		    std::abs(h2 - expected) > 1e-4f || std::abs(h3 - expected) > 1e-4f) {
			return false;
		}
		if (LiquidBlock::getSlopeAngle(region, wp, waterMat) > -999.0) {
			return false;
		}
		return true;
	}

	inline uint32_t packABGR(float r, float g, float b, float a) {
		const uint32_t rb = static_cast<uint32_t>(Math::clamp(static_cast<int>(r * 255.0f + 0.5f), 0, 255));
		const uint32_t gb = static_cast<uint32_t>(Math::clamp(static_cast<int>(g * 255.0f + 0.5f), 0, 255));
		const uint32_t bb = static_cast<uint32_t>(Math::clamp(static_cast<int>(b * 255.0f + 0.5f), 0, 255));
		const uint32_t ab = static_cast<uint32_t>(Math::clamp(static_cast<int>(a * 255.0f + 0.5f), 0, 255));
		return (ab << 24) | (bb << 16) | (gb << 8) | rb;
	}

	inline float exactUint16ToNorm(uint16_t k) {
		return (k == 0) ? 0.0f : ((static_cast<float>(k) - 0.25f) / 65535.0f);
	}

	using GreedyCell = RenderChunkBuilder::GreedyCell;

	inline uint16_t packLight4(uint8_t blkL4, uint8_t skyL4) {
		return static_cast<uint16_t>((blkL4 & 63u) | ((skyL4 & 63u) << 8));
	}

	inline bool greedySameBase(const GreedyCell& a, const GreedyCell& b) {
		return a.baseKey == b.baseKey &&
		       a.u0 == b.u0 && a.v0 == b.v0 &&
		       a.u1 == b.u1 && a.v1 == b.v1;
	}

	inline bool greedyCanMergeFlat(const GreedyCell& a, const GreedyCell& b) {
		return (b.mergeFlags & 1u) != 0 && greedySameBase(a, b) &&
		       a.c[0] == b.c[0] && a.l4[0] == b.l4[0];
	}

	inline bool greedyCanMergeU(const GreedyCell& a, const GreedyCell& b) {
		return (b.mergeFlags & 2u) != 0 && greedySameBase(a, b) &&
		       a.c[0] == b.c[0] && a.c[3] == b.c[3] &&
		       a.l4[0] == b.l4[0] && a.l4[3] == b.l4[3];
	}

	inline bool greedyCanMergeV(const GreedyCell& a, const GreedyCell& b) {
		return (b.mergeFlags & 4u) != 0 && greedySameBase(a, b) &&
		       a.c[0] == b.c[0] && a.c[1] == b.c[1] &&
		       a.l4[0] == b.l4[0] && a.l4[1] == b.l4[1];
	}

	inline void emitGreedyQuad(Tessellator& t, int face,
	                           float aX, float aY, float aZ,
	                           float bX, float bY, float bZ,
	                           const GreedyCell& cell, bool merged, uint8_t cpuRot = 0) {
		t.quadFacing(static_cast<FacingID>(face));

		const float u0 = cell.u0;
		const float v0 = cell.v0;
		const float u1 = merged ? cell.u0 : cell.u1;
		const float v1 = merged ? cell.v0 : cell.v1;

		// Corner UVs for 1x1 unmerged quad (v0..v3 order per face), rotated by cpuRot (0..3)
		float cu[4], cv[4];
		switch (face) {
		case Facing::DOWN:
			cu[0]=u0; cv[0]=v1; cu[1]=u0; cv[1]=v0; cu[2]=u1; cv[2]=v0; cu[3]=u1; cv[3]=v1; break;
		case Facing::UP:
			cu[0]=u1; cv[0]=v1; cu[1]=u1; cv[1]=v0; cu[2]=u0; cv[2]=v0; cu[3]=u0; cv[3]=v1; break;
		case Facing::NORTH:
			cu[0]=u1; cv[0]=v0; cu[1]=u0; cv[1]=v0; cu[2]=u0; cv[2]=v1; cu[3]=u1; cv[3]=v1; break;
		case Facing::SOUTH:
			cu[0]=u0; cv[0]=v0; cu[1]=u0; cv[1]=v1; cu[2]=u1; cv[2]=v1; cu[3]=u1; cv[3]=v0; break;
		case Facing::WEST:
			cu[0]=u1; cv[0]=v0; cu[1]=u0; cv[1]=v0; cu[2]=u0; cv[2]=v1; cu[3]=u1; cv[3]=v1; break;
		case Facing::EAST:
		default:
			cu[0]=u0; cv[0]=v1; cu[1]=u1; cv[1]=v1; cu[2]=u1; cv[2]=v0; cu[3]=u0; cv[3]=v0; break;
		}
		if (!merged && cpuRot != 0) {
			uint8_t effRot = cpuRot;
			if ((face == Facing::DOWN || face == Facing::NORTH || face == Facing::EAST) && (effRot == 1 || effRot == 2)) {
				effRot = static_cast<uint8_t>(3 - effRot);
			}
			const bool flipRotV = (face == Facing::NORTH || face == Facing::EAST) && (effRot == 1 || effRot == 2);
			auto rotUV = [&](float& u, float& v) {
				const float nu = (u - u0) / (u1 - u0);
				const float nv = (v - v0) / (v1 - v0);
				float ru = nu, rv = nv;
				if (effRot == 1) { ru = nv; rv = flipRotV ? nu : (1.0f - nu); }
				else if (effRot == 2) { ru = 1.0f - nv; rv = flipRotV ? (1.0f - nu) : nu; }
				else if (effRot == 3) { ru = 1.0f - nu; rv = 1.0f - nv; }
				u = u0 + ru * (u1 - u0);
				v = v0 + rv * (v1 - v0);
			};
			for (int i = 0; i < 4; ++i) rotUV(cu[i], cv[i]);
		}

		// Maps each face's vertex index 0..3 to canonical (u,v) corner 0=C00, 1=C10, 2=C11, 3=C01
		static const int kVertToCorner[6][4] = {
			{ 3, 0, 1, 2 }, // DOWN
			{ 2, 1, 0, 3 }, // UP
			{ 3, 2, 1, 0 }, // NORTH
			{ 3, 0, 1, 2 }, // SOUTH
			{ 2, 3, 0, 1 }, // WEST
			{ 1, 0, 3, 2 }  // EAST
		};
		const uint32_t rot = (cell.baseKey >> 8) & 3u;
		const uint32_t isoBit = (cell.baseKey & (1u << 10)) ? 4u : 0u;
		auto emitVert = [&](int vi, float vx, float vy, float vz) {
			const int ci = kVertToCorner[face][vi];
			const uint32_t blkL4 = static_cast<uint32_t>(cell.l4[ci] & 63u);
			const uint32_t skyL4 = static_cast<uint32_t>((cell.l4[ci] >> 8) & 63u);
			uint16_t eu1, ev1;
			if (!merged) {
				eu1 = static_cast<uint16_t>(blkL4 << 10);
				ev1 = static_cast<uint16_t>(skyL4 << 10);
			} else {
				eu1 = static_cast<uint16_t>((blkL4 << 10) | static_cast<uint32_t>(1 + face));
				ev1 = static_cast<uint16_t>((skyL4 << 10) | isoBit | rot);
			}
			t.tex1(exactUint16ToNorm(eu1), exactUint16ToNorm(ev1));
			t.colorABGR(static_cast<int>(cell.c[ci]));
			t.vertexUV(vx, vy, vz, cu[vi], cv[vi]);
		};

		switch (face) {
		case Facing::DOWN:
			emitVert(0, aX, aY, bZ);
			emitVert(1, aX, aY, aZ);
			emitVert(2, bX, aY, aZ);
			emitVert(3, bX, aY, bZ);
			break;
		case Facing::UP:
			emitVert(0, bX, bY, bZ);
			emitVert(1, bX, bY, aZ);
			emitVert(2, aX, bY, aZ);
			emitVert(3, aX, bY, bZ);
			break;
		case Facing::NORTH:
			emitVert(0, aX, bY, aZ);
			emitVert(1, bX, bY, aZ);
			emitVert(2, bX, aY, aZ);
			emitVert(3, aX, aY, aZ);
			break;
		case Facing::SOUTH:
			emitVert(0, aX, bY, bZ);
			emitVert(1, aX, aY, bZ);
			emitVert(2, bX, aY, bZ);
			emitVert(3, bX, bY, bZ);
			break;
		case Facing::WEST:
			emitVert(0, aX, bY, bZ);
			emitVert(1, aX, bY, aZ);
			emitVert(2, aX, aY, aZ);
			emitVert(3, aX, aY, bZ);
			break;
		case Facing::EAST:
		default:
			emitVert(0, bX, aY, bZ);
			emitVert(1, bX, aY, aZ);
			emitVert(2, bX, bY, aZ);
			emitVert(3, bX, bY, bZ);
			break;
		}
	}
}

bool RenderChunkBuilder::_sortBlocks(BlockSource& region, RenderChunk& rc, VisibilityExtimator* VE, bool transparentLeaves, uint8_t lodLevel, bool greedyMeshing) {
	std::fill(std::begin(mHasGreedyLayer), std::end(mHasGreedyLayer), false);
	mHasAnyGreedy = false;
	mNeedsBlockTessCache = false;
	mLightAoBuilt = false;
	mMinGreedyY = 16;
	mMaxGreedyY = -1;

	BlockPos min = rc.getPosition();
	LevelChunk* lc = region.getChunk(min);
	if (!lc) {
		return true;
	}
	const size_t subY = static_cast<size_t>(min.y >> 4);
	const auto subs = lc->getSubChunks();
	const LevelChunk::SubChunk* sc = (subY < subs.size()) ? subs[subY].get() : nullptr;
	if (!sc || !sc->hasBlocks()) {
		if (!skyLit) {
			if (subY >= subs.size() || !sc || !Util::isAllZero(sc->mSkyLight.span())) {
				skyLit = true;
			}
		}
		if (allDark) {
			if (subY >= subs.size() || !sc) {
				allDark = lc->getRawBrightness(ChunkBlockPos(0, min.y, 0), Brightness::MIN) <= 2;
			} else if (!Util::isAllZero(sc->mSkyLight.span()) || !Util::isAllZero(sc->mBlockLight.span())) {
				allDark = false;
			}
		}
		return true;
	}

	if (greedyMeshing) {
		mGreedyVoxelLayer.fill(0);
		std::memset(mGreedyActivePlanes, 0, sizeof(mGreedyActivePlanes));
		std::memset(mGreedyActiveRows, 0, sizeof(mGreedyActiveRows));
	}

	const LevelChunk::SubChunk* scAbove = (subY + 1 < subs.size()) ? subs[subY + 1].get() : nullptr;
	const LevelChunk::SubChunk* scBelow = (subY > 0) ? subs[subY - 1].get() : nullptr;
	auto getNeighborSubChunk = [&](int dx, int dz) -> const LevelChunk::SubChunk* {
		LevelChunk* nlc = region.getChunk(ChunkPos(lc->getPosition().x + dx, lc->getPosition().z + dz));
		if (!nlc) return nullptr;
		const auto nsubs = nlc->getSubChunks();
		return (subY < nsubs.size()) ? nsubs[subY].get() : nullptr;
	};
	const LevelChunk::SubChunk* scWest = getNeighborSubChunk(-1, 0);
	const LevelChunk::SubChunk* scEast = getNeighborSubChunk(1, 0);
	const LevelChunk::SubChunk* scNorth = getNeighborSubChunk(0, -1);
	const LevelChunk::SubChunk* scSouth = getNeighborSubChunk(0, 1);
	const bool checkTopRow = (min.y + RENDERCHUNK_SIDE) < region.getMaxHeight();

	// Evaluate skyLit and allDark once per subchunk using spans instead of 4096 nibble lookups inside the loop
	if (!skyLit && !Util::isAllZero(sc->mSkyLight.span())) {
		skyLit = true;
	}
	if (allDark && (!Util::isAllZero(sc->mSkyLight.span()) || !Util::isAllZero(sc->mBlockLight.span()))) {
		const NibblePair* skyPtr = sc->mSkyLight.data();
		const NibblePair* blkPtr = sc->mBlockLight.data();
		for (size_t i = 0; i < DataLayer<CUBIC_CHUNK_VOLUME>::BYTES; ++i) {
			if ((skyPtr[i].first + blkPtr[i].first) > 2 || (skyPtr[i].second + blkPtr[i].second) > 2) {
				allDark = false;
				break;
			}
		}
	}
	if (checkTopRow && (!skyLit || allDark)) {
		if (scAbove) {
			if (!skyLit && !Util::isAllZero(scAbove->mSkyLight.span())) {
				const NibblePair* topSkyPtr = scAbove->mSkyLight.data();
				for (int lx = 0; lx < RENDERCHUNK_SIDE && !skyLit; ++lx) {
					for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
						if (topSkyPtr[static_cast<size_t>((lz << 3) | (lx << 7))].first > 0) {
							skyLit = true;
							break;
						}
					}
				}
			}
			if (allDark && (!Util::isAllZero(scAbove->mSkyLight.span()) || !Util::isAllZero(scAbove->mBlockLight.span()))) {
				const NibblePair* topSkyPtr = scAbove->mSkyLight.data();
				const NibblePair* topBlkPtr = scAbove->mBlockLight.data();
				for (int lx = 0; lx < RENDERCHUNK_SIDE && allDark; ++lx) {
					for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
						const size_t topPairIdx = static_cast<size_t>((lz << 3) | (lx << 7));
						if ((topSkyPtr[topPairIdx].first + topBlkPtr[topPairIdx].first) > 2) {
							allDark = false;
							break;
						}
					}
				}
			}
		} else {
			const LightLayer& skyLayer = region.getDimension().getSkyLightLayer();
			for (int lx = 0; lx < RENDERCHUNK_SIDE && (!skyLit || allDark); ++lx) {
				for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
					const uint8_t topSky = static_cast<uint8_t>(lc->getBrightness(skyLayer, ChunkBlockPos(lx, min.y + RENDERCHUNK_SIDE, lz)));
					if (topSky > 0) skyLit = true;
					if (allDark && topSky > 2) allDark = false;
					if (skyLit && !allDark) break;
				}
			}
		}
	}
	if (!skyLit || allDark) {
		auto checkHorizontalFace = [&](const LevelChunk::SubChunk* nsc, bool isXFace, int fixedCoord) {
			if (!nsc || (skyLit && !allDark)) {
				return;
			}
			if (Util::isAllZero(nsc->mSkyLight.span()) && Util::isAllZero(nsc->mBlockLight.span())) {
				return;
			}
			const NibblePair* nSky = nsc->mSkyLight.data();
			const NibblePair* nBlk = nsc->mBlockLight.data();
			for (int c = 0; c < RENDERCHUNK_SIDE && (!skyLit || allDark); ++c) {
				const size_t base = isXFace
					? static_cast<size_t>((c << 3) | (fixedCoord << 7))
					: static_cast<size_t>((fixedCoord << 3) | (c << 7));
				for (size_t py = 0; py < 8; ++py) {
					const size_t idx = base | py;
					const uint8_t s0 = nSky[idx].first;
					const uint8_t s1 = nSky[idx].second;
					if (!skyLit && (s0 > 0 || s1 > 0)) {
						skyLit = true;
					}
					if (allDark && ((s0 + nBlk[idx].first) > 2 || (s1 + nBlk[idx].second) > 2)) {
						allDark = false;
					}
					if (skyLit && !allDark) {
						return;
					}
				}
			}
		};
		checkHorizontalFace(scWest, true, 15);
		checkHorizontalFace(scEast, true, 0);
		checkHorizontalFace(scNorth, false, 15);
		checkHorizontalFace(scSouth, false, 0);

		if (min.y > 0 && (!skyLit || allDark) && scBelow) {
			if (!Util::isAllZero(scBelow->mSkyLight.span()) || !Util::isAllZero(scBelow->mBlockLight.span())) {
				const NibblePair* botSky = scBelow->mSkyLight.data();
				const NibblePair* botBlk = scBelow->mBlockLight.data();
				for (int lx = 0; lx < RENDERCHUNK_SIDE && (!skyLit || allDark); ++lx) {
					for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
						const size_t idx = static_cast<size_t>(7 | (lz << 3) | (lx << 7));
						const uint8_t s = botSky[idx].second;
						if (!skyLit && s > 0) {
							skyLit = true;
						}
						if (allDark && (s + botBlk[idx].second) > 2) {
							allDark = false;
						}
						if (skyLit && !allDark) {
							break;
						}
					}
				}
			}
		}
	}

	const GreedyBlockTable& tbl = getGreedyBlockTable();
	uint8_t colSnowfall[16 * 16]{}; // 0=unset, 1=false, 2=true

	auto getBlockIdLocal = [&](int lx, int ly, int lz) -> BlockID {
		const bool inX = (lx >= 0 && lx < 16);
		const bool inY = (ly >= 0 && ly < 16);
		const bool inZ = (lz >= 0 && lz < 16);
		if (inX & inY & inZ) {
			return sc->mBlocks[static_cast<size_t>(ly | (lz << 4) | (lx << 8))];
		}
		if (inX & inZ) {
			if (ly == -1) return scBelow ? scBelow->mBlocks[static_cast<size_t>(15 | (lz << 4) | (lx << 8))] : BlockID::AIR;
			if (ly == 16) return scAbove ? scAbove->mBlocks[static_cast<size_t>(0 | (lz << 4) | (lx << 8))] : BlockID::AIR;
		}
		if (inX & inY) {
			if (lz == -1) return scNorth ? scNorth->mBlocks[static_cast<size_t>(ly | (15 << 4) | (lx << 8))] : BlockID::AIR;
			if (lz == 16) return scSouth ? scSouth->mBlocks[static_cast<size_t>(ly | (0 << 4) | (lx << 8))] : BlockID::AIR;
		}
		if (inY & inZ) {
			if (lx == -1) return scWest ? scWest->mBlocks[static_cast<size_t>(ly | (lz << 4) | (15 << 8))] : BlockID::AIR;
			if (lx == 16) return scEast ? scEast->mBlocks[static_cast<size_t>(ly | (lz << 4) | (0 << 8))] : BlockID::AIR;
		}
		return region.getBlockID(BlockPos(min.x + lx, min.y + ly, min.z + lz));
	};

	auto getDataLocal = [&](int lx, int ly, int lz) -> DataID {
		const bool inX = (lx >= 0 && lx < 16);
		const bool inY = (ly >= 0 && ly < 16);
		const bool inZ = (lz >= 0 && lz < 16);
		if (inX & inY & inZ) {
			return sc->mData.get(static_cast<size_t>(ly | (lz << 4) | (lx << 8)));
		}
		if (inX & inZ) {
			if (ly == -1) return scBelow ? scBelow->mData.get(static_cast<size_t>(15 | (lz << 4) | (lx << 8))) : 0;
			if (ly == 16) return scAbove ? scAbove->mData.get(static_cast<size_t>(0 | (lz << 4) | (lx << 8))) : 0;
		}
		if (inX & inY) {
			if (lz == -1) return scNorth ? scNorth->mData.get(static_cast<size_t>(ly | (15 << 4) | (lx << 8))) : 0;
			if (lz == 16) return scSouth ? scSouth->mData.get(static_cast<size_t>(ly | (0 << 4) | (lx << 8))) : 0;
		}
		if (inY & inZ) {
			if (lx == -1) return scWest ? scWest->mData.get(static_cast<size_t>(ly | (lz << 4) | (15 << 8))) : 0;
			if (lx == 16) return scEast ? scEast->mData.get(static_cast<size_t>(ly | (lz << 4) | (0 << 8))) : 0;
		}
		return region.getData(BlockPos(min.x + lx, min.y + ly, min.z + lz));
	};

	auto isDeepLeafOccluderLocal = [&](int lx, int ly, int lz) -> bool {
		if (!transparentLeaves) return true;
		return isDeepLeafOccluderFromNeighbors(
			getBlockIdLocal(lx, ly - 1, lz),
			getBlockIdLocal(lx, ly + 1, lz),
			getBlockIdLocal(lx, ly, lz - 1),
			getBlockIdLocal(lx, ly, lz + 1),
			getBlockIdLocal(lx - 1, ly, lz),
			getBlockIdLocal(lx + 1, ly, lz),
			tbl);
	};

	for (int lx = 0; lx < RENDERCHUNK_SIDE; ++lx) {
		const int wx = min.x + lx;
		for (int lz = 0; lz < RENDERCHUNK_SIDE; ++lz) {
			const int wz = min.z + lz;
			const size_t colBase = static_cast<size_t>((lz << 4) | (lx << 8));
			uint64_t col0, col1;
			std::memcpy(&col0, &sc->mBlocks[colBase], 8);
			std::memcpy(&col1, &sc->mBlocks[colBase + 8], 8);
			if ((col0 | col1) == 0) {
				continue;
			}

			for (int ly = 0; ly < RENDERCHUNK_SIDE; ++ly) {
				const size_t sbIdx = colBase | static_cast<size_t>(ly);
				const BlockID id = sc->mBlocks[sbIdx];

				if (id == BlockID::AIR) {
					continue;
				}

				auto fetchNeighbors = [&](BlockID& nDown, BlockID& nUp, BlockID& nNorth, BlockID& nSouth, BlockID& nWest, BlockID& nEast) {
					if (lx > 0 && lx < 15 && ly > 0 && ly < 15 && lz > 0 && lz < 15) {
						nDown = sc->mBlocks[sbIdx - 1];
						nUp = sc->mBlocks[sbIdx + 1];
						nNorth = sc->mBlocks[sbIdx - 16];
						nSouth = sc->mBlocks[sbIdx + 16];
						nWest = sc->mBlocks[sbIdx - 256];
						nEast = sc->mBlocks[sbIdx + 256];
					} else {
						nDown = (ly > 0) ? sc->mBlocks[sbIdx - 1]
							: (scBelow ? scBelow->mBlocks[static_cast<size_t>(15 | (lz << 4) | (lx << 8))] : BlockID::AIR);
						nUp = (ly < 15) ? sc->mBlocks[sbIdx + 1]
							: (scAbove ? scAbove->mBlocks[static_cast<size_t>(0 | (lz << 4) | (lx << 8))] : BlockID::AIR);
						nNorth = (lz > 0) ? sc->mBlocks[sbIdx - 16]
							: (scNorth ? scNorth->mBlocks[static_cast<size_t>(ly | (15 << 4) | (lx << 8))] : BlockID::AIR);
						nSouth = (lz < 15) ? sc->mBlocks[sbIdx + 16]
							: (scSouth ? scSouth->mBlocks[static_cast<size_t>(ly | (0 << 4) | (lx << 8))] : BlockID::AIR);
						nWest = (lx > 0) ? sc->mBlocks[sbIdx - 256]
							: (scWest ? scWest->mBlocks[static_cast<size_t>(ly | (lz << 4) | (15 << 8))] : BlockID::AIR);
						nEast = (lx < 15) ? sc->mBlocks[sbIdx + 256]
							: (scEast ? scEast->mBlocks[static_cast<size_t>(ly | (lz << 4) | (0 << 8))] : BlockID::AIR);
					}
				};

				auto recordGreedyVoxel = [&](BlockRenderLayer rl, uint8_t faceMask) {
					const int rlIdx = static_cast<int>(rl);
					mGreedyVoxelLayer[sbIdx] = static_cast<uint8_t>(rlIdx + 1);
					mGreedyVoxelFaceMask[sbIdx] = faceMask;
					const uint16_t bitY = static_cast<uint16_t>(1u << ly);
					const uint16_t bitZ = static_cast<uint16_t>(1u << lz);
					const uint16_t bitX = static_cast<uint16_t>(1u << lx);
					if (faceMask & (1u << Facing::DOWN))  { mGreedyActivePlanes[rlIdx][Facing::DOWN]  |= bitY; mGreedyActiveRows[rlIdx][Facing::DOWN][ly]  |= bitZ; }
					if (faceMask & (1u << Facing::UP))    { mGreedyActivePlanes[rlIdx][Facing::UP]    |= bitY; mGreedyActiveRows[rlIdx][Facing::UP][ly]    |= bitZ; }
					if (faceMask & (1u << Facing::NORTH)) { mGreedyActivePlanes[rlIdx][Facing::NORTH] |= bitZ; mGreedyActiveRows[rlIdx][Facing::NORTH][lz] |= bitY; }
					if (faceMask & (1u << Facing::SOUTH)) { mGreedyActivePlanes[rlIdx][Facing::SOUTH] |= bitZ; mGreedyActiveRows[rlIdx][Facing::SOUTH][lz] |= bitY; }
					if (faceMask & (1u << Facing::WEST))  { mGreedyActivePlanes[rlIdx][Facing::WEST]  |= bitX; mGreedyActiveRows[rlIdx][Facing::WEST][lx]  |= bitY; }
					if (faceMask & (1u << Facing::EAST))  { mGreedyActivePlanes[rlIdx][Facing::EAST]  |= bitX; mGreedyActiveRows[rlIdx][Facing::EAST][lx]  |= bitY; }
					mHasGreedyLayer[rlIdx] = true;
					mHasAnyGreedy = true;
					if (ly < mMinGreedyY) mMinGreedyY = ly;
					if (ly > mMaxGreedyY) mMaxGreedyY = ly;
				};

				// Fast-cull completely buried full-opaque cubes (interior + subchunk borders)
				if (tbl.isFullOpaqueCube[id]) {
					BlockID nDown, nUp, nNorth, nSouth, nWest, nEast;
					fetchNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast);
					uint8_t faceMask = 0;
					if (!isFullAndOpaqueAt(nDown, transparentLeaves, tbl))  faceMask |= (1u << Facing::DOWN);
					if (!isFullAndOpaqueAt(nUp, transparentLeaves, tbl))    faceMask |= (1u << Facing::UP);
					if (!isFullAndOpaqueAt(nNorth, transparentLeaves, tbl)) faceMask |= (1u << Facing::NORTH);
					if (!isFullAndOpaqueAt(nSouth, transparentLeaves, tbl)) faceMask |= (1u << Facing::SOUTH);
					if (!isFullAndOpaqueAt(nWest, transparentLeaves, tbl))  faceMask |= (1u << Facing::WEST);
					if (!isFullAndOpaqueAt(nEast, transparentLeaves, tbl))  faceMask |= (1u << Facing::EAST);
					if (faceMask == 0) {
						continue;
					}
					if (greedyMeshing) {
						recordGreedyVoxel(BlockRenderLayer::RENDERLAYER_OPAQUE, faceMask);
						if (VE) VE->setBlock(BlockPos(wx, min.y + ly, wz), Block::mBlocks[id]);
						continue;
					}
				}

				// Water: fast-cull completely occluded water, and send flat still water to greedy
				if (id == 8 || id == 9) {
					BlockID nDown, nUp, nNorth, nSouth, nWest, nEast;
					fetchNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast);
					if (isWaterOccluded(nDown, transparentLeaves, tbl) && isWaterOccluded(nUp, transparentLeaves, tbl) &&
					    isWaterOccluded(nNorth, transparentLeaves, tbl) && isWaterOccluded(nSouth, transparentLeaves, tbl) &&
					    isWaterOccluded(nWest, transparentLeaves, tbl) && isWaterOccluded(nEast, transparentLeaves, tbl)) {
						continue;
					}
					const BlockPos wp(wx, min.y + ly, wz);
					if (greedyMeshing && isFlatStillWater(region, wp, id, sc->mData.get(sbIdx), nUp, nNorth, nSouth, nWest, nEast, tbl, transparentLeaves)) {
						uint8_t faceMask = 0;
						if (!isWaterOccluded(nDown, transparentLeaves, tbl)) faceMask |= (1u << Facing::DOWN);
						if (!isWaterOccluded(nUp, transparentLeaves, tbl))   faceMask |= (1u << Facing::UP);
						if (faceMask != 0) {
							recordGreedyVoxel(BlockRenderLayer::RENDERLAYER_WATER, faceMask);
							if (VE) VE->setBlock(wp, Block::mBlocks[id]);
						}
						continue;
					}
				}

				// LOD 2+: Cull interior leaf blocks (leaf-on-leaf) and skip far decorative micro-clutter
				if (lodLevel >= 2) {
					const BlockGraphics* bg = BlockGraphics::mBlocks[id];
					if (bg && isSmallClutterShape(bg->getBlockShape())) {
						continue;
					}
					if (tbl.isLeaf[id]) {
						BlockID nDown, nUp, nNorth, nSouth, nWest, nEast;
						fetchNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast);
						auto isLeafOrOpaque = [&](BlockID nid) -> bool {
							return tbl.isFullOpaqueCube[nid] || tbl.isLeaf[nid];
						};
						if (isLeafOrOpaque(nDown) && isLeafOrOpaque(nUp) &&
						    isLeafOrOpaque(nNorth) && isLeafOrOpaque(nSouth) &&
						    isLeafOrOpaque(nWest) && isLeafOrOpaque(nEast)) {
							continue;
						}
					}
				}

				const BlockPos p(wx, min.y + ly, wz);
				const Block& block = *Block::mBlocks[id];
				if (VE) {
					VE->setBlock(p, &block);
				}

				auto computeLeafRenderLayer = [&](BlockID nDown, BlockID nUp, BlockID nNorth, BlockID nSouth, BlockID nWest, BlockID nEast) -> BlockRenderLayer {
					const int colIdx = lz * 16 + lx;
					if (colSnowfall[colIdx] == 0) {
						colSnowfall[colIdx] = lc->getBiome(ChunkBlockPos(lx, 0, lz)).canHaveSnowfall() ? 2 : 1;
					}
					const bool isSeasonsTinted = transparentLeaves && (colSnowfall[colIdx] == 2);
					const DataID cellData = sc->mData.get(sbIdx);
					const int leafType = Block::mLeaves->getBlockState(BlockState::MappedType).get<int>(cellData);
					if (leafType == enum_cast(OldLeafBlock::LeafType::Jungle) ||
					    isDeepLeafFromNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast, tbl)) {
						return isSeasonsTinted ? BlockRenderLayer::RENDERLAYER_SEASONS_OPAQUE : BlockRenderLayer::RENDERLAYER_OPAQUE;
					}
					if (isSeasonsTinted) {
						return BlockRenderLayer::RENDERLAYER_SEASONS_OPTIONAL_ALPHATEST;
					}
					return transparentLeaves ? BlockRenderLayer::RENDERLAYER_OPTIONAL_ALPHATEST : BlockRenderLayer::RENDERLAYER_OPAQUE;
				};

				// Fast-cull completely occluded glass/ice/fast-leaves, and route all other full-cube blocks to greedy
				if (greedyMeshing && tbl.canGreedyCube[id]) {
					BlockID nDown, nUp, nNorth, nSouth, nWest, nEast;
					fetchNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast);
					const BlockID nArr[6] = { nDown, nUp, nNorth, nSouth, nWest, nEast };
					uint8_t faceMask = 0;

					if (tbl.isGlassOrIce[id]) {
						for (int f = 0; f < 6; ++f) {
							const BlockID nid = nArr[f];
							if (nid != id && !isFullAndOpaqueAt(nid, transparentLeaves, tbl)) {
								faceMask |= static_cast<uint8_t>(1u << f);
							}
						}
					} else if (tbl.isLeaf[id]) {
						if (!transparentLeaves) {
							for (int f = 0; f < 6; ++f) {
								if (!isFullAndOpaqueAt(nArr[f], transparentLeaves, tbl)) {
									faceMask |= static_cast<uint8_t>(1u << f);
								}
							}
						} else {
							static const int kNx[6] = { 0, 0, 0, 0, -1, 1 };
							static const int kNy[6] = { -1, 1, 0, 0, 0, 0 };
							static const int kNz[6] = { 0, 0, -1, 1, 0, 0 };
							const bool thisOpaque = isDeepLeafOccluderFromNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast, tbl);
							for (int f = 0; f < 6; ++f) {
								const BlockID nid = nArr[f];
								if (thisOpaque) {
									if (!isFullAndOpaqueAt(nid, transparentLeaves, tbl) &&
									    !isDeepLeafOccluderLocal(lx + kNx[f], ly + kNy[f], lz + kNz[f])) {
										faceMask |= static_cast<uint8_t>(1u << f);
									}
								} else if (nid == BlockID::AIR) {
									faceMask |= static_cast<uint8_t>(1u << f);
								} else {
									if (Block::mInvisibleBedrock && nid == Block::mInvisibleBedrock->mID) continue;
									if (tbl.isLeaf[nid]) {
										if (f == Facing::WEST || f == Facing::NORTH || f == Facing::UP) continue;
										if (isDeepLeafOccluderLocal(lx + kNx[f], ly + kNy[f], lz + kNz[f])) continue;
										faceMask |= static_cast<uint8_t>(1u << f);
									} else if ((Block::mStoneSlab && nid == Block::mStoneSlab->mID) ||
									           (Block::mWoodenSlab && nid == Block::mWoodenSlab->mID)) {
										const DataID ndata = getDataLocal(lx + kNx[f], ly + kNy[f], lz + kNz[f]);
										const bool isBottom = SlabBlock::isBottomSlab(ndata);
										if (!((f == Facing::UP && isBottom) || (f == Facing::DOWN && !isBottom))) {
											faceMask |= static_cast<uint8_t>(1u << f);
										}
									} else if (!isFullAndOpaqueAt(nid, transparentLeaves, tbl)) {
										faceMask |= static_cast<uint8_t>(1u << f);
									}
								}
							}
						}
					} else {
						for (int f = 0; f < 6; ++f) {
							if (!isFullAndOpaqueAt(nArr[f], transparentLeaves, tbl)) {
								faceMask |= static_cast<uint8_t>(1u << f);
							}
						}
					}

					if (faceMask == 0) {
						continue;
					}
					const BlockRenderLayer renderLayer = tbl.isLeaf[id]
						? computeLeafRenderLayer(nDown, nUp, nNorth, nSouth, nWest, nEast)
						: block.getRenderLayer(region, p);
					recordGreedyVoxel(renderLayer, faceMask);
					continue;
				}

				BlockRenderLayer renderLayer;
				if (tbl.isLeaf[id]) {
					BlockID nDown, nUp, nNorth, nSouth, nWest, nEast;
					fetchNeighbors(nDown, nUp, nNorth, nSouth, nWest, nEast);
					renderLayer = computeLeafRenderLayer(nDown, nUp, nNorth, nSouth, nWest, nEast);
				} else {
					renderLayer = block.getRenderLayer(region, p);
				}

				if (block.canHaveExtraData()) {
					const uint16_t extraData = region.getExtraData(p);
					if (extraData != 0) {
						auto& pBlock = Block::mBlocks[extraData & 0xFF];
						if (pBlock != nullptr) {
							mQueues[pBlock->getRenderLayer()].add(p);
							mNeedsBlockTessCache = true;
						}
					}
				}

				const int extraLayers = block.getExtraRenderLayers();
				if (extraLayers != 0) {
					for (int i = 0; i < enum_cast(BlockRenderLayer::_RENDERLAYER_COUNT); i++) {
						if ((extraLayers & (1 << i)) != 0) {
							mQueues[i].add(p);
							mNeedsBlockTessCache = true;
						}
					}
				}

				mQueues[renderLayer].add(p);
				mNeedsBlockTessCache = true;
			}
		}
	}

	return true;
}

void RenderChunkBuilder::_buildLightAoCache(const BlockPos& rcPos, BlockSource& region) {
	if (mLightAoBuilt) return;
	mLightAoBuilt = true;

	const GreedyBlockTable& tbl = getGreedyBlockTable();
	LevelChunk* lc = region.getChunk(rcPos);
	const size_t subY = static_cast<size_t>(rcPos.y >> 4);
	auto getSub = [&](LevelChunk* c, size_t sy) -> const LevelChunk::SubChunk* {
		if (!c) return nullptr;
		const auto subs = c->getSubChunks();
		return (sy < subs.size()) ? subs[sy].get() : nullptr;
	};
	const LevelChunk::SubChunk* sc = getSub(lc, subY);
	const LevelChunk::SubChunk* scAbove = (rcPos.y + RENDERCHUNK_SIDE < region.getMaxHeight()) ? getSub(lc, subY + 1) : nullptr;
	const LevelChunk::SubChunk* scBelow = (subY > 0) ? getSub(lc, subY - 1) : nullptr;
	auto getNeighborSub = [&](int dx, int dz) -> const LevelChunk::SubChunk* {
		if (!lc) return nullptr;
		LevelChunk* nlc = region.getChunk(ChunkPos(lc->getPosition().x + dx, lc->getPosition().z + dz));
		return getSub(nlc, subY);
	};
	const LevelChunk::SubChunk* scWest  = getNeighborSub(-1, 0);
	const LevelChunk::SubChunk* scEast  = getNeighborSub(1, 0);
	const LevelChunk::SubChunk* scNorth = getNeighborSub(0, -1);
	const LevelChunk::SubChunk* scSouth = getNeighborSub(0, 1);

	auto packCell = [&](BlockID bid, uint8_t sky, uint8_t rawBlk, int wx, int wy, int wz) -> uint16_t {
		uint8_t blk = std::max<uint8_t>(rawBlk, tbl.lightEmission[bid]);
		if (sky == 0 && blk == 0 && tbl.isHalfSlab[bid] && wy > 0) {
			const BlockPos belowPos(wx, wy - 1, wz);
			const BlockID bBid = region.getBlockID(belowPos);
			const BrightnessPair bBp = region.getLightColor(belowPos, Brightness(tbl.lightEmission[bBid]));
			sky = bBp.sky;
			blk = bBp.block;
		}
		return static_cast<uint16_t>(((sky & 15) << 4) | (blk & 15) | tbl.aoBlockFlags[bid]);
	};

	auto packSub = [&](const LevelChunk::SubChunk* s, int sx, int sy, int sz, int wx, int wy, int wz) -> uint16_t {
		if (!s) return static_cast<uint16_t>((15u << 4) | 0x400u);
		const size_t idx = static_cast<size_t>(sy | (sz << 4) | (sx << 8));
		return packCell(s->mBlocks[idx], s->mSkyLight.get(idx), s->mBlockLight.get(idx), wx, wy, wz);
	};

	const int yStart = (mMinGreedyY <= mMaxGreedyY) ? std::max(0, mMinGreedyY) : 0;
	const int yEnd = (mMinGreedyY <= mMaxGreedyY) ? std::min(17, mMaxGreedyY + 2) : 17;
	const int lyBegin = std::max(0, yStart - 1);
	const int lyEnd = std::min(15, yEnd - 1);
	const int maxHeight = region.getMaxHeight();
	const uint16_t belowWorldVal = tbl.aoBlockFlags[0];
	const uint16_t aboveWorldVal = static_cast<uint16_t>(((region.getDimension().getSkyLight() & 15) << 4) | tbl.aoBlockFlags[0]);

	for (int x = 0; x < 18; ++x) {
		const int lx = x - 1;
		const int wx = rcPos.x + lx;
		const bool inX = (lx >= 0 && lx < 16);
		for (int z = 0; z < 18; ++z) {
			const int lz = z - 1;
			const int wz = rcPos.z + lz;
			const bool inZ = (lz >= 0 && lz < 16);
			uint16_t* colOut = &mLightAoCache[static_cast<size_t>((x * 18 + z) * 18)];

			if (sc && inX && inZ) {
				if (yStart == 0) {
					const int wy0 = rcPos.y - 1;
					colOut[0] = (wy0 < 0) ? belowWorldVal : packSub(scBelow, lx, 15, lz, wx, wy0, wz);
				}
				const size_t colBase = static_cast<size_t>((lz << 4) | (lx << 8));
				const BlockID* blkCol = &sc->mBlocks[colBase];
				const NibblePair* skyCol = &sc->mSkyLight.data()[colBase >> 1];
				const NibblePair* blkLightCol = &sc->mBlockLight.data()[colBase >> 1];
				for (int ly = lyBegin; ly <= lyEnd; ++ly) {
					const NibblePair sp = skyCol[ly >> 1];
					const NibblePair bp = blkLightCol[ly >> 1];
					const uint8_t sky = (ly & 1) ? sp.second : sp.first;
					const uint8_t rawBlk = (ly & 1) ? bp.second : bp.first;
					colOut[ly + 1] = packCell(blkCol[ly], sky, rawBlk, wx, rcPos.y + ly, wz);
				}
				if (yEnd == 17) {
					const int wy16 = rcPos.y + 16;
					colOut[17] = (wy16 >= maxHeight) ? aboveWorldVal : packSub(scAbove, lx, 0, lz, wx, wy16, wz);
				}
				continue;
			}

			for (int y = yStart; y <= yEnd; ++y) {
				const int ly = y - 1;
				const int wy = rcPos.y + ly;
				if (wy < 0) {
					colOut[y] = belowWorldVal;
					continue;
				}
				if (wy >= maxHeight) {
					colOut[y] = aboveWorldVal;
					continue;
				}
				const bool inY = (ly >= 0 && ly < 16);
				uint16_t val;
				if (inX && inY && inZ) {
					val = packSub(sc, lx, ly, lz, wx, wy, wz);
				} else if (inX && inZ && ly == -1) {
					val = packSub(scBelow, lx, 15, lz, wx, wy, wz);
				} else if (inX && inZ && ly == 16) {
					val = packSub(scAbove, lx, 0, lz, wx, wy, wz);
				} else if (inX && inY && lz == -1) {
					val = packSub(scNorth, lx, ly, 15, wx, wy, wz);
				} else if (inX && inY && lz == 16) {
					val = packSub(scSouth, lx, ly, 0, wx, wy, wz);
				} else if (inY && inZ && lx == -1) {
					val = packSub(scWest, 15, ly, lz, wx, wy, wz);
				} else if (inY && inZ && lx == 16) {
					val = packSub(scEast, 0, ly, lz, wx, wy, wz);
				} else {
					const BlockPos wp(wx, wy, wz);
					const BlockID bid = region.getBlockID(wp);
					const BrightnessPair bp = region.getLightColor(wp, Brightness(tbl.lightEmission[bid]));
					val = packCell(bid, bp.sky, bp.block, wx, wy, wz);
				}
				colOut[y] = val;
			}
		}
	}
}

void RenderChunkBuilder::_greedyMeshPass(RenderChunk& rc, BlockSource& region, uint8_t lodLevel, bool smoothLighting, bool transparentLeaves, BlockRenderLayer targetLayer) {
	auto& t = renderer->getTessellator();
	const BlockPos rcPos = rc.getPosition();
	const GreedyBlockTable& tbl = getGreedyBlockTable();
	const bool isWaterPass = (targetLayer == BlockRenderLayer::RENDERLAYER_WATER);
	const bool isSeasonsLayer = (targetLayer == BlockRenderLayer::RENDERLAYER_SEASONS_OPAQUE ||
	                             targetLayer == BlockRenderLayer::RENDERLAYER_SEASONS_OPTIONAL_ALPHATEST);
	const int rlIdx = static_cast<int>(targetLayer);
	const uint8_t layerTag = static_cast<uint8_t>(rlIdx + 1);

	static std::atomic<uint64_t> sGreedyInputFaces{0};
	static std::atomic<uint64_t> sGreedyOutputQuads{0};
	static std::atomic<uint64_t> sGrassIn{0}, sGrassOut{0};
	static std::atomic<uint64_t> sDirtIn{0}, sDirtOut{0};
	static std::atomic<uint64_t> sStoneIn{0}, sStoneOut{0};
	static std::atomic<uint64_t> sWaterIn{0}, sWaterOut{0};
	static std::atomic<uint64_t> sLeavesIn{0}, sLeavesOut{0};
	static std::atomic<uint64_t> sOtherIn{0}, sOtherOut{0};
	static const bool sLogStats = (std::getenv("MCPE_GREEDY_STATS") != nullptr);

	const bool upsideDownLight = region.getDimensionConst().hasUpsideDownLight();
	const int udIdx = upsideDownLight ? 1 : 0;
	const float kFaceShade[6] = {
		upsideDownLight ? 0.95f : 0.5f,
		upsideDownLight ? 0.7f : 1.0f,
		0.8f, 0.8f, 0.6f, 0.6f
	};
	static const int kNx[6] = { 0, 0, 0, 0, -1, 1 };
	static const int kNy[6] = { -1, 1, 0, 0, 0, 0 };
	static const int kNz[6] = { 0, 0, -1, 1, 0, 0 };
	static const int kCornerSU[4] = { -1, 1, 1, -1 };
	static const int kCornerSV[4] = { -1, -1, 1, 1 };

	LevelChunk* lc = region.getChunk(rcPos);
	const size_t subY = static_cast<size_t>(rcPos.y >> 4);
	const auto subs = lc ? lc->getSubChunks() : buffer_span<std::unique_ptr<LevelChunk::SubChunk>>{};
	const LevelChunk::SubChunk* sc = (subY < subs.size()) ? subs[subY].get() : nullptr;
	const LevelChunk::SubChunk* scAbove = (subY + 1 < subs.size()) ? subs[subY + 1].get() : nullptr;

	auto getCache = [&](int tx, int ty, int tz) -> uint16_t {
		return mLightAoCache[static_cast<size_t>((tx * 18 + tz) * 18 + ty)];
	};

	uint32_t grassColCache[16 * 16];
	bool grassColValid[16 * 16];
	if (targetLayer == BlockRenderLayer::RENDERLAYER_OPAQUE) {
		std::memset(grassColValid, 0, sizeof(grassColValid));
	}
	uint32_t leafColCache[16 * 16 * 4];
	uint8_t leafColValid[16 * 16];
	if (!isWaterPass && !isSeasonsLayer) {
		std::memset(leafColValid, 0, sizeof(leafColValid));
	}
	const Color* waterBiomeCache[18 * 18];
	if (isWaterPass) {
		std::memset(waterBiomeCache, 0, sizeof(waterBiomeCache));
	}

	auto& grid = mGreedyGrid;

	uint64_t chunkInFaces = 0;
	uint64_t chunkOutQuads = 0;
	uint64_t cGrassIn = 0, cGrassOut = 0;
	uint64_t cDirtIn = 0, cDirtOut = 0;
	uint64_t cStoneIn = 0, cStoneOut = 0;
	uint64_t cWaterIn = 0, cWaterOut = 0;
	uint64_t cLeavesIn = 0, cLeavesOut = 0;
	uint64_t cOtherIn = 0, cOtherOut = 0;

	const float topYOffset = isWaterPass ? (8.0f / 9.0f - 0.001f) : 1.0f;
	const bool smoothLightHereBase = smoothLighting && (lodLevel < 3);

	for (int face = Facing::DOWN; face <= Facing::EAST; ++face) {
		uint16_t planeMask = mGreedyActivePlanes[rlIdx][face];
		if (!planeMask) continue;

		const int nxOff = kNx[face], nyOff = kNy[face], nzOff = kNz[face];
		const int t1x = (face < 4) ? 1 : 0;
		const int t1z = (face < 4) ? 0 : 1;
		const int t2y = (face < 2) ? 0 : 1;
		const int t2z = (face < 2) ? 1 : 0;

		while (planeMask) {
			const int plane = __builtin_ctz(planeMask);
			planeMask &= static_cast<uint16_t>(planeMask - 1);

			uint16_t validRowMask[16]{};
			uint16_t usedMask[16]{};
			uint16_t activeRows = mGreedyActiveRows[rlIdx][face][plane];

			while (activeRows) {
				const int v = __builtin_ctz(activeRows);
				activeRows &= static_cast<uint16_t>(activeRows - 1);
				uint16_t rowValid = 0;
				for (int u = 0; u < RENDERCHUNK_SIDE; ++u) {
					int lx, ly, lz;
					if (face < 2) {
						lx = u; ly = plane; lz = v;
					} else if (face < 4) {
						lx = u; ly = v; lz = plane;
					} else {
						lx = plane; ly = v; lz = u;
					}

					const size_t sbIdx = static_cast<size_t>(ly | (lz << 4) | (lx << 8));
					if (mGreedyVoxelLayer[sbIdx] != layerTag ||
					    (mGreedyVoxelFaceMask[sbIdx] & (1u << face)) == 0) {
						continue;
					}

					const FullBlock fb = sc
						? FullBlock(sc->mBlocks[sbIdx], sc->mData.get(sbIdx))
						: region.getBlockAndData(BlockPos(rcPos.x + lx, rcPos.y + ly, rcPos.z + lz));
					if (fb.id == BlockID::AIR) continue;

					rowValid |= static_cast<uint16_t>(1u << u);
					const int gIdx = v * RENDERCHUNK_SIDE + u;
					const BlockPos wp(rcPos.x + lx, rcPos.y + ly, rcPos.z + lz);
					const int ntx = lx + 1 + nxOff;
					const int nty = ly + 1 + nyOff;
					const int ntz = lz + 1 + nzOff;
					const uint16_t nRaw = getCache(ntx, nty, ntz);
					const uint8_t nBlk = static_cast<uint8_t>(nRaw & 15u);
					const uint8_t nSky = static_cast<uint8_t>((nRaw >> 4) & 15u);

					GreedyCell& cell = grid[gIdx];
					++chunkInFaces;
					if (isWaterPass) ++cWaterIn;
					else if (fb.id == 2) ++cGrassIn;
					else if (fb.id == 3) ++cDirtIn;
					else if (fb.id == 1) ++cStoneIn;
					else if (tbl.isLeaf[fb.id]) ++cLeavesIn;
					else ++cOtherIn;

					float tintR = 1.0f, tintG = 1.0f, tintB = 1.0f, baseAlpha = 1.0f;
					bool smoothLightHere = smoothLightHereBase;

					if (isWaterPass) {
						cell.baseKey = 9u; // id=9, rot=0, iso=0, emissive=0, enableAO=0
						const BlockGraphics* bg = BlockGraphics::mBlocks[9];
						if (bg) {
							const TextureUVCoordinateSet& tex = bg->getTexture(face == Facing::DOWN ? Facing::DOWN : Facing::UP, 0);
							cell.u0 = tex._u0; cell.v0 = tex._v0; cell.u1 = tex._u1; cell.v1 = tex._v1;
						} else {
							cell.u0 = cell.v0 = cell.u1 = cell.v1 = 0.0f;
						}
						smoothLightHere = smoothLightHere && (face == Facing::UP);
						const float shade = kFaceShade[face];

						const Color* biomeCols[9];
						const Color* firstCol = nullptr;
						bool useSimpleDepthBlend = true;
						for (int bx = -1; bx <= 1; ++bx) {
							for (int bz = -1; bz <= 1; ++bz) {
								const int wIdx = (lx + bx + 1) * 18 + (lz + bz + 1);
								const Color* bc = waterBiomeCache[wIdx];
								if (!bc) {
									bc = &region.getBiome(BlockPos(wp.x + bx, wp.y, wp.z + bz)).mWaterColor;
									waterBiomeCache[wIdx] = bc;
								}
								if (firstCol && bc != firstCol) useSimpleDepthBlend = false;
								firstCol = bc;
								biomeCols[(bx + 1) * 3 + (bz + 1)] = bc;
							}
						}

						float cR[4], cG[4], cB[4], cA[4];
						if (useSimpleDepthBlend) {
							const float d = findWaterDepth(region, wp, firstCol->a);
							for (int ci = 0; ci < 4; ++ci) {
								cR[ci] = firstCol->r;
								cG[ci] = firstCol->g;
								cB[ci] = firstCol->b;
								cA[ci] = d;
							}
						} else {
							float inR[9], inG[9], inB[9], inA[9];
							for (int bx = -1; bx <= 1; ++bx) {
								for (int bz = -1; bz <= 1; ++bz) {
									const int idx9 = (bx + 1) * 3 + (bz + 1);
									const Color* bc = biomeCols[idx9];
									inR[idx9] = bc->r;
									inG[idx9] = bc->g;
									inB[idx9] = bc->b;
									inA[idx9] = findWaterDepth(region, BlockPos(wp.x + bx, wp.y, wp.z + bz), bc->a);
								}
							}
							// Canonical corners: 0=C00(0,0), 1=C10(1,0), 2=C11(1,1), 3=C01(0,1)
							static const int kCornerX[4] = { 0, 1, 1, 0 };
							static const int kCornerZ[4] = { 0, 0, 1, 1 };
							for (int ci = 0; ci < 4; ++ci) {
								const int x0 = kCornerX[ci], z0 = kCornerZ[ci];
								const int i00 = x0 * 3 + z0;
								const int i10 = (x0 + 1) * 3 + z0;
								const int i11 = (x0 + 1) * 3 + (z0 + 1);
								const int i01 = x0 * 3 + (z0 + 1);
								cR[ci] = (inR[i00] + inR[i10] + inR[i11] + inR[i01]) * 0.25f;
								cG[ci] = (inG[i00] + inG[i10] + inG[i11] + inG[i01]) * 0.25f;
								cB[ci] = (inB[i00] + inB[i10] + inB[i11] + inB[i01]) * 0.25f;
								cA[ci] = (inA[i00] + inA[i10] + inA[i11] + inA[i01]) * 0.25f;
							}
						}

						if (face == Facing::DOWN) {
							const uint32_t pk = packABGR(cR[0] * shade, cG[0] * shade, cB[0] * shade, cA[0] * shade);
							const uint16_t lpk = packLight4(static_cast<uint8_t>(nBlk << 2), static_cast<uint8_t>(nSky << 2));
							for (int ci = 0; ci < 4; ++ci) {
								cell.c[ci] = pk;
								cell.l4[ci] = lpk;
							}
							cell.mergeFlags = 7u; // isFlat | canMergeU | canMergeV
						} else {
							const uint16_t selfRaw = getCache(lx + 1, ly + 1, lz + 1);
							const uint8_t thisBlk = (selfRaw & 0x400u) ? static_cast<uint8_t>(selfRaw & 15u) : 11u;
							const uint8_t thisSky = (selfRaw & 0x400u) ? static_cast<uint8_t>((selfRaw >> 4) & 15u) : 11u;
							auto unpackWaterBlk = [&](uint16_t d) -> uint8_t {
								return (d & 0x400u) ? static_cast<uint8_t>(d & 15u) : thisBlk;
							};
							auto unpackWaterSky = [&](uint16_t d) -> uint8_t {
								return (d & 0x400u) ? static_cast<uint8_t>((d >> 4) & 15u) : thisSky;
							};
							const uint8_t l0b = unpackWaterBlk(nRaw);
							const uint8_t l0s = unpackWaterSky(nRaw);
							if (!smoothLightHere) {
								const uint16_t lpk = packLight4(static_cast<uint8_t>(l0b << 2), static_cast<uint8_t>(l0s << 2));
								for (int ci = 0; ci < 4; ++ci) {
									cell.c[ci] = packABGR(cR[ci] * shade, cG[ci] * shade, cB[ci] * shade, cA[ci]);
									cell.l4[ci] = lpk;
								}
							} else {
								for (int ci = 0; ci < 4; ++ci) {
									const int sU = kCornerSU[ci];
									const int sV = kCornerSV[ci];
									const int d1x = sU * t1x, d1z = sU * t1z;
									const int d2y = sV * t2y, d2z = sV * t2z;
									const uint16_t d1 = getCache(ntx + d1x, nty, ntz + d1z);
									const uint16_t d2 = getCache(ntx, nty + d2y, ntz + d2z);
									const uint16_t dc = getCache(ntx + d1x, nty + d2y, ntz + d1z + d2z);
									cell.c[ci] = packABGR(cR[ci] * shade, cG[ci] * shade, cB[ci] * shade, cA[ci]);
									const uint8_t b4 = static_cast<uint8_t>(l0b + unpackWaterBlk(d1) + unpackWaterBlk(d2) + unpackWaterBlk(dc));
									const uint8_t s4 = static_cast<uint8_t>(l0s + unpackWaterSky(d1) + unpackWaterSky(d2) + unpackWaterSky(dc));
									cell.l4[ci] = packLight4(b4, s4);
								}
							}
							const bool canU = (cell.c[0] == cell.c[1] && cell.c[3] == cell.c[2] &&
							                   cell.l4[0] == cell.l4[1] && cell.l4[3] == cell.l4[2]);
							const bool canV = (cell.c[0] == cell.c[3] && cell.c[1] == cell.c[2] &&
							                   cell.l4[0] == cell.l4[3] && cell.l4[1] == cell.l4[2]);
							const bool flat = canU && canV && (cell.c[0] == cell.c[3] && cell.l4[0] == cell.l4[3]);
							cell.mergeFlags = static_cast<uint8_t>((flat ? 1u : 0u) | (canU ? 2u : 0u) | (canV ? 4u : 0u));
						}
					} else {
						const Block& block = *Block::mBlocks[fb.id];
						const BlockGraphics& bg = *BlockGraphics::mBlocks[fb.id];
						const int colIdx = lz * 16 + lx;
						BlockID topId = BlockID::AIR;
						bool topIdLoaded = false;
						auto getTopId = [&]() -> BlockID {
							if (!topIdLoaded) {
								topIdLoaded = true;
								if (ly < 15 && sc) {
									topId = sc->mBlocks[sbIdx + 1];
								} else if (ly == 15 && scAbove) {
									topId = scAbove->mBlocks[static_cast<size_t>(0 | (lz << 4) | (lx << 8))];
								} else {
									topId = region.getBlockID(wp.above());
								}
							}
							return topId;
						};

						DataID calcData = fb.data;
						if (fb.id == 2 && face >= Facing::NORTH) {
							const BlockID aboveBid = getTopId();
							const Block* aboveBlk = Block::mBlocks[aboveBid];
							if (aboveBid != 0 && aboveBlk &&
							    (aboveBlk->getMaterial().isType(MaterialType::TopSnow) ||
							     aboveBlk->getMaterial().isType(MaterialType::Snow))) {
								calcData = block.calcVariant(region, wp, fb.data);
							} else {
								if (!grassColValid[colIdx]) {
									grassColCache[colIdx] = lc
										? static_cast<uint32_t>(lc->getGrassColor(ChunkBlockPos(lx, 0, lz)))
										: static_cast<uint32_t>(region.getGrassColor(wp));
									grassColValid[colIdx] = true;
								}
								calcData = static_cast<DataID>(static_cast<const GrassBlock&>(block).getSideVariantFromGrassColor(static_cast<int>(grassColCache[colIdx])));
							}
						}

						const FacingID mappedFace = block.getMappedFace(static_cast<FacingID>(face), calcData);
						const TextureUVCoordinateSet& tex = bg.getTexture(mappedFace, block.getVariant(calcData));
						cell.u0 = tex._u0; cell.v0 = tex._v0; cell.u1 = tex._u1; cell.v1 = tex._v1;

						uint8_t rot = 0;
						if (bg.getBlockShape() == BlockShape::TREE) {
							const int facing = Block::mQuartzBlock->getBlockState(BlockState::Direction).get<int>(calcData);
							if (facing == RotatedPillarBlock::FACING_X) {
								if (face == Facing::NORTH || face == Facing::SOUTH || face == Facing::UP || face == Facing::DOWN) {
									rot = 1;
								}
							} else if (facing == RotatedPillarBlock::FACING_Z) {
								if (face == Facing::EAST || face == Facing::WEST) {
									rot = 1;
								}
							}
						}
						const bool isIsotropic = (rot == 0) && bg.isTextureIsotropic(static_cast<FacingID>(face));
						const bool isEmissive = tbl.isEmissive[fb.id];
						const bool enableAO = smoothLightHere && tbl.useAO[fb.id];
						cell.baseKey = static_cast<uint32_t>(fb.id) |
						               (static_cast<uint32_t>(rot) << 8) |
						               (isIsotropic ? (1u << 10) : 0u) |
						               (isEmissive ? (1u << 11) : 0u) |
						               (enableAO ? (1u << 12) : 0u);

						if (fb.id == 2 && face == Facing::UP) {
							if (!grassColValid[colIdx]) {
								grassColCache[colIdx] = lc
									? static_cast<uint32_t>(lc->getGrassColor(ChunkBlockPos(lx, 0, lz)))
									: static_cast<uint32_t>(region.getGrassColor(wp));
								grassColValid[colIdx] = true;
							}
							const uint32_t gcol = grassColCache[colIdx];
							tintR = static_cast<float>((gcol >> 16) & 0xFF) / 255.0f;
							tintG = static_cast<float>((gcol >> 8) & 0xFF) / 255.0f;
							tintB = static_cast<float>(gcol & 0xFF) / 255.0f;
						} else if (tbl.isLeaf[fb.id]) {
							int argb;
							if (!isSeasonsLayer) {
								const int leafSlot = (fb.id == 18) ? (calcData & 3) : 0;
								const uint8_t bit = static_cast<uint8_t>(1u << leafSlot);
								if ((leafColValid[colIdx] & bit) == 0) {
									leafColCache[colIdx * 4 + leafSlot] = static_cast<uint32_t>(block.getColor(region, wp, calcData));
									leafColValid[colIdx] |= bit;
								}
								argb = static_cast<int>(leafColCache[colIdx * 4 + leafSlot]);
							} else {
								argb = block.getColor(region, wp, calcData);
							}
							if (argb != -1 && argb != 0xFFFFFF) {
								tintR = static_cast<float>((argb >> 16) & 0xFF) / 255.0f;
								tintG = static_cast<float>((argb >> 8) & 0xFF) / 255.0f;
								tintB = static_cast<float>(argb & 0xFF) / 255.0f;
							}
						}
						if (isSeasonsLayer) {
							tintB = 1.0f;
						}

						if (!enableAO) {
							const float flatShade = tbl.flatShadeLut[udIdx][fb.id][face];
							const uint32_t pk = isSeasonsLayer
								? packABGR(tintR, tintG, tintB, flatShade)
								: packABGR(tintR * flatShade, tintG * flatShade, tintB * flatShade, baseAlpha);
							const uint16_t lpk = packLight4(static_cast<uint8_t>(nBlk << 2), static_cast<uint8_t>(nSky << 2));
							for (int ci = 0; ci < 4; ++ci) {
								cell.c[ci] = pk;
								cell.l4[ci] = lpk;
							}
							cell.mergeFlags = 7u;
						} else {
							uint8_t topGammaBid = fb.id;
							if (face >= Facing::NORTH) {
								const BlockID tId = getTopId();
								const Block* topBlk = Block::mBlocks[tId];
								const BlockGraphics* topBg = BlockGraphics::mBlocks[tId];
								if (topBlk && topBg && topBg->getBlockShape() != BlockShape::INVISIBLE) {
									topGammaBid = tId;
								}
							}
							const bool isTranslucent = tbl.isTranslucent[fb.id];
							const bool hasTint = (tintR != 1.0f || tintG != 1.0f || tintB != 1.0f);
							const uint16_t defRaw = Block::mSolid[fb.id] ? nRaw : getCache(lx + 1, ly + 1, lz + 1);
							const uint8_t defBlk = static_cast<uint8_t>(defRaw & 15u);
							const uint8_t defSky = static_cast<uint8_t>((defRaw >> 4) & 15u);
							const int fShade = (nRaw & 0x200u) ? 1 : 0;

							for (int ci = 0; ci < 4; ++ci) {
								const int sU = kCornerSU[ci];
								const int sV = kCornerSV[ci];
								const int d1x = sU * t1x, d1z = sU * t1z;
								const int d2y = sV * t2y, d2z = sV * t2z;
								const uint16_t d1 = getCache(ntx + d1x, nty, ntz + d1z);
								const uint16_t d2 = getCache(ntx, nty + d2y, ntz + d2z);
								const uint16_t dc = getCache(ntx + d1x, nty + d2y, ntz + d1z + d2z);

								const int s1 = (d1 & 0x200u) ? 1 : 0;
								const int s2 = (d2 & 0x200u) ? 1 : 0;
								const int b1 = (d1 & 0x100u) ? 1 : 0;
								const int b2 = (d2 & 0x100u) ? 1 : 0;
								const int scBit = (b1 && b2) ? 1 : ((dc & 0x200u) ? 1 : 0);
								const int occ = fShade + s1 + s2 + scBit;
								const uint8_t useGammaBid = (face >= Facing::NORTH && (ci == 2 || ci == 3)) ? topGammaBid : fb.id;
								const float ao = tbl.aoLut[udIdx][useGammaBid][face][occ];

								cell.c[ci] = isSeasonsLayer
									? packABGR(tintR, tintG, tintB, ao)
									: (hasTint
										? packABGR(tintR * ao, tintG * ao, tintB * ao, baseAlpha * ao)
										: packABGR(ao, ao, ao, isTranslucent ? 1.0f : ao));

								const uint16_t occDc = (b1 && b2)
									? (((face == Facing::DOWN || face == Facing::SOUTH || face == Facing::WEST) ? ((ci & 1) ? d2 : d1) : ((ci & 1) ? d1 : d2)))
									: dc;
								auto unpackBlk = [&](uint16_t d) -> uint8_t {
									return ((d & 0xFFu) == 0u) ? defBlk : static_cast<uint8_t>(d & 15u);
								};
								auto unpackSky = [&](uint16_t d) -> uint8_t {
									return ((d & 0xFFu) == 0u) ? defSky : static_cast<uint8_t>((d >> 4) & 15u);
								};
								const uint8_t b4 = static_cast<uint8_t>((defBlk + unpackBlk(d1) + unpackBlk(d2) + unpackBlk(occDc)) & ~3u);
								const uint8_t s4 = static_cast<uint8_t>((defSky + unpackSky(d1) + unpackSky(d2) + unpackSky(occDc)) & ~3u);
								cell.l4[ci] = packLight4(b4, s4);
							}

							const bool canU = (cell.c[0] == cell.c[1] && cell.c[3] == cell.c[2] &&
							                   cell.l4[0] == cell.l4[1] && cell.l4[3] == cell.l4[2]);
							const bool canV = (cell.c[0] == cell.c[3] && cell.c[1] == cell.c[2] &&
							                   cell.l4[0] == cell.l4[3] && cell.l4[1] == cell.l4[2]);
							const bool flat = canU && canV && (cell.c[0] == cell.c[3] && cell.l4[0] == cell.l4[3]);
							cell.mergeFlags = static_cast<uint8_t>((flat ? 1u : 0u) | (canU ? 2u : 0u) | (canV ? 4u : 0u));
						}
					}
				}
				validRowMask[v] = rowValid;
			}

			uint16_t activeRows2 = mGreedyActiveRows[rlIdx][face][plane];
			while (activeRows2) {
				const int v = __builtin_ctz(activeRows2);
				activeRows2 &= static_cast<uint16_t>(activeRows2 - 1);
				while (true) {
					const uint16_t rowAvail = static_cast<uint16_t>(validRowMask[v] & ~usedMask[v]);
					if (!rowAvail) break;
					const int u = __builtin_ctz(rowAvail);

					const int gIdx = v * RENDERCHUNK_SIDE + u;
					const GreedyCell& seed = grid[gIdx];
					int w = 1;
					int h = 1;

					if (seed.mergeFlags & 1u) { // isFlat
						while (u + w < RENDERCHUNK_SIDE) {
							if ((rowAvail & (1u << (u + w))) == 0) break;
							if (!greedyCanMergeFlat(seed, grid[v * RENDERCHUNK_SIDE + (u + w)])) break;
							++w;
						}
						const uint16_t spanMask = static_cast<uint16_t>(((1u << w) - 1u) << u);
						while (v + h < RENDERCHUNK_SIDE) {
							const uint16_t nextAvail = static_cast<uint16_t>(validRowMask[v + h] & ~usedMask[v + h]);
							if ((nextAvail & spanMask) != spanMask) break;
							bool rowOk = true;
							const int rowOffset = (v + h) * RENDERCHUNK_SIDE + u;
							for (int du = 0; du < w; ++du) {
								if (!greedyCanMergeFlat(seed, grid[rowOffset + du])) {
									rowOk = false;
									break;
								}
							}
							if (!rowOk) break;
							++h;
						}
					} else if (seed.mergeFlags & 2u) { // canMergeU
						while (u + w < RENDERCHUNK_SIDE) {
							if ((rowAvail & (1u << (u + w))) == 0) break;
							if (!greedyCanMergeU(seed, grid[v * RENDERCHUNK_SIDE + (u + w)])) break;
							++w;
						}
					} else if (seed.mergeFlags & 4u) { // canMergeV
						const uint16_t colBit = static_cast<uint16_t>(1u << u);
						while (v + h < RENDERCHUNK_SIDE) {
							if (((validRowMask[v + h] & ~usedMask[v + h]) & colBit) == 0) break;
							if (!greedyCanMergeV(seed, grid[(v + h) * RENDERCHUNK_SIDE + u])) break;
							++h;
						}
					}

					const uint16_t spanMask = static_cast<uint16_t>(((1u << w) - 1u) << u);
					for (int dv = 0; dv < h; ++dv) {
						usedMask[v + dv] |= spanMask;
					}

					float aX, aY, aZ, bX, bY, bZ;
					if (face < 2) {
						aX = static_cast<float>(rcPos.x + u);
						bX = aX + static_cast<float>(w);
						aY = static_cast<float>(rcPos.y + plane);
						bY = aY + topYOffset;
						aZ = static_cast<float>(rcPos.z + v);
						bZ = aZ + static_cast<float>(h);
					} else if (face < 4) {
						aX = static_cast<float>(rcPos.x + u);
						bX = aX + static_cast<float>(w);
						aY = static_cast<float>(rcPos.y + v);
						bY = aY + static_cast<float>(h - 1) + topYOffset;
						aZ = static_cast<float>(rcPos.z + plane);
						bZ = aZ + 1.0f;
					} else {
						aX = static_cast<float>(rcPos.x + plane);
						bX = aX + 1.0f;
						aY = static_cast<float>(rcPos.y + v);
						bY = aY + static_cast<float>(h - 1) + topYOffset;
						aZ = static_cast<float>(rcPos.z + u);
						bZ = aZ + static_cast<float>(w);
					}

					const bool isMulti = (w > 1 || h > 1);
					if (!isMulti) {
						uint8_t cpuRot = static_cast<uint8_t>((seed.baseKey >> 8) & 3u);
						if (seed.baseKey & (1u << 10)) {
							int lx = 0, ly = 0, lz = 0;
							if (face < 2) { lx = u; ly = plane; lz = v; }
							else if (face < 4) { lx = u; ly = v; lz = plane; }
							else { lx = plane; ly = v; lz = u; }
							const int wx = rcPos.x + lx, wy = rcPos.y + ly, wz = rcPos.z + lz;
							int32_t hs = (wx * 3129871) ^ (wz * 116129781l) ^ wy;
							hs = hs * hs * 42317861 + hs * 11;
							cpuRot = static_cast<uint8_t>((hs >> 24) & 0x3);
						}
						emitGreedyQuad(t, face, aX, aY, aZ, bX, bY, bZ, seed, false, cpuRot);
					} else {
						emitGreedyQuad(t, face, aX, aY, aZ, bX, bY, bZ, seed, true, 0);
					}

					++chunkOutQuads;
					const uint8_t seedId = static_cast<uint8_t>(seed.baseKey & 0xFFu);
					if (isWaterPass) ++cWaterOut;
					else if (seedId == 2) ++cGrassOut;
					else if (seedId == 3) ++cDirtOut;
					else if (seedId == 1) ++cStoneOut;
					else if (tbl.isLeaf[seedId]) ++cLeavesOut;
					else ++cOtherOut;
				}
			}
		}
	}

	if (sLogStats && chunkInFaces > 0) {
		const uint64_t totIn = sGreedyInputFaces.fetch_add(chunkInFaces, std::memory_order_relaxed) + chunkInFaces;
		const uint64_t totOut = sGreedyOutputQuads.fetch_add(chunkOutQuads, std::memory_order_relaxed) + chunkOutQuads;
		const uint64_t gIn = sGrassIn.fetch_add(cGrassIn, std::memory_order_relaxed) + cGrassIn;
		const uint64_t gOut = sGrassOut.fetch_add(cGrassOut, std::memory_order_relaxed) + cGrassOut;
		const uint64_t dIn = sDirtIn.fetch_add(cDirtIn, std::memory_order_relaxed) + cDirtIn;
		const uint64_t dOut = sDirtOut.fetch_add(cDirtOut, std::memory_order_relaxed) + cDirtOut;
		const uint64_t sIn = sStoneIn.fetch_add(cStoneIn, std::memory_order_relaxed) + cStoneIn;
		const uint64_t sOut = sStoneOut.fetch_add(cStoneOut, std::memory_order_relaxed) + cStoneOut;
		const uint64_t wIn = sWaterIn.fetch_add(cWaterIn, std::memory_order_relaxed) + cWaterIn;
		const uint64_t wOut = sWaterOut.fetch_add(cWaterOut, std::memory_order_relaxed) + cWaterOut;
		const uint64_t lIn = sLeavesIn.fetch_add(cLeavesIn, std::memory_order_relaxed) + cLeavesIn;
		const uint64_t lOut = sLeavesOut.fetch_add(cLeavesOut, std::memory_order_relaxed) + cLeavesOut;
		const uint64_t oIn = sOtherIn.fetch_add(cOtherIn, std::memory_order_relaxed) + cOtherIn;
		const uint64_t oOut = sOtherOut.fetch_add(cOtherOut, std::memory_order_relaxed) + cOtherOut;
		if ((totOut % 1000) < chunkOutQuads || cWaterOut > 0 || cLeavesOut > 0) {
			LOGI("GREEDY_STATS: total=%llu->%llu (%.2fx) grass=%llu->%llu dirt=%llu->%llu stone=%llu->%llu water=%llu->%llu leaves=%llu->%llu other=%llu->%llu\n",
			     static_cast<unsigned long long>(totIn), static_cast<unsigned long long>(totOut),
			     totOut ? static_cast<double>(totIn) / static_cast<double>(totOut) : 1.0,
			     static_cast<unsigned long long>(gIn), static_cast<unsigned long long>(gOut),
			     static_cast<unsigned long long>(dIn), static_cast<unsigned long long>(dOut),
			     static_cast<unsigned long long>(sIn), static_cast<unsigned long long>(sOut),
			     static_cast<unsigned long long>(wIn), static_cast<unsigned long long>(wOut),
			     static_cast<unsigned long long>(lIn), static_cast<unsigned long long>(lOut),
			     static_cast<unsigned long long>(oIn), static_cast<unsigned long long>(oOut));
		}
	}
}

bool RenderChunkBuilder::_tessellateQueues(RenderChunk& rc, BlockSource& region, uint8_t lodLevel, bool greedyMeshing, bool smoothLighting, bool transparentLeaves) {
	auto& t = renderer->getTessellator();
	bool cacheReset = false;

	const BlockPos rcPos = rc.getPosition();
	LevelChunk* lc = region.getChunk(rcPos);
	const size_t subY = static_cast<size_t>(rcPos.y >> 4);
	const auto subs = lc ? lc->getSubChunks() : buffer_span<std::unique_ptr<LevelChunk::SubChunk>>{};
	const LevelChunk::SubChunk* sc = (subY < subs.size()) ? subs[subY].get() : nullptr;

	if (greedyMeshing && mHasAnyGreedy) {
		_buildLightAoCache(rcPos, region);
	}

	for (int l = 0; l < BlockRenderLayer::_RENDERLAYER_COUNT; ++l) {
		const bool greedyHere = greedyMeshing && mHasGreedyLayer[l];

		if (!mQueues[l].empty() || greedyHere) {
			if (!t.isTessellating()) {	//lazy-begin tessellating
 				t.begin(12000);	//made up average
				t.setOffset(-rcPos);
			}

			auto existingVertices = t.getVertexCount();

			if (greedyHere) {
				_greedyMeshPass(rc, region, lodLevel, smoothLighting, transparentLeaves, static_cast<BlockRenderLayer>(l));
			}

			if (!mQueues[l].empty()) {
				if (!cacheReset) {
					renderer->resetCache(rcPos, region);
					cacheReset = true;
				}
				renderer->setRenderLayer(l);
				renderer->setForceOpaque(l == BlockRenderLayer::RENDERLAYER_DOUBLE_SIDED);

				for (BlockPos& pos : mQueues[l]) {
					FullBlock fullBlock = sc
						? FullBlock(sc->mBlocks[static_cast<size_t>((pos.y & 15) | ((pos.z & 15) << 4) | ((pos.x & 15) << 8))],
						            sc->mData.get(static_cast<size_t>((pos.y & 15) | ((pos.z & 15) << 4) | ((pos.x & 15) << 8))))
						: region.getBlockAndData(pos);
					const Block* block = Block::mBlocks[fullBlock.id];
					renderer->tessellateInWorld(*block, pos, fullBlock.data);
				}
				renderer->setForceOpaque(false);
			}

			mQueues[l].setIndexCount((t.getVertexCount() - existingVertices) / 4 * 6);
		}
	}

	return true;
}

void RenderChunkBuilder::_buildRanges() {

	//calculate the "near" index ranges
	memset(mTerrainLayerRange, 0, sizeof(mTerrainLayerRange));
	memset(mRenderLayerRange, 0, sizeof(mRenderLayerRange));

	//WARNING: the order in which _setRenderLayerRange is called is *VERY* important and depends on the ordering of the renderlayers!!
	int offset = 0;
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_DOUBLE_SIDED, offset, mQueues[BlockRenderLayer::RENDERLAYER_DOUBLE_SIDED].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_BLEND, offset, mQueues[BlockRenderLayer::RENDERLAYER_BLEND].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_WATER, offset, mQueues[BlockRenderLayer::RENDERLAYER_WATER].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_OPAQUE, offset, mQueues[BlockRenderLayer::RENDERLAYER_OPAQUE].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_LAVA, offset, mQueues[BlockRenderLayer::RENDERLAYER_LAVA].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_ENDPORTAL, offset, mQueues[BlockRenderLayer::RENDERLAYER_ENDPORTAL].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_OPTIONAL_ALPHATEST, offset, mQueues[BlockRenderLayer::RENDERLAYER_OPTIONAL_ALPHATEST].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_ALPHATEST, offset, mQueues[BlockRenderLayer::RENDERLAYER_ALPHATEST].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_SEASONS_OPAQUE, offset, mQueues[BlockRenderLayer::RENDERLAYER_SEASONS_OPAQUE].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_SEASONS_OPTIONAL_ALPHATEST, offset, mQueues[BlockRenderLayer::RENDERLAYER_SEASONS_OPTIONAL_ALPHATEST].getIndexCount());
	offset = _setRenderLayerRange(BlockRenderLayer::RENDERLAYER_ALPHATEST_SINGLE_SIDE, offset, mQueues[BlockRenderLayer::RENDERLAYER_ALPHATEST_SINGLE_SIDE].getIndexCount());

	mRenderChunkSorter.setupIndexRanges(mTerrainLayerRange, mRenderLayerRange);

	// Pre-sort quad indices by layer & facing bucket directly in one linear scan of quadFacingList
	mSortedIndices16.clear();
	mSortedIndices32.clear();
	memset(mSortedRenderLayerRange, 0, sizeof(mSortedRenderLayerRange));
	memset(mSortedTerrainLayerRange, 0, sizeof(mSortedTerrainLayerRange));

	const auto& faces = renderer->getTessellator().getFaces();
	mSortedNumFaces = static_cast<uint32_t>(faces.size());
	if (mSortedNumFaces == 0) {
		mSortedIndexSize = 0;
		return;
	}

	constexpr int INDICES_PER_FACE = 4;
	mSortedIndexSize = ((mSortedNumFaces * INDICES_PER_FACE + 3) <= std::numeric_limits<uint16_t>::max())
		? sizeof(uint16_t)
		: sizeof(uint32_t);

	static const int kFaceOrder[7] = {
		Facing::EAST, Facing::WEST, Facing::UP, Facing::DOWN,
		Facing::SOUTH, Facing::NORTH, Facing::NOT_DEFINED
	};

	uint32_t totalSortedFaces = 0;
	for (int rangeIdx = 0; rangeIdx < BlockRenderLayer::_RENDERLAYER_COUNT; ++rangeIdx) {
		const uint32_t startFace = static_cast<uint32_t>(mRenderLayerRange[rangeIdx].mStart) / 6;
		const uint32_t faceCount = static_cast<uint32_t>(mRenderLayerRange[rangeIdx].mCount) / 6;
		const uint32_t endFace = std::min(startFace + faceCount, mSortedNumFaces);
		if (endFace > startFace) {
			totalSortedFaces += (endFace - startFace);
		}
	}

	if (mSortedIndexSize == sizeof(uint16_t)) {
		mSortedIndices16.resize(static_cast<size_t>(totalSortedFaces) * 6);
	} else {
		mSortedIndices32.resize(static_cast<size_t>(totalSortedFaces) * 6);
	}

	int outIdx = 0;
	uint16_t* dst16 = mSortedIndices16.data();
	uint32_t* dst32 = mSortedIndices32.data();

	for (int rangeIdx = 0; rangeIdx < BlockRenderLayer::_RENDERLAYER_COUNT; ++rangeIdx) {
		const uint32_t startFace = static_cast<uint32_t>(mRenderLayerRange[rangeIdx].mStart) / 6;
		const uint32_t faceCount = static_cast<uint32_t>(mRenderLayerRange[rangeIdx].mCount) / 6;
		const uint32_t endFace = std::min(startFace + faceCount, mSortedNumFaces);
		mSortedRenderLayerRange[rangeIdx].mStart = outIdx;
		if (endFace <= startFace) {
			mSortedRenderLayerRange[rangeIdx].mCount = 0;
			continue;
		}

		uint32_t counts[Facing::NUM_CULLING_IDS]{};
		for (uint32_t f = startFace; f < endFace; ++f) {
			++counts[faces[f]];
		}

		uint32_t writePos[Facing::NUM_CULLING_IDS]{};
		uint32_t cursor = static_cast<uint32_t>(outIdx);
		for (int k = 0; k < 7; ++k) {
			const int bucketId = kFaceOrder[k];
			writePos[bucketId] = cursor;
			cursor += counts[bucketId] * 6;
		}

		if (mSortedIndexSize == sizeof(uint16_t)) {
			for (uint32_t f = startFace; f < endFace; ++f) {
				const uint32_t p = writePos[faces[f]];
				writePos[faces[f]] = p + 6;
				const uint16_t baseidx = static_cast<uint16_t>(f * INDICES_PER_FACE);
				dst16[p + 0] = baseidx + 1;
				dst16[p + 1] = baseidx + 2;
				dst16[p + 2] = baseidx + 0;
				dst16[p + 3] = baseidx + 0;
				dst16[p + 4] = baseidx + 2;
				dst16[p + 5] = baseidx + 3;
			}
		} else {
			for (uint32_t f = startFace; f < endFace; ++f) {
				const uint32_t p = writePos[faces[f]];
				writePos[faces[f]] = p + 6;
				const uint32_t baseidx = f * INDICES_PER_FACE;
				dst32[p + 0] = baseidx + 1;
				dst32[p + 1] = baseidx + 2;
				dst32[p + 2] = baseidx + 0;
				dst32[p + 3] = baseidx + 0;
				dst32[p + 4] = baseidx + 2;
				dst32[p + 5] = baseidx + 3;
			}
		}

		const int writtenCount = static_cast<int>(cursor) - outIdx;
		mSortedRenderLayerRange[rangeIdx].mCount = writtenCount;
		outIdx = static_cast<int>(cursor);
	}

	mRenderChunkSorter.setupIndexRanges(mSortedTerrainLayerRange, mSortedRenderLayerRange);
}


VisibilityExtimator* RenderChunkBuilder::_getVisibilityHelper() {
	// Visibility graph (canSeeChunkLookingFrom) is unused; frustum culling handles chunk visibility directly
	return nullptr;
}

void RenderChunkBuilder::build(RenderChunk& rc, bool transparentLeaves, bool smoothLighting, uint8_t lodLevel, bool greedyMeshing, bool /*allowCluster*/) {

	//create a new BlockSource
	BlockSource region(localSource->getLevel(), localSource->getDimension(), *localSource, false);

	DEBUG_ASSERT(rc.isBuildState(RenderChunk::BuildState::Building), "Wrong state, wrong thread");

	rc.setGreedyClusterOwner(false);
	rc.setBuiltWithCluster(false);

	if (auto lc = region.getChunk(rc.getCenter())) {
		lc->updateCachedData(region);
	}

	mVisibility = VisibilityNode(true);
	//get our local visibility extimator if needed
	auto VE = _getVisibilityHelper();
	if (VE) {
		VE->start(rc);
	}

	{
		renderer->setRegion(region);
		renderer->setSmoothLightingEnabled(smoothLighting);
		skyLit = _seesSkyDirectly(rc, region);
		allDark = true;
 		mQueues = queuePool.getLocal().data();

		for (int i = 0; i < BlockRenderLayer::_RENDERLAYER_COUNT; ++i) {
			mQueues[i].reset();
		}
	}

	if (!_sortBlocks(region, rc, VE, transparentLeaves, lodLevel, greedyMeshing)) {
		return;
	}

	averageSkyLight = skyLit ? 15.f : 0;

	if (!_tessellateQueues(rc, region, lodLevel, greedyMeshing, smoothLighting, transparentLeaves)) {
		return;
	}

	_buildRanges();

	if (VE) {
		mVisibility = VE->finish();
	}
}
