/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/BlockEntityRenderDispatcher.h"
#include "client/renderer/blockentity/ChestRenderer.h"
#include "client/renderer/blockentity/SignRenderer.h"
#include "client/renderer/blockentity/MobSpawnerRenderer.h"
#include "client/renderer/blockentity/SkullBlockRenderer.h"
#include "client/renderer/blockentity/EnchantingTableRenderer.h"
#include "client/renderer/blockentity/PistonBlockEntityRenderer.h"
#include "client/renderer/blockentity/ItemFrameRenderer.h"
#include "client/renderer/blockentity/MovingBlockEntityRenderer.h"
#include "client/renderer/blockentity/ChalkboardRenderer.h"
#include "client/renderer/blockentity/BeaconRenderer.h"
#include "client/renderer/blockentity/EndGatewayRenderer.h"
#include "client/renderer/blockentity/StructureBlockRenderer.h"
#include "world/level/block/entity/BlockEntity.h"

Unique<BlockEntityRenderDispatcher> BlockEntityRenderDispatcher::sInstance;

BlockEntityRenderDispatcher& BlockEntityRenderDispatcher::getInstance() {
	if (!sInstance) {
		sInstance.reset(new BlockEntityRenderDispatcher());
	}
	return *sInstance;
}

void BlockEntityRenderDispatcher::destroyInstance() {
	if (sInstance) {
		sInstance->shutdown();
		sInstance.reset();
	}
}

void BlockEntityRenderDispatcher::init() {
	if (mInitialized) {
		return;
	}
	mInitialized = true;
	mRenderers.clear();
	mRenderers[TR_CHEST_RENDERER] = make_unique<ChestRenderer>();
	mRenderers[TR_ENDERCHEST_RENDERER] = make_unique<ChestRenderer>();
	mRenderers[TR_SIGN_RENDERER] = make_unique<SignRenderer>();
	mRenderers[TR_MOBSPAWNER_RENDERER] = make_unique<MobSpawnerRenderer>();
	mRenderers[TR_SKULL_RENDERER] = make_unique<SkullBlockRenderer>();
	mRenderers[TR_ENCHANTER_RENDERER] = make_unique<EnchantingTableRenderer>();
	mRenderers[TR_PISTONARM_RENDERER] = make_unique<PistonBlockEntityRenderer>();
	mRenderers[TR_ITEMFRAME_RENDERER] = make_unique<ItemFrameRenderer>();
	mRenderers[TR_MOVINGBLOCK_RENDERER] = make_unique<MovingBlockEntityRenderer>();
	mRenderers[TR_CHALKBOARD_RENDERER] = make_unique<ChalkboardRenderer>();
	mRenderers[TR_BEACON_RENDERER] = make_unique<BeaconRenderer>();
	mRenderers[TR_ENDGATEWAY_RENDERER] = make_unique<EndGatewayRenderer>();
	mRenderers[TR_STRUCTUREBLOCK_RENDERER] = make_unique<StructureBlockRenderer>();
}

void BlockEntityRenderDispatcher::shutdown() {
	mRenderers.clear();
	mInitialized = false;
}

BlockEntityRenderer* BlockEntityRenderDispatcher::getRenderer(BlockEntityRendererId id) const {
	auto it = mRenderers.find(id);
	return it != mRenderers.end() ? it->second.get() : nullptr;
}

BlockEntityRenderer* BlockEntityRenderDispatcher::getRenderer(const BlockEntity& entity) const {
	return getRenderer(entity.getRendererId());
}

void BlockEntityRenderDispatcher::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	if (BlockEntityRenderer* renderer = getRenderer(entity)) {
		BlockEntityRenderer::setCurrentLight(1.0f, 1.0f, 1.0f);
		renderer->render(region, entity, pos, partialTicks, destroyStage);
	}
}

void BlockEntityRenderDispatcher::renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) {
	if (BlockEntityRenderer* renderer = getRenderer(entity)) {
		BlockEntityRenderer::setCurrentLight(1.0f, 1.0f, 1.0f);
		renderer->renderAlpha(region, entity, pos, partialTicks);
	}
}
