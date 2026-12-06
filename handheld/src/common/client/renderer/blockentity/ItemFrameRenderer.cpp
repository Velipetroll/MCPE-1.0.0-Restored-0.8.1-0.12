/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/ItemFrameRenderer.h"
#include "world/level/block/entity/ItemFrameBlockEntity.h"
#include "world/level/block/ItemFrameBlock.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void ItemFrameRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(partialTicks);
	UNUSED_PARAMETER(destroyStage);
	auto& frame = static_cast<ItemFrameBlockEntity&>(entity);
	const ItemInstance& item = frame.getFramedItem();
	if (item.isNull()) {
		return;
	}

	int rawDir = ItemFrameBlock::getDirection(region.getData(frame.getPosition()));
	FacingID facing = Facing::NORTH;
	float yaw = 0.0f;
	float ox = 0.5f, oz = 0.5f;
	switch (rawDir) {
	case ItemFrameBlock::DIR_NORTH: facing = Facing::NORTH; yaw = 180.0f; oz = 0.93f; break;
	case ItemFrameBlock::DIR_SOUTH: facing = Facing::SOUTH; yaw = 0.0f;   oz = 0.07f; break;
	case ItemFrameBlock::DIR_WEST:  facing = Facing::WEST;  yaw = 90.0f;  ox = 0.93f; break;
	case ItemFrameBlock::DIR_EAST:  facing = Facing::EAST;  yaw = -90.0f; ox = 0.07f; break;
	default: UNUSED_PARAMETER(facing); break;
	}

	glPushMatrix();
	glTranslatef(pos.x + ox, pos.y + 0.5f, pos.z + oz);
	glRotatef(yaw, 0.0f, 1.0f, 0.0f);
	glRotatef(-45.0f * static_cast<float>(frame.getRotation() % 8), 0.0f, 0.0f, 1.0f);

	if (GuiComponent::isBlock3D(item)) {
		glScalef(0.4f, 0.4f, 0.4f);
		GuiComponent::drawBlock3DModel(item, 1.0f, false);
	} else {
		std::string tex;
		uint32_t tint = 0xFFFFFFFF;
		GuiComponent::getItemSpritePathAndTint(item, tex, tint);
		if (!tex.empty() && GuiComponent::bindTexture(tex)) {
			glEnable(GL_TEXTURE_2D);
			glEnable(GL_ALPHA_TEST);
			glAlphaFunc(GL_GREATER, 0.1f);
			float lr = 1.0f, lg = 1.0f, lb = 1.0f;
			getWorldLightRGB(region, frame.getPosition(), lr, lg, lb);
			float r = static_cast<float>((tint >> 16) & 0xFF) / 255.0f * lr;
			float g = static_cast<float>((tint >> 8) & 0xFF) / 255.0f * lg;
			float b = static_cast<float>(tint & 0xFF) / 255.0f * lb;
			glColor4f(r, g, b, 1.0f);
			const float hs = 0.25f;
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 1.0f); glVertex3f(-hs, -hs, 0.0f);
			glTexCoord2f(1.0f, 1.0f); glVertex3f(hs, -hs, 0.0f);
			glTexCoord2f(1.0f, 0.0f); glVertex3f(hs, hs, 0.0f);
			glTexCoord2f(0.0f, 0.0f); glVertex3f(-hs, hs, 0.0f);
			glEnd();
			glDisable(GL_ALPHA_TEST);
		}
	}

	glPopMatrix();
}
