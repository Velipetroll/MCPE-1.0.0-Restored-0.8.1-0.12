/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "CommonTypes.h"
#include "world/level/block/entity/BlockEntityRendererId.h"
#include "client/renderer/blockentity/BlockEntityRenderer.h"
#include "world/phys/Vec3.h"
#include <map>

class BlockEntity;
class BlockSource;

class BlockEntityRenderDispatcher {
public:
	static BlockEntityRenderDispatcher& getInstance();
	static void destroyInstance();
	~BlockEntityRenderDispatcher() = default;

	void init();
	void shutdown();

	BlockEntityRenderer* getRenderer(BlockEntityRendererId id) const;
	BlockEntityRenderer* getRenderer(const BlockEntity& entity) const;

	void render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage = -1);
	void renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks);

private:
	BlockEntityRenderDispatcher() = default;

	static Unique<BlockEntityRenderDispatcher> sInstance;
	std::map<BlockEntityRendererId, Unique<BlockEntityRenderer>> mRenderers;
	bool mInitialized = false;
};
