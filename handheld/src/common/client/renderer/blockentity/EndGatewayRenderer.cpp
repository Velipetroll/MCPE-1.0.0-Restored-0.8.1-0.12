/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/EndGatewayRenderer.h"
#include "world/level/block/entity/EndGatewayBlockEntity.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>
#include <cmath>

void EndGatewayRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(region);
	UNUSED_PARAMETER(entity);
	UNUSED_PARAMETER(pos);
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
	// BlockShape::END_GATEWAY is rendered through TerrainLayer::EndPortal (end_portal shader)
	// in BlockTessellator::tessellateEndGatewayInWorld; keep render() empty so no opaque box covers it.
}

void EndGatewayRenderer::renderAlpha(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks) {
	auto& gateway = static_cast<EndGatewayBlockEntity&>(entity);
	if (!gateway.isSpawning() && !gateway.isCoolingDown()) {
		return;
	}
	if (!GuiComponent::bindTexture("textures/entity/beacon_beam.png")) {
		return;
	}

	float time = static_cast<float>(region.getLevel().getTime() % 24000) + partialTicks;
	float angle = std::fmod(time * 2.5f, 360.0f);
	float cr = gateway.isCoolingDown() ? 0.50f : 0.85f;
	float cg = gateway.isCoolingDown() ? 0.15f : 0.20f;
	float cb = gateway.isCoolingDown() ? 0.70f : 0.95f;
	float radius = gateway.isSpawning() ? 0.22f * (1.0f - gateway.getSpawnPercent()) + 0.12f : 0.2f;
	float height = 64.0f;

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_CULL_FACE);

	glTranslatef(pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f);
	glRotatef(angle, 0.0f, 1.0f, 0.0f);
	drawColoredBox(-radius, -height, -radius, radius, height, radius, cr, cg, cb, 0.55f);

	glEnable(GL_CULL_FACE);
	glPopMatrix();
}
