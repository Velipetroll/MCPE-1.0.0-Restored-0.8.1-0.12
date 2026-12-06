/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "client/renderer/blockentity/MobSpawnerRenderer.h"
#include "world/level/block/entity/MobSpawnerBlockEntity.h"
#include "world/level/block/Block.h"
#include "world/item/ItemInstance.h"
#include "client/gui/GuiComponent.h"
#include <glad/glad.h>

void MobSpawnerRenderer::render(BlockSource& region, BlockEntity& entity, const Vec3& pos, float partialTicks, int destroyStage) {
	UNUSED_PARAMETER(destroyStage);
	auto& spawnerBe = static_cast<MobSpawnerBlockEntity&>(entity);
	const BaseMobSpawner& spawner = spawnerBe.getSpawner();
	const EntityType et = spawner.getEntityId();
	if (et == EntityType::Undefined) {
		return;
	}

	const char* texPath = "textures/entity/pig/pig.png";
	enum class PreviewShape { Quadruped, Humanoid, Spider, Slime, Silverfish };
	PreviewShape shape = PreviewShape::Quadruped;
	float texW = 64.0f, texH = 32.0f;

	switch (et) {
	case EntityType::Zombie:         texPath = "textures/entity/zombie/zombie.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::Husk:           texPath = "textures/entity/zombie/husk.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::PigZombie:      texPath = "textures/entity/pig/pigzombie.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::Skeleton:       texPath = "textures/entity/skeleton/skeleton.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::Stray:          texPath = "textures/entity/skeleton/stray.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::WitherSkeleton: texPath = "textures/entity/skeleton/wither_skeleton.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::Creeper:        texPath = "textures/entity/creeper/creeper.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::Blaze:          texPath = "textures/entity/blaze.png"; shape = PreviewShape::Humanoid; break;
	case EntityType::EnderMan:       texPath = "textures/entity/enderman/enderman.tga"; shape = PreviewShape::Humanoid; break;
	case EntityType::Spider:         texPath = "textures/entity/spider/spider.tga"; shape = PreviewShape::Spider; break;
	case EntityType::CaveSpider:     texPath = "textures/entity/spider/cave_spider.tga"; shape = PreviewShape::Spider; break;
	case EntityType::Slime:          texPath = "textures/entity/slime/slime.png"; shape = PreviewShape::Slime; break;
	case EntityType::LavaSlime:      texPath = "textures/entity/slime/magmacube.png"; shape = PreviewShape::Slime; break;
	case EntityType::Silverfish:     texPath = "textures/entity/silverfish.png"; shape = PreviewShape::Silverfish; break;
	case EntityType::Cow:            texPath = "textures/entity/cow/cow.png"; shape = PreviewShape::Quadruped; break;
	case EntityType::Sheep:          texPath = "textures/entity/sheep/sheep.tga"; shape = PreviewShape::Quadruped; break;
	case EntityType::Pig:
	default:                         texPath = "textures/entity/pig/pig.png"; shape = PreviewShape::Quadruped; break;
	}

	if (!GuiComponent::bindTexture(texPath)) {
		return;
	}

	float spin = spawner.getOSpin() + (spawner.getSpin() - spawner.getOSpin()) * partialTicks;
	const float s = 1.0f / 16.0f;

	glPushMatrix();
	glEnable(GL_TEXTURE_2D);
	applyWorldLight(region, spawnerBe.getPosition());
	glTranslatef(pos.x + 0.5f, pos.y + 0.2f, pos.z + 0.5f);
	glRotatef(spin, 0.0f, 1.0f, 0.0f);
	glRotatef(-20.0f, 1.0f, 0.0f, 0.0f);
	glScalef(0.4375f, 0.4375f, 0.4375f);

	switch (shape) {
	case PreviewShape::Humanoid:
		// Head (8x8x8), Body (8x12x4), Arms (4x12x4), Legs (4x12x4)
		drawTexturedBox(-4*s, 24*s, -4*s,  4*s, 32*s, 4*s,  0,  0, 8,  8, 8, texW, texH);
		drawTexturedBox(-4*s, 12*s, -2*s,  4*s, 24*s, 2*s, 16, 16, 8, 12, 4, texW, texH);
		drawTexturedBox(-8*s, 12*s, -2*s, -4*s, 24*s, 2*s, 40, 16, 4, 12, 4, texW, texH);
		drawTexturedBox( 4*s, 12*s, -2*s,  8*s, 24*s, 2*s, 40, 16, 4, 12, 4, texW, texH);
		drawTexturedBox(-4*s,  0*s, -2*s,  0*s, 12*s, 2*s,  0, 16, 4, 12, 4, texW, texH);
		drawTexturedBox( 0*s,  0*s, -2*s,  4*s, 12*s, 2*s,  0, 16, 4, 12, 4, texW, texH);
		break;
	case PreviewShape::Spider:
		// Head, thorax, abdomen
		drawTexturedBox(-4*s, 4*s, -11*s, 4*s, 12*s, -3*s, 32,  4, 8,  8,  8, texW, texH);
		drawTexturedBox(-3*s, 5*s,  -3*s, 3*s, 11*s,  3*s,  0,  0, 6,  6,  6, texW, texH);
		drawTexturedBox(-5*s, 4*s,   3*s, 5*s, 12*s, 15*s,  0, 12, 10, 8, 12, texW, texH);
		break;
	case PreviewShape::Slime:
		drawTexturedBox(-4*s, 2*s, -4*s, 4*s, 10*s, 4*s, 0, 16, 8, 8, 8, texW, texH);
		break;
	case PreviewShape::Silverfish:
		drawTexturedBox(-2*s, 0*s, -6*s, 2*s, 3*s, -2*s, 0, 0, 4, 3, 4, texW, texH);
		drawTexturedBox(-3*s, 0*s, -2*s, 3*s, 4*s,  4*s, 0, 9, 6, 4, 6, texW, texH);
		drawTexturedBox(-1*s, 0*s,  4*s, 1*s, 2*s,  8*s, 0, 18, 2, 2, 4, texW, texH);
		break;
	case PreviewShape::Quadruped:
	default:
		// Pig/Cow/Sheep miniature
		drawTexturedBox(-4*s,  8*s, -12*s,  4*s, 16*s, -4*s,  0,  0,  8,  8,  8, texW, texH);
		drawTexturedBox(-5*s,  6*s,  -6*s,  5*s, 14*s,  8*s, 28,  8, 10,  8, 14, texW, texH);
		drawTexturedBox(-5*s,  0*s,  -6*s, -1*s,  6*s, -2*s,  0, 16,  4,  6,  4, texW, texH);
		drawTexturedBox( 1*s,  0*s,  -6*s,  5*s,  6*s, -2*s,  0, 16,  4,  6,  4, texW, texH);
		drawTexturedBox(-5*s,  0*s,   4*s, -1*s,  6*s,  8*s,  0, 16,  4,  6,  4, texW, texH);
		drawTexturedBox( 1*s,  0*s,   4*s,  5*s,  6*s,  8*s,  0, 16,  4,  6,  4, texW, texH);
		break;
	}

	glPopMatrix();
}
