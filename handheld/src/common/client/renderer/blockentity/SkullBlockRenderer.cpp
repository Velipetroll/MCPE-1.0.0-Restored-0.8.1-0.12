/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/SkullBlockRenderer.h"
#include "world/level/block/entity/SkullBlockEntity.h"
#include "world/level/block/Block.h"
#include "world/level/BlockSource.h"
#include "world/Facing.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>
#include <cmath>

void SkullBlockRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& skull = static_cast<SkullBlockEntity&>(entity);

	const char* texPath = "textures/entity/skeleton/skeleton.png";
	float texH = 32.0f;
	switch (skull.getSkullType()) {
	case SkullBlockEntity::SkullType::SKELETON:
		texPath = "textures/entity/skeleton/skeleton.png";
		break;
	case SkullBlockEntity::SkullType::WITHER:
		texPath = "textures/entity/skeleton/wither_skeleton.png";
		break;
	case SkullBlockEntity::SkullType::ZOMBIE:
		texPath = "textures/entity/zombie/zombie.png";
		texH = 64.0f;
		break;
	case SkullBlockEntity::SkullType::CHAR:
		texPath = "textures/entity/steve.png";
		texH = 64.0f;
		break;
	case SkullBlockEntity::SkullType::CREEPER:
		texPath = "textures/entity/creeper/creeper.png";
		break;
	case SkullBlockEntity::SkullType::DRAGON:
		texPath = "textures/entity/dragon/dragon.png";
		texH = 256.0f;
		break;
	}

	if (!GuiComponent::bindTexture(texPath)) {
		return;
	}

	const FullBlock fb = region.getBlockAndData(skull.getPosition());
	int facing = Block::mSkull ? Block::mSkull->getBlockState(BlockState::FacingDirection).get<int>(fb.data) : Facing::UP;

	const float s = 1.0f / 16.0f;
	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	applyWorldLight(region, skull.getPosition());

	float rotDeg = -static_cast<float>(skull.getRotation() * 360) / 16.0f;
	if (facing == Facing::NORTH) {
		glTranslatef(pos.x + 0.5f, pos.y + 0.25f, pos.z + 0.74f);
		rotDeg = 0.0f;
	} else if (facing == Facing::SOUTH) {
		glTranslatef(pos.x + 0.5f, pos.y + 0.25f, pos.z + 0.26f);
		rotDeg = 180.0f;
	} else if (facing == Facing::WEST) {
		glTranslatef(pos.x + 0.74f, pos.y + 0.25f, pos.z + 0.5f);
		rotDeg = 90.0f;
	} else if (facing == Facing::EAST) {
		glTranslatef(pos.x + 0.26f, pos.y + 0.25f, pos.z + 0.5f);
		rotDeg = -90.0f;
	} else {
		glTranslatef(pos.x + 0.5f, pos.y, pos.z + 0.5f);
	}

	glRotatef(rotDeg, 0.0f, 1.0f, 0.0f);

	if (skull.getSkullType() == SkullBlockEntity::SkullType::DRAGON) {
		float mouthFactor = skull.isMouthMoving()
			? (static_cast<float>(std::sin((static_cast<float>(skull.getMouthTickCount()) + partialTicks) * 0.2f * 3.14159265f)) + 1.0f) * 0.2f
			: 0.0f;
		// Upper snout / head
		drawTexturedBox(-5.0f * s, 2.0f * s, -5.0f * s, 5.0f * s, 10.0f * s, 5.0f * s, 112, 30, 16, 16, 16, 256.0f, 256.0f);
		// Lower jaw
		glPushMatrix();
		glRotatef(mouthFactor * 45.0f, 1.0f, 0.0f, 0.0f);
		drawTexturedBox(-4.0f * s, 0.0f, -6.0f * s, 4.0f * s, 2.5f * s, 4.0f * s, 176, 65, 12, 4, 16, 256.0f, 256.0f);
		glPopMatrix();
	} else {
		drawTexturedBox(-4.0f * s, 0.0f, -4.0f * s, 4.0f * s, 8.0f * s, 4.0f * s, 0, 0, 8, 8, 8, 64.0f, texH);
	}

	glPopMatrix();
}
