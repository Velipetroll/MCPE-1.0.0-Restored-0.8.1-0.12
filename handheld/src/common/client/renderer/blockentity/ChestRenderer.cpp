/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/ChestRenderer.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/Block.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>
#include <cmath>

void ChestRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& chest = static_cast<ChestBlockEntity&>(entity);

	if (chest.isLargeChest() && !chest.isMainSubchest()) {
		return;
	}

	const FullBlock fb = region.getBlockAndData(chest.getPosition());
	const bool isEnder = chest.isEnderChest();
	const bool isTrapped = (Block::mTrappedChest && fb.id == Block::mTrappedChest->mID);
	const bool isLarge = !isEnder && chest.isLargeChest();

	const char* texPath = "textures/entity/chest/normal.png";
	if (isEnder) {
		texPath = "textures/entity/chest/ender.png";
	} else if (isLarge) {
		texPath = isTrapped ? "textures/entity/chest/trapped_double.png" : "textures/entity/chest/double_normal.png";
	} else if (isTrapped) {
		texPath = "textures/entity/chest/trapped.png";
	}

	if (!GuiComponent::bindTexture(texPath)) {
		return;
	}

	float open = chest.getOldOpenness() + (chest.getOpenness() - chest.getOldOpenness()) * partialTicks;
	if (isLarge) {
		if (BlockEntity* peer = region.getBlockEntity(chest.getPairedChestPosition())) {
			if (peer->getType() == chest.getType()) {
				auto* peerChest = static_cast<ChestBlockEntity*>(peer);
				float peerOpen = peerChest->getOldOpenness() + (peerChest->getOpenness() - peerChest->getOldOpenness()) * partialTicks;
				if (peerOpen > open) {
					open = peerOpen;
				}
			}
		}
	}
	open = 1.0f - open;
	open = 1.0f - open * open * open;
	float lidAngleDeg = -open * 90.0f;

	float yaw = 0.0f;
	switch (fb.data & 0x07) {
	case Facing::NORTH: yaw = 180.0f; break;
	case Facing::SOUTH: yaw = 0.0f; break;
	case Facing::WEST:  yaw = -90.0f; break;
	case Facing::EAST:  yaw = 90.0f; break;
	default: break;
	}

	const float s = 1.0f / 16.0f;
	const float texW = isLarge ? 128.0f : 64.0f;
	const float texH = 64.0f;
	const float widthUnits = isLarge ? 30.0f : 14.0f;

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	float lr = 1.0f, lg = 1.0f, lb = 1.0f;
	getWorldLightRGB(region, chest.getPosition(), lr, lg, lb);
	if (isLarge) {
		float pr = 1.0f, pg = 1.0f, pb = 1.0f;
		getWorldLightRGB(region, chest.getPairedChestPosition(), pr, pg, pb);
		lr = std::max(lr, pr);
		lg = std::max(lg, pg);
		lb = std::max(lb, pb);
	}
	setCurrentLight(lr, lg, lb);
	glColor4f(lr, lg, lb, 1.0f);

	float worldCenterX = pos.x + 0.5f;
	float worldCenterZ = pos.z + 0.5f;
	float localCenterX = 0.5f;
	if (isLarge) {
		BlockPos pairPos = chest.getPairedChestPosition();
		worldCenterX = (pos.x + static_cast<float>(pairPos.x)) * 0.5f + 0.5f;
		worldCenterZ = (pos.z + static_cast<float>(pairPos.z)) * 0.5f + 0.5f;
		localCenterX = 1.0f;
		if (pairPos.x != chest.getPosition().x && yaw != 0.0f && yaw != 180.0f) {
			yaw = 0.0f;
		} else if (pairPos.z != chest.getPosition().z && yaw != 90.0f && yaw != -90.0f) {
			yaw = 90.0f;
		}
	}

	glTranslatef(worldCenterX, pos.y, worldCenterZ);
	glRotatef(yaw, 0.0f, 1.0f, 0.0f);
	glTranslatef(-localCenterX, 0.0f, -0.5f);

	// Base box: 14x10x14 (or 30x10x14 for double chest)
	drawTexturedBox(1.0f * s, 0.0f, 1.0f * s,
	                (1.0f + widthUnits) * s, 10.0f * s, 15.0f * s,
	                0, 19, static_cast<int>(widthUnits), 10, 14, texW, texH);

	// Lid + latch hinged at back top edge
	glPushMatrix();
	glTranslatef(0.0f, 9.0f * s, 1.0f * s);
	glRotatef(lidAngleDeg, 1.0f, 0.0f, 0.0f);
	glTranslatef(0.0f, -9.0f * s, -1.0f * s);

	drawTexturedBox(1.0f * s, 9.0f * s, 1.0f * s,
	                (1.0f + widthUnits) * s, 14.0f * s, 15.0f * s,
	                0, 0, static_cast<int>(widthUnits), 5, 14, texW, texH);

	float latchX = (isLarge ? 15.0f : 7.0f) * s;
	drawTexturedBox(latchX, 7.0f * s, 15.0f * s,
	                latchX + 2.0f * s, 11.0f * s, 16.0f * s,
	                0, 0, 2, 4, 1, texW, texH);

	glPopMatrix();
	glPopMatrix();
}
