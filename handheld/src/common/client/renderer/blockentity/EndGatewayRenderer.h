/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "client/renderer/blockentity/BlockEntityRenderer.h"

class EndGatewayRenderer : public BlockEntityRenderer {
public:
	void render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage = -1) override;
	void renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) override;
};
