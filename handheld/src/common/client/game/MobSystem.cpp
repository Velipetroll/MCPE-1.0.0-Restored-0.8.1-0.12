#include "common_header.h"
#include "client/game/MobSystem.h"
#include "client/game/WorldLighting.h"
#include "client/gui/GuiComponent.h"
#include "client/renderer/block/BlockGraphics.h"
#include "../src-client/win/SoundEngine.h"
#include "util/Math.h"
#include "util/Random.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/entity/data/EntityDefinitionRegistry.h"
#include "world/entity/ai/goal/CoreGoals.h"
#include "world/entity/ai/goal/GoalFactory.h"
#include "world/entity/ai/goal/SpecialMobGoals.h"
#include "world/entity/ai/goal/TargetGoals.h"
#include "world/entity/ai/navigation/WallClimberPathNavigation.h"
#include "world/entity/ai/navigation/WaterBoundPathNavigation.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "world/effect/MobEffect.h"
#include "world/item/ArmorItem.h"
#include "world/item/HorseArmorItem.h"
#include "world/item/Item.h"
#include "world/item/alchemy/Potion.h"
#include "world/Facing.h"
#include "world/level/BlockPos.h"
#include "world/level/BlockSource.h"
#include "world/level/Level.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/LightLayer.h"
#include "world/level/storage/LevelData.h"
#include "world/level/Spawner.h"
#include "world/level/biome/Biome.h"
#include "world/level/block/Block.h"
#include "world/level/block/FenceBlock.h"
#include "world/level/block/MonsterEggBlock.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/material/Material.h"
#include "world/level/storage/loot/LootTableManager.h"
#include "world/phys/HitResult.h"
#include "stb_image.h"
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_map>

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kPxScale = 0.0625f;

Random& mobRng() {
	static Random rng;
	return rng;
}

int getMobItemEnchantLevel(const ItemInstance& item, short enchId) {
	if (!item.isEnchanted() || !item.getUserData()) return 0;
	const ListTag* enchants = item.getUserData()->getList(ItemInstance::TAG_ENCHANTS);
	if (!enchants) return 0;
	for (int i = 0; i < enchants->size(); ++i) {
		const Tag* t = enchants->get(i);
		if (t && t->getId() == Tag::Type::Compound) {
			const CompoundTag* ct = static_cast<const CompoundTag*>(t);
			if (ct->getShort("id") == enchId) {
				return std::max(1, static_cast<int>(ct->getShort("lvl")));
			}
		}
	}
	return 0;
}

float wrapDegrees(float deg) {
	while (deg >= 180.0f) deg -= 360.0f;
	while (deg < -180.0f) deg += 360.0f;
	return deg;
}

float approachAngle(float current, float target, float maxDelta) {
	float diff = wrapDegrees(target - current);
	if (diff > maxDelta) diff = maxDelta;
	else if (diff < -maxDelta) diff = -maxDelta;
	return wrapDegrees(current + diff);
}

// MCPE 0.8.1 yaw convention: 0 = +Z, -90 = +X, +90 = -X, +-180 = -Z
float dirToMcpeYaw(float dx, float dz) {
	return std::atan2(dz, dx) * kRadToDeg - 90.0f;
}

float rayIntersectsAABB(const Vec3& origin, const Vec3& dir, const AABB& box, float maxDist) {
	float tMin = 0.0f;
	float tMax = maxDist;
	const float orig[3] = { origin.x, origin.y, origin.z };
	const float d[3] = { dir.x, dir.y, dir.z };
	const float bmin[3] = { box.min.x, box.min.y, box.min.z };
	const float bmax[3] = { box.max.x, box.max.y, box.max.z };

	for (int i = 0; i < 3; ++i) {
		if (std::abs(d[i]) < 1e-6f) {
			if (orig[i] < bmin[i] || orig[i] > bmax[i]) return -1.0f;
		} else {
			float invD = 1.0f / d[i];
			float t1 = (bmin[i] - orig[i]) * invD;
			float t2 = (bmax[i] - orig[i]) * invD;
			if (t1 > t2) std::swap(t1, t2);
			tMin = std::max(tMin, t1);
			tMax = std::min(tMax, t2);
			if (tMin > tMax) return -1.0f;
		}
	}
	return (tMin >= 0.0f && tMin <= maxDist) ? tMin : -1.0f;
}

// ============================================================================
// MCPE 0.8.1 faithful Cube + PolygonQuad + ModelPart renderer
// ============================================================================

struct MobQuad {
	Vec3 v[4];
	float u[4];
	float tv[4];
	Vec3 normal;

	void init(const Vec3& v0, const Vec3& v1, const Vec3& v2, const Vec3& v3,
	          int a, int b, int c, int d, float texW, float texH, bool mirror) {
		v[0] = v0; v[1] = v1; v[2] = v2; v[3] = v3;
		float u0 = static_cast<float>(a) / texW;
		float vTop = static_cast<float>(b) / texH;
		float u1 = static_cast<float>(c) / texW;
		float vBot = static_cast<float>(d) / texH;
		u[0] = u1; tv[0] = vTop;
		u[1] = u0; tv[1] = vTop;
		u[2] = u0; tv[2] = vBot;
		u[3] = u1; tv[3] = vBot;

		if (mirror) {
			std::swap(v[0], v[3]);
			std::swap(v[1], v[2]);
			std::swap(u[0], u[3]);
			std::swap(u[1], u[2]);
			std::swap(tv[0], tv[3]);
			std::swap(tv[1], tv[2]);
		}

		// Match PolygonQuad::render normal calculation (cross(v0 - v1, v0 - v3))
		Vec3 e1 = v[0] - v[1];
		Vec3 e2 = v[0] - v[3];
		Vec3 n(e1.y * e2.z - e1.z * e2.y,
		       e1.z * e2.x - e1.x * e2.z,
		       e1.x * e2.y - e1.y * e2.x);
		float len = n.length();
		normal = (len > 1e-5f) ? (n / len) : Vec3(0.0f, -1.0f, 0.0f);
	}
};

struct MobCube {
	MobQuad quads[6];

	MobCube(int u, int v, float x, float y, float z, int w, int h, int d,
	        float inflate, float texW, float texH, bool mirror) {
		float x1 = x + static_cast<float>(w);
		float y1 = y + static_cast<float>(h);
		float z1 = z + static_cast<float>(d);

		float v20 = x - inflate;
		float v21 = y - inflate;
		float v22 = z - inflate;
		float v23 = x1 + inflate;
		float v24 = y1 + inflate;
		float v25 = z1 + inflate;
		if (!mirror) {
			std::swap(v20, v23);
		}

		Vec3 p[8] = {
			Vec3(v23, v21, v22),
			Vec3(v20, v21, v22),
			Vec3(v20, v24, v22),
			Vec3(v23, v24, v22),
			Vec3(v23, v21, v25),
			Vec3(v20, v21, v25),
			Vec3(v20, v24, v25),
			Vec3(v23, v24, v25),
		};

		int uMid = u + d + w;
		int vMid = v + d;
		quads[0].init(p[5], p[1], p[2], p[6], uMid, vMid, uMid + d, vMid + h, texW, texH, mirror);
		quads[1].init(p[0], p[4], p[7], p[3], u, vMid, u + d, vMid + h, texW, texH, mirror);
		quads[2].init(p[5], p[4], p[0], p[1], u + d, v, uMid, v + d, texW, texH, mirror);
		quads[3].init(p[2], p[3], p[7], p[6], uMid, v + d, uMid + w, v, texW, texH, mirror);
		quads[4].init(p[1], p[0], p[3], p[2], u + d, vMid, uMid, vMid + h, texW, texH, mirror);
		quads[5].init(p[4], p[5], p[6], p[7], uMid + d, vMid, uMid + d + w, vMid + h, texW, texH, mirror);
	}
};

struct MobModelPart {
	float xOffset = 0.0f;
	float yOffset = 0.0f;
	float zOffset = 0.0f;
	float xRot = 0.0f;
	float yRot = 0.0f;
	float zRot = 0.0f;
	int texOffX = 0;
	int texOffY = 0;
	float texW = 64.0f;
	float texH = 32.0f;
	bool mirror = false;
	std::vector<MobCube> cubes;

	MobModelPart() = default;
	MobModelPart(int u, int v, int tw = 64, int th = 32, bool mir = false)
		: texOffX(u), texOffY(v), texW(static_cast<float>(tw)), texH(static_cast<float>(th)), mirror(mir) {}

	MobModelPart& setPos(float x, float y, float z) {
		xOffset = x;
		yOffset = y;
		zOffset = z;
		return *this;
	}

	MobModelPart& texOffs(int u, int v) {
		texOffX = u;
		texOffY = v;
		return *this;
	}

	MobModelPart& setMirror(bool mir) {
		mirror = mir;
		return *this;
	}

	MobModelPart& addBox(float x, float y, float z, int w, int h, int d, float inflate = 0.0f) {
		cubes.emplace_back(texOffX, texOffY, x, y, z, w, h, d, inflate, texW, texH, mirror);
		return *this;
	}

	void translateTo(float scale) const {
		if (xOffset != 0.0f || yOffset != 0.0f || zOffset != 0.0f) {
			glTranslatef(scale * xOffset, scale * yOffset, scale * zOffset);
		}
		if (zRot != 0.0f) glRotatef(zRot * kRadToDeg, 0.0f, 0.0f, 1.0f);
		if (yRot != 0.0f) glRotatef(yRot * kRadToDeg, 0.0f, 1.0f, 0.0f);
		if (xRot != 0.0f) glRotatef(xRot * kRadToDeg, 1.0f, 0.0f, 0.0f);
	}

	void render(float scale, float tr, float tg, float tb, float ta = 1.0f, bool flatOverlay = false) const {
		glPushMatrix();
		translateTo(scale);

		glm::mat3 rot(1.0f);
		if (!flatOverlay) {
			if (zRot != 0.0f) {
				float c = std::cos(zRot), s = std::sin(zRot);
				rot = rot * glm::mat3(c, s, 0.0f, -s, c, 0.0f, 0.0f, 0.0f, 1.0f);
			}
			if (yRot != 0.0f) {
				float c = std::cos(yRot), s = std::sin(yRot);
				rot = rot * glm::mat3(c, 0.0f, -s, 0.0f, 1.0f, 0.0f, s, 0.0f, c);
			}
			if (xRot != 0.0f) {
				float c = std::cos(xRot), s = std::sin(xRot);
				rot = rot * glm::mat3(1.0f, 0.0f, 0.0f, 0.0f, c, s, 0.0f, -s, c);
			}
		}

		glBegin(GL_QUADS);
		for (const auto& cube : cubes) {
			for (int qi = 0; qi < 6; ++qi) {
				const MobQuad& q = cube.quads[qi];
				if (flatOverlay) {
					glColor4f(tr, tg, tb, ta);
				} else {
					glm::vec3 wn = rot * glm::vec3(q.normal.x, q.normal.y, q.normal.z);
					float up = -wn.y;
					float faceShade = 0.88f;
					if (up > 0.55f) faceShade = 1.0f;
					else if (up < -0.55f) faceShade = 0.68f;
					else if (std::abs(wn.z) > 0.55f) faceShade = 0.94f;
					else faceShade = 0.82f;

					glColor4f(std::min(1.0f, tr * faceShade),
					          std::min(1.0f, tg * faceShade),
					          std::min(1.0f, tb * faceShade), ta);
				}
				for (int vi = 0; vi < 4; ++vi) {
					glTexCoord2f(q.u[vi], q.tv[vi]);
					glVertex3f(q.v[vi].x * scale, q.v[vi].y * scale, q.v[vi].z * scale);
				}
			}
		}
		glEnd();
		glPopMatrix();
	}
};

// ============================================================================
// Extruded 2D item sprite renderer (for Skeleton's bow in hand)
// ============================================================================

struct MobExtrudedEdge {
	float x0, y0, x1, y1, z0, z1;
	float u, v, shade;
	int axis;
};

const std::vector<MobExtrudedEdge>& getMobExtrudedEdges(const std::string& texPath) {
	static std::unordered_map<std::string, std::vector<MobExtrudedEdge>> cache;
	auto it = cache.find(texPath);
	if (it != cache.end()) return it->second;

	std::vector<MobExtrudedEdge> edges;
	std::string fullPath = GuiComponent::resolveAssetPath(texPath);
	int w = 0, h = 0, ch = 0;
	stbi_set_flip_vertically_on_load(0);
	unsigned char* data = stbi_load(fullPath.c_str(), &w, &h, &ch, 4);
	if (data && w > 0 && h > 0 && w <= 64 && h <= 64) {
		auto isOpaque = [&](int px, int py) -> bool {
			if (px < 0 || py < 0 || px >= w || py >= h) return false;
			return data[(py * w + px) * 4 + 3] >= 128;
		};
		const float halfZ = 0.03125f;
		const float fw = static_cast<float>(w);
		const float fh = static_cast<float>(h);
		for (int py = 0; py < h; ++py) {
			float y1 = 0.5f - static_cast<float>(py) / fh;
			float y0 = 0.5f - static_cast<float>(py + 1) / fh;
			float v = (static_cast<float>(py) + 0.5f) / fh;
			for (int px = 0; px < w; ++px) {
				if (!isOpaque(px, py)) continue;
				float x0 = -0.5f + static_cast<float>(px) / fw;
				float x1 = -0.5f + static_cast<float>(px + 1) / fw;
				float u = (static_cast<float>(px) + 0.5f) / fw;

				if (!isOpaque(px - 1, py)) edges.push_back({ x0, y0, x0, y1, -halfZ, halfZ, u, v, 0.72f, 0 });
				if (!isOpaque(px + 1, py)) edges.push_back({ x1, y0, x1, y1, -halfZ, halfZ, u, v, 0.72f, 0 });
				if (!isOpaque(px, py - 1)) edges.push_back({ x0, y1, x1, y1, -halfZ, halfZ, u, v, 0.92f, 1 });
				if (!isOpaque(px, py + 1)) edges.push_back({ x0, y0, x1, y0, -halfZ, halfZ, u, v, 0.62f, 1 });
			}
		}
	}
	if (data) stbi_image_free(data);
	auto res = cache.emplace(texPath, std::move(edges));
	return res.first->second;
}

void drawMobExtrudedSprite3D(const std::string& texPath, float tr, float tg, float tb, bool bindTex = true) {
	if (bindTex && !GuiComponent::bindTexture(texPath)) return;
	const float halfZ = 0.03125f;

	glBegin(GL_QUADS);
	glColor4f(std::min(1.0f, tr), std::min(1.0f, tg), std::min(1.0f, tb), 1.0f);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, -0.5f, halfZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(0.5f, -0.5f, halfZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(0.5f, 0.5f, halfZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 0.5f, halfZ);

	glColor4f(std::min(1.0f, tr * 0.85f), std::min(1.0f, tg * 0.85f), std::min(1.0f, tb * 0.85f), 1.0f);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, -0.5f, -halfZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 0.5f, -halfZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(0.5f, 0.5f, -halfZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(0.5f, -0.5f, -halfZ);

	const auto& edges = getMobExtrudedEdges(texPath);
	for (const auto& q : edges) {
		glColor4f(std::min(1.0f, tr * q.shade), std::min(1.0f, tg * q.shade), std::min(1.0f, tb * q.shade), 1.0f);
		glTexCoord2f(q.u, q.v);
		if (q.axis == 0) {
			glVertex3f(q.x0, q.y0, q.z0);
			glVertex3f(q.x0, q.y0, q.z1);
			glVertex3f(q.x0, q.y1, q.z1);
			glVertex3f(q.x0, q.y1, q.z0);
		} else {
			glVertex3f(q.x0, q.y0, q.z0);
			glVertex3f(q.x1, q.y0, q.z0);
			glVertex3f(q.x1, q.y0, q.z1);
			glVertex3f(q.x0, q.y0, q.z1);
		}
	}
	glEnd();
}

// ============================================================================
// MCPE 0.8.1 Mob Model Definitions (Pig, Cow, Sheep, Chicken, Zombie, Skeleton, Creeper)
// ============================================================================

struct PigModelData {
	MobModelPart head, body, leg0, leg1, leg2, leg3;
	PigModelData()
		: head(0, 0, 64, 32), body(28, 8, 64, 32),
		  leg0(0, 16, 64, 32), leg1(0, 16, 64, 32), leg2(0, 16, 64, 32), leg3(0, 16, 64, 32) {
		head.addBox(-4.0f, -4.0f, -8.0f, 8, 8, 8).texOffs(16, 16).addBox(-2.0f, 0.0f, -9.0f, 4, 3, 1).setPos(0.0f, 12.0f, -6.0f);
		body.addBox(-5.0f, -10.0f, -7.0f, 10, 16, 8).setPos(0.0f, 11.0f, 2.0f);
		body.xRot = 90.0f * kDegToRad;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4).setPos(-3.0f, 18.0f, 7.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4).setPos(3.0f, 18.0f, 7.0f);
		leg2.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4).setPos(-3.0f, 18.0f, -5.0f);
		leg3.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4).setPos(3.0f, 18.0f, -5.0f);
	}
};

struct CowModelData {
	MobModelPart head, body, leg0, leg1, leg2, leg3;
	CowModelData()
		: head(0, 0, 64, 32), body(18, 4, 64, 32),
		  leg0(0, 16, 64, 32), leg1(0, 16, 64, 32), leg2(0, 16, 64, 32), leg3(0, 16, 64, 32) {
		head.addBox(-4.0f, -4.0f, -6.0f, 8, 8, 6)
			.texOffs(22, 0).addBox(-5.0f, -5.0f, -4.0f, 1, 3, 1)
			.texOffs(22, 0).addBox(4.0f, -5.0f, -4.0f, 1, 3, 1)
			.setPos(0.0f, 4.0f, -8.0f);
		body.addBox(-6.0f, -10.0f, -7.0f, 12, 18, 10)
			.texOffs(52, 0).addBox(-2.0f, 2.0f, -8.0f, 4, 6, 1)
			.setPos(0.0f, 5.0f, 2.0f);
		body.xRot = 90.0f * kDegToRad;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-4.0f, 12.0f, 7.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(4.0f, 12.0f, 7.0f);
		leg2.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-4.0f, 12.0f, -6.0f);
		leg3.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(4.0f, 12.0f, -6.0f);
	}
};

struct SheepModelData {
	MobModelPart head, body, leg0, leg1, leg2, leg3;
	MobModelPart headWool, bodyWool, leg0Wool, leg1Wool, leg2Wool, leg3Wool;
	SheepModelData()
		: head(0, 0, 64, 64), body(28, 8, 64, 64),
		  leg0(0, 16, 64, 64), leg1(0, 16, 64, 64), leg2(0, 16, 64, 64), leg3(0, 16, 64, 64),
		  headWool(0, 32, 64, 64), bodyWool(28, 40, 64, 64),
		  leg0Wool(0, 48, 64, 64), leg1Wool(0, 48, 64, 64), leg2Wool(0, 48, 64, 64), leg3Wool(0, 48, 64, 64) {
		head.addBox(-3.0f, -4.0f, -6.0f, 6, 6, 8).setPos(0.0f, 6.0f, -8.0f);
		body.addBox(-4.0f, -10.0f, -7.0f, 8, 16, 6).setPos(0.0f, 5.0f, 2.0f);
		body.xRot = 90.0f * kDegToRad;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-3.0f, 12.0f, 7.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(3.0f, 12.0f, 7.0f);
		leg2.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-3.0f, 12.0f, -5.0f);
		leg3.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(3.0f, 12.0f, -5.0f);

		headWool.addBox(-3.0f, -4.0f, -4.0f, 6, 6, 6, 0.6f).setPos(0.0f, 6.0f, -8.0f);
		bodyWool.addBox(-4.0f, -10.0f, -7.0f, 8, 16, 6, 1.75f).setPos(0.0f, 5.0f, 2.0f);
		bodyWool.xRot = 90.0f * kDegToRad;
		leg0Wool.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, 0.5f).setPos(-3.0f, 12.0f, 7.0f);
		leg1Wool.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, 0.5f).setPos(3.0f, 12.0f, 7.0f);
		leg2Wool.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, 0.5f).setPos(-3.0f, 12.0f, -5.0f);
		leg3Wool.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, 0.5f).setPos(3.0f, 12.0f, -5.0f);
	}
};

struct ChickenModelData {
	MobModelPart head, beak, wattle, body, rightLeg, leftLeg, rightWing, leftWing;
	ChickenModelData()
		: head(0, 0, 64, 32), beak(14, 0, 64, 32), wattle(14, 4, 64, 32),
		  body(0, 9, 64, 32), rightLeg(26, 0, 64, 32), leftLeg(26, 0, 64, 32),
		  rightWing(24, 13, 64, 32), leftWing(24, 13, 64, 32) {
		head.addBox(-2.0f, -6.0f, -2.0f, 4, 6, 3).setPos(0.0f, 15.0f, -4.0f);
		beak.addBox(-2.0f, -4.0f, -4.0f, 4, 2, 2).setPos(0.0f, 15.0f, -4.0f);
		wattle.addBox(-1.0f, -2.0f, -3.0f, 2, 2, 2).setPos(0.0f, 15.0f, -4.0f);
		body.addBox(-3.0f, -4.0f, -3.0f, 6, 8, 6).setPos(0.0f, 16.0f, 0.0f);
		body.xRot = 90.0f * kDegToRad;
		rightLeg.addBox(-1.0f, 0.0f, -3.0f, 3, 5, 3).setPos(-2.0f, 19.0f, 1.0f);
		leftLeg.addBox(-1.0f, 0.0f, -3.0f, 3, 5, 3).setPos(1.0f, 19.0f, 1.0f);
		rightWing.addBox(0.0f, 0.0f, -3.0f, 1, 4, 6).setPos(-4.0f, 13.0f, 0.0f);
		leftWing.addBox(-1.0f, 0.0f, -3.0f, 1, 4, 6).setPos(4.0f, 13.0f, 0.0f);
	}
};

struct ZombieModelData {
	MobModelPart head, hat, body, rightArm, leftArm, rightLeg, leftLeg;
	ZombieModelData()
		: head(0, 0, 64, 32), hat(32, 0, 64, 32), body(16, 16, 64, 32),
		  rightArm(40, 16, 64, 32), leftArm(40, 16, 64, 32, true),
		  rightLeg(0, 16, 64, 32), leftLeg(0, 16, 64, 32, true) {
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8).setPos(0.0f, 0.0f, 0.0f);
		hat.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, 0.5f).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4).setPos(0.0f, 0.0f, 0.0f);
		rightArm.addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4).setPos(-5.0f, 2.0f, 0.0f);
		leftArm.addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4).setPos(5.0f, 2.0f, 0.0f);
		rightLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-2.0f, 12.0f, 0.0f);
		leftLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct SkeletonModelData {
	MobModelPart head, body, rightArm, leftArm, rightLeg, leftLeg;
	SkeletonModelData()
		: head(0, 0, 64, 32), body(16, 16, 64, 32),
		  rightArm(40, 16, 64, 32), leftArm(40, 16, 64, 32, true),
		  rightLeg(0, 16, 64, 32), leftLeg(0, 16, 64, 32, true) {
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4).setPos(0.0f, 0.0f, 0.0f);
		rightArm.addBox(-1.0f, -2.0f, -1.0f, 2, 12, 2).setPos(-5.0f, 2.0f, 0.0f);
		leftArm.addBox(-1.0f, -2.0f, -1.0f, 2, 12, 2).setPos(5.0f, 2.0f, 0.0f);
		rightLeg.addBox(-1.0f, 0.0f, -1.0f, 2, 12, 2).setPos(-2.0f, 12.0f, 0.0f);
		leftLeg.addBox(-1.0f, 0.0f, -1.0f, 2, 12, 2).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct CreeperModelData {
	MobModelPart head, body, leg0, leg1, leg2, leg3;
	explicit CreeperModelData(float inflate = 0.0f)
		: head(0, 0, 64, 32), body(16, 16, 64, 32),
		  leg0(0, 16, 64, 32), leg1(0, 16, 64, 32), leg2(0, 16, 64, 32), leg3(0, 16, 64, 32) {
		// Feet rest cleanly at model y=24 -> world y=0 (head y=6, body y=6, legs y=18)
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, inflate).setPos(0.0f, 6.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, inflate).setPos(0.0f, 6.0f, 0.0f);
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, inflate).setPos(-2.0f, 18.0f, 4.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, inflate).setPos(2.0f, 18.0f, 4.0f);
		leg2.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, inflate).setPos(-2.0f, 18.0f, -4.0f);
		leg3.addBox(-2.0f, 0.0f, -2.0f, 4, 6, 4, inflate).setPos(2.0f, 18.0f, -4.0f);
	}
};

struct SpiderModelData {
	MobModelPart head, body0, body1, leg0, leg1, leg2, leg3, leg4, leg5, leg6, leg7;
	SpiderModelData()
		: head(32, 4, 64, 32), body0(0, 0, 64, 32), body1(0, 12, 64, 32),
		  leg0(18, 0, 64, 32), leg1(18, 0, 64, 32), leg2(18, 0, 64, 32), leg3(18, 0, 64, 32),
		  leg4(18, 0, 64, 32), leg5(18, 0, 64, 32), leg6(18, 0, 64, 32), leg7(18, 0, 64, 32) {
		head.addBox(-4.0f, -4.0f, -8.0f, 8, 8, 8).setPos(0.0f, 15.0f, -3.0f);
		body0.addBox(-3.0f, -3.0f, -3.0f, 6, 6, 6).setPos(0.0f, 15.0f, 0.0f);
		body1.addBox(-5.0f, -4.0f, -6.0f, 10, 8, 12).setPos(0.0f, 15.0f, 9.0f);
		leg0.addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 2.0f);
		leg1.addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 2.0f);
		leg2.addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 1.0f);
		leg3.addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 1.0f);
		leg4.addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 0.0f);
		leg5.addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 0.0f);
		leg6.addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, -1.0f);
		leg7.addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, -1.0f);
	}
};

struct WolfModelData {
	MobModelPart head, body, upperBody, leg0, leg1, leg2, leg3, tail;
	WolfModelData()
		: head(0, 0, 64, 32), body(18, 14, 64, 32), upperBody(21, 0, 64, 32),
		  leg0(0, 18, 64, 32), leg1(0, 18, 64, 32), leg2(0, 18, 64, 32), leg3(0, 18, 64, 32),
		  tail(9, 18, 64, 32) {
		head.addBox(-3.0f, -3.0f, -2.0f, 6, 6, 4)
			.texOffs(16, 14).addBox(-3.0f, -5.0f, 0.0f, 2, 2, 1)
			.texOffs(16, 14).addBox(1.0f, -5.0f, 0.0f, 2, 2, 1)
			.texOffs(0, 10).addBox(-1.5f, 0.0f, -5.0f, 3, 3, 4)
			.setPos(-1.0f, 13.5f, -7.0f);
		body.addBox(-4.0f, -2.0f, -3.0f, 6, 9, 6).setPos(0.0f, 14.0f, 2.0f);
		body.xRot = kPi * 0.5f;
		upperBody.addBox(-4.0f, -3.0f, -3.0f, 8, 6, 7).setPos(-1.0f, 14.0f, 2.0f);
		upperBody.xRot = kPi * 0.5f;
		leg0.addBox(-1.0f, 0.0f, -1.0f, 2, 8, 2).setPos(-2.5f, 16.0f, 7.0f);
		leg1.addBox(-1.0f, 0.0f, -1.0f, 2, 8, 2).setPos(0.5f, 16.0f, 7.0f);
		leg2.addBox(-1.0f, 0.0f, -1.0f, 2, 8, 2).setPos(-2.5f, 16.0f, -4.0f);
		leg3.addBox(-1.0f, 0.0f, -1.0f, 2, 8, 2).setPos(0.5f, 16.0f, -4.0f);
		tail.addBox(-1.0f, 0.0f, -1.0f, 2, 8, 2).setPos(-1.0f, 12.0f, 8.0f);
	}
};

struct OcelotModelData {
	MobModelPart head, body, tail1, tail2, backLegL, backLegR, frontLegL, frontLegR;
	OcelotModelData()
		: head(0, 0, 64, 32), body(20, 0, 64, 32), tail1(0, 15, 64, 32), tail2(4, 15, 64, 32),
		  backLegL(8, 13, 64, 32), backLegR(8, 13, 64, 32), frontLegL(40, 0, 64, 32), frontLegR(40, 0, 64, 32) {
		head.addBox(-2.5f, -2.0f, -3.0f, 5, 4, 5)
			.texOffs(0, 24).addBox(-1.5f, -0.0156f, -4.0f, 3, 2, 2)
			.texOffs(0, 10).addBox(-2.0f, -3.0f, 0.0f, 1, 1, 2)
			.texOffs(6, 10).addBox(1.0f, -3.0f, 0.0f, 1, 1, 2)
			.setPos(0.0f, 15.0f, -9.0f);
		body.addBox(-2.0f, 3.0f, -8.0f, 4, 16, 6).setPos(0.0f, 12.0f, -10.0f);
		body.xRot = kPi * 0.5f;
		tail1.addBox(-0.5f, 0.0f, 0.0f, 1, 8, 1).setPos(0.0f, 15.0f, 8.0f);
		tail1.xRot = 0.9f;
		tail2.addBox(-0.5f, 0.0f, 0.0f, 1, 8, 1).setPos(0.0f, 20.0f, 13.0f);
		backLegL.addBox(-1.0f, 0.0f, 1.0f, 2, 6, 2).setPos(1.1f, 18.0f, 5.0f);
		backLegR.addBox(-1.0f, 0.0f, 1.0f, 2, 6, 2).setPos(-1.1f, 18.0f, 5.0f);
		frontLegL.addBox(-1.0f, 0.0f, 0.0f, 2, 10, 2).setPos(1.2f, 13.8f, -5.0f);
		frontLegR.addBox(-1.0f, 0.0f, 0.0f, 2, 10, 2).setPos(-1.2f, 13.8f, -5.0f);
	}
};

struct RabbitModelData {
	MobModelPart rearFootLeft, rearFootRight, haunchLeft, haunchRight, body;
	MobModelPart frontLegLeft, frontLegRight, head, earRight, earLeft, tail, nose;
	RabbitModelData()
		: rearFootLeft(8, 24, 64, 32, true), rearFootRight(26, 24, 64, 32, true),
		  haunchLeft(16, 15, 64, 32, true), haunchRight(30, 15, 64, 32, true),
		  body(0, 0, 64, 32, true),
		  frontLegLeft(8, 15, 64, 32, true), frontLegRight(0, 15, 64, 32, true),
		  head(32, 0, 64, 32, true), earRight(52, 0, 64, 32, true), earLeft(58, 0, 64, 32, true),
		  tail(52, 6, 64, 32, true), nose(32, 9, 64, 32, true) {
		rearFootLeft.addBox(-1.0f, 5.5f, -3.7f, 2, 1, 7).setPos(3.0f, 17.5f, 3.7f);
		rearFootRight.addBox(-1.0f, 5.5f, -3.7f, 2, 1, 7).setPos(-3.0f, 17.5f, 3.7f);
		haunchLeft.addBox(-1.0f, 0.0f, 0.0f, 2, 4, 5).setPos(3.0f, 17.5f, 3.7f);
		haunchRight.addBox(-1.0f, 0.0f, 0.0f, 2, 4, 5).setPos(-3.0f, 17.5f, 3.7f);
		body.addBox(-3.0f, -2.0f, -10.0f, 6, 5, 10).setPos(0.0f, 19.0f, 8.0f);
		frontLegLeft.addBox(-1.0f, 0.0f, -1.0f, 2, 7, 2).setPos(3.0f, 17.0f, -1.0f);
		frontLegRight.addBox(-1.0f, 0.0f, -1.0f, 2, 7, 2).setPos(-3.0f, 17.0f, -1.0f);
		head.addBox(-2.5f, -4.0f, -5.0f, 5, 4, 5).setPos(0.0f, 16.0f, -1.0f);
		earRight.addBox(-2.5f, -9.0f, -1.0f, 2, 5, 1).setPos(0.0f, 16.0f, -1.0f);
		earRight.yRot = -15.0f * kDegToRad;
		earLeft.addBox(0.5f, -9.0f, -1.0f, 2, 5, 1).setPos(0.0f, 16.0f, -1.0f);
		earLeft.yRot = 15.0f * kDegToRad;
		tail.addBox(-1.5f, -1.5f, 0.0f, 3, 3, 2).setPos(0.0f, 20.0f, 7.0f);
		nose.addBox(-0.5f, -2.5f, -5.5f, 1, 1, 1).setPos(0.0f, 16.0f, -1.0f);
	}
};

struct HorseModelData {
	MobModelPart body, tailA, tailB, tailC;
	MobModelPart leg1A, leg1B, leg1C, leg2A, leg2B, leg2C;
	MobModelPart leg3A, leg3B, leg3C, leg4A, leg4B, leg4C;
	MobModelPart head, uMouth, lMouth, ear1, ear2, muleEarL, muleEarR, neck, mane;
	MobModelPart bag1, bag2;
	MobModelPart saddle, saddleB, saddleC, saddleL, saddleL2, saddleR, saddleR2;
	MobModelPart saddleMouthL, saddleMouthR, saddleMouthLine, saddleMouthLineR, headSaddle;

	static void initBone(MobModelPart& part, int u, int v, float px, float py, float pz,
	                     float ox, float oy, float oz, int sx, int sy, int sz, float inf = 0.0f) {
		part = MobModelPart(u, v, 128, 128, false);
		float yDown = 24.0f - py;
		part.setPos(px, yDown, pz);
		part.addBox(ox - px, py - (oy + static_cast<float>(sy)), oz - pz, sx, sy, sz, inf);
	}

	HorseModelData() {
		initBone(body,   0, 34,  0.0f, 13.0f,  9.0f,  -5.0f, 11.0f, -10.0f, 10, 10, 24);
		initBone(tailA, 44,  0,  0.0f, 21.0f, 14.0f,  -1.0f, 20.0f,  14.0f,  2,  2,  3);
		initBone(tailB, 38,  7,  0.0f, 21.0f, 14.0f,  -1.5f, 19.0f,  17.0f,  3,  4,  7);
		initBone(tailC, 24,  3,  0.0f, 21.0f, 14.0f,  -1.5f, 21.5f,  23.0f,  3,  4,  7);
		tailA.xRot = -65.0f * kDegToRad;
		tailB.xRot = -65.0f * kDegToRad;
		tailC.xRot = -80.34f * kDegToRad;

		initBone(leg1A, 78, 29,  4.0f, 15.0f, 11.0f,   1.5f,  8.0f,   8.5f,  4,  9,  5);
		initBone(leg1B, 78, 43,  4.0f,  8.0f, 11.0f,   2.0f,  3.0f,   9.5f,  3,  5,  3);
		initBone(leg1C, 78, 51,  4.0f,  8.0f, 11.0f,   1.5f, -0.1f,   9.0f,  4,  3,  4);
		initBone(leg2A, 96, 29, -4.0f, 15.0f, 11.0f,  -5.5f,  8.0f,   8.5f,  4,  9,  5);
		initBone(leg2B, 96, 43, -4.0f,  8.0f, 11.0f,  -5.0f,  3.0f,   9.5f,  3,  5,  3);
		initBone(leg2C, 96, 51, -4.0f,  8.0f, 11.0f,  -5.5f, -0.1f,   9.0f,  4,  3,  4);
		initBone(leg3A, 44, 29,  4.0f, 15.0f, -8.0f,   2.1f,  8.0f, -10.1f,  3,  8,  4);
		initBone(leg3B, 44, 41,  4.0f,  8.0f, -8.0f,   2.1f,  3.0f,  -9.6f,  3,  5,  3);
		initBone(leg3C, 44, 51,  4.0f,  8.0f, -8.0f,   1.6f, -0.1f, -10.1f,  4,  3,  4);
		initBone(leg4A, 60, 29, -4.0f, 15.0f, -8.0f,  -5.1f,  8.0f, -10.1f,  3,  8,  4);
		initBone(leg4B, 60, 41, -4.0f,  8.0f, -8.0f,  -5.1f,  3.0f,  -9.6f,  3,  5,  3);
		initBone(leg4C, 60, 51, -4.0f,  8.0f, -8.0f,  -5.6f, -0.1f, -10.1f,  4,  3,  4);

		initBone(head,     0,  0, 0.0f, 20.0f, -10.0f, -2.5f, 25.0f, -11.5f, 5, 5, 7);
		initBone(uMouth,  24, 18, 0.0f, 20.05f,-10.0f, -2.0f, 27.05f,-17.0f, 4, 3, 6);
		initBone(lMouth,  24, 27, 0.0f, 20.0f, -10.0f, -2.0f, 25.0f, -16.5f, 4, 2, 5);
		initBone(ear1,     0,  0, 0.0f, 20.0f, -10.0f,  0.45f,29.0f,  -6.0f, 2, 3, 1);
		initBone(ear2,     0,  0, 0.0f, 20.0f, -10.0f, -2.45f,29.0f,  -6.0f, 2, 3, 1);
		initBone(muleEarL, 0, 12, 0.0f, 20.0f, -10.0f, -2.0f, 29.0f,  -6.0f, 2, 7, 1);
		initBone(muleEarR, 0, 12, 0.0f, 20.0f, -10.0f,  0.0f, 29.0f,  -6.0f, 2, 7, 1);
		initBone(neck,     0, 12, 0.0f, 20.0f, -10.0f, -2.05f,15.8f, -12.0f, 4, 14, 8);
		initBone(mane,    58,  0, 0.0f, 20.0f, -10.0f, -1.0f, 15.5f,  -5.0f, 2, 16, 4);

		initBone(bag1, 0, 34, -7.5f, 21.0f, 10.0f, -10.5f, 13.0f, 10.0f, 8, 8, 3);
		initBone(bag2, 0, 47,  4.5f, 21.0f, 10.0f,   1.5f, 13.0f, 10.0f, 8, 8, 3);
		bag1.yRot = kPi * 0.5f;
		bag2.yRot = kPi * 0.5f;

		initBone(saddle,         80,  0,  0.0f, 22.0f,   2.0f, -5.0f, 21.0f,  -1.0f, 10, 1,  8);
		initBone(saddleB,       106,  9,  0.0f, 22.0f,   2.0f, -1.5f, 22.0f,  -1.0f,  3, 1,  2);
		initBone(saddleC,        80,  9,  0.0f, 22.0f,   2.0f, -4.0f, 22.0f,   5.0f,  8, 1,  2);
		initBone(saddleL2,       74,  0,  5.0f, 21.0f,   2.0f,  4.5f, 13.0f,   1.0f,  1, 2,  2);
		initBone(saddleL,        70,  0,  5.0f, 21.0f,   2.0f,  4.5f, 15.0f,   1.5f,  1, 6,  1);
		initBone(saddleR2,       74,  4, -5.0f, 21.0f,   2.0f, -5.5f, 13.0f,   1.0f,  1, 2,  2);
		initBone(saddleR,        80,  0, -5.0f, 21.0f,   2.0f, -5.5f, 15.0f,   1.5f,  1, 6,  1);
		initBone(saddleMouthL,   74, 13,  0.0f, 20.0f, -10.0f,  1.5f, 26.0f, -14.0f,  1, 2,  2);
		initBone(saddleMouthR,   74, 13,  0.0f, 20.0f, -10.0f, -2.5f, 26.0f, -14.0f,  1, 2,  2);
		initBone(saddleMouthLine,44, 10,  0.0f, 20.0f, -10.0f,  2.6f, 23.0f, -16.0f,  0, 3, 16);
		initBone(saddleMouthLineR,44, 5,  0.0f, 20.0f, -10.0f, -2.6f, 23.0f, -16.0f,  0, 3, 16);
		initBone(headSaddle,     80, 12,  0.0f, 20.0f, -10.0f, -2.5f, 25.1f, -17.0f,  5, 5, 12, 0.05f);
	}
};

struct SquidModelData {
	MobModelPart body;
	MobModelPart tentacles[8];
	SquidModelData() : body(0, 0, 64, 32) {
		body.addBox(-6.0f, -8.0f, -6.0f, 12, 16, 12).setPos(0.0f, 12.0f, 0.0f);
		for (int i = 0; i < 8; ++i) {
			float ang = static_cast<float>(i) * kPi * 2.0f / 8.0f;
			float xo = std::cos(ang) * 5.0f;
			float zo = std::sin(ang) * 5.0f;
			tentacles[i] = MobModelPart(48, 0, 64, 32);
			tentacles[i].addBox(-1.0f, 0.0f, -1.0f, 2, 18, 2).setPos(xo, 19.0f, zo);
			tentacles[i].yRot = (static_cast<float>(i) * -45.0f + 90.0f) * kDegToRad;
		}
	}
};

struct BatModelData {
	MobModelPart head, rightEar, leftEar, body, rightWing, rightWingTip, leftWing, leftWingTip;
	BatModelData()
		: head(0, 0, 64, 64), rightEar(24, 0, 64, 64), leftEar(24, 0, 64, 64, true),
		  body(0, 16, 64, 64),
		  rightWing(42, 0, 64, 64), rightWingTip(24, 16, 64, 64),
		  leftWing(42, 0, 64, 64, true), leftWingTip(24, 16, 64, 64, true) {
		head.addBox(-3.0f, -3.0f, -3.0f, 6, 6, 6).setPos(0.0f, 0.0f, 0.0f);
		rightEar.addBox(-4.0f, -6.0f, -2.0f, 3, 4, 1).setPos(0.0f, 0.0f, 0.0f);
		leftEar.addBox(1.0f, -6.0f, -2.0f, 3, 4, 1).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-3.0f, 4.0f, -3.0f, 6, 12, 6)
			.texOffs(0, 34).addBox(-5.0f, 16.0f, 0.0f, 10, 16, 1)
			.setPos(0.0f, 0.0f, 0.0f);
		rightWing.addBox(-12.0f, 1.0f, 1.5f, 10, 16, 1).setPos(0.0f, 0.0f, 0.0f);
		rightWingTip.addBox(-8.0f, 1.0f, 0.0f, 8, 12, 1).setPos(-12.0f, 1.0f, 1.5f);
		leftWing.addBox(2.0f, 1.0f, 1.5f, 10, 16, 1).setPos(0.0f, 0.0f, 0.0f);
		leftWingTip.addBox(0.0f, 1.0f, 0.0f, 8, 12, 1).setPos(12.0f, 1.0f, 1.5f);
	}
};

struct PolarBearModelData {
	MobModelPart head, body, leg0, leg1, leg2, leg3;
	PolarBearModelData()
		: head(0, 0, 128, 64), body(0, 19, 128, 64),
		  leg0(50, 22, 128, 64), leg1(50, 22, 128, 64),
		  leg2(50, 40, 128, 64), leg3(50, 40, 128, 64) {
		head.addBox(-3.5f, -3.0f, -3.0f, 7, 7, 7)
			.texOffs(0, 44).addBox(-2.5f, 1.0f, -6.0f, 5, 3, 3)
			.texOffs(26, 0).addBox(-4.5f, -4.0f, -1.0f, 2, 2, 1)
			.texOffs(26, 0).setMirror(true).addBox(2.5f, -4.0f, -1.0f, 2, 2, 1)
			.setMirror(false)
			.setPos(0.0f, 10.0f, -16.0f);
		body.addBox(-5.0f, -13.0f, -7.0f, 14, 14, 11)
			.texOffs(39, 0).addBox(-4.0f, -25.0f, -7.0f, 12, 12, 10)
			.setPos(-2.0f, 9.0f, 12.0f);
		body.xRot = kPi * 0.5f;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 10, 8).setPos(-4.5f, 14.0f, 6.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 10, 8).setPos(4.5f, 14.0f, 6.0f);
		leg2.addBox(-2.0f, 0.0f, -2.0f, 4, 10, 6).setPos(-3.5f, 14.0f, -8.0f);
		leg3.addBox(-2.0f, 0.0f, -2.0f, 4, 10, 6).setPos(3.5f, 14.0f, -8.0f);
	}
};

struct VillagerModelData {
	MobModelPart head, nose, body, arms, leg0, leg1;
	VillagerModelData()
		: head(0, 0, 64, 64), nose(24, 0, 64, 64), body(16, 20, 64, 64),
		  arms(40, 38, 64, 64), leg0(0, 22, 64, 64), leg1(0, 22, 64, 64, true) {
		head.addBox(-4.0f, -10.0f, -4.0f, 8, 10, 8).setPos(0.0f, 0.0f, 0.0f);
		nose.addBox(-1.0f, -3.0f, -6.0f, 2, 4, 2).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -3.0f, 8, 12, 6)
			.texOffs(0, 38).addBox(-4.0f, 0.0f, -3.0f, 8, 18, 6, 0.5f)
			.setPos(0.0f, 0.0f, 0.0f);
		arms.addBox(-4.0f, 2.0f, -2.0f, 8, 4, 4)
			.texOffs(44, 22).addBox(-8.0f, -2.0f, -2.0f, 4, 8, 4)
			.texOffs(44, 22).addBox(4.0f, -2.0f, -2.0f, 4, 8, 4)
			.setPos(0.0f, 2.0f, 0.0f);
		arms.xRot = -0.75f;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-2.0f, 12.0f, 0.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct IronGolemModelData {
	MobModelPart body, head, arm0, arm1, leg0, leg1;
	IronGolemModelData()
		: body(0, 40, 128, 128), head(0, 0, 128, 128),
		  arm0(60, 21, 128, 128), arm1(60, 58, 128, 128),
		  leg0(37, 0, 128, 128), leg1(60, 0, 128, 128, true) {
		body.addBox(-9.0f, -2.0f, -6.0f, 18, 12, 11)
			.texOffs(0, 70).addBox(-4.5f, 10.0f, -3.0f, 9, 5, 6, 0.5f)
			.setPos(0.0f, -7.0f, 0.0f);
		head.addBox(-4.0f, -12.0f, -5.5f, 8, 10, 8)
			.texOffs(24, 0).addBox(-1.0f, -5.0f, -7.5f, 2, 4, 2)
			.setPos(0.0f, -7.0f, -2.0f);
		arm0.addBox(-13.0f, -2.5f, -3.0f, 4, 30, 6).setPos(0.0f, -7.0f, 0.0f);
		arm1.addBox(9.0f, -2.5f, -3.0f, 4, 30, 6).setPos(0.0f, -7.0f, 0.0f);
		leg0.addBox(-3.5f, -3.0f, -3.0f, 6, 16, 5).setPos(-4.0f, 11.0f, 0.0f);
		leg1.addBox(-3.5f, -3.0f, -3.0f, 6, 16, 5).setPos(5.0f, 11.0f, 0.0f);
	}
};

struct SnowGolemModelData {
	MobModelPart head, arm1, arm2, piece1, piece2;
	SnowGolemModelData()
		: head(0, 0, 64, 64), arm1(32, 0, 64, 64), arm2(32, 0, 64, 64),
		  piece1(0, 16, 64, 64), piece2(0, 36, 64, 64) {
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, -0.5f).setPos(0.0f, 4.0f, 0.0f);
		arm1.addBox(-1.0f, 0.0f, -1.0f, 12, 2, 2, -0.5f).setPos(0.0f, 6.0f, 0.0f);
		arm1.zRot = 0.25f;
		arm2.addBox(-1.0f, 0.0f, -1.0f, 12, 2, 2, -0.5f).setPos(0.0f, 6.0f, 0.0f);
		arm2.yRot = kPi;
		arm2.zRot = 0.25f;
		piece1.addBox(-5.0f, -10.0f, -5.0f, 10, 10, 10, -0.5f).setPos(0.0f, 13.0f, 0.0f);
		piece2.addBox(-6.0f, -12.0f, -6.0f, 12, 12, 12, -0.5f).setPos(0.0f, 24.0f, 0.0f);
	}
};

struct SlimeModelData {
	MobModelPart inner, eye0, eye1, mouth, outer;
	SlimeModelData()
		: inner(0, 16, 64, 32), eye0(32, 0, 64, 32), eye1(32, 4, 64, 32),
		  mouth(32, 8, 64, 32), outer(0, 0, 64, 32) {
		inner.addBox(-3.0f, 17.0f, -3.0f, 6, 6, 6).setPos(0.0f, 0.0f, 0.0f);
		eye0.addBox(-3.25f, 18.0f, -3.5f, 2, 2, 2).setPos(0.0f, 0.0f, 0.0f);
		eye1.addBox(1.25f, 18.0f, -3.5f, 2, 2, 2).setPos(0.0f, 0.0f, 0.0f);
		mouth.addBox(0.0f, 21.0f, -3.5f, 1, 1, 1).setPos(0.0f, 0.0f, 0.0f);
		outer.addBox(-4.0f, 16.0f, -4.0f, 8, 8, 8).setPos(0.0f, 0.0f, 0.0f);
	}
};

struct LavaSlimeModelData {
	MobModelPart bodyCubes[8];
	MobModelPart insideCube;
	LavaSlimeModelData()
		: bodyCubes{
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 1, 64, 32),
			MobModelPart(24, 10, 64, 32), MobModelPart(24, 19, 64, 32),
			MobModelPart(0, 4, 64, 32), MobModelPart(0, 5, 64, 32),
			MobModelPart(0, 6, 64, 32), MobModelPart(0, 7, 64, 32)
		  },
		  insideCube(0, 16, 64, 32) {
		for (int i = 0; i < 8; ++i) {
			bodyCubes[i].addBox(-4.0f, 16.0f + static_cast<float>(i), -4.0f, 8, 1, 8).setPos(0.0f, 0.0f, 0.0f);
		}
		insideCube.addBox(-2.0f, 18.0f, -2.0f, 4, 4, 4).setPos(0.0f, 0.0f, 0.0f);
	}
};

struct SilverfishModelData {
	MobModelPart bodyParts[7];
	MobModelPart bodyLayers[3];
	SilverfishModelData()
		: bodyParts{
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 4, 64, 32),
			MobModelPart(0, 9, 64, 32), MobModelPart(0, 16, 64, 32),
			MobModelPart(0, 22, 64, 32), MobModelPart(11, 0, 64, 32),
			MobModelPart(13, 4, 64, 32)
		  },
		  bodyLayers{
			MobModelPart(20, 0, 64, 32), MobModelPart(20, 11, 64, 32),
			MobModelPart(20, 18, 64, 32)
		  } {
		// mobs.json geometry.silverfish converted: pivY_down = 24 - py, boxY = py - (oy + sy)
		bodyParts[0].addBox(-1.5f, -1.0f, -1.0f, 3, 2, 2).setPos(0.0f, 23.0f, -3.5f);
		bodyParts[1].addBox(-2.0f, -1.0f, -1.0f, 4, 3, 2).setPos(0.0f, 22.0f, -1.5f);
		bodyParts[2].addBox(-3.0f, -1.5f, -1.5f, 6, 4, 3).setPos(0.0f, 21.5f, 1.0f);
		bodyParts[3].addBox(-1.5f, -1.0f, -1.5f, 3, 3, 3).setPos(0.0f, 22.0f, 4.0f);
		bodyParts[4].addBox(-1.0f, -0.5f, -1.5f, 2, 2, 3).setPos(0.0f, 22.5f, 7.0f);
		bodyParts[5].addBox(-1.0f,  0.0f, -1.0f, 2, 1, 2).setPos(0.0f, 23.0f, 9.5f);
		bodyParts[6].addBox(-0.5f, -0.5f, -1.0f, 1, 1, 2).setPos(0.0f, 23.5f, 11.5f);

		bodyLayers[0].addBox(-5.0f, -4.0f, -1.5f, 10, 8, 3).setPos(0.0f, 20.0f, 1.0f);
		bodyLayers[1].addBox(-3.0f, -2.0f, -1.5f, 6, 4, 3).setPos(0.0f, 22.0f, 7.0f);
		bodyLayers[2].addBox(-3.0f, -2.5f, -1.0f, 6, 5, 2).setPos(0.0f, 21.5f, -1.5f);
	}
};

struct ZombieVillagerModelData {
	MobModelPart head, nose, body, rightArm, leftArm, rightLeg, leftLeg;
	ZombieVillagerModelData()
		: head(0, 0, 64, 64), nose(24, 0, 64, 64), body(16, 20, 64, 64),
		  rightArm(44, 38, 64, 64), leftArm(44, 38, 64, 64, true),
		  rightLeg(0, 22, 64, 64), leftLeg(0, 22, 64, 64, true) {
		head.addBox(-4.0f, -10.0f, -4.0f, 8, 10, 8, 0.25f).setPos(0.0f, 0.0f, 0.0f);
		nose.addBox(-1.0f, -3.0f, -6.0f, 2, 4, 2, 0.25f).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -3.0f, 8, 12, 6)
			.texOffs(0, 38).addBox(-4.0f, 0.0f, -3.0f, 8, 18, 6, 0.5f)
			.setPos(0.0f, 0.0f, 0.0f);
		rightArm.addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4).setPos(-5.0f, 2.0f, 0.0f);
		leftArm.addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4).setPos(5.0f, 2.0f, 0.0f);
		rightLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-2.0f, 12.0f, 0.0f);
		leftLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct WitchModelData {
	MobModelPart head, nose, wart, hat, hat2, hat3, hat4, body, arms, leg0, leg1;
	WitchModelData()
		: head(0, 0, 64, 128), nose(24, 0, 64, 128), wart(0, 0, 64, 128),
		  hat(0, 64, 64, 128), hat2(0, 76, 64, 128), hat3(0, 87, 64, 128), hat4(0, 95, 64, 128),
		  body(16, 20, 64, 128), arms(40, 38, 64, 128),
		  leg0(0, 22, 64, 128), leg1(0, 22, 64, 128, true) {
		head.addBox(-4.0f, -10.0f, -4.0f, 8, 10, 8).setPos(0.0f, 0.0f, 0.0f);
		nose.addBox(-1.0f, -3.0f, -6.0f, 2, 4, 2).setPos(0.0f, 0.0f, 0.0f);
		wart.addBox(0.0f, 0.0f, 0.0f, 1, 1, 1, -0.25f).setPos(-1.0f, -2.0f, -6.75f);
		hat.addBox(0.0f, 0.0f, 0.0f, 10, 2, 10).setPos(-5.0f, -10.03125f, -5.0f);
		hat2.addBox(0.0f, 0.0f, 0.0f, 7, 4, 7).setPos(1.75f, -4.0f, 2.0f);
		hat2.xRot = -3.0f * kDegToRad; hat2.zRot = 1.5f * kDegToRad;
		hat3.addBox(0.0f, 0.0f, 0.0f, 4, 4, 4).setPos(1.75f, -4.0f, 2.0f);
		hat3.xRot = -6.0f * kDegToRad; hat3.zRot = 3.0f * kDegToRad;
		hat4.addBox(0.0f, 0.0f, 0.0f, 1, 2, 1, 0.25f).setPos(1.75f, -2.0f, 2.0f);
		hat4.xRot = -12.0f * kDegToRad; hat4.zRot = 6.0f * kDegToRad;
		body.addBox(-4.0f, 0.0f, -3.0f, 8, 12, 6)
			.texOffs(0, 38).addBox(-4.0f, 0.0f, -3.0f, 8, 18, 6, 0.5f)
			.setPos(0.0f, 0.0f, 0.0f);
		arms.addBox(-4.0f, 2.0f, -2.0f, 8, 4, 4)
			.texOffs(44, 22).addBox(-8.0f, -2.0f, -2.0f, 4, 8, 4)
			.texOffs(44, 22).addBox(4.0f, -2.0f, -2.0f, 4, 8, 4)
			.setPos(0.0f, 2.0f, 0.0f);
		arms.xRot = -0.75f;
		leg0.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(-2.0f, 12.0f, 0.0f);
		leg1.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct GhastModelData {
	MobModelPart body;
	MobModelPart tentacles[9];
	GhastModelData()
		: body(0, 0, 64, 32),
		  tentacles{
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32),
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32),
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32), MobModelPart(0, 0, 64, 32)
		  } {
		body.addBox(-8.0f, -8.0f, -8.0f, 16, 16, 16).setPos(0.0f, 16.0f, 0.0f);
		static const float tx[9] = { -3.8f, 1.3f, 6.3f, -6.3f, -1.3f, 3.8f, -3.8f, 1.3f, 6.3f };
		static const float tz[9] = { -5.0f, -5.0f, -5.0f, 0.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f };
		static const int len[9]  = { 9, 11, 8, 9, 13, 11, 12, 12, 13 };
		for (int i = 0; i < 9; ++i) {
			tentacles[i].addBox(-1.0f, 0.0f, -1.0f, 2, len[i], 2).setPos(tx[i], 23.0f, tz[i]);
		}
	}
};

struct BlazeModelData {
	MobModelPart head;
	MobModelPart upperBodyParts[12];
	BlazeModelData()
		: head(0, 0, 64, 32),
		  upperBodyParts{
			MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32),
			MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32),
			MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32),
			MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32), MobModelPart(0, 16, 64, 32)
		  } {
		head.addBox(-4.0f, -4.0f, -4.0f, 8, 8, 8).setPos(0.0f, 0.0f, 0.0f);
		for (int i = 0; i < 12; ++i) {
			upperBodyParts[i].addBox(0.0f, 0.0f, 0.0f, 2, 8, 2);
		}
	}
};

struct EnderManModelData {
	MobModelPart head, hat, body, rightArm, leftArm, rightLeg, leftLeg;
	EnderManModelData()
		: head(0, 0, 64, 32), hat(0, 16, 64, 32), body(32, 16, 64, 32),
		  rightArm(56, 0, 64, 32), leftArm(56, 0, 64, 32, true),
		  rightLeg(56, 0, 64, 32), leftLeg(56, 0, 64, 32, true) {
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8).setPos(0.0f, -14.0f, 0.0f);
		hat.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, -0.5f).setPos(0.0f, -14.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4).setPos(0.0f, -14.0f, 0.0f);
		rightArm.addBox(-1.0f, -2.0f, -1.0f, 2, 30, 2).setPos(-5.0f, -12.0f, 0.0f);
		leftArm.addBox(-1.0f, -2.0f, -1.0f, 2, 30, 2).setPos(5.0f, -12.0f, 0.0f);
		rightLeg.addBox(-1.0f, 0.0f, -1.0f, 2, 30, 2).setPos(-2.0f, -2.0f, 0.0f);
		leftLeg.addBox(-1.0f, 0.0f, -1.0f, 2, 30, 2).setPos(2.0f, -2.0f, 0.0f);
	}
};

struct GuardianModelData {
	MobModelPart head, eye, tail0, tail1, tail2;
	MobModelPart spikepart[12];
	GuardianModelData()
		: head(0, 0, 64, 64), eye(8, 0, 64, 64),
		  tail0(40, 0, 64, 64), tail1(0, 54, 64, 64), tail2(41, 32, 64, 64) {
		head.addBox(-6.0f, 10.0f, -8.0f, 12, 12, 16)
			.texOffs(0, 28).addBox(-8.0f, 10.0f, -6.0f, 2, 12, 12)
			.texOffs(0, 28).setMirror(true).addBox(6.0f, 10.0f, -6.0f, 2, 12, 12)
			.setMirror(false)
			.texOffs(16, 40).addBox(-6.0f, 8.0f, -6.0f, 12, 2, 12)
			.texOffs(16, 40).addBox(-6.0f, 22.0f, -6.0f, 12, 2, 12)
			.setPos(0.0f, 0.0f, 0.0f);
		eye.addBox(-1.0f, 15.0f, 0.0f, 2, 2, 1).setPos(0.0f, 0.0f, -8.25f);
		tail0.addBox(-2.0f, 14.0f, 7.0f, 4, 4, 8).setPos(0.0f, 0.0f, 0.0f);
		tail1.addBox(0.0f, 14.0f, 0.0f, 3, 3, 7).setPos(-1.5f, 0.5f, 14.0f);
		tail2.addBox(0.0f, 14.0f, 0.0f, 2, 2, 6)
			.texOffs(25, 19).addBox(1.0f, 10.5f, 3.0f, 1, 9, 9)
			.setPos(0.5f, 0.5f, 6.0f);
		static const float kSpikeXRotPi[12] = { 1.75f, 0.25f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 1.25f, 0.75f, 0.0f, 0.0f };
		static const float kSpikeYRotPi[12] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 1.75f, 1.25f, 0.75f, 0.0f, 0.0f, 0.0f, 0.0f };
		static const float kSpikeZRotPi[12] = { 0.0f, 0.0f, 0.25f, 1.75f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.75f, 1.25f };
		for (int i = 0; i < 12; ++i) {
			spikepart[i] = MobModelPart(0, 0, 64, 64);
			spikepart[i].addBox(-1.0f, -4.5f, -1.0f, 2, 9, 2);
			spikepart[i].xRot = kSpikeXRotPi[i] * kPi;
			spikepart[i].yRot = kSpikeYRotPi[i] * kPi;
			spikepart[i].zRot = kSpikeZRotPi[i] * kPi;
		}
	}
};

struct ShulkerModelData {
	MobModelPart base, lid, head;
	ShulkerModelData()
		: base(0, 28, 64, 64), lid(0, 0, 64, 64), head(0, 52, 64, 64) {
		base.addBox(-8.0f, -8.0f, -8.0f, 16, 8, 16).setPos(0.0f, 24.0f, 0.0f);
		lid.addBox(-8.0f, -16.0f, -8.0f, 16, 12, 16).setPos(0.0f, 24.0f, 0.0f);
		head.addBox(-3.0f, 0.0f, -3.0f, 6, 6, 6).setPos(0.0f, 12.0f, 0.0f);
	}
};

struct EndermiteModelData {
	MobModelPart bodyParts[4];
	EndermiteModelData()
		: bodyParts{
			MobModelPart(0, 0, 64, 32), MobModelPart(0, 5, 64, 32),
			MobModelPart(0, 14, 64, 32), MobModelPart(0, 18, 64, 32)
		  } {
		bodyParts[0].addBox(-2.0f, 0.0f, -1.0f, 4, 3, 2).setPos(0.0f, 21.0f, -3.5f);
		bodyParts[1].addBox(-3.0f, 0.0f, -2.5f, 6, 4, 5).setPos(0.0f, 20.0f, 0.0f);
		bodyParts[2].addBox(-1.5f, 0.0f, -0.5f, 3, 3, 1).setPos(0.0f, 21.0f, 3.0f);
		bodyParts[3].addBox(-0.5f, 0.0f, -0.5f, 1, 2, 1).setPos(0.0f, 22.0f, 4.0f);
	}
};

struct WitherBossModelData {
	MobModelPart upperBodyPart1, upperBodyPart2, upperBodyPart3;
	MobModelPart head1, head2, head3;
	explicit WitherBossModelData(float inflate = 0.0f)
		: upperBodyPart1(0, 16, 64, 64), upperBodyPart2(0, 22, 64, 64), upperBodyPart3(12, 22, 64, 64),
		  head1(0, 0, 64, 64), head2(32, 0, 64, 64), head3(32, 0, 64, 64) {
		upperBodyPart1.addBox(-10.0f, 3.9f, -0.5f, 20, 3, 3, inflate);
		upperBodyPart2.addBox(0.0f, 0.0f, 0.0f, 3, 10, 3, inflate)
			.texOffs(24, 22)
			.addBox(-4.0f, 1.5f, 0.5f, 11, 2, 2, inflate)
			.addBox(-4.0f, 4.0f, 0.5f, 11, 2, 2, inflate)
			.addBox(-4.0f, 6.5f, 0.5f, 11, 2, 2, inflate)
			.setPos(-2.0f, 6.9f, -0.5f);
		upperBodyPart3.addBox(0.0f, 0.0f, 0.0f, 3, 6, 3, inflate);
		head1.addBox(-4.0f, -4.0f, -4.0f, 8, 8, 8, inflate).setPos(0.0f, 4.0f, 0.0f);
		head2.addBox(-3.0f, -4.0f, -3.0f, 6, 6, 6, inflate).setPos(-9.0f, 6.0f, -1.0f);
		head3.addBox(-3.0f, -4.0f, -3.0f, 6, 6, 6, inflate).setPos(9.0f, 6.0f, -1.0f);
	}
};

struct EnderDragonModelData {
	MobModelPart head, jaw, neck, body, tail;
	MobModelPart wing, wingSkin, wingTip, wingTipSkin;
	MobModelPart frontLeg, frontLegTip, frontFoot;
	MobModelPart rearLeg, rearLegTip, rearFoot;
	EnderDragonModelData()
		: head(112, 30, 256, 256), jaw(176, 65, 256, 256), neck(192, 104, 256, 256),
		  body(0, 0, 256, 256), tail(192, 104, 256, 256),
		  wing(112, 88, 256, 256), wingSkin(0, 88, 256, 256),
		  wingTip(112, 136, 256, 256), wingTipSkin(0, 144, 256, 256),
		  frontLeg(112, 104, 256, 256), frontLegTip(226, 138, 256, 256), frontFoot(144, 104, 256, 256),
		  rearLeg(0, 0, 256, 256), rearLegTip(196, 0, 256, 256), rearFoot(112, 0, 256, 256) {
		head.addBox(-8.0f, -8.0f, -10.0f, 16, 16, 16)
			.texOffs(176, 44).addBox(-6.0f, -1.0f, -24.0f, 12, 5, 16)
			.texOffs(112, 0).addBox(-5.0f, -3.0f, -22.0f, 2, 2, 4)
			.addBox(3.0f, -3.0f, -22.0f, 2, 2, 4)
			.texOffs(0, 0).addBox(-5.0f, -12.0f, -4.0f, 2, 4, 6)
			.addBox(3.0f, -12.0f, -4.0f, 2, 4, 6);
		jaw.addBox(-6.0f, 0.0f, -16.0f, 12, 4, 16).setPos(0.0f, 4.0f, -8.0f);
		neck.addBox(-5.0f, -5.0f, -5.0f, 10, 10, 10).texOffs(48, 0).addBox(-1.0f, -9.0f, -3.0f, 2, 4, 6);
		body.addBox(-12.0f, 0.0f, -16.0f, 24, 24, 64)
			.texOffs(220, 53).addBox(-1.0f, -6.0f, -10.0f, 2, 6, 12)
			.addBox(-1.0f, -6.0f, 10.0f, 2, 6, 12)
			.addBox(-1.0f, -6.0f, 30.0f, 2, 6, 12)
			.setPos(0.0f, 4.0f, 8.0f);
		tail.addBox(-5.0f, -5.0f, -5.0f, 10, 10, 10).texOffs(48, 0).addBox(-1.0f, -9.0f, -3.0f, 2, 4, 6);
		wing.addBox(-56.0f, -4.0f, -4.0f, 56, 8, 8).setPos(-12.0f, 5.0f, 2.0f);
		wingSkin.addBox(-56.0f, 0.0f, 2.0f, 56, 1, 56);
		wingTip.addBox(-56.0f, -2.0f, -2.0f, 56, 4, 4).setPos(-56.0f, 0.0f, 0.0f);
		wingTipSkin.addBox(-56.0f, 0.0f, 2.0f, 56, 1, 56);
		frontLeg.addBox(-4.0f, -4.0f, -4.0f, 8, 24, 8);
		frontLegTip.addBox(-3.0f, -1.0f, -3.0f, 6, 24, 6).setPos(0.0f, 20.0f, -1.0f);
		frontFoot.addBox(-4.0f, 0.0f, -12.0f, 8, 4, 16).setPos(0.0f, 23.0f, 0.0f);
		rearLeg.addBox(-8.0f, -4.0f, -8.0f, 16, 32, 16);
		rearLegTip.addBox(-6.0f, -2.0f, 0.0f, 12, 32, 12).setPos(0.0f, 32.0f, -4.0f);
		rearFoot.addBox(-9.0f, 0.0f, -20.0f, 18, 6, 24).setPos(0.0f, 31.0f, 4.0f);
	}
};

struct HumanoidArmorModelData {
	MobModelPart head, body, rightArm, leftArm, rightLeg, leftLeg;
	explicit HumanoidArmorModelData(float inflate)
		: head(0, 0, 64, 32), body(16, 16, 64, 32),
		  rightArm(40, 16, 64, 32), leftArm(40, 16, 64, 32, true),
		  rightLeg(0, 16, 64, 32), leftLeg(0, 16, 64, 32, true) {
		head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, inflate).setPos(0.0f, 0.0f, 0.0f);
		body.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, inflate).setPos(0.0f, 0.0f, 0.0f);
		rightArm.addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4, inflate).setPos(-5.0f, 2.0f, 0.0f);
		leftArm.addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4, inflate).setPos(5.0f, 2.0f, 0.0f);
		rightLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, inflate).setPos(-2.0f, 12.0f, 0.0f);
		leftLeg.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, inflate).setPos(2.0f, 12.0f, 0.0f);
	}
};

struct ElytraModelData {
	MobModelPart leftWing, rightWing;
	ElytraModelData()
		: leftWing(22, 0, 64, 32), rightWing(22, 0, 64, 32, true) {
		leftWing.addBox(-10.0f, 0.0f, 0.0f, 10, 20, 2, 1.0f).setPos(5.0f, 0.0f, 0.0f);
		rightWing.addBox(0.0f, 0.0f, 0.0f, 10, 20, 2, 1.0f).setPos(-5.0f, 0.0f, 0.0f);
	}
};

constexpr float kPaletteRGB[16][3] = {
	{ 1.00f, 1.00f, 1.00f }, // 0  White
	{ 0.85f, 0.50f, 0.20f }, // 1  Orange
	{ 0.70f, 0.30f, 0.85f }, // 2  Magenta
	{ 0.40f, 0.60f, 0.85f }, // 3  Light Blue
	{ 0.90f, 0.90f, 0.20f }, // 4  Yellow
	{ 0.50f, 0.80f, 0.10f }, // 5  Lime (Light Green)
	{ 0.95f, 0.50f, 0.65f }, // 6  Pink
	{ 0.30f, 0.30f, 0.30f }, // 7  Gray
	{ 0.60f, 0.60f, 0.60f }, // 8  Light Gray (Silver)
	{ 0.30f, 0.50f, 0.60f }, // 9  Cyan
	{ 0.50f, 0.25f, 0.70f }, // 10 Purple
	{ 0.20f, 0.30f, 0.70f }, // 11 Blue
	{ 0.40f, 0.30f, 0.20f }, // 12 Brown
	{ 0.40f, 0.50f, 0.20f }, // 13 Green
	{ 0.60f, 0.20f, 0.20f }, // 14 Red
	{ 0.10f, 0.10f, 0.10f }  // 15 Black
};

void getSheepFleeceRGB(uint8_t color, float& r, float& g, float& b) {
	uint8_t idx = color & 15;
	r = kPaletteRGB[idx][0];
	g = kPaletteRGB[idx][1];
	b = kPaletteRGB[idx][2];
}

uint8_t pickRandomSheepColor(Random& rng) {
	int r = rng.nextInt(100);
	if (r < 5) return 15; // black
	if (r < 10) return 7; // dark gray
	if (r < 15) return 8; // light gray
	if (r < 18) return 12; // brown
	if (rng.nextInt(500) == 0) return 6; // rare pink
	return 0; // white
}

const char* getMobEntityName(MobType type) {
	switch (type) {
	case MobType::Pig:           return "pig";
	case MobType::Cow:           return "cow";
	case MobType::Sheep:         return "sheep";
	case MobType::Chicken:       return "chicken";
	case MobType::Zombie:        return "zombie";
	case MobType::Creeper:       return "creeper";
	case MobType::Skeleton:      return "skeleton";
	case MobType::Spider:        return "spider";
	case MobType::PigZombie:     return "pigzombie";
	case MobType::Wolf:          return "wolf";
	case MobType::Ocelot:        return "ocelot";
	case MobType::Rabbit:        return "rabbit";
	case MobType::Horse:         return "horse";
	case MobType::Donkey:        return "donkey";
	case MobType::Mule:          return "mule";
	case MobType::SkeletonHorse: return "skeletonhorse";
	case MobType::ZombieHorse:   return "zombiehorse";
	case MobType::MushroomCow:   return "mushroomcow";
	case MobType::Squid:         return "squid";
	case MobType::Bat:           return "bat";
	case MobType::PolarBear:     return "polarbear";
	case MobType::Villager:      return "villager";
	case MobType::IronGolem:      return "irongolem";
	case MobType::SnowGolem:      return "snowgolem";
	case MobType::Slime:          return "slime";
	case MobType::LavaSlime:      return "lavaslime";
	case MobType::CaveSpider:     return "cavespider";
	case MobType::Silverfish:     return "silverfish";
	case MobType::ZombieVillager: return "zombie";
	case MobType::Husk:           return "husk";
	case MobType::Stray:          return "stray";
	case MobType::WitherSkeleton: return "witherskeleton";
	case MobType::Witch:          return "witch";
	case MobType::Ghast:          return "ghast";
	case MobType::Blaze:          return "blaze";
	case MobType::EnderMan:       return "enderman";
	case MobType::Guardian:       return "guardian";
	case MobType::ElderGuardian:  return "elderguardian";
	case MobType::Shulker:        return "shulker";
	case MobType::Endermite:      return "endermite";
	case MobType::WitherBoss:     return "wither";
	case MobType::EnderDragon:    return "enderdragon";
	}
	return "pig";
}

EntityType mobTypeToEntityType(MobType type) {
	switch (type) {
	case MobType::Pig:            return EntityType::Pig;
	case MobType::Cow:            return EntityType::Cow;
	case MobType::Sheep:          return EntityType::Sheep;
	case MobType::Chicken:        return EntityType::Chicken;
	case MobType::Zombie:         return EntityType::Zombie;
	case MobType::Creeper:        return EntityType::Creeper;
	case MobType::Skeleton:       return EntityType::Skeleton;
	case MobType::Spider:         return EntityType::Spider;
	case MobType::PigZombie:      return EntityType::PigZombie;
	case MobType::Wolf:           return EntityType::Wolf;
	case MobType::Ocelot:         return EntityType::Ocelot;
	case MobType::Rabbit:         return EntityType::Rabbit;
	case MobType::Horse:          return EntityType::Horse;
	case MobType::Donkey:         return EntityType::Donkey;
	case MobType::Mule:           return EntityType::Mule;
	case MobType::SkeletonHorse:  return EntityType::SkeletonHorse;
	case MobType::ZombieHorse:    return EntityType::ZombieHorse;
	case MobType::MushroomCow:    return EntityType::MushroomCow;
	case MobType::Squid:          return EntityType::Squid;
	case MobType::Bat:            return EntityType::Bat;
	case MobType::PolarBear:      return EntityType::PolarBear;
	case MobType::Villager:       return EntityType::Villager;
	case MobType::IronGolem:      return EntityType::IronGolem;
	case MobType::SnowGolem:      return EntityType::SnowGolem;
	case MobType::Slime:          return EntityType::Slime;
	case MobType::LavaSlime:      return EntityType::LavaSlime;
	case MobType::CaveSpider:     return EntityType::CaveSpider;
	case MobType::Silverfish:     return EntityType::Silverfish;
	case MobType::ZombieVillager: return EntityType::ZombieVillager;
	case MobType::Husk:           return EntityType::Husk;
	case MobType::Stray:          return EntityType::Stray;
	case MobType::WitherSkeleton: return EntityType::WitherSkeleton;
	case MobType::Witch:          return EntityType::Witch;
	case MobType::Ghast:          return EntityType::Ghast;
	case MobType::Blaze:          return EntityType::Blaze;
	case MobType::EnderMan:       return EntityType::EnderMan;
	case MobType::Guardian:       return EntityType::Guardian;
	case MobType::ElderGuardian:  return EntityType::ElderGuardian;
	case MobType::Shulker:        return EntityType::Shulker;
	case MobType::Endermite:      return EntityType::Endermite;
	case MobType::WitherBoss:     return EntityType::WitherBoss;
	case MobType::EnderDragon:    return EntityType::Dragon;
	}
	return EntityType::Undefined;
}

MobType entityTypeToMobType(EntityType type, bool& outOk) {
	outOk = true;
	switch (type) {
	case EntityType::Pig:            return MobType::Pig;
	case EntityType::Cow:            return MobType::Cow;
	case EntityType::Sheep:          return MobType::Sheep;
	case EntityType::Chicken:        return MobType::Chicken;
	case EntityType::Zombie:         return MobType::Zombie;
	case EntityType::Creeper:        return MobType::Creeper;
	case EntityType::Skeleton:       return MobType::Skeleton;
	case EntityType::Spider:         return MobType::Spider;
	case EntityType::PigZombie:      return MobType::PigZombie;
	case EntityType::Wolf:           return MobType::Wolf;
	case EntityType::Ocelot:         return MobType::Ocelot;
	case EntityType::Rabbit:         return MobType::Rabbit;
	case EntityType::Horse:          return MobType::Horse;
	case EntityType::Donkey:         return MobType::Donkey;
	case EntityType::Mule:           return MobType::Mule;
	case EntityType::SkeletonHorse:  return MobType::SkeletonHorse;
	case EntityType::ZombieHorse:    return MobType::ZombieHorse;
	case EntityType::MushroomCow:    return MobType::MushroomCow;
	case EntityType::Squid:          return MobType::Squid;
	case EntityType::Bat:            return MobType::Bat;
	case EntityType::PolarBear:      return MobType::PolarBear;
	case EntityType::Villager:       return MobType::Villager;
	case EntityType::IronGolem:      return MobType::IronGolem;
	case EntityType::SnowGolem:      return MobType::SnowGolem;
	case EntityType::Slime:          return MobType::Slime;
	case EntityType::LavaSlime:      return MobType::LavaSlime;
	case EntityType::CaveSpider:     return MobType::CaveSpider;
	case EntityType::Silverfish:     return MobType::Silverfish;
	case EntityType::ZombieVillager: return MobType::ZombieVillager;
	case EntityType::Husk:           return MobType::Husk;
	case EntityType::Stray:          return MobType::Stray;
	case EntityType::WitherSkeleton: return MobType::WitherSkeleton;
	case EntityType::Witch:          return MobType::Witch;
	case EntityType::Ghast:          return MobType::Ghast;
	case EntityType::Blaze:          return MobType::Blaze;
	case EntityType::EnderMan:       return MobType::EnderMan;
	case EntityType::Guardian:       return MobType::Guardian;
	case EntityType::ElderGuardian:  return MobType::ElderGuardian;
	case EntityType::Shulker:        return MobType::Shulker;
	case EntityType::Endermite:      return MobType::Endermite;
	case EntityType::WitherBoss:     return MobType::WitherBoss;
	case EntityType::Dragon:         return MobType::EnderDragon;
	default:
		outOk = false;
		return MobType::Pig;
	}
}

bool hasCustomMobStepSound(MobType type) {
	switch (type) {
	case MobType::Pig:
	case MobType::Cow:
	case MobType::Sheep:
	case MobType::Chicken:
	case MobType::Zombie:
	case MobType::Skeleton:
	case MobType::Spider:
	case MobType::Wolf:
	case MobType::MushroomCow:
	case MobType::PolarBear:
	case MobType::IronGolem:
	case MobType::Slime:
	case MobType::LavaSlime:
	case MobType::CaveSpider:
	case MobType::Silverfish:
	case MobType::Husk:
	case MobType::Stray:
	case MobType::WitherSkeleton:
		return true;
	default:
		return false;
	}
}

std::string getMobBlockSoundTypeStr(BlockID bid) {
	if (bid > 0 && bid < Block::NUM_BLOCK_TYPES && BlockGraphics::mBlocks[bid]) {
		BlockSoundType st = BlockGraphics::mBlocks[bid]->getSoundType();
		if (st == BlockSoundType::Silent) return "";
		return BlockSoundTypeToString(st);
	}
	return "normal";
}

void playMobHurtOrDeathSound(const WorldMobEntity& mob, bool isDeath) {
	const char* ent = getMobEntityName(mob.type);
	const bool inW = mob.headInWater && (mob.type == MobType::Guardian || mob.type == MobType::ElderGuardian);
	const char* evt = isDeath
		? (inW ? "death.in.water" : "death")
		: (inW ? "hurt.in.water" : "hurt");
	SoundEngine::playEntitySound(evt, ent, mob.pos.x, mob.pos.y + mob.height() * 0.85f, mob.pos.z, mob.isBaby);
}

void playMobAmbientSound(const WorldMobEntity& mob) {
	const char* ent = getMobEntityName(mob.type);
	const bool inW = mob.headInWater && (mob.type == MobType::Guardian || mob.type == MobType::ElderGuardian);
	const char* evt = inW ? "ambient.in.water" : (mob.isBaby ? "ambient.baby" : "ambient");
	SoundEngine::playEntitySound(evt, ent, mob.pos.x, mob.pos.y + mob.height() * 0.85f, mob.pos.z, mob.isBaby);
}

int getMaxHealthForType(MobType type) {
	switch (type) {
	case MobType::Pig:           return 10;
	case MobType::Cow:           return 10;
	case MobType::Sheep:         return 8;
	case MobType::Chicken:       return 4;
	case MobType::Zombie:        return 20;
	case MobType::Creeper:       return 20;
	case MobType::Skeleton:      return 20;
	case MobType::Spider:        return 16;
	case MobType::PigZombie:     return 20;
	case MobType::Wolf:          return 8;
	case MobType::Ocelot:        return 10;
	case MobType::Rabbit:        return 3;
	case MobType::Horse:
	case MobType::Donkey:
	case MobType::Mule:          return 22;
	case MobType::SkeletonHorse:
	case MobType::ZombieHorse:   return 15;
	case MobType::MushroomCow:   return 10;
	case MobType::Squid:         return 10;
	case MobType::Bat:           return 6;
	case MobType::PolarBear:     return 30;
	case MobType::Villager:      return 20;
	case MobType::IronGolem:      return 100;
	case MobType::SnowGolem:      return 4;
	case MobType::Slime:
	case MobType::LavaSlime:      return 4;
	case MobType::CaveSpider:     return 12;
	case MobType::Silverfish:     return 8;
	case MobType::ZombieVillager:
	case MobType::Husk:
	case MobType::Stray:
	case MobType::WitherSkeleton: return 20;
	case MobType::Witch:          return 26;
	case MobType::Ghast:          return 10;
	case MobType::Blaze:          return 20;
	case MobType::EnderMan:       return 40;
	case MobType::Guardian:       return 30;
	case MobType::ElderGuardian:  return 80;
	case MobType::Shulker:        return 30;
	case MobType::Endermite:      return 8;
	case MobType::WitherBoss:     return 450;
	case MobType::EnderDragon:    return 200;
	}
	return 10;
}

const char* getMobTexturePathForEntity(const WorldMobEntity& m) {
	switch (m.type) {
	case MobType::Pig:
		return m.isSaddled ? "textures/entity/pig/pig_saddle.png" : "textures/entity/pig/pig.png";
	case MobType::Cow:           return "textures/entity/cow/cow.png";
	case MobType::Sheep:         return "textures/entity/sheep/sheep.tga";
	case MobType::Chicken:       return "textures/entity/chicken.png";
	case MobType::Zombie:        return "textures/entity/zombie/zombie.png";
	case MobType::Creeper:       return "textures/entity/creeper/creeper.png";
	case MobType::Skeleton:      return "textures/entity/skeleton/skeleton.png";
	case MobType::Spider:        return "textures/entity/spider/spider.tga";
	case MobType::PigZombie:     return "textures/entity/pig/pigzombie.png";
	case MobType::Wolf:
		if (m.isTamed) return "textures/entity/wolf/wolf_tame.tga";
		if (m.isAngry || m.hasTarget) return "textures/entity/wolf/wolf_angry.png";
		return "textures/entity/wolf/wolf.png";
	case MobType::Ocelot: {
		static const char* kCatTex[4] = {
			"textures/entity/cat/ocelot.png",
			"textures/entity/cat/blackcat.png",
			"textures/entity/cat/red.png",
			"textures/entity/cat/siamese.png"
		};
		return kCatTex[std::clamp(m.variant, 0, 3)];
	}
	case MobType::Rabbit: {
		if (m.nameTag == "Toast") return "textures/entity/rabbit/toast.png";
		static const char* kRabbitTex[6] = {
			"textures/entity/rabbit/brown.png",
			"textures/entity/rabbit/white.png",
			"textures/entity/rabbit/blackrabbit.png",
			"textures/entity/rabbit/white_splotched.png",
			"textures/entity/rabbit/gold.png",
			"textures/entity/rabbit/salt.png"
		};
		return kRabbitTex[std::clamp(m.variant, 0, 5)];
	}
	case MobType::Horse: {
		static const char* kHorseTex[7] = {
			"textures/entity/horse/horse_white.png",
			"textures/entity/horse/horse_creamy.png",
			"textures/entity/horse/horse_chestnut.png",
			"textures/entity/horse/horse_brown.png",
			"textures/entity/horse/horse_black.png",
			"textures/entity/horse/horse_gray.png",
			"textures/entity/horse/horse_darkbrown.png"
		};
		return kHorseTex[std::clamp(m.variant, 0, 6)];
	}
	case MobType::Donkey:        return "textures/entity/horse/donkey.png";
	case MobType::Mule:          return "textures/entity/horse/mule.png";
	case MobType::SkeletonHorse: return "textures/entity/horse/horse_skeleton.png";
	case MobType::ZombieHorse:   return "textures/entity/horse/horse_zombie.png";
	case MobType::MushroomCow:   return "textures/entity/cow/mooshroom.png";
	case MobType::Squid:         return "textures/entity/squid.png";
	case MobType::Bat:           return "textures/entity/bat.png";
	case MobType::PolarBear:     return "textures/entity/polarbear.png";
	case MobType::Villager: {
		static const char* kVillagerTex[5] = {
			"textures/entity/villager/farmer.png",
			"textures/entity/villager/librarian.png",
			"textures/entity/villager/priest.png",
			"textures/entity/villager/smith.png",
			"textures/entity/villager/butcher.png"
		};
		return kVillagerTex[std::clamp(m.variant, 0, 4)];
	}
	case MobType::IronGolem:     return "textures/entity/iron_golem.png";
	case MobType::SnowGolem:     return "textures/entity/snow_golem.png";
	case MobType::Slime:         return "textures/entity/slime/slime.png";
	case MobType::LavaSlime:     return "textures/entity/slime/magmacube.tga";
	case MobType::CaveSpider:    return "textures/entity/spider/cave_spider.tga";
	case MobType::Silverfish:    return "textures/entity/silverfish.png";
	case MobType::ZombieVillager: {
		static const char* kZVTex[5] = {
			"textures/entity/zombie_villager/zombie_farmer.png",
			"textures/entity/zombie_villager/zombie_librarian.png",
			"textures/entity/zombie_villager/zombie_priest.png",
			"textures/entity/zombie_villager/zombie_smith.png",
			"textures/entity/zombie_villager/zombie_butcher.png"
		};
		return kZVTex[std::clamp(m.variant, 0, 4)];
	}
	case MobType::Husk:           return "textures/entity/zombie/husk.png";
	case MobType::Stray:          return "textures/entity/skeleton/stray.png";
	case MobType::WitherSkeleton: return "textures/entity/skeleton/wither_skeleton.png";
	case MobType::Witch:          return "textures/entity/witch.png";
	case MobType::Ghast:          return m.isCharging ? "textures/entity/ghast/ghast_shooting.tga" : "textures/entity/ghast/ghast.png";
	case MobType::Blaze:          return "textures/entity/blaze.tga";
	case MobType::EnderMan:       return "textures/entity/enderman/enderman.tga";
	case MobType::Guardian:       return "textures/entity/guardian.png";
	case MobType::ElderGuardian:  return "textures/entity/guardian_elder.png";
	case MobType::Shulker: {
		static const char* kShulkerTex[16] = {
			"textures/entity/shulker/shulker_purple.png",
			"textures/entity/shulker/shulker_black.png",
			"textures/entity/shulker/shulker_blue.png",
			"textures/entity/shulker/shulker_brown.png",
			"textures/entity/shulker/shulker_cyan.png",
			"textures/entity/shulker/shulker_gray.png",
			"textures/entity/shulker/shulker_green.png",
			"textures/entity/shulker/shulker_light_blue.png",
			"textures/entity/shulker/shulker_lime.png",
			"textures/entity/shulker/shulker_magenta.png",
			"textures/entity/shulker/shulker_orange.png",
			"textures/entity/shulker/shulker_pink.png",
			"textures/entity/shulker/shulker_red.png",
			"textures/entity/shulker/shulker_silver.png",
			"textures/entity/shulker/shulker_white.png",
			"textures/entity/shulker/shulker_yellow.png"
		};
		return kShulkerTex[std::clamp(static_cast<int>(m.shulkerColor), 0, 15)];
	}
	case MobType::Endermite:      return "textures/entity/endermite.png";
	case MobType::WitherBoss:
		if (m.witherInvulnTicks > 0 && (m.witherInvulnTicks > 80 || ((m.witherInvulnTicks / 5) & 1) != 1)) {
			return "textures/entity/wither_boss/wither_invulnerable.png";
		}
		return "textures/entity/wither_boss/wither.png";
	case MobType::EnderDragon:
		return m.isDying ? "textures/entity/dragon/dragon_exploding.png" : "textures/entity/dragon/dragon.png";
	}
	return "textures/entity/pig/pig.png";
}

bool isFireImmuneMobType(MobType type) {
	return type == MobType::PigZombie || type == MobType::LavaSlime ||
	       type == MobType::WitherSkeleton || type == MobType::Ghast || type == MobType::Blaze ||
	       type == MobType::Shulker || type == MobType::WitherBoss || type == MobType::EnderDragon;
}

bool isHumanoidMobType(MobType type) {
	return type == MobType::Zombie || type == MobType::ZombieVillager || type == MobType::Husk ||
	       type == MobType::PigZombie || type == MobType::Skeleton || type == MobType::Stray ||
	       type == MobType::WitherSkeleton;
}

std::string getMobArmorTexturePath(const ItemInstance& armorItem, bool isLegs) {
	if (armorItem.isNull() || armorItem.getStackSize() <= 0) return "";
	const ArmorItem* armor = dynamic_cast<const ArmorItem*>(armorItem.getItem());
	if (!armor) return "";
	int idx = armor->mModelIndex;
	const char* mat = "iron";
	if (idx == 0) {
		return isLegs ? "textures/models/armor/leather_2.tga" : "textures/models/armor/leather_1.tga";
	} else if (idx == 1) mat = "chain";
	else if (idx == 2) mat = "iron";
	else if (idx == 3) mat = "diamond";
	else if (idx == 4) mat = "gold";
	return std::string("textures/models/armor/") + mat + (isLegs ? "_2.png" : "_1.png");
}

static void drawMobBlockGlintBox(const ItemInstance& item) {
	AABB shapeBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	const int bid = item.getId();
	if (bid > 0 && bid < 256 && Block::mBlocks[bid]) {
		shapeBox = Block::mBlocks[bid]->getVisualShape(static_cast<DataID>(item.getAuxValue()), shapeBox, false);
	}
	const float x0 = shapeBox.min.x - 0.5f;
	const float y0 = shapeBox.min.y - 0.5f;
	const float z0 = shapeBox.min.z - 0.5f;
	const float x1 = shapeBox.max.x - 0.5f;
	const float y1 = shapeBox.max.y - 0.5f;
	const float z1 = shapeBox.max.z - 0.5f;

	glColor4f(0.55f, 0.25f, 0.90f, 1.0f);
	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y1, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y1, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);

	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);

	glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z0);

	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z1);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z1);

	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z1);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);

	glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z1);
	glEnd();
}

void renderMobHeldItem(const MobModelPart& rightArm,
                       const ItemInstance& held,
                       float cr, float cg, float cb,
                       float light,
                       const char*& lastBoundTex,
                       float ageTicks = 0.0f) {
	if (held.isNull() || held.getStackSize() <= 0 || !held.getItem()) return;
	lastBoundTex = nullptr;
	glPushMatrix();
	rightArm.translateTo(kPxScale);
	glTranslatef(-0.0625f, 0.4375f, 0.0625f);

	if (GuiComponent::isBlock3D(held)) {
		glTranslatef(0.0f, 0.1875f, -0.3125f);
		glRotatef(200.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
		glScalef(0.375f, 0.375f, 0.375f);
		GuiComponent::drawBlock3DModel(held, light, false);
		if (held.isEnchanted() || held.isGlint()) {
			MobManager::renderEnchantGlintOverlay([&]() {
				drawMobBlockGlintBox(held);
			}, ageTicks);
		}
		glPopMatrix();
		return;
	}

	if (Item::mBow && held.getItem() == Item::mBow) {
		glTranslatef(0.2f, 0.125f, -0.3875f);
		glRotatef(-180.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(10.0f, 0.0f, 1.0f, 0.0f);
		glScalef(0.625f, 0.625f, 0.625f);
		glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
	} else if (held.getItem()->isHandEquipped()) {
		glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
		glTranslatef(0.1f, 0.265f, 0.0f);
		glScalef(0.625f, 0.625f, 0.625f);
		glRotatef(80.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
	} else {
		glTranslatef(0.25f, 0.1875f, -0.1875f);
		glScalef(0.375f, 0.375f, 0.375f);
		glRotatef(60.0f, 0.0f, 0.0f, 1.0f);
		glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(20.0f, 0.0f, 0.0f, 1.0f);
	}

	std::string tex;
	uint32_t tint = 0xFFFFFFu;
	GuiComponent::getItemSpritePathAndTint(held, tex, tint);
	if (!tex.empty()) {
		glScalef(1.5f, 1.5f, 1.5f);
		glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
		glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
		glTranslatef(0.075f, -0.245f, -0.1f);
		glScalef(0.0625f, 0.0625f, 0.0625f);
		glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(-180.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
		glTranslatef(0.0f, 0.0f, -16.0f);
		glTranslatef(8.0f, 0.5f, 8.0f);
		glScalef(16.0f, 16.0f, -16.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		const float rT = ((tint >> 16) & 0xFF) / 255.0f;
		const float gT = ((tint >> 8) & 0xFF) / 255.0f;
		const float bT = (tint & 0xFF) / 255.0f;
		drawMobExtrudedSprite3D(tex, cr * rT, cg * gT, cb * bT, true);
		if (held.isEnchanted() || held.isGlint()) {
			MobManager::renderEnchantGlintOverlay([&]() {
				drawMobExtrudedSprite3D(tex, 0.55f, 0.25f, 0.90f, false);
			}, ageTicks);
		}
	}
	glPopMatrix();
}

// ============================================================================
// Physics & Pathfinding Helpers on BlockSource
// ============================================================================

bool checkAABBAnyLiquid(BlockSource& region, const AABB& box, MaterialType matType, bool& outSubmerged, float midY) {
	int x0 = Math::floor(box.min.x);
	int x1 = Math::floor(box.max.x);
	int y0 = Math::floor(box.min.y);
	int y1 = Math::floor(box.max.y);
	int z0 = Math::floor(box.min.z);
	int z1 = Math::floor(box.max.z);
	bool any = false;
	outSubmerged = false;
	int midBy = Math::floor(midY);
	for (int x = x0; x <= x1; ++x) {
		for (int z = z0; z <= z1; ++z) {
			for (int y = y0; y <= y1; ++y) {
				if (region.getMaterial(x, y, z).isType(matType)) {
					any = true;
					if (y >= midBy) {
						outSubmerged = true;
					}
				}
			}
		}
	}
	return any;
}

bool getColumnFloorY(BlockSource& region, int bx, int hintY, int bz, float mobHeight, float& outFloorY, bool& outInWater) {
	outInWater = false;
	for (int dy = 1; dy >= -2; --dy) {
		int ty = hintY + dy;
		if (ty < 1 || ty > 125) continue;
		const Material& feetMat = region.getMaterial(bx, ty, bz);
		if (feetMat.isType(MaterialType::Lava)) continue;

		AABB floorProbe(bx + 0.2f, ty - 0.95f, bz + 0.2f, bx + 0.8f, ty + 0.05f, bz + 0.8f);
		std::vector<AABB>& floorShapes = region.fetchCollisionShapes(region, floorProbe, nullptr, false, nullptr);
		if (floorShapes.empty()) continue;

		float topY = static_cast<float>(ty);
		for (const auto& s : floorShapes) {
			topY = std::max(topY, s.max.y);
		}
		if (topY > static_cast<float>(ty) + 0.6f) continue; // e.g. fence

		AABB headProbe(bx + 0.2f, topY + 0.05f, bz + 0.2f, bx + 0.8f, topY + mobHeight - 0.05f, bz + 0.8f);
		if (!region.fetchCollisionShapes(region, headProbe, nullptr, false, nullptr).empty()) continue;

		if (feetMat.isType(MaterialType::Water) || region.getMaterial(bx, ty + 1, bz).isType(MaterialType::Water)) {
			outInWater = true;
		}
		outFloorY = topY;
		return true;
	}
	return false;
}

bool hasDirectWalkableLine(BlockSource& region, const Vec3& from, const Vec3& to, float mobHeight) {
	float dx = to.x - from.x;
	float dz = to.z - from.z;
	float hDist = std::sqrt(dx * dx + dz * dz);
	if (hDist < 0.4f) return true;
	if (hDist > 12.0f) return false;

	int steps = static_cast<int>(std::ceil(hDist / 0.5f));
	float prevY = from.y;
	for (int s = 1; s <= steps; ++s) {
		float t = static_cast<float>(s) / static_cast<float>(steps);
		float wx = from.x + dx * t;
		float wz = from.z + dz * t;
		int bx = Math::floor(wx);
		int bz = Math::floor(wz);
		float floorY = 0.0f;
		bool inWat = false;
		if (!getColumnFloorY(region, bx, Math::floor(prevY + 0.3f), bz, mobHeight, floorY, inWat)) {
			return false;
		}
		if (inWat || (floorY - prevY) > 1.05f || (prevY - floorY) > 2.2f) {
			return false;
		}
		prevY = floorY;
	}
	return true;
}

std::vector<Vec3> computeGridPath(BlockSource& region, const Vec3& start, const Vec3& goal, float mobHeight) {
	std::vector<Vec3> result;
	int sx = Math::floor(start.x);
	int sy = Math::floor(start.y + 0.25f);
	int sz = Math::floor(start.z);
	int gx = Math::floor(goal.x);
	int gy = Math::floor(goal.y + 0.25f);
	int gz = Math::floor(goal.z);

	if (sx == gx && sz == gz && std::abs(sy - gy) <= 1) return result;
	if (std::abs(gx - sx) > 20 || std::abs(gz - sz) > 20) return result;

	auto packKey = [](int x, int y, int z) -> int64_t {
		return (static_cast<int64_t>(x & 0xFFFFF) << 40) |
		       (static_cast<int64_t>(y & 0xFFF) << 28) |
		       static_cast<int64_t>(z & 0xFFFFF);
	};

	struct ANode {
		int x, y, z;
		float g, f;
		int64_t parent;
	};
	struct Cmp {
		bool operator()(const ANode& a, const ANode& b) const { return a.f > b.f; }
	};

	auto heuristic = [&](int x, int y, int z) -> float {
		float dx = static_cast<float>(gx - x);
		float dy = static_cast<float>(gy - y);
		float dz = static_cast<float>(gz - z);
		return std::sqrt(dx * dx + dy * dy + dz * dz);
	};

	std::priority_queue<ANode, std::vector<ANode>, Cmp> open;
	std::unordered_map<int64_t, ANode> closed;

	int64_t startKey = packKey(sx, sy, sz);
	ANode startNode{ sx, sy, sz, 0.0f, heuristic(sx, sy, sz), startKey };
	open.push(startNode);
	std::unordered_map<int64_t, float> bestG;
	bestG[startKey] = 0.0f;

	static const int dx4[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dz4[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

	int expansions = 0;
	const int maxExpansions = 220;
	int64_t bestKey = startKey;
	float bestH = heuristic(sx, sy, sz);

	while (!open.empty() && expansions < maxExpansions) {
		ANode cur = open.top();
		open.pop();
		int64_t cKey = packKey(cur.x, cur.y, cur.z);
		if (closed.find(cKey) != closed.end()) continue;
		closed[cKey] = cur;
		++expansions;

		float ch = heuristic(cur.x, cur.y, cur.z);
		if (ch < bestH) {
			bestH = ch;
			bestKey = cKey;
		}
		if (cur.x == gx && cur.z == gz && std::abs(cur.y - gy) <= 1) {
			bestKey = cKey;
			break;
		}

		for (int dir = 0; dir < 8; ++dir) {
			int nx = cur.x + dx4[dir];
			int nz = cur.z + dz4[dir];
			if (std::abs(nx - sx) > 20 || std::abs(nz - sz) > 20) continue;

			float nFloorY = 0.0f;
			bool nWater = false;
			if (!getColumnFloorY(region, nx, cur.y, nz, mobHeight, nFloorY, nWater)) continue;
			int ny = Math::floor(nFloorY + 0.1f);
			if (ny - cur.y > 1 || cur.y - ny > 2) continue;

			// If stepping up, verify current cell has headroom for jump
			if (ny > cur.y) {
				AABB jumpHead(cur.x + 0.2f, cur.y + mobHeight, cur.z + 0.2f,
				              cur.x + 0.8f, cur.y + mobHeight + 1.0f, cur.z + 0.8f);
				if (!region.fetchCollisionShapes(region, jumpHead, nullptr, false, nullptr).empty()) continue;
			}

			// Diagonal corner clearance
			if (dir >= 4) {
				float fy1 = 0.0f, fy2 = 0.0f;
				bool w1 = false, w2 = false;
				if (!getColumnFloorY(region, cur.x + dx4[dir], cur.y, cur.z, mobHeight, fy1, w1)) continue;
				if (!getColumnFloorY(region, cur.x, cur.y, cur.z + dz4[dir], mobHeight, fy2, w2)) continue;
				if (std::abs(fy1 - cur.y) > 0.6f || std::abs(fy2 - cur.y) > 0.6f) continue;
			}

			int64_t nKey = packKey(nx, ny, nz);
			if (closed.find(nKey) != closed.end()) continue;

			float stepCost = (dir < 4 ? 1.0f : 1.414f) + (nWater ? 4.0f : 0.0f) + (ny > cur.y ? 0.4f : 0.0f);
			float ng = cur.g + stepCost;
			auto git = bestG.find(nKey);
			if (git == bestG.end() || ng < git->second) {
				bestG[nKey] = ng;
				open.push(ANode{ nx, ny, nz, ng, ng + heuristic(nx, ny, nz) * 1.15f, cKey });
			}
		}
	}

	if (bestKey == startKey) return result;
	int64_t trace = bestKey;
	while (trace != startKey) {
		auto it = closed.find(trace);
		if (it == closed.end()) break;
		result.push_back(Vec3(it->second.x + 0.5f, static_cast<float>(it->second.y), it->second.z + 0.5f));
		trace = it->second.parent;
	}
	std::reverse(result.begin(), result.end());
	return result;
}

void moveMobWithPhysics(WorldMobEntity& mob, float dt, BlockSource& region) {
	AABB bbOrg = mob.getAABB();
	bool wasInWater = mob.inWater;
	bool submerged = false;
	float insetXZ = std::min(0.06f, std::max(0.0f, (bbOrg.max.x - bbOrg.min.x) * 0.25f));
	float wMinY = bbOrg.min.y + std::min(0.12f, mob.height() * 0.25f);
	float wMaxY = bbOrg.max.y - std::min(0.10f, mob.height() * 0.20f);
	AABB waterProbe(bbOrg.min.x + insetXZ, wMinY, bbOrg.min.z + insetXZ,
	                bbOrg.max.x - insetXZ, std::max(wMinY + 0.01f, wMaxY), bbOrg.max.z - insetXZ);
	mob.inWater = checkAABBAnyLiquid(region, waterProbe, MaterialType::Water, submerged,
	                                 bbOrg.min.y + mob.height() * 0.42f);
	mob.headInWater = region.getMaterial(Math::floor(mob.pos.x),
	                                     Math::floor(mob.pos.y + mob.height() * 0.85f),
	                                     Math::floor(mob.pos.z)).isType(MaterialType::Water);
	if (!wasInWater && mob.inWater && !mob.isDying && mob.age > 0.25f) {
		float tickVx = mob.vel.x * 0.05f;
		float tickVy = mob.vel.y * 0.05f;
		float tickVz = mob.vel.z * 0.05f;
		float splashVol = std::min(1.0f, std::sqrt(tickVx * tickVx * 0.2f + tickVy * tickVy + tickVz * tickVz * 0.2f) * 0.2f);
		SoundEngine::playEntitySoundVolume("splash", getMobEntityName(mob.type),
		                                   mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z,
		                                   splashVol, mob.isBaby);
	}

	bool lavaSubmerged = false;
	float ldx = std::min(0.1f, std::max(0.0f, (bbOrg.max.x - bbOrg.min.x) * 0.25f));
	float ldy = std::min(0.4f, std::max(0.0f, (bbOrg.max.y - bbOrg.min.y) * 0.25f));
	AABB lavaProbe(bbOrg.min.x + ldx, bbOrg.min.y + ldy, bbOrg.min.z + ldx,
	               bbOrg.max.x - ldx, std::max(bbOrg.min.y + ldy + 0.01f, bbOrg.max.y - ldy), bbOrg.max.z - ldx);
	mob.inLava = (mob.type != MobType::LavaSlime) &&
	             checkAABBAnyLiquid(region, lavaProbe, MaterialType::Lava, lavaSubmerged,
	                                bbOrg.min.y + mob.height() * 0.42f);

	bool inWeb = false;
	if (Block::mWeb && mob.type != MobType::Spider && mob.type != MobType::CaveSpider) {
		int wx0 = Math::floor(bbOrg.min.x);
		int wx1 = Math::floor(bbOrg.max.x);
		int wy0 = Math::floor(bbOrg.min.y);
		int wy1 = Math::floor(bbOrg.max.y);
		int wz0 = Math::floor(bbOrg.min.z);
		int wz1 = Math::floor(bbOrg.max.z);
		for (int wx = wx0; wx <= wx1 && !inWeb; ++wx) {
			for (int wy = wy0; wy <= wy1 && !inWeb; ++wy) {
				for (int wz = wz0; wz <= wz1 && !inWeb; ++wz) {
					if (region.getBlockID(wx, wy, wz) == Block::mWeb->mID) {
						inWeb = true;
					}
				}
			}
		}
	}
	if (inWeb) {
		mob.fallDistance = 0.0f;
	}

	float tickScale = dt * 20.0f;
	if (mob.type == MobType::Bat && !mob.isDying) {
		if (mob.isResting) {
			mob.vel = Vec3::ZERO;
			mob.fallDistance = 0.0f;
			return;
		}
		mob.vel.y *= std::pow(0.60f, tickScale);
	} else if (mob.type == MobType::Ghast && !mob.isDying) {
		mob.vel.y *= std::pow(0.91f, tickScale);
	} else if (mob.type == MobType::WitherBoss) {
		mob.vel.y *= std::pow(0.60f, tickScale);
	} else if (mob.type == MobType::EnderDragon) {
		mob.pos += mob.vel * dt;
		mob.fallDistance = 0.0f;
		mob.onGround = false;
		return;
	} else if (mob.type == MobType::Squid && mob.inWater && !mob.isDying) {
		mob.vel.y += mob.squidSwimDir.y * 3.0f * dt;
		mob.vel.y *= std::pow(0.85f, tickScale);
	} else if (mob.type == MobType::Shulker) {
		mob.vel = Vec3::ZERO;
		mob.fallDistance = 0.0f;
		mob.onGround = true;
		mob.pos = Vec3(mob.shulkerAttachPos.x + 0.5f, static_cast<float>(mob.shulkerAttachPos.y), mob.shulkerAttachPos.z + 0.5f);
		return;
	} else if ((mob.type == MobType::Guardian || mob.type == MobType::ElderGuardian) && mob.inWater && !mob.isDying) {
		if (!mob.guardianMoving) {
			mob.vel.y -= 0.005f * 20.0f * tickScale;
		}
		mob.vel.y *= std::pow(0.90f, tickScale);
	} else if (mob.inWater) {
		if (mob.type == MobType::IronGolem || mob.type == MobType::EnderMan) {
			// IronGolem and EnderMan (canFloat=false) sink in water
			mob.vel.y -= 0.04f * 20.0f * tickScale;
		} else if (submerged) {
			mob.vel.y += 16.0f * dt;
			if (mob.vel.y > 2.2f) mob.vel.y = 2.2f;
		} else {
			mob.vel.y -= 0.02f * 20.0f * tickScale;
		}
		float wYDrag = (mob.type == MobType::PolarBear) ? 0.98f : 0.80f;
		mob.vel.y *= std::pow(wYDrag, tickScale);
	} else if (mob.inLava) {
		mob.vel.y -= 0.02f * 20.0f * tickScale;
		mob.vel.y *= std::pow(0.50f, tickScale);
	} else {
		mob.vel.y -= 0.08f * 20.0f * tickScale;
		mob.vel.y *= std::pow(0.98f, tickScale);
		// MCPE 0.8.1 Chicken.cpp L92-97: soft glide (motionY *= 0.6 per tick when falling); Blaze 0.7x fall damping
		if (mob.type == MobType::Chicken && !mob.onGround && mob.vel.y < 0.0f) {
			mob.vel.y *= std::pow(0.60f, tickScale);
		} else if (mob.type == MobType::Blaze && !mob.onGround && mob.vel.y < 0.0f) {
			mob.vel.y *= std::pow(0.70f, tickScale);
		}
	}

	float dragBase = 0.91f;
	if (mob.inWater) {
		dragBase = (mob.type == MobType::PolarBear) ? 0.98f : 0.80f;
	} else if (mob.inLava) {
		dragBase = 0.50f;
	} else if (mob.onGround) {
		BlockID underId = region.getBlockID(Math::floor(mob.pos.x), Math::floor(mob.pos.y - 0.5f), Math::floor(mob.pos.z));
		const Block* underBlk = (underId > 0) ? Block::mBlocks[underId] : nullptr;
		dragBase = underBlk ? (underBlk->getFriction() * 0.91f) : 0.546f;
	}
	float drag = std::pow(dragBase, tickScale);

	// Exact MCPE 0.8.1 Mob::travel order: apply moveRelative acceleration BEFORE Entity::move, then multiply by friction
	if (mob.desiredSpeed > 0.0f && !mob.isDying) {
		float moveGain = mob.onGround ? (1.0f - drag)
		               : (mob.inWater ? (1.0f - drag) * ((mob.type == MobType::PolarBear || mob.type == MobType::Squid) ? 1.0f : 0.75f)
		                              : (1.0f - drag) * ((mob.type == MobType::Bat || mob.type == MobType::Ghast) ? 0.9f : 0.35f));
		float spdScale = (mob.inWater && mob.type != MobType::PolarBear && mob.type != MobType::Squid) ? 0.65f : 1.0f;
		mob.vel.x += (mob.moveDirX * mob.desiredSpeed * spdScale) * moveGain;
		mob.vel.z += (mob.moveDirZ * mob.desiredSpeed * spdScale) * moveGain;
		if (mob.type == MobType::Bat) {
			float dyBat = mob.batTargetPos.y - mob.pos.y;
			mob.vel.y += std::clamp(dyBat, -1.0f, 1.0f) * 3.5f * dt;
		} else if (mob.type == MobType::Ghast) {
			float dyGhast = mob.ghastTargetPos.y - mob.pos.y;
			mob.vel.y += std::clamp(dyGhast, -1.0f, 1.0f) * 2.5f * dt;
		} else if (mob.type == MobType::Squid && mob.inWater) {
			mob.vel.x += mob.squidSwimDir.x * 2.2f * dt;
			mob.vel.z += mob.squidSwimDir.z * 2.2f * dt;
		}
	}

	if (inWeb) {
		mob.vel.x *= 0.25f;
		mob.vel.y *= 0.05f;
		mob.vel.z *= 0.25f;
	}

	bool wasOnGround = mob.onGround;
	Vec3 step = mob.vel * dt;
	AABB bb = bbOrg;
	std::vector<AABB>& shapes = region.fetchCollisionShapes(region, bb.expanded(step), nullptr, false, nullptr);

	float xaOrg = step.x;
	float yaOrg = step.y;
	float zaOrg = step.z;

	Vec3 axisSteps[3] = {
		Vec3(0.0f, step.y, 0.0f),
		Vec3(step.x, 0.0f, 0.0f),
		Vec3(0.0f, 0.0f, step.z)
	};
	for (int axis = 0; axis < 3; ++axis) {
		for (const auto& s : shapes) {
			axisSteps[axis] = s.clipCollide(bb, axisSteps[axis], false);
		}
		bb.move(axisSteps[axis]);
	}

	bool hitY = (std::abs(axisSteps[0].y - yaOrg) > 1e-5f);
	bool onGroundNow = hitY && (yaOrg < 0.0f);
	bool hitHoriz = (std::abs(axisSteps[1].x - xaOrg) > 1e-5f || std::abs(axisSteps[2].z - zaOrg) > 1e-5f);

	// Smooth auto-step matching MCPE Mob::mMaxAutoStep (1.0625f EnderMan, 1.0f equines, 0.5625f otherwise)
	if (hitHoriz && (wasOnGround || onGroundNow)) {
		const float maxStepUp = (mob.type == MobType::EnderMan) ? 1.0625f : (mob.isEquine() ? 1.0f : 0.5625f);
		AABB bbStep = bbOrg;
		Vec3 orgExpand(xaOrg, maxStepUp, zaOrg);
		std::vector<AABB>& stepShapes = region.fetchCollisionShapes(region, bbStep.expanded(orgExpand), nullptr, false, nullptr);

		Vec3 sY(0.0f, maxStepUp, 0.0f);
		Vec3 sX(xaOrg, 0.0f, 0.0f);
		Vec3 sZ(0.0f, 0.0f, zaOrg);
		for (const auto& s : stepShapes) sY = s.clipCollide(bbStep, sY, false);
		bbStep.move(sY);
		for (const auto& s : stepShapes) sX = s.clipCollide(bbStep, sX, false);
		bbStep.move(sX);
		for (const auto& s : stepShapes) sZ = s.clipCollide(bbStep, sZ, false);
		bbStep.move(sZ);

		Vec3 revY(0.0f, -sY.y, 0.0f);
		for (const auto& s : stepShapes) revY = s.clipCollide(bbStep, revY, false);
		bbStep.move(revY);

		bool headClear = region.fetchCollisionShapes(region, bbStep, nullptr, false, nullptr).empty();
		float origHorizSq = axisSteps[1].x * axisSteps[1].x + axisSteps[2].z * axisSteps[2].z;
		float stepHorizSq = sX.x * sX.x + sZ.z * sZ.z;
		if (headClear && stepHorizSq > origHorizSq + 1e-6f) {
			bb = bbStep;
			axisSteps[1].x = sX.x;
			axisSteps[2].z = sZ.z;
			onGroundNow = true;
			hitHoriz = (std::abs(sX.x - xaOrg) > 1e-5f || std::abs(sZ.z - zaOrg) > 1e-5f);
		}
	}

	float prevX = mob.pos.x;
	float prevY = mob.pos.y;
	float prevZ = mob.pos.z;
	mob.pos.x = (bb.min.x + bb.max.x) * 0.5f;
	mob.pos.y = bb.min.y;
	mob.pos.z = (bb.min.z + bb.max.z) * 0.5f;

	if (std::abs(axisSteps[1].x - xaOrg) > 1e-5f) mob.vel.x = 0.0f;
	if (std::abs(axisSteps[2].z - zaOrg) > 1e-5f) mob.vel.z = 0.0f;
	if (hitY) {
		mob.onGround = (yaOrg < 0.0f);
		mob.vel.y = 0.0f;
	} else {
		mob.onGround = onGroundNow;
	}

	if ((mob.type == MobType::Spider || mob.type == MobType::CaveSpider) && !mob.isDying) {
		mob.isClimbing = hitHoriz;
		if (mob.isClimbing) {
			mob.fallDistance = 0.0f;
			mob.vel.y = 4.0f;
			mob.vel.x = std::clamp(mob.vel.x, -3.0f, 3.0f);
			mob.vel.z = std::clamp(mob.vel.z, -3.0f, 3.0f);
		}
	} else {
		mob.isClimbing = false;
	}

	// Slime / LavaSlime squish animation on landing
	mob.oSquish = mob.squish;
	if (!wasOnGround && mob.onGround && (mob.type == MobType::Slime || mob.type == MobType::LavaSlime)) {
		mob.squish = -0.5f;
	}
	mob.squish += (0.0f - mob.squish) * std::min(1.0f, dt * 8.0f);

	if (mob.inWater || mob.isImmuneToFallDamage()) {
		mob.fallDistance = 0.0f;
	} else if (mob.onGround) {
		if (!wasOnGround && !mob.isDying) {
			if (mob.isEquine() && mob.fallDistance > 1.0f) {
				SoundEngine::playEntitySound("land", getMobEntityName(mob.type), mob.pos.x, mob.pos.y, mob.pos.z, mob.isBaby);
			}
			int fallDmgApprox = 0;
			if (mob.isEquine()) {
				fallDmgApprox = static_cast<int>(std::ceil(mob.fallDistance * 0.5f - 3.0f));
			} else if (mob.fallDistance > 3.0f) {
				fallDmgApprox = static_cast<int>(std::ceil(mob.fallDistance - 3.0f));
			}
			if (fallDmgApprox > 0) {
				SoundEngine::playEntitySound(fallDmgApprox > 4 ? "fall.big" : "fall.small",
				                             getMobEntityName(mob.type),
				                             mob.pos.x, mob.pos.y, mob.pos.z, mob.isBaby);
				BlockID fallBid = region.getBlockID(Math::floor(mob.pos.x), Math::floor(mob.pos.y - 0.2f), Math::floor(mob.pos.z));
				if (fallBid > 0) {
					std::string bst = getMobBlockSoundTypeStr(fallBid);
					if (!bst.empty()) {
						SoundEngine::playInteractiveSound("fall", getMobEntityName(mob.type), bst,
						                                  mob.pos.x, mob.pos.y, mob.pos.z);
					}
				}
				mob.health = std::max(0, mob.health - fallDmgApprox);
				mob.hurtTimer = 0.50f;
				playMobHurtOrDeathSound(mob, mob.health <= 0);
				if (mob.health <= 0) {
					mob.isDying = true;
					mob.deathTimer = 0.0f;
					mob.desiredSpeed = 0.0f;
				}
			}
		}
		mob.fallDistance = 0.0f;
	} else if (mob.pos.y < prevY) {
		mob.fallDistance += (prevY - mob.pos.y);
	}

	// Rabbit hop physics (getJumpPower = 0.5f -> 10 m/s)
	if (mob.hopTimer > 0.0f) mob.hopTimer = std::max(0.0f, mob.hopTimer - dt);
	if (mob.type == MobType::Rabbit && !mob.isDying) {
		if (!mob.onGround && !mob.inWater) {
			mob.jumpCompletion = std::min(1.0f, mob.jumpCompletion + dt * 2.4f);
		} else {
			mob.jumpCompletion = 0.0f;
		}
	}

	bool blockedByState = mob.isDying || mob.isSitting || (mob.type == MobType::Sheep && mob.eatTimer > 0.0f) ||
	                      mob.type == MobType::Bat || mob.type == MobType::Squid;
	bool jumpedFromGround = false;
	if (!blockedByState) {
		if (mob.type == MobType::Rabbit && mob.onGround && mob.desiredSpeed > 0.05f && mob.hopTimer <= 0.0f) {
			mob.vel.y = 10.0f;
			mob.onGround = false;
			mob.hopTimer = 0.42f;
			mob.jumpCompletion = 0.02f;
			jumpedFromGround = true;
		} else if (mob.inWater && hitHoriz && (std::abs(mob.moveDirX) > 0.05f || std::abs(mob.moveDirZ) > 0.05f)) {
			AABB shoreCheck = bb.translated(Vec3(0.0f, 0.60f, 0.0f));
			if (region.fetchCollisionShapes(region, shoreCheck, nullptr, false, nullptr).empty()) {
				mob.vel.y = std::max(mob.vel.y, 6.0f);
			}
		} else if (mob.onGround) {
			if (mob.hasActivePath) {
				if (mob.wantsJump) {
					mob.vel.y = (mob.type == MobType::LavaSlime) ? (8.4f + mob.slimeSize * 2.0f) : 8.4f;
					mob.onGround = false;
					jumpedFromGround = true;
				}
			} else if ((mob.type == MobType::Slime || mob.type == MobType::LavaSlime) && mob.wantsJump) {
				mob.vel.y = (mob.type == MobType::LavaSlime) ? (8.4f + mob.slimeSize * 2.0f) : 8.4f;
				mob.onGround = false;
				jumpedFromGround = true;
			} else if (hitHoriz && (std::abs(mob.moveDirX) > 0.05f || std::abs(mob.moveDirZ) > 0.05f)) {
				float dLen = std::sqrt(mob.moveDirX * mob.moveDirX + mob.moveDirZ * mob.moveDirZ);
				float nx = (dLen > 0.001f) ? (mob.moveDirX / dLen) : 0.0f;
				float nz = (dLen > 0.001f) ? (mob.moveDirZ / dLen) : 0.0f;
				AABB jumpCheck = bb.translated(Vec3(nx * 0.35f, mob.isEquine() ? 1.15f : 1.05f, nz * 0.35f));
				if (region.fetchCollisionShapes(region, jumpCheck, nullptr, false, nullptr).empty()) {
					mob.vel.y = 8.4f;
					mob.onGround = false;
					jumpedFromGround = true;
				}
			}
		}
	}
	if (jumpedFromGround) {
		if (mob.type == MobType::Rabbit) {
			SoundEngine::playEntitySound("jump", "rabbit", mob.pos.x, mob.pos.y, mob.pos.z, mob.isBaby);
		} else {
			BlockID jumpBid = region.getBlockID(Math::floor(mob.pos.x), Math::floor(mob.pos.y - 0.2f), Math::floor(mob.pos.z));
			if (jumpBid > 0) {
				std::string bst = getMobBlockSoundTypeStr(jumpBid);
				if (!bst.empty()) {
					SoundEngine::playInteractiveSound("jump", getMobEntityName(mob.type), bst,
					                                  mob.pos.x, mob.pos.y, mob.pos.z);
				}
			}
		}
	}

	// Exact MCPE 0.8.1 Mob::updateWalkAnim() (Mob.cpp L1047-1089)
	float dx = mob.pos.x - prevX;
	float dz = mob.pos.z - prevZ;
	float dist = std::sqrt(dx * dx + dz * dz);
	mob.walkDist += dist;
	float moveDist = mob.walkDist * 0.6f;
	if (moveDist > mob.nextStepDist && !mob.isDying && mob.type != MobType::Bat && mob.type != MobType::Squid) {
		mob.nextStepDist = static_cast<float>(static_cast<int>(moveDist) + 1);
		if (mob.inWater) {
			float tickVx = mob.vel.x * 0.05f;
			float tickVy = mob.vel.y * 0.05f;
			float tickVz = mob.vel.z * 0.05f;
			float swimVol = std::min(1.0f, std::sqrt(tickVx * tickVx * 0.2f + tickVy * tickVy + tickVz * tickVz * 0.2f) * 0.35f);
			SoundEngine::playEntitySoundVolume("swim", getMobEntityName(mob.type),
			                                   mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z,
			                                   swimVol, mob.isBaby);
		} else if (mob.onGround) {
			if (hasCustomMobStepSound(mob.type)) {
				const char* stepEvt = (mob.type == MobType::IronGolem) ? "walk" : "step";
				SoundEngine::playEntitySound(stepEvt, getMobEntityName(mob.type),
				                             mob.pos.x, mob.pos.y, mob.pos.z, mob.isBaby);
			} else {
				BlockID stepBid = region.getBlockID(Math::floor(mob.pos.x), Math::floor(mob.pos.y - 0.2f), Math::floor(mob.pos.z));
				if (stepBid > 0) {
					std::string bst = getMobBlockSoundTypeStr(stepBid);
					if (!bst.empty()) {
						const bool isGalloping = mob.isEquine() && mob.riddenByPlayer && mob.desiredSpeed > 7.0f;
						SoundEngine::playInteractiveSound(isGalloping ? "gallop" : "step", getMobEntityName(mob.type), bst,
						                                  mob.pos.x, mob.pos.y, mob.pos.z);
						if (isGalloping) {
							if (++mob.equineGallopStepCount >= 5) {
								mob.equineGallopStepCount = 0;
								SoundEngine::playEntitySound("breathe", getMobEntityName(mob.type),
								                             mob.pos.x, mob.pos.y + mob.height() * 0.8f, mob.pos.z, mob.isBaby);
							}
						}
					}
				}
			}
		}
	}
	float v2 = (mob.isBurning || mob.hurtTimer > 0.0f) ? 1.5f : 1.0f;
	if (!mob.onGround && mob.vel.y > 0.0f) {
		v2 *= 0.35f;
	}
	float distPerTick = (tickScale > 0.001f) ? (dist / tickScale) : 0.0f;
	float v9 = std::min(1.0f, distPerTick * 4.0f);
	float animBlend = 1.0f - std::pow(0.60f, tickScale);
	mob.walkSpeedVis += (v9 * v2 - mob.walkSpeedVis) * animBlend;
	mob.walkAnimPos += mob.walkSpeedVis * tickScale;

	mob.vel.x *= drag;
	mob.vel.z *= drag;
}

bool isWitherDestructible(const Block* b) {
	if (!b) return false;
	return b != Block::mBedrock && b != Block::mEndPortal && b != Block::mEndPortalFrame &&
	       b != Block::mEndGateway && b != Block::mInvisibleBedrock;
}

bool isDragonDestructible(const Block* b) {
	if (!b) return false;
	return b != Block::mBedrock && b != Block::mObsidian && b != Block::mEndStone &&
	       b != Block::mIronFence && b != Block::mEndPortal && b != Block::mEndPortalFrame &&
	       b != Block::mEndGateway && b != Block::mDragonEgg && b != Block::mInvisibleBedrock;
}

bool isEndermanTakeableBlock(BlockID bid) {
	if (bid == BlockID::AIR) return false;
	const Block* b = Block::mBlocks[bid];
	if (!b) return false;
	return b == Block::mGrass || b == Block::mDirt || b == Block::mSand || b == Block::mGravel ||
	       b == Block::mYellowFlower || b == Block::mRedFlower || b == Block::mBrownMushroom || b == Block::mRedMushroom ||
	       b == Block::mTNT || b == Block::mCactus || b == Block::mClay || b == Block::mPumpkin ||
	       b == Block::mMelon || b == Block::mMycelium;
}

bool teleportEnderman(WorldMobEntity& mob,
                      BlockSource& region,
                      const Vec3* nearTarget,
                      Random& rng,
                      int maxAttempts,
                      const std::function<void(const Vec3& pos, int particleKind)>& onSpawnMobParticle) {
	const Vec3 origPos = mob.pos;
	for (int attempt = 0; attempt < maxAttempts; ++attempt) {
		float tx = mob.pos.x;
		float ty = mob.pos.y;
		float tz = mob.pos.z;
		if (nearTarget) {
			if ((attempt & 1) == 0) {
				tx = nearTarget->x + static_cast<float>(rng.nextInt(17) - 8);
				ty = nearTarget->y + static_cast<float>(rng.nextInt(9) - 4);
				tz = nearTarget->z + static_cast<float>(rng.nextInt(17) - 8);
			} else {
				Vec3 d = (*nearTarget) - mob.pos;
				float dLen = d.length();
				if (dLen > 0.5f) {
					Vec3 step = d / dLen * std::min(16.0f, dLen * 0.6f);
					tx = mob.pos.x + step.x + static_cast<float>(rng.nextInt(9) - 4);
					ty = mob.pos.y + step.y + static_cast<float>(rng.nextInt(5) - 2);
					tz = mob.pos.z + step.z + static_cast<float>(rng.nextInt(9) - 4);
				}
			}
		} else {
			tx += (rng.nextFloat() - 0.5f) * 64.0f;
			ty += static_cast<float>(rng.nextInt(33) - 16);
			tz += (rng.nextFloat() - 0.5f) * 64.0f;
		}
		const int bx = Math::floor(tx);
		const int bz = Math::floor(tz);
		LevelChunk* lc = region.getChunk(ChunkPos(bx >> 4, bz >> 4));
		if (!lc || lc->getState() != ChunkState::Loaded) continue;
		int by = std::clamp(Math::floor(ty), 2, 250);
		for (int up = 0; up < 8 && by < 250 && region.isSolidBlockingBlock(BlockPos(bx, by, bz)); ++up) {
			++by;
		}
		bool foundGround = false;
		while (by > 1) {
			BlockPos belowPos(bx, by - 1, bz);
			BlockID belowId = region.getBlockID(belowPos);
			if (region.isSolidBlockingBlock(belowPos) && !region.getMaterial(belowPos).isLiquid()) {
				if ((Block::mFire && belowId == Block::mFire->mID) || (Block::mCactus && belowId == Block::mCactus->mID)) {
					break;
				}
				foundGround = true;
				break;
			}
			--by;
		}
		if (!foundGround) continue;
		bool clearHeadroom = true;
		for (int hy = 0; hy < 3; ++hy) {
			BlockPos hp(bx, by + hy, bz);
			BlockID hid = region.getBlockID(hp);
			if (region.isSolidBlockingBlock(hp) || region.getMaterial(hp).isLiquid() ||
			    (Block::mFire && hid == Block::mFire->mID) || (Block::mCactus && hid == Block::mCactus->mID)) {
				clearHeadroom = false;
				break;
			}
		}
		if (!clearHeadroom) continue;
		mob.pos = Vec3(static_cast<float>(bx) + 0.5f, static_cast<float>(by), static_cast<float>(bz) + 0.5f);
		mob.vel = Vec3::ZERO;
		mob.fallDistance = 0.0f;
		if (mob.navigation) mob.navigation->stop();
		if (onSpawnMobParticle) {
			for (int p = 0; p < 12; ++p) {
				onSpawnMobParticle(Vec3(origPos.x + (rng.nextFloat() - 0.5f) * 0.8f,
				                        origPos.y + rng.nextFloat() * 2.8f,
				                        origPos.z + (rng.nextFloat() - 0.5f) * 0.8f), 4);
				onSpawnMobParticle(Vec3(mob.pos.x + (rng.nextFloat() - 0.5f) * 0.8f,
				                        mob.pos.y + rng.nextFloat() * 2.8f,
				                        mob.pos.z + (rng.nextFloat() - 0.5f) * 0.8f), 4);
			}
		}
		SoundEngine::playEvent("mob.endermen.portal", origPos.x, origPos.y + 1.4f, origPos.z, 1.0f, 1.0f);
		SoundEngine::playEvent("mob.endermen.portal", mob.pos.x, mob.pos.y + 1.4f, mob.pos.z, 1.0f, 1.0f);
		return true;
	}
	return false;
}

bool attachShulkerToNearestFace(WorldMobEntity& mob, const BlockSource& region) {
	BlockPos ap(Math::floor(mob.pos.x), Math::floor(mob.pos.y), Math::floor(mob.pos.z));
	mob.shulkerAttachPos = ap;
	static const FacingID kAttachOrder[6] = {
		Facing::DOWN, Facing::UP, Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST
	};
	bool found = false;
	for (FacingID f : kAttachOrder) {
		if (const_cast<BlockSource&>(region).isSolidBlockingBlock(ap.neighbor(f))) {
			mob.shulkerAttachFace = f;
			found = true;
			break;
		}
	}
	if (!found) mob.shulkerAttachFace = Facing::DOWN;
	mob.pos = Vec3(static_cast<float>(ap.x) + 0.5f, static_cast<float>(ap.y), static_cast<float>(ap.z) + 0.5f);
	mob.vel = Vec3::ZERO;
	return found;
}

bool teleportShulkerSomewhere(WorldMobEntity& mob,
                              BlockSource& region,
                              Random& rng,
                              const std::function<void(const Vec3& pos, int particleKind)>& onSpawnMobParticle) {
	static const FacingID kAttachOrder[6] = {
		Facing::DOWN, Facing::UP, Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST
	};
	const BlockPos base = mob.shulkerAttachPos;
	const Vec3 origPos = mob.pos;
	for (int attempt = 0; attempt < 5; ++attempt) {
		BlockPos cand(base.x + rng.nextInt(17) - 8,
		              std::clamp(base.y + rng.nextInt(17) - 8, 1, 250),
		              base.z + rng.nextInt(17) - 8);
		LevelChunk* lc = region.getChunk(ChunkPos(cand.x >> 4, cand.z >> 4));
		if (!lc || lc->getState() != ChunkState::Loaded) continue;
		if (region.isSolidBlockingBlock(cand) || region.getMaterial(cand).isLiquid()) continue;
		for (FacingID f : kAttachOrder) {
			if (region.isSolidBlockingBlock(cand.neighbor(f))) {
				mob.shulkerAttachPos = cand;
				mob.shulkerAttachFace = f;
				mob.pos = Vec3(static_cast<float>(cand.x) + 0.5f, static_cast<float>(cand.y), static_cast<float>(cand.z) + 0.5f);
				mob.vel = Vec3::ZERO;
				mob.shulkerPeek = 0.0f;
				mob.shulkerOldPeek = 0.0f;
				mob.shulkerTargetPeek = 0.0f;
				if (onSpawnMobParticle) {
					for (int p = 0; p < 8; ++p) {
						onSpawnMobParticle(Vec3(origPos.x + (rng.nextFloat() - 0.5f), origPos.y + rng.nextFloat(), origPos.z + (rng.nextFloat() - 0.5f)), 4);
						onSpawnMobParticle(Vec3(mob.pos.x + (rng.nextFloat() - 0.5f), mob.pos.y + rng.nextFloat(), mob.pos.z + (rng.nextFloat() - 0.5f)), 4);
					}
				}
				SoundEngine::playEvent("mob.shulker.teleport", mob.pos.x, mob.pos.y + 0.5f, mob.pos.z, 1.0f, 1.0f);
				return true;
			}
		}
	}
	return false;
}

} // namespace

bool WorldMobEntity::isHostile() const {
	return type == MobType::Zombie || type == MobType::Creeper || type == MobType::Skeleton ||
	       type == MobType::Spider || type == MobType::PigZombie ||
	       type == MobType::Slime || type == MobType::LavaSlime || type == MobType::CaveSpider ||
	       type == MobType::Silverfish || type == MobType::ZombieVillager || type == MobType::Husk ||
	       type == MobType::Stray || type == MobType::WitherSkeleton || type == MobType::Witch ||
	       type == MobType::Ghast || type == MobType::Blaze ||
	       type == MobType::EnderMan || type == MobType::Guardian || type == MobType::ElderGuardian ||
	       type == MobType::Shulker || type == MobType::Endermite ||
	       type == MobType::WitherBoss || type == MobType::EnderDragon;
}

bool WorldMobEntity::isEquine() const {
	return type == MobType::Horse || type == MobType::Donkey || type == MobType::Mule ||
	       type == MobType::SkeletonHorse || type == MobType::ZombieHorse;
}

bool WorldMobEntity::isRideable() const {
	return type == MobType::Pig || (isEquine() && type != MobType::SkeletonHorse && type != MobType::ZombieHorse);
}

bool WorldMobEntity::isImmuneToFallDamage() const {
	return type == MobType::Chicken || type == MobType::Ocelot || type == MobType::Bat ||
	       type == MobType::Squid || type == MobType::IronGolem || type == MobType::SnowGolem ||
	       type == MobType::LavaSlime || type == MobType::Ghast || type == MobType::Blaze ||
	       type == MobType::WitherBoss || type == MobType::EnderDragon;
}

float WorldMobEntity::getEquineAgeScale() const {
	if (!isBaby) return 1.0f;
	float ageFrac = 1.0f - std::clamp(babyTimer / 1200.0f, 0.0f, 1.0f);
	return 0.5f + 0.5f * ageFrac;
}

float WorldMobEntity::getRideHeight() const {
	float s = isEquine() ? getEquineAgeScale() : (isBaby ? 0.5f : 1.0f);
	if (type == MobType::Pig) return 0.63f * s;
	if (type == MobType::Cow || type == MobType::MushroomCow) return 1.105f * s;
	if (type == MobType::Sheep) return (isSheared ? 0.90f : 0.975f) * s;
	if (type == MobType::Chicken) return 0.40f * s;
	if (type == MobType::Donkey) return 1.45f * 0.87f * s;
	if (type == MobType::Mule) return 1.45f * 0.92f * s;
	if (isEquine()) return 1.45f * s;
	return height() * 0.75f;
}

float WorldMobEntity::halfWidth() const {
	float s = isBaby ? 0.5f : 1.0f;
	switch (type) {
	case MobType::Pig:           return 0.45f * s;
	case MobType::Cow:           return 0.45f * s;
	case MobType::Sheep:         return 0.45f * s;
	case MobType::Chicken:       return 0.30f * s;
	case MobType::Zombie:        return 0.30f * s;
	case MobType::Creeper:       return 0.30f;
	case MobType::Skeleton:      return 0.30f;
	case MobType::Spider:        return 0.70f;
	case MobType::PigZombie:     return 0.30f * s;
	case MobType::Wolf:          return 0.30f * s;
	case MobType::Ocelot:        return 0.30f * s;
	case MobType::Rabbit:        return 0.335f * (isBaby ? 0.4f : 1.0f);
	case MobType::Horse:
	case MobType::Donkey:
	case MobType::Mule:
	case MobType::SkeletonHorse:
	case MobType::ZombieHorse:   return 0.70f * getEquineAgeScale();
	case MobType::MushroomCow:   return 0.45f * s;
	case MobType::Squid:         return 0.475f * s;
	case MobType::Bat:           return 0.25f;
	case MobType::PolarBear:     return 0.65f * s;
	case MobType::Villager:      return 0.30f * s;
	case MobType::IronGolem:      return 0.70f;
	case MobType::SnowGolem:      return 0.20f;
	case MobType::Slime:
	case MobType::LavaSlime:      return 0.255f * static_cast<float>(std::max(1, slimeSize));
	case MobType::CaveSpider:     return 0.35f;
	case MobType::Silverfish:     return 0.20f;
	case MobType::ZombieVillager:
	case MobType::Husk:           return 0.30f * s;
	case MobType::Stray:          return 0.30f;
	case MobType::WitherSkeleton: return 0.35f;
	case MobType::Witch:          return 0.30f;
	case MobType::Ghast:          return 2.00f;
	case MobType::Blaze:          return 0.25f;
	case MobType::EnderMan:       return 0.30f;
	case MobType::Guardian:       return 0.425f;
	case MobType::ElderGuardian:  return 1.00f;
	case MobType::Shulker:        return 0.50f;
	case MobType::Endermite:      return 0.20f;
	case MobType::WitherBoss:     return 0.50f;
	case MobType::EnderDragon:    return 6.50f;
	}
	return 0.35f * s;
}

float WorldMobEntity::height() const {
	float s = isBaby ? 0.5f : 1.0f;
	switch (type) {
	case MobType::Pig:           return 0.90f * s;
	case MobType::Cow:           return 1.30f * s;
	case MobType::Sheep:         return 1.30f * s;
	case MobType::Chicken:       return 0.80f * s;
	case MobType::Zombie:        return 1.80f * s;
	case MobType::Creeper:       return 1.80f;
	case MobType::Skeleton:      return 1.95f;
	case MobType::Spider:        return 0.90f;
	case MobType::PigZombie:     return 1.80f * s;
	case MobType::Wolf:          return 0.80f * s;
	case MobType::Ocelot:        return 0.70f * s;
	case MobType::Rabbit:        return 0.67f * (isBaby ? 0.4f : 1.0f);
	case MobType::Horse:
	case MobType::Donkey:
	case MobType::Mule:
	case MobType::SkeletonHorse:
	case MobType::ZombieHorse:   return 1.60f * getEquineAgeScale();
	case MobType::MushroomCow:   return 1.30f * s;
	case MobType::Squid:         return 0.95f * s;
	case MobType::Bat:           return 0.90f;
	case MobType::PolarBear:     return 1.40f * s;
	case MobType::Villager:      return 1.80f * s;
	case MobType::IronGolem:      return 2.90f;
	case MobType::SnowGolem:      return 1.80f;
	case MobType::Slime:
	case MobType::LavaSlime:      return 0.51f * static_cast<float>(std::max(1, slimeSize));
	case MobType::CaveSpider:     return 0.50f;
	case MobType::Silverfish:     return 0.30f;
	case MobType::ZombieVillager:
	case MobType::Husk:           return 1.80f * s;
	case MobType::Stray:          return 1.95f;
	case MobType::WitherSkeleton: return 2.40f;
	case MobType::Witch:          return 1.95f;
	case MobType::Ghast:          return 4.00f;
	case MobType::Blaze:          return 1.80f;
	case MobType::EnderMan:       return 2.90f;
	case MobType::Guardian:       return 0.85f;
	case MobType::ElderGuardian:  return 1.99f;
	case MobType::Shulker:        return 1.00f + shulkerPeek * 0.5f;
	case MobType::Endermite:      return 0.30f;
	case MobType::WitherBoss:     return 3.00f;
	case MobType::EnderDragon:    return 4.00f;
	}
	return 1.0f * s;
}

AABB WorldMobEntity::getAABB() const {
	float hw = halfWidth();
	return AABB(pos.x - hw, pos.y, pos.z - hw, pos.x + hw, pos.y + height(), pos.z + hw);
}

bool MobManager::sAnimateTextures = true;

bool MobManager::canBeAffectedByPotion(MobType type, int mobEffectId) {
	// MCPE 1.0.2.1 WitherBoss::canBeAffected & EnderDragon::canBeAffected: immune to all status effects
	if (type == MobType::WitherBoss || type == MobType::EnderDragon) {
		return false;
	}
	// MCPE 1.0.2.1 Spider::canBeAffected: spiders and cave spiders are immune to Poison
	if ((type == MobType::Spider || type == MobType::CaveSpider) &&
	    MobEffect::POISON && mobEffectId == MobEffect::POISON->getId()) {
		return false;
	}
	// Undead mobs are immune to Regeneration and Poison (Mob::canBeAffected)
	const bool isUndead = (type == MobType::Zombie || type == MobType::Skeleton || type == MobType::Husk ||
	                       type == MobType::Stray || type == MobType::WitherSkeleton || type == MobType::PigZombie ||
	                       type == MobType::ZombieVillager || type == MobType::ZombieHorse || type == MobType::SkeletonHorse ||
	                       type == MobType::WitherBoss);
	if (isUndead && ((MobEffect::POISON && mobEffectId == MobEffect::POISON->getId()) ||
	                 (MobEffect::REGENERATION && mobEffectId == MobEffect::REGENERATION->getId()))) {
		return false;
	}
	return true;
}

void MobManager::clear() {
	mobs.clear();
	arrows.clear();
	mNextId = 1;
	mSpawnTimer = 1.0f;
	lastPlayerAttackedMobId = 0;
	lastMobHurtPlayerId = 0;
}

WorldMobEntity* MobManager::findMobById(int mobId) {
	if (mobId <= 0) return nullptr;
	for (auto& m : mobs) {
		if (m.id == mobId) return &m;
	}
	return nullptr;
}

const WorldMobEntity* MobManager::findMobById(int mobId) const {
	if (mobId <= 0) return nullptr;
	for (const auto& m : mobs) {
		if (m.id == mobId) return &m;
	}
	return nullptr;
}

static int getWolfHealAmount(const Item* it) {
	if (!it) return 0;
	if (Item::mPorkChop_raw && it == Item::mPorkChop_raw) return 3;
	if (Item::mPorkChop_cooked && it == Item::mPorkChop_cooked) return 8;
	if (Item::mFish_raw_cod && it == Item::mFish_raw_cod) return 2;
	if (Item::mFish_raw_salmon && it == Item::mFish_raw_salmon) return 2;
	if (Item::mFish_raw_clownfish && it == Item::mFish_raw_clownfish) return 1;
	if (Item::mFish_raw_pufferfish && it == Item::mFish_raw_pufferfish) return 1;
	if (Item::mFish_cooked_cod && it == Item::mFish_cooked_cod) return 5;
	if (Item::mFish_cooked_salmon && it == Item::mFish_cooked_salmon) return 6;
	if (Item::mBeef_raw && it == Item::mBeef_raw) return 3;
	if (Item::mBeef_cooked && it == Item::mBeef_cooked) return 8;
	if (Item::mChicken_raw && it == Item::mChicken_raw) return 2;
	if (Item::mChicken_cooked && it == Item::mChicken_cooked) return 6;
	if (Item::mMutton_raw && it == Item::mMutton_raw) return 2;
	if (Item::mMutton_cooked && it == Item::mMutton_cooked) return 6;
	if (Item::mRotten_flesh && it == Item::mRotten_flesh) return 4;
	if (Item::mRabbitRaw && it == Item::mRabbitRaw) return 3;
	if (Item::mRabbitCooked && it == Item::mRabbitCooked) return 5;
	if (Item::mRabbitStew && it == Item::mRabbitStew) return 10;
	return 0;
}

bool MobManager::isAnimalFood(MobType type, const ItemInstance& item) {
	if (item.isNull() || item.getStackSize() <= 0 || !item.getItem()) return false;
	const Item* it = item.getItem();
	switch (type) {
	case MobType::Cow:
	case MobType::Sheep:
	case MobType::MushroomCow:
		return (Item::mWheat && it == Item::mWheat);
	case MobType::Pig:
		return (Item::mPotato && it == Item::mPotato) ||
		       (Item::mCarrot && it == Item::mCarrot) ||
		       (Item::mBeetroot && it == Item::mBeetroot);
	case MobType::Chicken:
		return (Item::mSeeds_wheat && it == Item::mSeeds_wheat) ||
		       (Item::mSeeds_melon && it == Item::mSeeds_melon) ||
		       (Item::mSeeds_pumpkin && it == Item::mSeeds_pumpkin) ||
		       (Item::mSeeds_beetroot && it == Item::mSeeds_beetroot);
	case MobType::Wolf:
		return (Item::mChicken_raw && it == Item::mChicken_raw) ||
		       (Item::mChicken_cooked && it == Item::mChicken_cooked) ||
		       (Item::mBeef_raw && it == Item::mBeef_raw) ||
		       (Item::mBeef_cooked && it == Item::mBeef_cooked) ||
		       (Item::mMutton_raw && it == Item::mMutton_raw) ||
		       (Item::mMutton_cooked && it == Item::mMutton_cooked) ||
		       (Item::mPorkChop_raw && it == Item::mPorkChop_raw) ||
		       (Item::mPorkChop_cooked && it == Item::mPorkChop_cooked) ||
		       (Item::mRabbitRaw && it == Item::mRabbitRaw) ||
		       (Item::mRabbitCooked && it == Item::mRabbitCooked) ||
		       (Item::mRotten_flesh && it == Item::mRotten_flesh);
	case MobType::Ocelot:
		return (Item::mFish_raw_cod && it == Item::mFish_raw_cod) ||
		       (Item::mFish_raw_salmon && it == Item::mFish_raw_salmon);
	case MobType::Rabbit:
		return (Item::mCarrot && it == Item::mCarrot) ||
		       (Item::mGoldenCarrot && it == Item::mGoldenCarrot) ||
		       (Block::mYellowFlower && item.getId() == Block::mYellowFlower->mID);
	case MobType::Horse:
	case MobType::Donkey:
	case MobType::Mule:
		return (Item::mWheat && it == Item::mWheat) ||
		       (Item::mSugar && it == Item::mSugar) ||
		       (Item::mApple && it == Item::mApple) ||
		       (Item::mGoldenCarrot && it == Item::mGoldenCarrot) ||
		       (Item::mApple_gold && it == Item::mApple_gold) ||
		       (Item::mApple_enchanted && it == Item::mApple_enchanted) ||
		       (Block::mHayBlock && item.getId() == Block::mHayBlock->mID);
	default:
		return false;
	}
}

namespace {
int getExperienceRewardForMob(const WorldMobEntity& mob, Random& rng) {
	if (mob.lastHurtByPlayerTimer <= 0.0f) {
		return 0;
	}
	switch (mob.type) {
	case MobType::Pig:
	case MobType::Cow:
	case MobType::Sheep:
	case MobType::Chicken:
	case MobType::Wolf:
	case MobType::Ocelot:
	case MobType::Rabbit:
	case MobType::Horse:
	case MobType::Donkey:
	case MobType::Mule:
	case MobType::SkeletonHorse:
	case MobType::ZombieHorse:
	case MobType::MushroomCow:
	case MobType::Squid:
	case MobType::PolarBear:
		return mob.isBaby ? 0 : (1 + rng.nextInt(3));
	case MobType::Bat:
	case MobType::Villager:
	case MobType::IronGolem:
	case MobType::SnowGolem:
		return 0;
	case MobType::Zombie:
	case MobType::ZombieVillager:
	case MobType::Husk:
	case MobType::PigZombie:
		return mob.isBaby ? 12 : 5;
	case MobType::Creeper:
	case MobType::Skeleton:
	case MobType::Stray:
	case MobType::WitherSkeleton:
	case MobType::Spider:
	case MobType::CaveSpider:
	case MobType::Silverfish:
	case MobType::Witch:
	case MobType::Ghast:
	case MobType::EnderMan:
	case MobType::Shulker:
		return 5;
	case MobType::Endermite:
		return 3;
	case MobType::Blaze:
	case MobType::Guardian:
	case MobType::ElderGuardian:
		return 10;
	case MobType::WitherBoss:
		return 50;
	case MobType::EnderDragon:
		return 0; // EnderDragon spawns 12000/500 XP progressively during death ticks 151..200
	case MobType::Slime:
	case MobType::LavaSlime:
		return std::max(1, mob.slimeSize);
	}
	return 0;
}
} // namespace

void MobManager::spawnDropsForMob(const WorldMobEntity& mob,
                                  const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem) const {
	if (!onDropItem || mob.isBaby) return; // MCPE Mob::die: babies don't drop loot
	Random& rng = mobRng();
	Vec3 dropPos(mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z);

	if ((mob.type == MobType::Slime && mob.slimeSize != 1) ||
	    (mob.type == MobType::LavaSlime && mob.slimeSize <= 1)) {
		return; // MCPE: Slime only drops at size 1; LavaSlime only drops magma_cream at size > 1
	}
	if (mob.isLeashed && Item::mLead) {
		onDropItem(ItemInstance(Item::mLead, 1, 0), dropPos);
	}
	for (int s = 0; s < 4; ++s) {
		if (!mob.armorSlots[s].isNull() && mob.armorSlots[s].getStackSize() > 0 && rng.nextFloat() < 0.085f) {
			onDropItem(mob.armorSlots[s], dropPos);
		}
	}
	if (!mob.heldItem.isNull() && mob.heldItem.getStackSize() > 0 && rng.nextFloat() < 0.085f) {
		onDropItem(mob.heldItem, dropPos);
	}
	if (mob.type == MobType::EnderMan && mob.carryBlockId != BlockID::AIR) {
		onDropItem(ItemInstance(mob.carryBlockId, 1, mob.carryBlockData), dropPos);
	}

	if (mob.isEquine()) {
		if (mob.isSaddled && Item::mSaddle) onDropItem(ItemInstance(Item::mSaddle, 1, 0), dropPos);
		if (mob.isChested && Block::mChest) onDropItem(ItemInstance(Block::mChest, 1, 0), dropPos);
		if (mob.isChested) {
			for (auto& slot : mob.chestSlots) {
				if (!slot.isNull()) { onDropItem(slot, dropPos); }
			}
		}
		if (mob.horseArmorTier == 1 && Item::mLeatherHorseArmor) {
			ItemInstance leatherDrop(Item::mLeatherHorseArmor, 1, 0);
			if (mob.horseArmorRgb != 0xA06540) {
				if (const auto* hai = dynamic_cast<const HorseArmorItem*>(Item::mLeatherHorseArmor)) {
					hai->setColor(leatherDrop, Color::fromARGB(0xFF000000u | (mob.horseArmorRgb & 0x00FFFFFFu)));
				}
			}
			onDropItem(leatherDrop, dropPos);
		}
		else if (mob.horseArmorTier == 2 && Item::mIronHorseArmor) onDropItem(ItemInstance(Item::mIronHorseArmor, 1, 0), dropPos);
		else if (mob.horseArmorTier == 3 && Item::mGoldHorseArmor) onDropItem(ItemInstance(Item::mGoldHorseArmor, 1, 0), dropPos);
		else if (mob.horseArmorTier == 4 && Item::mDiamondHorseArmor) onDropItem(ItemInstance(Item::mDiamondHorseArmor, 1, 0), dropPos);
	}

	bool onFire = (mob.isBurning || mob.onFireTicks > 0);
	bool killedByPlayer = (mob.lastHurtByPlayerTimer > 0.0f);

	std::string tablePath;
	if (mob.type == MobType::Pig && mob.isSaddled) {
		tablePath = "loot_tables/entities/pig_saddled.json";
	} else {
		const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(mob.type));
		if (def) {
			EntityComponentSet eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, mob.activeGroups);
			tablePath = eff.lootTable;
		}
		if (tablePath.empty()) {
			switch (mob.type) {
			case MobType::Pig:           tablePath = "loot_tables/entities/pig.json"; break;
			case MobType::Cow:           tablePath = "loot_tables/entities/cow.json"; break;
			case MobType::Sheep:         tablePath = "loot_tables/entities/sheep.json"; break;
			case MobType::Chicken:       tablePath = "loot_tables/entities/chicken.json"; break;
			case MobType::Zombie:        tablePath = "loot_tables/entities/zombie.json"; break;
			case MobType::Creeper:       tablePath = "loot_tables/entities/creeper.json"; break;
			case MobType::Skeleton:      tablePath = "loot_tables/entities/skeleton.json"; break;
			case MobType::Spider:        tablePath = "loot_tables/entities/spider.json"; break;
			case MobType::PigZombie:     tablePath = "loot_tables/entities/zombie_pigman.json"; break;
			case MobType::Wolf:          tablePath = "loot_tables/entities/wolf.json"; break;
			case MobType::Ocelot:        tablePath = "loot_tables/entities/ocelot.json"; break;
			case MobType::Rabbit:        tablePath = "loot_tables/entities/rabbit.json"; break;
			case MobType::Horse:
			case MobType::Donkey:
			case MobType::Mule:          tablePath = "loot_tables/entities/horse.json"; break;
			case MobType::SkeletonHorse: tablePath = "loot_tables/entities/skeleton_horse.json"; break;
			case MobType::ZombieHorse:   tablePath = "loot_tables/entities/zombie_horse.json"; break;
			case MobType::MushroomCow:   tablePath = "loot_tables/entities/mushroom_cow.json"; break;
			case MobType::Squid:         tablePath = "loot_tables/entities/squid.json"; break;
			case MobType::Bat:           tablePath = "loot_tables/entities/bat.json"; break;
			case MobType::PolarBear:     tablePath = "loot_tables/entities/polar_bear.json"; break;
			case MobType::IronGolem:      tablePath = "loot_tables/entities/iron_golem.json"; break;
			case MobType::SnowGolem:      tablePath = "loot_tables/entities/snowman.json"; break;
			case MobType::Villager:       tablePath.clear(); break;
			case MobType::Slime:          tablePath = "loot_tables/entities/slime.json"; break;
			case MobType::LavaSlime:      tablePath = "loot_tables/entities/magma_cube.json"; break;
			case MobType::CaveSpider:     tablePath = "loot_tables/entities/cave_spider.json"; break;
			case MobType::Silverfish:     tablePath = "loot_tables/entities/silverfish.json"; break;
			case MobType::ZombieVillager:
			case MobType::Husk:           tablePath = "loot_tables/entities/zombie.json"; break;
			case MobType::Stray:          tablePath = "loot_tables/entities/stray.json"; break;
			case MobType::WitherSkeleton: tablePath = "loot_tables/entities/wither_skeleton.json"; break;
			case MobType::Witch:          tablePath = "loot_tables/entities/witch.json"; break;
			case MobType::Ghast:          tablePath = "loot_tables/entities/ghast.json"; break;
			case MobType::Blaze:          tablePath = "loot_tables/entities/blaze.json"; break;
			case MobType::EnderMan:       tablePath = "loot_tables/entities/enderman.json"; break;
			case MobType::Guardian:       tablePath = "loot_tables/entities/guardian.json"; break;
			case MobType::ElderGuardian:  tablePath = "loot_tables/entities/elder_guardian.json"; break;
			case MobType::Shulker:        tablePath = "loot_tables/entities/shulker.json"; break;
			case MobType::Endermite:      tablePath = "loot_tables/entities/endermite.json"; break;
			case MobType::WitherBoss:     tablePath = "loot_tables/entities/wither_boss.json"; break;
			case MobType::EnderDragon:    tablePath.clear(); break;
			}
		}
	}

	if (!tablePath.empty()) {
		LootTableManager& ltm = LootTableManager::getInstance();
		if (const LootTable* table = ltm.getLootTable(tablePath)) {
			LootTableContext ctx;
			ctx.killedByPlayer = killedByPlayer;
			ctx.onFire = onFire;
			ctx.lootingLevel = mob.lastHurtByLooting;
			ctx.difficulty = difficulty;
			ctx.regionalDifficulty = 0.5f;
			ctx.colorIndex = mob.woolColor;
			std::vector<ItemInstance> drops = table->getRandomItems(rng, ctx, ltm);
			for (const ItemInstance& it : drops) {
				if (!it.isNull() && it.getStackSize() > 0) {
					onDropItem(it, dropPos);
				}
			}
			return;
		}
	}

	auto drop = [&](const Item* it, int count) {
		if (it && count > 0) {
			onDropItem(ItemInstance(it, count, 0), dropPos);
		}
	};

	switch (mob.type) {
	case MobType::Pig:
		drop(onFire ? Item::mPorkChop_cooked : Item::mPorkChop_raw, 1 + rng.nextInt(3));
		if (mob.isSaddled) drop(Item::mSaddle, 1);
		break;
	case MobType::Cow:
	case MobType::MushroomCow:
		drop(Item::mLeather, rng.nextInt(3));
		drop(onFire ? Item::mBeef_cooked : Item::mBeef_raw, 1 + rng.nextInt(3));
		break;
	case MobType::Sheep:
		if (!mob.isSheared && Block::mWool) {
			onDropItem(ItemInstance(Block::mWool, 1, mob.woolColor), dropPos);
		}
		drop(onFire ? Item::mMutton_cooked : Item::mMutton_raw, 1 + rng.nextInt(2));
		break;
	case MobType::Chicken:
		drop(Item::mFeather, rng.nextInt(3));
		drop(onFire ? Item::mChicken_cooked : Item::mChicken_raw, 1);
		break;
	case MobType::Zombie:
		drop(Item::mRotten_flesh, rng.nextInt(3));
		if (killedByPlayer && rng.nextFloat() < 0.025f) {
			int r = rng.nextInt(3);
			drop(r == 0 ? Item::mIronIngot : (r == 1 ? Item::mCarrot : Item::mPotato), 1);
		}
		break;
	case MobType::Creeper:
		drop(Item::mSulphur, rng.nextInt(3));
		break;
	case MobType::Skeleton:
		drop(Item::mBone, rng.nextInt(3));
		drop(Item::mArrow, rng.nextInt(3));
		break;
	case MobType::Spider:
		drop(Item::mString, rng.nextInt(3));
		if (killedByPlayer) {
			drop(Item::mSpider_eye, rng.nextInt(2));
		}
		break;
	case MobType::PigZombie:
		drop(Item::mRotten_flesh, rng.nextInt(2));
		drop(Item::mGold_nugget, rng.nextInt(2));
		if (killedByPlayer && rng.nextFloat() < 0.025f) {
			drop(Item::mGoldIngot, 1);
		}
		break;
	default:
		break;
	}
}

static void triggerMobEvent(WorldMobEntity& mob, const std::string& eventName, Random& rng);

bool MobManager::damageMob(int index,
                           int damage,
                           const Vec3& knockDir,
                           const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem,
                           int kbBonus,
                           float attackerYawDeg,
                           bool byPlayer,
                           int attackerMobId,
                           bool isMelee,
                           int lootingLevel,
                           bool isMagic) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying) return false;
	if (mob.type == MobType::WitherBoss && mob.witherInvulnTicks > 0) return false;

	int dmg = std::max(1, damage);
	if (mob.type == MobType::Witch && isMagic) {
		// MCPE 1.0.2.1 Witch::getDamageAfterMagicAbsorb: 85% resistance to magic/potion damage
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * 0.15f)));
	}
	const bool shulkerClosed = (mob.type == MobType::Shulker && mob.shulkerPeek <= 0.01f);
	if (shulkerClosed) {
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * 0.2f)));
	} else if (mob.type == MobType::WitherBoss) {
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * 0.84f)));
	} else if (mob.type == MobType::Horse && mob.horseArmorTier >= 1 && mob.horseArmorTier <= 4) {
		float dr = 1.0f - static_cast<float>(HorseArmorItem::mHealthPerTier[mob.horseArmorTier]) * 0.04f;
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * dr)));
	} else if (mob.type == MobType::Zombie || mob.type == MobType::ZombieVillager || mob.type == MobType::Husk || mob.type == MobType::PigZombie) {
		// Zombies & Zombie Pigmen have 2 natural armor points (8% damage reduction in MCPE 1.0.2.1)
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * 0.92f)));
	} else if (mob.type == MobType::LavaSlime) {
		// MCPE 1.0.2.1 LavaSlime natural armor: 3 * size (3/6/12 -> 12%/24%/48% DR)
		float dr = 1.0f - static_cast<float>(mob.slimeSize * 3) * 0.04f;
		dmg = std::max(1, static_cast<int>(std::round(static_cast<float>(dmg) * dr)));
	}
	bool wasInIframes = (mob.hurtTimer > 0.0f);
	int deltaDmg = dmg;
	if (wasInIframes) {
		if (dmg <= mob.lastHurt) return false;
		deltaDmg = dmg - mob.lastHurt;
		mob.lastHurt = dmg;
	} else {
		mob.lastHurt = dmg;
		mob.hurtTimer = 0.50f;    // hurtTime = 10 ticks
	}

	mob.health = std::max(0, mob.health - deltaDmg);
	if (byPlayer) {
		mob.lastHurtByPlayerTimer = 5.0f; // Mob::PLAYER_HURT_EXPERIENCE_TIME = 100 ticks (5s)
		mob.lastHurtByLooting = std::max(0, lootingLevel);
		mob.hurtByPlayerTicks = 100;
		lastPlayerAttackedMobId = mob.id;
	} else if (attackerMobId > 0) {
		mob.lastHurtByMobId = attackerMobId;
	}
	mob.walkSpeedVis = 1.5f;  // field_16C = 1.5 (leg-kick burst on hit)

	float len = std::sqrt(knockDir.x * knockDir.x + knockDir.z * knockDir.z);
	// IronGolem has kbRes = 1.0f; Ghast, Shulker, WitherBoss & EnderDragon are immune to knockback
	if (!wasInIframes && mob.type != MobType::IronGolem && mob.type != MobType::Ghast &&
	    mob.type != MobType::Shulker && mob.type != MobType::WitherBoss && mob.type != MobType::EnderDragon) {
		if (len > 0.001f) {
			mob.vel.x = mob.vel.x * 0.5f + (knockDir.x / len) * 8.0f;
			mob.vel.z = mob.vel.z * 0.5f + (knockDir.z / len) * 8.0f;
		}
		mob.vel.y = std::min(8.0f, mob.vel.y * 0.5f + 8.0f);
		mob.onGround = false;

		if (kbBonus >= 1) {
			float rad = attackerYawDeg * (kPi / 180.0f);
			mob.vel.x += -std::sin(rad) * static_cast<float>(kbBonus) * 10.0f;
			mob.vel.y += 2.0f;
			mob.vel.z += std::cos(rad) * static_cast<float>(kbBonus) * 10.0f;
		}
	}

	if (mob.type == MobType::PigZombie) {
		mob.hasTarget = true;
		if (byPlayer) {
			mob.isAngry = true;
			mob.angryTimer = 25.0f;
			triggerMobEvent(mob, "minecraft:become_angry", mobRng());
			if (mob.aiContext) mob.aiContext->hasTargetPlayer = true;
			for (auto& other : mobs) {
				if (&other == &mob || other.isDying || other.type != MobType::PigZombie) continue;
				if ((other.pos - mob.pos).lengthSquared() <= 400.0f) { // 20m broadcastRange
					bool wasAngry = other.isAngry;
					other.isAngry = true;
					other.hasTarget = true;
					other.angryTimer = 25.0f;
					other.hurtByPlayerTicks = 100;
					triggerMobEvent(other, "minecraft:become_angry", mobRng());
					if (other.aiContext) other.aiContext->hasTargetPlayer = true;
					if (!wasAngry) {
						SoundEngine::playEntitySound("mad", "pigzombie", other.pos.x, other.pos.y + other.height() * 0.85f, other.pos.z, other.isBaby);
					}
				}
			}
		}
	} else if (mob.type == MobType::Wolf && !mob.isTamed && byPlayer) {
		mob.isAngry = true;
		mob.wolfAngryTimer = 25.0f;
		for (auto& other : mobs) {
			if (&other == &mob || other.isDying || other.type != MobType::Wolf || other.isTamed) continue;
			if ((other.pos - mob.pos).lengthSquared() <= 400.0f) { // 20m broadcastRange
				other.isAngry = true;
				other.wolfAngryTimer = 25.0f;
				other.hurtByPlayerTicks = 100;
				if (other.aiContext) other.aiContext->hasTargetPlayer = true;
			}
		}
	} else if (mob.type == MobType::PolarBear && byPlayer) {
		if (mob.isBaby) {
			mob.panicTimer = 3.0f;
			for (auto& other : mobs) {
				if (&other == &mob || other.isDying || other.type != MobType::PolarBear || other.isBaby) continue;
				if ((other.pos - mob.pos).lengthSquared() <= 1681.0f) { // 41m broadcastRange
					if (!other.isAngry) {
						SoundEngine::playEntitySound("mob.warning", "polarbear", other.pos.x, other.pos.y + other.height(), other.pos.z, false);
					}
					other.isAngry = true;
					other.hurtByPlayerTicks = 100;
					if (other.aiContext) other.aiContext->hasTargetPlayer = true;
				}
			}
		} else {
			if (!mob.isAngry) {
				SoundEngine::playEntitySound("mob.warning", "polarbear", mob.pos.x, mob.pos.y + mob.height(), mob.pos.z, false);
			}
			mob.isAngry = true;
		}
	} else if (mob.type == MobType::Squid) {
		mob.squidInkPending = true;
		mob.squidFleeTimer = 2.0f;
		Vec3 fleeDir = (len > 0.001f)
			? Vec3(knockDir.x / len, 0.15f, knockDir.z / len)
			: Vec3(mobRng().nextFloat() - 0.5f, 0.15f, mobRng().nextFloat() - 0.5f);
		float fl = fleeDir.length();
		if (fl > 0.001f) fleeDir = fleeDir * (1.0f / fl);
		mob.squidSwimDir = fleeDir;
		if (mob.inWater) {
			mob.vel.x = fleeDir.x * 5.0f;
			mob.vel.y = fleeDir.y * 3.0f;
			mob.vel.z = fleeDir.z * 5.0f;
		}
	} else if (mob.type == MobType::Bat) {
		mob.isResting = false;
	} else if (mob.type == MobType::EnderMan) {
		if (byPlayer) {
			mob.isAngry = true;
			mob.angryTimer = 25.0f;
		}
		if (mob.health > 0 && isMelee && mobRng().nextInt(4) == 0) {
			mob.endermanNeedsTeleport = true;
		}
	} else if (mob.type == MobType::Shulker) {
		if (mob.health > 0 && mob.health < mob.maxHealth / 2 && mobRng().nextInt(4) == 0) {
			mob.shulkerNeedsTeleport = true;
		}
	} else if ((mob.type == MobType::Guardian || mob.type == MobType::ElderGuardian) &&
	           byPlayer && isMelee && !mob.guardianMoving && mob.guardianSpikesAnim > 0.5f) {
		mob.guardianThornsPending = true;
	} else if (mob.type == MobType::WitherBoss && mob.health > 0) {
		mob.witherDestroyBlocksTimer = 20;
	}

	if (!mob.isHostile() && mob.type != MobType::Wolf && !(mob.type == MobType::PolarBear && !mob.isBaby) && mob.type != MobType::IronGolem) {
		mob.panicTimer = 3.0f;
		mob.inLoveTimer = 0.0f;
		mob.breedProgress = 0.0f;
		mob.eatTimer = 0.0f;
		mob.aiTimer = 0.0f;
		if (len > 0.001f) {
			mob.moveDirX = knockDir.x / len;
			mob.moveDirZ = knockDir.z / len;
		}
	}

	if (mob.health <= 0) {
		// villager.json become_zombie: fatal hit by Zombie/ZombieVillager/Husk converts Villager (0% Easy, 50% Normal, 100% Hard)
		bool infectedVillager = false;
		if (mob.type == MobType::Villager && attackerMobId > 0 && difficulty >= 2) {
			const WorldMobEntity* attacker = findMobById(attackerMobId);
			if (attacker && (attacker->type == MobType::Zombie ||
			                 attacker->type == MobType::ZombieVillager ||
			                 attacker->type == MobType::Husk)) {
				if (difficulty >= 3 || mobRng().nextInt(2) == 0) {
					infectedVillager = true;
					const int savedVariant = mob.variant;
					const bool savedIsBaby = mob.isBaby;
					SoundEngine::playEntitySound("death.to.zombie", "villager", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z, savedIsBaby);
					mob.type = MobType::ZombieVillager;
					mob.isDying = false;
					mob.deathTimer = 0.0f;
					mob.maxHealth = getMaxHealthForType(MobType::ZombieVillager);
					mob.health = mob.maxHealth;
					mob.isConverting = false;
					mob.convertTimer = 0.0f;
					mob.hasWeakness = false;
					mob.activeGroups.clear();
					mob.activeGroups.push_back(savedIsBaby ? "baby" : "adult");
					mob.variant = savedVariant;
					mob.isBaby = savedIsBaby;
					initializeMobAI(mob);
					mob.variant = savedVariant;
				}
			}
		}
		if (!infectedVillager) {
			mob.isDying = true;
			mob.deathTimer = 0.0f;
			mob.desiredSpeed = 0.0f;
			playMobHurtOrDeathSound(mob, true);
			if (mob.type != MobType::WitherBoss) {
				spawnDropsForMob(mob, onDropItem);
				mob.carryBlockId = BlockID::AIR;
			}
		}
	} else if (!wasInIframes) {
		if (shulkerClosed) {
			SoundEngine::playEntitySound("hurt_closed", "shulker", mob.pos.x, mob.pos.y + 0.5f, mob.pos.z, false);
		} else {
			playMobHurtOrDeathSound(mob, false);
		}
	}
	if (mob.type == MobType::Silverfish && mob.health > 0) {
		if (mob.silverfishWakeFriendsTicks <= 0) {
			mob.silverfishWakeFriendsTicks = 20;
		}
		if (byPlayer) {
			for (auto& other : mobs) {
				if (other.id != mob.id && other.type == MobType::Silverfish && !other.isDying) {
					if ((other.pos - mob.pos).lengthSquared() <= 400.0f) {
						other.hurtByPlayerTicks = 100;
						other.hasTarget = true;
						if (other.aiContext) other.aiContext->hasTargetPlayer = true;
					}
				}
			}
		}
	}
	return true;
}

bool MobManager::tryDodgeProjectile(int index, BlockSource& region) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || mob.type != MobType::EnderMan) return false;
	mob.hasTarget = true;
	mob.isAngry = true;
	Random& rng = mobRng();
	return teleportEnderman(mob, region, nullptr, rng, 64, nullptr);
}

bool MobManager::damageDragonPart(int index,
                                  int damage,
                                  const Vec3& hitPos,
                                  const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem,
                                  bool byPlayer) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || mob.type != MobType::EnderDragon) return false;

	const float yawRad = mob.yaw * kDegToRad;
	const Vec3 fwd(-std::sin(yawRad), 0.0f, std::cos(yawRad));
	const Vec3 headPos = mob.pos + fwd * 4.5f + Vec3(0.0f, 1.0f, 0.0f);
	const bool hitHead = ((hitPos - headPos).lengthSquared() <= 2.2f * 2.2f);
	const int scaledDmg = hitHead ? std::max(1, damage) : std::max(1, damage / 4);

	if (damageMob(index, scaledDmg, Vec3::ZERO, onDropItem, 0, 0.0f, byPlayer, 0, false)) {
		if (mob.isDying) {
			mob.dragonPhase = 8;
			mob.dragonDeathTicks = 0;
		} else if (mob.dragonPhase == 4 || mob.dragonPhase == 5) {
			mob.dragonSittingDamage += scaledDmg;
			if (mob.dragonSittingDamage >= 50) {
				mob.dragonPhase = 6;
				mob.dragonPhaseTicks = 0;
				mob.dragonSittingDamage = 0;
				mob.dragonFlameCount = 0;
			}
		}
		return true;
	}
	return false;
}

void MobManager::onCrystalExploded(const Vec3& crystalPos,
                                   const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem) {
	for (size_t i = 0; i < mobs.size(); ++i) {
		WorldMobEntity& m = mobs[i];
		if (m.isDying || m.type != MobType::EnderDragon) continue;
		// MCPE 1.0.2.1 EnderDragon::onCrystalDestroyed (0x00b8c181): only deals 10 dmg if this was mNearestCrystal
		const float dx = m.dragonHealCrystalPos.x - crystalPos.x;
		const float dz = m.dragonHealCrystalPos.z - crystalPos.z;
		const float dy = m.dragonHealCrystalPos.y - crystalPos.y;
		if (m.dragonHasHealBeam && (dx * dx + dy * dy + dz * dz) <= 3.0f * 3.0f) {
			m.dragonHasHealBeam = false;
			const Vec3 headPos = m.pos + Vec3(-std::sin(m.yaw * kDegToRad), 0.0f, std::cos(m.yaw * kDegToRad)) * 4.5f + Vec3(0.0f, 1.0f, 0.0f);
			damageDragonPart(static_cast<int>(i), 10, headPos, onDropItem, true);
			if (m.health <= 0 && !m.isDying) {
				m.isDying = true;
				m.dragonPhase = 8;
				m.dragonDeathTicks = 0;
			}
		}
	}
}

bool MobManager::getActiveBossInfo(const Vec3& playerPos, std::string& outName, float& outFrac) const {
	float bestSq = 128.0f * 128.0f;
	bool found = false;
	for (const auto& m : mobs) {
		if (m.type != MobType::WitherBoss && m.type != MobType::EnderDragon) continue;
		if (m.isDying && ((m.type == MobType::WitherBoss && m.witherDeathTicks >= 200) ||
		                  (m.type == MobType::EnderDragon && m.dragonDeathTicks >= 200))) continue;
		float ds = (m.pos - playerPos).lengthSquared();
		if (ds <= bestSq) {
			bestSq = ds;
			found = true;
			outName = (m.type == MobType::WitherBoss) ? "Wither" : "Ender Dragon";
			if (m.type == MobType::WitherBoss && m.witherInvulnTicks > 0) {
				outFrac = std::clamp(static_cast<float>(220 - m.witherInvulnTicks) / 220.0f, 0.0f, 1.0f);
			} else {
				outFrac = std::clamp(static_cast<float>(m.health) / static_cast<float>(std::max(1, m.maxHealth)), 0.0f, 1.0f);
			}
		}
	}
	return found;
}

bool MobManager::hasActiveWither(const Vec3& playerPos, float maxDist) const {
	const float r2 = maxDist * maxDist;
	for (const auto& m : mobs) {
		if (m.type == MobType::WitherBoss && !m.isDying && (m.pos - playerPos).lengthSquared() <= r2) {
			return true;
		}
	}
	return false;
}

float MobManager::calcExplosionSeenPercent(BlockSource& region, const Vec3& expPos, const AABB& targetBB) {
	int seenHits = 0;
	int seenTotal = 0;
	for (int sx = 0; sx <= 1; ++sx) {
		for (int sy = 0; sy <= 2; ++sy) {
			for (int sz = 0; sz <= 1; ++sz) {
				Vec3 samplePos(
					targetBB.min.x + (targetBB.max.x - targetBB.min.x) * static_cast<float>(sx),
					targetBB.min.y + (targetBB.max.y - targetBB.min.y) * (static_cast<float>(sy) * 0.5f),
					targetBB.min.z + (targetBB.max.z - targetBB.min.z) * static_cast<float>(sz));
				++seenTotal;
				if (!region.clip(expPos, samplePos, false, true, 16, false).isHit()) {
					++seenHits;
				}
			}
		}
	}
	return (seenTotal > 0) ? (static_cast<float>(seenHits) / static_cast<float>(seenTotal)) : 1.0f;
}

void MobManager::applyExplosionDamage(const Vec3& expPos,
                                      float radius,
                                      float srcRadius,
                                      BlockSource& region,
                                      const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
                                      int ignoreMobIndex,
                                      bool isChargedCreeper) {
	if (radius <= 0.0f) return;
	const float diameter = 2.0f * radius;
	bool droppedChargedSkull = false;
	for (size_t j = 0; j < mobs.size(); ++j) {
		if (static_cast<int>(j) == ignoreMobIndex) continue;
		WorldMobEntity& mob = mobs[j];
		if (mob.isDying) continue;

		// MCPE 1.0.2.1 Explosion::explode (0x00cfc0f1) & Entity::getRadius (0x00b25a0f)
		float mobRadius = std::max(mob.halfWidth() * 2.0f, mob.height()) * 0.5f;
		float dx = mob.pos.x - expPos.x;
		float dy = mob.pos.y - expPos.y;
		float dz = mob.pos.z - expPos.z;
		float fullDist = std::sqrt(dx * dx + dy * dy + dz * dz);
		float distAdj = std::max(0.0f, fullDist - mobRadius - srcRadius);
		float distRatio = distAdj / diameter;
		if (distRatio > 1.0f) continue;

		float seenPercent = calcExplosionSeenPercent(region, expPos, mob.getAABB());
		float impact = (1.0f - distRatio) * seenPercent;
		int expDmg = static_cast<int>((impact * impact + impact) * (8.0f * radius) + 1.0f);

		if (expDmg > 0) {
			bool wasInIframes = (mob.hurtTimer > 0.0f);
			int deltaDmg = expDmg;
			bool applyHit = true;
			if (wasInIframes) {
				if (expDmg <= mob.lastHurt) {
					applyHit = false;
				} else {
					deltaDmg = expDmg - mob.lastHurt;
					mob.lastHurt = expDmg;
				}
			} else {
				mob.lastHurt = expDmg;
				mob.hurtTimer = 0.50f;
				mob.walkSpeedVis = 1.5f;
			}

			if (applyHit) {
				mob.health = std::max(0, mob.health - deltaDmg);
				if (!mob.isHostile()) {
					mob.panicTimer = 3.0f;
					mob.inLoveTimer = 0.0f;
					mob.breedProgress = 0.0f;
					mob.eatTimer = 0.0f;
					mob.aiTimer = 0.0f;
				}
				if (mob.health <= 0) {
					mob.isDying = true;
					mob.deathTimer = 0.0f;
					mob.desiredSpeed = 0.0f;
					playMobHurtOrDeathSound(mob, true);
					spawnDropsForMob(mob, onDropItem);
					if (isChargedCreeper && !droppedChargedSkull && onDropItem && Item::mSkull) {
						int skullAux = -1;
						if (mob.type == MobType::Skeleton) skullAux = 0;
						else if (mob.type == MobType::WitherSkeleton) skullAux = 1;
						else if (mob.type == MobType::Zombie) skullAux = 2;
						else if (mob.type == MobType::Creeper) skullAux = 4;
						if (skullAux >= 0) {
							onDropItem(ItemInstance(Item::mSkull, 1, skullAux),
							           Vec3(mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z));
							droppedChargedSkull = true;
						}
					}
				} else if (!wasInIframes) {
					playMobHurtOrDeathSound(mob, false);
				}
			}
		}

		// Explosion::explode push: delta * impact / |delta| (blocks/tick -> * 20 m/s in MobSystem)
		if (fullDist > 0.0001f && impact > 0.0f) {
			float invLen = 1.0f / fullDist;
			mob.vel.x += dx * invLen * impact * 20.0f;
			mob.vel.y += dy * invLen * impact * 20.0f;
			mob.vel.z += dz * invLen * impact * 20.0f;
			if (mob.vel.y > 0.1f) {
				mob.onGround = false;
			}
		}
	}
}

bool MobManager::dyeSheep(int index, int woolColor) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || mob.type != MobType::Sheep) return false;
	int c = woolColor & 0xF;
	if (mob.woolColor == c) return false;
	mob.woolColor = c;
	return true;
}

void MobManager::removePigZombiesNear(const BlockPos& pos, float radius) {
	float r2 = radius * radius;
	mobs.erase(
		std::remove_if(mobs.begin(), mobs.end(), [&](const WorldMobEntity& m) {
			if (m.type != MobType::PigZombie) return false;
			float dx = m.pos.x - (pos.x + 0.5f);
			float dy = m.pos.y - (pos.y + 0.5f);
			float dz = m.pos.z - (pos.z + 0.5f);
			return (dx * dx + dy * dy + dz * dz) <= r2;
		}),
		mobs.end());
}

void MobManager::onLightningStrike(const Vec3& strikePos, float radius) {
	const float r2 = radius * radius;
	Random& rng = mobRng();
	for (WorldMobEntity& m : mobs) {
		if (m.isDying) continue;
		float dx = m.pos.x - strikePos.x;
		float dy = m.pos.y - strikePos.y;
		float dz = m.pos.z - strikePos.z;
		if (dx * dx + dy * dy + dz * dz > r2) continue;
		if (m.type == MobType::Pig && m.pigTransformTimer <= 0.0f) {
			// pig.json damage_sensor: deals_damage:false, event "become_zombie" -> 0.5s transform into pig_zombie
			if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Pig)) {
				EntityDefinitionRegistry::getInstance().executeEvent(*def, "become_zombie", m.activeGroups, rng);
			}
			m.pigTransformTimer = 0.5f;
		} else if (m.type == MobType::Villager && m.pigTransformTimer <= 0.0f) {
			// villager.json damage_sensor: deals_damage:false, event "become_witch" -> 0.5s transform into witch
			if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Villager)) {
				EntityDefinitionRegistry::getInstance().executeEvent(*def, "become_witch", m.activeGroups, rng);
			}
			m.pigTransformTimer = 0.5f;
		} else if (m.type == MobType::Creeper) {
			m.isPowered = true;
		}
	}
}

bool MobManager::shearSheep(int index,
                            const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || mob.type != MobType::Sheep || mob.isSheared || mob.isBaby) return false;

	mob.isSheared = true;
	if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(mob.type))) {
		EntityDefinitionRegistry::getInstance().executeEvent(*def, "minecraft:on_sheared", mob.activeGroups, mobRng());
	}
	SoundEngine::playIndividualEvent("shear", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z);
	if (onDropItem) {
		Vec3 dropPos(mob.pos.x, mob.pos.y + 1.0f, mob.pos.z);
		LootTableManager& ltm = LootTableManager::getInstance();
		if (const LootTable* table = ltm.getLootTable("loot_tables/entities/sheep_shear.json")) {
			LootTableContext ctx;
			ctx.killedByPlayer = true;
			ctx.difficulty = difficulty;
			ctx.colorIndex = mob.woolColor;
			std::vector<ItemInstance> drops = table->getRandomItems(mobRng(), ctx, ltm);
			for (const ItemInstance& it : drops) {
				if (!it.isNull() && it.getStackSize() > 0) {
					onDropItem(it, dropPos);
				}
			}
		} else if (Block::mWool) {
			int count = 1 + mobRng().nextInt(3);
			for (int k = 0; k < count; ++k) {
				onDropItem(ItemInstance(Block::mWool, 1, mob.woolColor), dropPos);
			}
		}
	}
	return true;
}

bool MobManager::feedAnimal(int index,
                            const ItemInstance& held,
                            const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || mob.isHostile() || mob.isBaby || mob.inLoveTimer > 0.0f || mob.breedCooldown > 0.0f) return false;
	if (!isAnimalFood(mob.type, held)) return false;

	// MCPE 0.8.1 Animal::interactWithPlayer (Animal.cpp L58-77): inLove = 600 ticks (30s), 7 PT_HEART particles
	mob.inLoveTimer = 30.0f;
	mob.heartParticleTimer = 0.8f;
	mob.breedProgress = 0.0f;
	if (onHearts) {
		onHearts(mob.pos, mob.halfWidth(), mob.height(), 7);
	}
	return true;
}

bool MobManager::milkCow(int index) {
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying || (mob.type != MobType::Cow && mob.type != MobType::MushroomCow) || mob.isBaby || mob.milkCooldown > 0.0f) return false;
	mob.milkCooldown = 1.0f; // milkedTicks > 20 in Cow.cpp L45
	SoundEngine::playIndividualEvent("milk", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z);
	return true;
}

static std::string stripColorCodes(const std::string& s) {
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (c == 0xC2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA7) {
			i += 2;
			continue;
		}
		if (c == 0xA7 && i + 1 < s.size()) {
			i += 1;
			continue;
		}
		out.push_back(s[i]);
	}
	return out;
}

bool MobManager::interactWithMob(int index,
                                 const ItemInstance& held,
                                 bool isCreative,
                                 const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
                                 const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts,
                                 const std::function<void(const Vec3& pos, float hw, float h)>& onSmoke,
                                 bool& outConsumedOne,
                                 ItemInstance* outReplacementItem,
                                 bool& outShouldMount) {
	outConsumedOne = false;
	outShouldMount = false;
	if (outReplacementItem) outReplacementItem->setNull();
	if (index < 0 || index >= static_cast<int>(mobs.size())) return false;
	WorldMobEntity& mob = mobs[static_cast<size_t>(index)];
	if (mob.isDying) return false;
	Random& rng = mobRng();
	const Item* it = (!held.isNull() && held.getStackSize() > 0) ? held.getItem() : nullptr;

	// Priority 1 on mobs: NameTag, Lead (attach/detach), Creeper ignition (before type-specific branches return false!)
	if (it && Item::mNameTag && it == Item::mNameTag && held.hasCustomHoverName() && mob.type != MobType::EnderDragon) {
		std::string newName = stripColorCodes(held.getCustomName());
		if (newName.empty()) newName = stripColorCodes(held.getHoverName());
		if (newName.empty() || mob.nameTag == newName) return false;
		mob.nameTag = newName;
		outConsumedOne = !isCreative;
		return true;
	}

	if (mob.type == MobType::Creeper && !mob.igniteForced && it &&
	    ((Item::mFlintAndSteel && it == Item::mFlintAndSteel) || (Item::mFireCharge && it == Item::mFireCharge))) {
		mob.igniteForced = true;
		mob.fuseTimer = std::max(mob.fuseTimer, 0.01f);
		SoundEngine::playIndividualEvent("ignite", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z);
		SoundEngine::playEntitySound("fuse", "creeper", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z, mob.isBaby);
		outConsumedOne = !isCreative;
		return true;
	}

	if (it && Item::mLead && it == Item::mLead) {
		bool leashable = !mob.isHostile() || mob.type == MobType::IronGolem || mob.type == MobType::SnowGolem;
		if (leashable && !mob.isLeashed) {
			mob.isLeashed = true;
			mob.leashedToPlayer = true;
			triggerMobEvent(mob, "minecraft:on_leash", rng);
			outConsumedOne = !isCreative;
			return true;
		}
	}
	if (mob.isLeashed) {
		mob.isLeashed = false;
		mob.leashedToPlayer = false;
		triggerMobEvent(mob, "minecraft:on_unleash", rng);
		if (onDropItem && Item::mLead) {
			onDropItem(ItemInstance(Item::mLead, 1, 0), Vec3(mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z));
		}
		return true;
	}

	if (mob.type == MobType::Sheep) {
		if (it && Item::mShears && it == Item::mShears) {
			if (shearSheep(index, onDropItem)) {
				outConsumedOne = !isCreative;
				return true;
			}
			return false;
		}
		if (it && Item::mDye_powder && it == Item::mDye_powder) {
			if (dyeSheep(index, (~held.getAuxValue()) & 0xF)) {
				outConsumedOne = !isCreative;
				return true;
			}
			return false;
		}
		if (it && feedAnimal(index, held, onHearts)) {
			outConsumedOne = !isCreative;
			return true;
		}
		return false;
	}

	if (mob.type == MobType::Shulker) {
		if (it && Item::mDye_powder && it == Item::mDye_powder) {
			static const uint8_t kDyeToShulkerColor[16] = {
				1, 12, 6, 3, 2, 0, 4, 13, 5, 11, 8, 15, 7, 9, 10, 14
			};
			uint8_t nextCol = kDyeToShulkerColor[held.getAuxValue() & 0xF];
			if (mob.shulkerColor != nextCol) {
				mob.shulkerColor = nextCol;
				outConsumedOne = !isCreative;
				return true;
			}
		}
		return false;
	}

	if (mob.type == MobType::Cow || mob.type == MobType::MushroomCow) {
		if (mob.type == MobType::MushroomCow && !mob.isBaby) {
			if (it && Item::mBowl && it == Item::mBowl && Item::mMushroomStew) {
				if (outReplacementItem) *outReplacementItem = ItemInstance(Item::mMushroomStew, 1, 0);
				outConsumedOne = !isCreative;
				return true;
			}
			if (it && Item::mShears && it == Item::mShears) {
				mob.type = MobType::Cow;
				mob.activeGroups.clear();
				if (const EntityDefinitionData* cowDef = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Cow)) {
					EntityDefinitionRegistry::getInstance().executeEvent(*cowDef, "minecraft:entity_transformed", mob.activeGroups, rng);
				}
				SoundEngine::playIndividualEvent("shear", mob.pos.x, mob.pos.y + mob.height() * 0.5f, mob.pos.z);
				if (onSmoke) {
					onSmoke(mob.pos, mob.halfWidth(), mob.height());
				}
				if (onDropItem && Block::mRedMushroom) {
					Vec3 dropPos(mob.pos.x, mob.pos.y + mob.height(), mob.pos.z);
					for (int k = 0; k < 5; ++k) {
						onDropItem(ItemInstance(Block::mRedMushroom, 1, 0), dropPos);
					}
				}
				initializeMobAI(mob);
				outConsumedOne = !isCreative;
				return true;
			}
		}
		if (it && Item::mBucket && it == Item::mBucket && held.getAuxValue() == 0) {
			if (milkCow(index)) {
				if (outReplacementItem) *outReplacementItem = ItemInstance(Item::mBucket, 1, 1);
				outConsumedOne = !isCreative;
				return true;
			}
		}
		if (it && feedAnimal(index, held, onHearts)) {
			outConsumedOne = !isCreative;
			return true;
		}
		return false;
	}

	if (mob.type == MobType::SnowGolem) {
		if (it && Item::mShears && it == Item::mShears && !mob.isSheared) {
			mob.isSheared = true;
			triggerMobEvent(mob, "minecraft:on_sheared", rng);
			SoundEngine::playIndividualEvent("shear", mob.pos.x, mob.pos.y + mob.height() * 0.75f, mob.pos.z);
			// renderer.cpp applies 1 durability damage (hurt_item: 1) when outConsumedOne is true for Item::mShears
			outConsumedOne = !isCreative;
			return true;
		}
		return false;
	}

	if (mob.type == MobType::Pig) {
		if (!mob.isBaby && !mob.isSaddled && it && Item::mSaddle && it == Item::mSaddle) {
			mob.isSaddled = true;
			outConsumedOne = !isCreative;
			SoundEngine::playEntitySound("saddle", "pig", mob.pos.x, mob.pos.y + 0.5f, mob.pos.z, false);
			return true;
		}
		if (!mob.isBaby && mob.isSaddled) {
			outShouldMount = true;
			return true;
		}
		if (it && feedAnimal(index, held, onHearts)) {
			outConsumedOne = !isCreative;
			return true;
		}
		return false;
	}

	if (mob.type == MobType::Wolf) {
		if (!mob.isTamed && !mob.isAngry) {
			if (it && Item::mBone && it == Item::mBone) {
				outConsumedOne = !isCreative;
				if (rng.nextInt(3) == 0) {
					mob.isTamed = true;
					mob.isAngry = false;
					mob.isSitting = true;
					mob.collarColor = 14;
					mob.maxHealth = 20;
					mob.health = 20;
					mob.attackDamage = 4;
					if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Wolf)) {
						EntityDefinitionRegistry::getInstance().executeEvent(*def, "minecraft:on_tame", mob.activeGroups, rng);
					}
					initializeMobAI(mob);
					if (onHearts) onHearts(mob.pos, mob.halfWidth(), mob.height(), 7);
				} else {
					if (onSmoke) onSmoke(mob.pos, mob.halfWidth(), mob.height());
				}
				return true;
			}
			return false;
		}
		if (mob.isTamed) {
			if (it && Item::mDye_powder && it == Item::mDye_powder) {
				uint8_t newCol = static_cast<uint8_t>((~held.getAuxValue()) & 0xF);
				if (newCol != mob.collarColor) {
					mob.collarColor = newCol;
					outConsumedOne = !isCreative;
					return true;
				}
				return false;
			}
			int wolfHeal = getWolfHealAmount(it);
			if (wolfHeal > 0 && mob.health < mob.maxHealth) {
				mob.health = std::min(mob.maxHealth, mob.health + wolfHeal);
				outConsumedOne = !isCreative;
				if (!isCreative && Item::mRabbitStew && it == Item::mRabbitStew && outReplacementItem && Item::mBowl) {
					*outReplacementItem = ItemInstance(Item::mBowl, 1, 0);
				}
				if (onHearts) onHearts(mob.pos, mob.halfWidth(), mob.height(), 5);
				return true;
			}
			if (it && isAnimalFood(MobType::Wolf, held)) {
				if (feedAnimal(index, held, onHearts)) {
					outConsumedOne = !isCreative;
					return true;
				}
			}
			mob.isSitting = !mob.isSitting;
			return true;
		}
		return false;
	}

	if (mob.type == MobType::Ocelot) {
		if (!mob.isTamed) {
			if (it && isAnimalFood(MobType::Ocelot, held)) {
				outConsumedOne = !isCreative;
				if (rng.nextInt(3) == 0) {
					mob.isTamed = true;
					mob.isSitting = true;
					mob.variant = 1 + rng.nextInt(3);
					mob.maxHealth = 20;
					mob.health = 20;
					if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Ocelot)) {
						EntityDefinitionRegistry::getInstance().executeEvent(*def, "minecraft:on_tame", mob.activeGroups, rng);
					}
					initializeMobAI(mob);
					if (onHearts) onHearts(mob.pos, mob.halfWidth(), mob.height(), 7);
				} else {
					if (onSmoke) onSmoke(mob.pos, mob.halfWidth(), mob.height());
				}
				return true;
			}
			return false;
		}
		if (it && feedAnimal(index, held, onHearts)) {
			outConsumedOne = !isCreative;
			return true;
		}
		mob.isSitting = !mob.isSitting;
		return true;
	}

	if (mob.type == MobType::ZombieVillager && mob.hasWeakness && !mob.isConverting &&
	    it && Item::mApple_gold && it == Item::mApple_gold) {
		mob.isConverting = true;
		mob.hasWeakness = false;
		mob.convertTimer = 100.0f; // zombie_villager.json to_villager delay.value = 100s
		mob.attackDamage += 3;     // strength I (+3 melee damage) for curing duration (100s)
		triggerMobEvent(mob, "villager_converted", rng);
		SoundEngine::playEvent("mob.zombie.remedy", mob.pos.x, mob.pos.y + mob.height() * 0.85f, mob.pos.z, 1.0f, 1.0f);
		if (onSmoke) onSmoke(mob.pos, mob.halfWidth(), mob.height());
		outConsumedOne = !isCreative;
		return true;
	}

	if (mob.isEquine() && mob.type != MobType::SkeletonHorse && mob.type != MobType::ZombieHorse) {
		if ((mob.type == MobType::Horse || mob.type == MobType::Donkey || mob.type == MobType::Mule) &&
		    it && isAnimalFood(mob.type, held)) {
			int healAmt = 0;
			int temperMod = 0;
			float growthFrac = 0.0f;
			bool canBreedItem = false;
			if (Item::mSugar && it == Item::mSugar) {
				healAmt = 1; temperMod = 3; growthFrac = 0.025f;
			} else if (Item::mWheat && it == Item::mWheat) {
				healAmt = 2; temperMod = 3; growthFrac = 0.016667f;
			} else if (Item::mApple && it == Item::mApple) {
				healAmt = 3; temperMod = 3; growthFrac = 0.05f;
			} else if (Item::mGoldenCarrot && it == Item::mGoldenCarrot) {
				healAmt = 4; temperMod = 5; growthFrac = 0.05f; canBreedItem = true;
			} else if (Item::mApple_gold && it == Item::mApple_gold) {
				healAmt = 10; temperMod = 10; growthFrac = 0.20f; canBreedItem = true;
			} else if (Item::mApple_enchanted && it == Item::mApple_enchanted) {
				healAmt = 10; temperMod = 10; growthFrac = 0.20f; canBreedItem = true;
			} else if (Block::mHayBlock && held.getId() == Block::mHayBlock->mID) {
				healAmt = 20; temperMod = 0; growthFrac = 0.15f;
			}

			bool didHeal = false;
			bool didTemper = false;
			bool didGrow = false;
			bool didBreed = false;
			if (healAmt > 0 && mob.health < mob.maxHealth) {
				mob.health = std::min(mob.maxHealth, mob.health + healAmt);
				didHeal = true;
			}
			if (!mob.isTamed && temperMod > 0 && mob.horseTameCounter < 100) {
				mob.horseTameCounter = std::min(100, mob.horseTameCounter + temperMod);
				didTemper = true;
			}
			if (mob.isBaby && growthFrac > 0.0f && mob.babyTimer > 0.0f) {
				mob.babyTimer = std::max(0.0f, mob.babyTimer - 1200.0f * growthFrac);
				didGrow = true;
			}
			if (mob.isTamed && !mob.isBaby && canBreedItem && mob.type != MobType::Mule &&
			    mob.inLoveTimer <= 0.0f && mob.breedCooldown <= 0.0f) {
				didBreed = feedAnimal(index, held, onHearts);
			}
			if (!didHeal && !didTemper && !didGrow && !didBreed) {
				return false;
			}
			mob.equineMouthAnim = 1.0f;
			SoundEngine::playEntitySound("eat", getMobEntityName(mob.type), mob.pos.x, mob.pos.y + mob.height() * 0.8f, mob.pos.z, mob.isBaby);
			if (!didBreed && onHearts) {
				onHearts(mob.pos, mob.halfWidth(), mob.height(), 3);
			}
			outConsumedOne = !isCreative;
			return true;
		}
		// MCPE 1.0.2.1 tamemount.autoRejectItems: saddle or horse armor on untamed adult horse
		if (!mob.isBaby && !mob.isTamed && it &&
		    ((Item::mSaddle && it == Item::mSaddle) || ItemInstance::isHorseArmorItem(&held))) {
			mob.isStanding = true;
			mob.equineMouthAnim = 1.0f;
			SoundEngine::playEntitySound("mad", getMobEntityName(mob.type), mob.pos.x, mob.pos.y + 1.0f, mob.pos.z, false);
			return true;
		}
		if (!mob.isBaby && mob.isTamed) {
			if (it && Item::mSaddle && it == Item::mSaddle && !mob.isSaddled) {
				mob.isSaddled = true;
				triggerMobEvent(mob, mob.type == MobType::Donkey ? "minecraft:donkey_saddled" : "minecraft:horse_saddled", rng);
				outConsumedOne = !isCreative;
				SoundEngine::playEntitySound("saddle", getMobEntityName(mob.type), mob.pos.x, mob.pos.y + 1.0f, mob.pos.z, false);
				return true;
			}
			if (mob.type == MobType::Horse && it) {
				int newTier = 0;
				uint32_t newRgb = 0xA06540;
				if (Item::mLeatherHorseArmor && it == Item::mLeatherHorseArmor) {
					newTier = 1;
					if (const auto* hai = dynamic_cast<const HorseArmorItem*>(it)) {
						newRgb = static_cast<uint32_t>(hai->getColor(held).toARGB()) & 0x00FFFFFFu;
					}
				} else if (Item::mIronHorseArmor && it == Item::mIronHorseArmor) newTier = 2;
				else if (Item::mGoldHorseArmor && it == Item::mGoldHorseArmor) newTier = 3;
				else if (Item::mDiamondHorseArmor && it == Item::mDiamondHorseArmor) newTier = 4;
				if (newTier > 0 && (newTier != mob.horseArmorTier || (newTier == 1 && newRgb != mob.horseArmorRgb))) {
					if (mob.horseArmorTier > 0) {
						ItemInstance prevArmor;
						if (mob.horseArmorTier == 1 && Item::mLeatherHorseArmor) {
							prevArmor = ItemInstance(Item::mLeatherHorseArmor, 1, 0);
							if (mob.horseArmorRgb != 0xA06540) {
								if (const auto* hai = dynamic_cast<const HorseArmorItem*>(Item::mLeatherHorseArmor)) {
									hai->setColor(prevArmor, Color::fromARGB(0xFF000000u | (mob.horseArmorRgb & 0x00FFFFFFu)));
								}
							}
						} else if (mob.horseArmorTier == 2 && Item::mIronHorseArmor) {
							prevArmor = ItemInstance(Item::mIronHorseArmor, 1, 0);
						} else if (mob.horseArmorTier == 3 && Item::mGoldHorseArmor) {
							prevArmor = ItemInstance(Item::mGoldHorseArmor, 1, 0);
						} else if (mob.horseArmorTier == 4 && Item::mDiamondHorseArmor) {
							prevArmor = ItemInstance(Item::mDiamondHorseArmor, 1, 0);
						}
						if (!prevArmor.isNull()) {
							if (outReplacementItem) {
								*outReplacementItem = prevArmor;
							} else if (onDropItem) {
								onDropItem(prevArmor, mob.pos + Vec3(0.0f, 0.8f, 0.0f));
							}
						}
					}
					mob.horseArmorTier = newTier;
					mob.horseArmorRgb = newRgb;
					outConsumedOne = !isCreative;
					SoundEngine::playEntitySound("armor", getMobEntityName(mob.type), mob.pos.x, mob.pos.y + 1.0f, mob.pos.z, false);
					return true;
				}
			}
			if ((mob.type == MobType::Donkey || mob.type == MobType::Mule) &&
			    !mob.isChested && it && Block::mChest && held.getId() == Block::mChest->mID) {
				mob.isChested = true;
				triggerMobEvent(mob, mob.type == MobType::Donkey ? "minecraft:on_chest" : "minecraft:mule_chested", rng);
				outConsumedOne = !isCreative;
				SoundEngine::playEntitySound("add.chest", getMobEntityName(mob.type), mob.pos.x, mob.pos.y + 1.0f, mob.pos.z, false);
				return true;
			}
		}
		if (!mob.isBaby) {
			outShouldMount = true;
			return true;
		}
		return false;
	}

	if (it && feedAnimal(index, held, onHearts)) {
		outConsumedOne = !isCreative;
		return true;
	}
	return false;
}

int MobManager::raycastMob(const Vec3& rayOrigin, const Vec3& rayDir, float maxDist, float& outDist, int ignoreMobId) const {
	int bestIdx = -1;
	float bestT = maxDist;
	for (size_t i = 0; i < mobs.size(); ++i) {
		if (mobs[i].isDying) continue;
		if (ignoreMobId > 0 && mobs[i].id == ignoreMobId) continue;
		// MCPE 1.0.2.1 Entity::getPickRadius() = 0.1f
		AABB hitBox = mobs[i].getAABB().expanded(Vec3(0.1f, 0.1f, 0.1f));
		float t = rayIntersectsAABB(rayOrigin, rayDir, hitBox, bestT);
		if (t >= 0.0f && t < bestT) {
			bestT = t;
			bestIdx = static_cast<int>(i);
		}
		if (mobs[i].type == MobType::EnderDragon) {
			const float yawRad = mobs[i].yaw * kDegToRad;
			const Vec3 fwd(-std::sin(yawRad), 0.0f, std::cos(yawRad));
			const Vec3 hp = mobs[i].pos + fwd * 4.5f + Vec3(0.0f, 1.0f, 0.0f);
			AABB headBox(hp.x - 2.2f, hp.y - 2.2f, hp.z - 2.2f, hp.x + 2.2f, hp.y + 2.2f, hp.z + 2.2f);
			float th = rayIntersectsAABB(rayOrigin, rayDir, headBox, bestT);
			if (th >= 0.0f && th < bestT) {
				bestT = th;
				bestIdx = static_cast<int>(i);
			}
		}
	}
	if (bestIdx >= 0) {
		outDist = bestT;
	}
	return bestIdx;
}

static void applyMobComponentsAndGoals(WorldMobEntity& mob, const EntityComponentSet& eff, bool applyMaxHealth) {
	mob.goalSelector = make_unique<GoalSelector>();
	mob.targetSelector = make_unique<GoalSelector>();
	if (eff.isTamed) mob.isTamed = true;
	if (applyMaxHealth && eff.hasHealth && eff.healthMax > 0.0f) {
		mob.maxHealth = static_cast<int>(eff.healthMax);
		if (mob.health <= 0 || mob.health > mob.maxHealth) {
			mob.health = mob.maxHealth;
		}
	}
	bool preserveCustomStats = (mob.type == MobType::Slime || mob.type == MobType::LavaSlime || mob.isEquine());
	if ((applyMaxHealth || !preserveCustomStats) && eff.hasMovement && eff.movementSpeed > 0.0f) {
		mob.baseMoveSpeed = eff.movementSpeed;
	}
	if ((applyMaxHealth || (!preserveCustomStats && mob.type != MobType::IronGolem)) && eff.hasAttack) {
		mob.attackDamage = eff.attackDamage;
	}
	mob.burnsInDaylight = (mob.type == MobType::WitherSkeleton) ? false : eff.burnsInDaylight;
	if (mob.aiContext) {
		mob.aiContext->typeFamilies = eff.typeFamilies;
		for (const GoalDefinition& gd : eff.goals) {
			Unique<Goal> g = GoalFactory::createGoal(gd, *mob.aiContext);
			if (!g) continue;
			if (g->isTargetGoal()) {
				mob.targetSelector->addGoal(gd.priority, std::move(g));
			} else {
				mob.goalSelector->addGoal(gd.priority, std::move(g));
			}
		}
		if (mob.type == MobType::Skeleton || mob.type == MobType::Stray) {
			// Fallback melee attack when unarmed (no bow)
			mob.goalSelector->addGoal(4, make_unique<MeleeAttackGoal>(*mob.aiContext, 1.2f, 1.0f, false));
		}
	}
}

static void triggerMobEvent(WorldMobEntity& mob, const std::string& eventName, Random& rng) {
	const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(mob.type));
	if (!def) return;
	EntityDefinitionRegistry::getInstance().executeEvent(*def, eventName, mob.activeGroups, rng);
	EntityComponentSet eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, mob.activeGroups);
	applyMobComponentsAndGoals(mob, eff, false);
}

void MobManager::initializeMobAI(WorldMobEntity& mob, const BlockSource* region, const Vec3* posHint) {
	mob.spawnOrigin = mob.pos;
	mob.targetBodyYaw = mob.yaw;
	mob.targetHeadYaw = mob.yaw;
	Random& rng = mobRng();

	if (mob.type == MobType::Spider || mob.type == MobType::CaveSpider) {
		mob.navigation = make_unique<WallClimberPathNavigation>();
	} else if (mob.type == MobType::Squid || mob.type == MobType::Guardian || mob.type == MobType::ElderGuardian) {
		mob.navigation = make_unique<WaterBoundPathNavigation>();
	} else {
		mob.navigation = make_unique<PathNavigation>();
	}

	if ((!mob.isHostile() && mob.type != MobType::Squid && mob.type != MobType::PolarBear && mob.type != MobType::IronGolem) ||
	    mob.type == MobType::EnderMan) {
		mob.navigation->setAvoidWater(true);
	}
	if (mob.type == MobType::EnderMan) {
		mob.navigation->setCanFloat(false);
	}
	if (mob.type == MobType::Zombie || mob.type == MobType::ZombieVillager || mob.type == MobType::Husk || mob.type == MobType::Villager) {
		mob.navigation->setCanOpenDoors(true);
	}

	mob.aiContext = make_unique<MobAIContext>();
	mob.goalSelector = make_unique<GoalSelector>();
	mob.targetSelector = make_unique<GoalSelector>();

	EntityType et = mobTypeToEntityType(mob.type);
	mob.aiContext->entityType = et;

	const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(et);
	if (!def) {
		mob.baseMoveSpeed = (mob.type == MobType::Rabbit) ? 0.30f : (mob.type == MobType::Zombie ? 0.23f : 0.25f);
		mob.attackDamage = (mob.type == MobType::WitherSkeleton) ? 8 : ((mob.type == MobType::PigZombie) ? 5 : 3);
		mob.burnsInDaylight = (mob.type == MobType::Zombie || mob.type == MobType::Skeleton || mob.type == MobType::Stray);
		mob.goalSelector->addGoal(0, make_unique<FloatGoal>(*mob.aiContext));
		if (mob.type == MobType::WitherSkeleton) {
			mob.aiContext->typeFamilies = { "wither", "skeleton", "monster", "undead" };
			mob.goalSelector->addGoal(3, make_unique<MeleeAttackGoal>(*mob.aiContext, 1.2f, 1.0f, false));
			mob.goalSelector->addGoal(6, make_unique<LookAtEntityGoal>(*mob.aiContext, 8.0f, 0.02f));
			mob.goalSelector->addGoal(6, make_unique<RandomLookAroundGoal>(*mob.aiContext));
			mob.targetSelector->addGoal(1, make_unique<HurtByTargetGoal>(*mob.aiContext, false));
			mob.targetSelector->addGoal(2, make_unique<NearestAttackableTargetGoal>(
				*mob.aiContext, std::vector<std::string>{ "player", "irongolem" }, 16.0f, true));
		}
		mob.goalSelector->addGoal(5, make_unique<RandomStrollGoal>(*mob.aiContext, 1.0f, 120, 10, 7));
		return;
	}

	if (mob.activeGroups.empty()) {
		const char* spawnEvent = mob.isBaby ? "minecraft:entity_born" : "minecraft:entity_spawned";
		if (mob.type == MobType::IronGolem) {
			spawnEvent = mob.isCreatedByPlayer ? "minecraft:from_player" : "minecraft:from_village";
		}
		EntityDefinitionRegistry::getInstance().executeEvent(
			*def,
			spawnEvent,
			mob.activeGroups,
			rng);
	}

	if (mob.type == MobType::Horse) {
		auto hasGroup = [&](const char* gName) {
			return std::find(mob.activeGroups.begin(), mob.activeGroups.end(), gName) != mob.activeGroups.end();
		};
		if (hasGroup("minecraft:horse_transformed")) {
			mob.type = MobType::Donkey;
			mob.activeGroups.clear();
			initializeMobAI(mob, region, posHint);
			return;
		}
		if (hasGroup("minecraft:horse_baby")) {
			mob.isBaby = true;
			if (mob.babyTimer <= 0.0f) mob.babyTimer = 1200.0f;
		}
	}

	EntityComponentSet eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, mob.activeGroups);
	if (eff.isBaby && !mob.isBaby) {
		mob.isBaby = true;
		if (mob.babyTimer <= 0.0f) mob.babyTimer = static_cast<float>(eff.ageableDuration > 0 ? eff.ageableDuration : 1200);
	}
	applyMobComponentsAndGoals(mob, eff, true);

	// Biome / attribute randomization matching MCPE 1.0.2.1 on initial spawn
	if (mob.age <= 0.001f) {
		if (mob.type == MobType::Horse) {
			mob.variant = rng.nextInt(7);
			mob.markVariant = rng.nextInt(5);
			mob.maxHealth = 15 + rng.nextInt(8) + rng.nextInt(9);
			mob.health = mob.maxHealth;
			mob.baseMoveSpeed = (rng.nextFloat() + rng.nextFloat() + rng.nextFloat()) * 0.075f + 0.1125f;
			mob.jumpStrength = (rng.nextFloat() + rng.nextFloat() + rng.nextFloat()) * 0.20f + 0.40f;
		} else if (mob.type == MobType::Donkey || mob.type == MobType::Mule) {
			mob.maxHealth = 15 + rng.nextInt(16);
			mob.health = mob.maxHealth;
			mob.baseMoveSpeed = 0.175f;
			mob.jumpStrength = 0.5f;
		} else if (mob.type == MobType::SkeletonHorse || mob.type == MobType::ZombieHorse) {
			mob.maxHealth = 15;
			mob.health = 15;
			mob.baseMoveSpeed = 0.20f;
			mob.jumpStrength = 0.4f + rng.nextFloat() * 0.6f;
		} else if (mob.type == MobType::Villager || mob.type == MobType::ZombieVillager) {
			mob.variant = rng.nextInt(5);
		} else if (mob.type == MobType::Slime || mob.type == MobType::LavaSlime) {
			if (mob.slimeSize != 1 && mob.slimeSize != 2 && mob.slimeSize != 4) {
				mob.slimeSize = 1 << rng.nextInt(3);
			}
			if (mob.slimeSize == 4) {
				mob.maxHealth = 16;
				mob.baseMoveSpeed = 0.25f;
				mob.attackDamage = (mob.type == MobType::LavaSlime) ? 6 : 4;
			} else if (mob.slimeSize == 2) {
				mob.maxHealth = 4;
				mob.baseMoveSpeed = 0.22f;
				mob.attackDamage = (mob.type == MobType::LavaSlime) ? 4 : 2;
			} else {
				mob.maxHealth = 1;
				mob.baseMoveSpeed = (mob.type == MobType::LavaSlime) ? 0.20f : 0.21f;
				mob.attackDamage = (mob.type == MobType::LavaSlime) ? 2 : 0;
			}
			mob.health = mob.maxHealth;
		} else if (mob.type == MobType::Ghast) {
			mob.ghastTargetPos = mob.pos;
		} else if (mob.type == MobType::Rabbit) {
			int rv = 0;
			if (region && posHint) {
				BlockPos bp(Math::floor(posHint->x), Math::floor(posHint->y), Math::floor(posHint->z));
				Biome& b = const_cast<BlockSource*>(region)->getBiome(bp);
				if ((Biome::desert && b.mId == Biome::desert->mId) ||
				    (Biome::desertHills && b.mId == Biome::desertHills->mId) ||
				    (Biome::desertMutated && b.mId == Biome::desertMutated->mId)) {
					rv = 4; // gold
				} else if (b.canHaveSnowfall() || b.mTemperature < 0.25f) {
					rv = (rng.nextInt(100) < 80) ? 1 : 3; // white 80 / splotched 20
				} else {
					int roll = rng.nextInt(100); // brown 50 / black 40 / salt 10
					rv = (roll < 50) ? 0 : ((roll < 90) ? 2 : 5);
				}
			} else {
				int roll = rng.nextInt(100);
				rv = (roll < 50) ? 0 : ((roll < 90) ? 2 : 5);
			}
			mob.variant = rv;
		} else if (mob.type == MobType::IronGolem) {
			mob.attackDamage = 7 + rng.nextInt(15); // 7..21
		} else if (mob.type == MobType::EnderMan) {
			mob.maxHealth = mob.health = 40;
			mob.baseMoveSpeed = 0.30f;
			mob.attackDamage = 7;
		} else if (mob.type == MobType::Endermite) {
			mob.maxHealth = mob.health = 8;
			mob.baseMoveSpeed = 0.25f;
			mob.attackDamage = 2;
		} else if (mob.type == MobType::Shulker) {
			mob.maxHealth = mob.health = 30;
			mob.baseMoveSpeed = 0.0f;
			mob.shulkerColor = 0;
			if (region) {
				attachShulkerToNearestFace(mob, *region);
			} else {
				mob.shulkerAttachPos = BlockPos(Math::floor(mob.pos.x), Math::floor(mob.pos.y), Math::floor(mob.pos.z));
			}
		} else if (mob.type == MobType::Guardian) {
			mob.maxHealth = mob.health = 30;
			mob.baseMoveSpeed = 0.50f;
		} else if (mob.type == MobType::ElderGuardian) {
			mob.maxHealth = mob.health = 80;
			mob.baseMoveSpeed = 0.30f;
			mob.elderCurseCooldown = 200;
		} else if (mob.type == MobType::WitherBoss) {
			const int diffHp = (difficulty <= 1) ? 300 : ((difficulty == 2) ? 450 : 600);
			mob.maxHealth = diffHp;
			mob.health = diffHp;
			mob.baseMoveSpeed = 0.60f;
			mob.witherInvulnTicks = 220;
			mob.witherPhase = 1;
		} else if (mob.type == MobType::EnderDragon) {
			mob.maxHealth = mob.health = 200;
			mob.baseMoveSpeed = 0.85f;
			mob.dragonPhase = 0;
			mob.dragonTargetPos = Vec3(42.0f, 82.0f, 0.0f);
		}

		// EquipmentTable rolling (weapon + armor slots)
		if (!eff.equipmentTable.empty()) {
			LootTableManager& ltm = LootTableManager::getInstance();
			if (const LootTable* eqTable = ltm.getLootTable(eff.equipmentTable)) {
				LootTableContext eqCtx;
				eqCtx.difficulty = difficulty;
				eqCtx.regionalDifficulty = 0.5f;
				std::vector<ItemInstance> eqItems = eqTable->getRandomItems(rng, eqCtx, ltm);
				for (const ItemInstance& eq : eqItems) {
					if (eq.isNull() || eq.getStackSize() <= 0) continue;
					if (const ArmorItem* arm = dynamic_cast<const ArmorItem*>(eq.getItem())) {
						int slot = static_cast<int>(arm->mSlot);
						if (slot >= 0 && slot < 4 && mob.armorSlots[slot].isNull()) {
							mob.armorSlots[slot] = eq;
						}
					} else if (mob.heldItem.isNull()) {
						mob.heldItem = eq;
					}
				}
			}
		}
		if (mob.heldItem.isNull()) {
			if ((mob.type == MobType::Skeleton || mob.type == MobType::Stray) && Item::mBow) {
				mob.heldItem = ItemInstance(Item::mBow, 1, 0);
			} else if (mob.type == MobType::WitherSkeleton && Item::mSword_stone) {
				mob.heldItem = ItemInstance(Item::mSword_stone, 1, 0);
			} else if (mob.type == MobType::PigZombie && Item::mSword_gold) {
				mob.heldItem = ItemInstance(Item::mSword_gold, 1, 0);
			}
		}
		if (mob.type == MobType::WitherSkeleton) {
			mob.attackDamage = 8;
		} else if (mob.type == MobType::CaveSpider) {
			mob.attackDamage = 2;
		}
	}
}

void MobManager::trySpawnMobs(BlockSource& region, const Vec3& playerPos, float sunFactor) {
	Random& rng = mobRng();
	std::vector<Spawner::ExistingMobInfo> existing;
	existing.reserve(mobs.size());
	for (const auto& m : mobs) {
		existing.push_back({ mobTypeToEntityType(m.type), m.pos });
	}

	int herdHorseVariant = -1;
	Vec3 herdHorseOrigin = Vec3::ZERO;
	Spawner::tickForMobManager(
		region,
		playerPos,
		sunFactor,
		peaceful ? 0 : difficulty,
		4,
		rng,
		existing,
		[](EntityType type) -> bool {
			bool ok = false;
			entityTypeToMobType(type, ok);
			return ok;
		},
		[&](EntityType type, const Vec3& feetPos, const std::string&) {
			bool ok = false;
			MobType chosen = entityTypeToMobType(type, ok);
			if (!ok) return;
			WorldMobEntity m;
			m.id = mNextId++;
			m.type = chosen;
			m.pos = feetPos;
			m.lastStuckPos = feetPos;
			m.yaw = wrapDegrees(rng.nextFloat() * 360.0f - 180.0f);
			m.headYaw = m.yaw;
			m.health = m.maxHealth = getMaxHealthForType(chosen);
			if (chosen == MobType::Sheep) {
				m.woolColor = pickRandomSheepColor(rng);
			}
			initializeMobAI(m, &region, &feetPos);
			if (m.type == MobType::Horse) {
				if (herdHorseVariant >= 0 && (feetPos - herdHorseOrigin).lengthSquared() <= 100.0f) {
					m.variant = herdHorseVariant;
				} else {
					herdHorseVariant = m.variant;
					herdHorseOrigin = feetPos;
				}
			}
			mobs.push_back(std::move(m));
		});
}

// MCPE 1.0.2.1 TargetGoal::canContinueToUse (0x00ae6b6c) & Entity::dropLeash:
// When player dies, dismount ridden mobs, drop player-held leads, clear all player targets/anger/charges/lasers.
void MobManager::onPlayerDeath(const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem) {
	lastPlayerAttackedMobId = 0;
	lastMobHurtPlayerId = 0;

	Random& rng = mobRng();
	for (WorldMobEntity& m : mobs) {
		m.riddenByPlayer = false;

		if (m.isLeashed && m.leashedToPlayer) {
			m.isLeashed = false;
			m.leashedToPlayer = false;
			if (onDropItem && Item::mLead) {
				onDropItem(ItemInstance(Item::mLead, 1, 0), m.pos + Vec3(0.0f, 0.5f, 0.0f));
			}
		}

		// Keep mob-vs-mob targets (e.g. Enderman vs Endermite, IronGolem vs hostile), only drop player aggro
		if (m.targetMobId <= 0) {
			m.hasTarget = false;
		}
		m.hurtByPlayerTicks = 0;
		m.lastHurtByPlayerTimer = 0.0f;
		m.desiredSpeed = 0.0f;
		m.moveDirX = 0.0f;
		m.moveDirZ = 0.0f;
		m.wantsJump = false;
		m.attackCooldown = std::max(m.attackCooldown, 0.5f);

		if (m.targetMobId <= 0) {
			m.isAngry = false;
			m.angryTimer = 0.0f;
		}
		m.wolfAngryTimer = 0.0f;

		if (m.type == MobType::EnderMan) {
			m.endermanStareTimer = 0.0f;
			m.endermanPlayedStare = false;
		} else if (m.type == MobType::Creeper) {
			if (!m.igniteForced) {
				m.fuseTimer = 0.0f;
			}
		} else if (m.type == MobType::Guardian || m.type == MobType::ElderGuardian) {
			if (m.guardianLaserTargetMobId <= 0) {
				m.guardianLaserActive = false;
				m.guardianAttackTicks = 0;
			}
		} else if (m.type == MobType::Shulker) {
			m.shulkerShootTimer = std::max(m.shulkerShootTimer, 1.0f);
		} else if (m.type == MobType::Blaze || m.type == MobType::Ghast) {
			m.isCharging = false;
			m.chargeTimer = 0.0f;
			m.blazeBurstLeft = 0;
		} else if (m.type == MobType::EnderDragon && !m.isDying) {
			if (m.dragonPhase == 1 || m.dragonPhase == 7) {
				m.dragonPhase = 0;
				m.dragonPhaseTicks = 0;
			}
		}

		if (m.aiContext) {
			m.aiContext->hasTargetPlayer = false;
			m.aiContext->canSeeTargetPlayer = false;
			m.aiContext->hurtByPlayerTicks = 0;
			if (m.targetMobId <= 0) {
				m.aiContext->isAngry = false;
			}
			m.aiContext->isSwellActive = false;
			m.aiContext->fuseProgress = 0.0f;
			m.aiContext->attackTriggered = false;
			m.aiContext->rangedShotTriggered = false;
			m.aiContext->explodeTriggered = false;
		}

		if (const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(m.type))) {
			EntityComponentSet eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
			if (eff.hasAngry && !eff.calmEvent.empty() && m.targetMobId <= 0) {
				std::vector<std::string> prevG = m.activeGroups;
				EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.calmEvent, m.activeGroups, rng);
				if (m.activeGroups != prevG) {
					eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
					applyMobComponentsAndGoals(m, eff, false);
				}
			}
		}

		if (m.targetSelector) m.targetSelector->stopGoals();
		if (m.goalSelector) m.goalSelector->stopGoals();
	}
}

void MobManager::update(float dt,
                        BlockSource& region,
                        const Vec3& playerEyePos,
                        const AABB& playerBB,
                        float sunFactor,
                        bool isCreative,
                        bool allowCombat,
                        const std::function<void(int, const Vec3&, EntityDamageCause, bool)>& onDamagePlayer,
                        const std::function<void(const Vec3&, float)>& onExplosion,
                        const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem,
                        const ItemInstance* playerHeld,
                        const std::function<void(const Vec3& pos, float hw, float h)>& onDeathPoof,
                        const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts,
                        const std::function<void(const Vec3& pos, const Vec3& dir)>& onThrowSnowball,
                        int riddenMobId,
                        float riderForward,
                        float riderStrafe,
                        float riderYawDeg,
                        float riderJumpScale,
                        const std::function<void(const Vec3& pos, float hw, float h)>& onSmoke,
                        const std::function<void(int mobEffectId, int durationTicks, int amplifier)>& onApplyPlayerEffect,
                        const std::function<void(const Vec3& pos, const Vec3& dir, bool isLarge)>& onThrowFireball,
                        const std::function<void(const Vec3& pos, const Vec3& dir, int auxValue)>& onThrowPotion,
                        const std::function<void(const Vec3& pos, int particleKind)>& onSpawnMobParticle,
                        const Vec3& playerLookDir,
                        bool playerHasPumpkinHelmet,
                        const std::function<void(const Vec3& pos, int initialAxis, bool targetsPlayer, const Vec3& targetPos, int targetMobId)>& onShootShulkerBullet,
                        const std::function<void()>& onElderCurse,
                        const std::vector<Vec3>* endCrystalPositions,
                        const std::function<void(const Vec3& pos, const Vec3& dir, bool isDangerous)>& onShootWitherSkull,
                        const std::function<void(const Vec3& pos, const Vec3& dir)>& onShootDragonFireball,
                        const std::function<void(const Vec3& pos, float radius, float durationSec)>& onSpawnDragonBreath,
                        const std::function<void(const Vec3& pos)>& onDragonKilled,
                        const std::function<void(int fireTicks)>& onIgnitePlayer) {
	dt = std::min(std::max(dt, 0.0001f), 0.05f);
	Random& rng = mobRng();
	auto nextGaussian = [](Random& r) -> float {
		float u1 = std::max(1e-6f, r.nextFloat());
		float u2 = r.nextFloat();
		return std::sqrt(-2.0f * std::log(u1)) * std::cos(2.0f * kPi * u2);
	};

	if (peaceful) {
		mobs.erase(std::remove_if(mobs.begin(), mobs.end(), [](const WorldMobEntity& e) { return e.isHostile(); }), mobs.end());
	}

	mSpawnTimer -= dt;
	if (mSpawnTimer <= 0.0f) {
		mSpawnTimer = 1.6f;
		trySpawnMobs(region, playerEyePos, sunFactor);
	}

	Vec3 playerFeet((playerBB.min.x + playerBB.max.x) * 0.5f,
	                playerBB.min.y,
	                (playerBB.min.z + playerBB.max.z) * 0.5f);

	std::vector<WorldMobEntity> newbornBabies;
	struct MobMeleeHit { int targetId; int dmg; Vec3 dir; bool throwUp; int attackerId; };
	std::vector<MobMeleeHit> pendingMobHits;

	for (size_t i = 0; i < mobs.size(); ) {
		WorldMobEntity& m = mobs[i];

		float dxP = playerFeet.x - m.pos.x;
		float dzP = playerFeet.z - m.pos.z;
		float distSq = dxP * dxP + dzP * dzP;
		const bool isBoss = (m.type == MobType::WitherBoss || m.type == MobType::EnderDragon);
		const bool isPassiveAnimal = (m.type == MobType::Pig || m.type == MobType::Cow ||
		                              m.type == MobType::Sheep || m.type == MobType::Chicken ||
		                              m.type == MobType::MushroomCow || m.type == MobType::Rabbit ||
		                              m.type == MobType::PolarBear);
		const bool isPersistent = (isPassiveAnimal || m.type == MobType::Villager ||
		                           m.type == MobType::IronGolem || m.type == MobType::SnowGolem ||
		                           m.type == MobType::ElderGuardian || m.type == MobType::Shulker ||
		                           (m.type == MobType::ZombieVillager && m.isConverting) ||
		                           m.id == riddenMobId || m.isTamed || m.isCreatedByPlayer ||
		                           !m.nameTag.empty() || m.isLeashed || m.isSaddled || m.horseArmorTier > 0);
		// MCPE 1.0.2.1 despawn curve: instant > 128 blocks; random (1/800 per tick) > 32 blocks after 30s
		bool shouldDespawn = false;
		if (!isBoss) {
			if (m.pos.y < -32.0f) {
				shouldDespawn = true;
			} else if (!isPersistent) {
				if (distSq > 128.0f * 128.0f) {
					shouldDespawn = true;
				} else if (distSq > 32.0f * 32.0f) {
					m.noActionTime += dt;
					if (m.noActionTime > 30.0f && rng.nextFloat() < (dt * 20.0f) / 800.0f) {
						shouldDespawn = true;
					}
				} else {
					m.noActionTime = 0.0f;
				}
			}
		}
		if (shouldDespawn) {
			mobs[i] = std::move(mobs.back());
			mobs.pop_back();
			continue;
		}

		// Pause non-dragon simulation if standing inside an unloaded/generating chunk
		if (m.type != MobType::EnderDragon) {
			LevelChunk* mobLc = region.getChunk(ChunkPos(Math::floor(m.pos.x) >> 4, Math::floor(m.pos.z) >> 4));
			if (!mobLc || mobLc->getState() != ChunkState::Loaded) {
				++i;
				continue;
			}
		}

		m.age += dt;
		m.riddenByPlayer = (riddenMobId > 0 && m.id == riddenMobId && !m.isDying);
		if (m.hurtTimer > 0.0f) {
			m.hurtTimer = std::max(0.0f, m.hurtTimer - dt);
			if (m.hurtTimer <= 0.0f) m.lastHurt = 0;
		}
		if (m.lastHurtByPlayerTimer > 0.0f) {
			m.lastHurtByPlayerTimer = std::max(0.0f, m.lastHurtByPlayerTimer - dt);
			if (m.lastHurtByPlayerTimer <= 0.0f) m.lastHurtByLooting = 0;
		}
		if (m.attackCooldown > 0.0f) m.attackCooldown = std::max(0.0f, m.attackCooldown - dt);
		if (m.panicTimer > 0.0f) m.panicTimer = std::max(0.0f, m.panicTimer - dt);
		if (m.attackSwing > 0.0f) m.attackSwing = std::max(0.0f, m.attackSwing - dt * 2.8f);
		if (m.pathTimer > 0.0f) m.pathTimer = std::max(0.0f, m.pathTimer - dt);
		if (m.breedCooldown > 0.0f) m.breedCooldown = std::max(0.0f, m.breedCooldown - dt);
		if (m.milkCooldown > 0.0f) m.milkCooldown = std::max(0.0f, m.milkCooldown - dt);
		if (m.type == MobType::Chicken && !m.isBaby && !m.isDying) {
			if (m.eggTimer < 0.0f) {
				m.eggTimer = 300.0f + static_cast<float>(rng.nextInt(300)); // 6000 + rand(6000) ticks
			}
			m.eggTimer -= dt;
			if (m.eggTimer <= 0.0f) {
				m.eggTimer = 300.0f + static_cast<float>(rng.nextInt(300));
				SoundEngine::playEntitySound("plop", "chicken", m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z, false);
				if (onDropItem && Item::mEgg) {
					onDropItem(ItemInstance(Item::mEgg, 1, 0), Vec3(m.pos.x, m.pos.y + 0.3f, m.pos.z));
				}
			}
		}
		if (m.type == MobType::Pig && m.pigTransformTimer > 0.0f && !m.isDying) {
			m.pigTransformTimer -= dt;
			if (m.pigTransformTimer <= 0.0f) {
				m.pigTransformTimer = 0.0f;
				SoundEngine::playEntitySound("death.to.zombie", "pig", m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z, m.isBaby);
				if (onSmoke) {
					onSmoke(m.pos, m.halfWidth(), m.height());
				}
				m.type = MobType::PigZombie;
				m.isSaddled = false;
				m.activeGroups.clear();
				m.maxHealth = getMaxHealthForType(MobType::PigZombie);
				m.health = m.maxHealth;
				initializeMobAI(m, &region, &m.pos);
			}
		}
		if (m.type == MobType::Villager && m.pigTransformTimer > 0.0f && !m.isDying) {
			m.pigTransformTimer -= dt;
			if (m.pigTransformTimer <= 0.0f) {
				m.pigTransformTimer = 0.0f;
				if (onSmoke) {
					onSmoke(m.pos, m.halfWidth(), m.height());
				}
				m.type = MobType::Witch;
				m.isBaby = false;
				m.activeGroups.clear();
				m.maxHealth = getMaxHealthForType(MobType::Witch);
				m.health = m.maxHealth;
				initializeMobAI(m, &region, &m.pos);
			}
		}
		if (m.wolfAngryTimer > 0.0f) {
			m.wolfAngryTimer = std::max(0.0f, m.wolfAngryTimer - dt);
			if (m.wolfAngryTimer <= 0.0f) m.isAngry = false;
		}
		if (m.attackAnimTicks > 0 && m.aiTickAccum + dt >= 0.05f) {
			--m.attackAnimTicks;
		}
		if (m.offerFlowerTicks > 0 && m.aiTickAccum + dt >= 0.05f) {
			--m.offerFlowerTicks;
		}
		if (m.isStanding) {
			m.standingAnim = std::min(1.0f, m.standingAnim + dt / 0.30f);
			if (m.isEquine() && !m.riddenByPlayer && m.standingAnim >= 1.0f) {
				m.isStanding = false;
			}
		} else {
			m.standingAnim = std::max(0.0f, m.standingAnim - dt / 0.30f);
		}
		if (m.isEquine()) {
			m.equineMouthAnim = std::max(0.0f, m.equineMouthAnim - dt * 2.5f);
			if (m.riddenByPlayer || m.isStanding || m.desiredSpeed > 0.1f || !m.onGround) {
				m.equineEating = false;
				m.equineEatAnim = std::max(0.0f, m.equineEatAnim - dt * 4.0f);
			} else if (m.equineEating) {
				m.equineEatTimer -= dt;
				m.equineEatAnim = std::min(1.0f, m.equineEatAnim + dt * 3.0f);
				if (m.equineEatTimer <= 0.0f) m.equineEating = false;
			} else {
				m.equineEatAnim = std::max(0.0f, m.equineEatAnim - dt * 3.0f);
				if (m.aiTickAccum + dt >= 0.05f && rng.nextInt(300) == 0) {
					m.equineEating = true;
					m.equineEatTimer = 2.0f + rng.nextFloat() * 1.5f;
				}
			}
			if (m.aiTickAccum + dt >= 0.05f) {
				if (m.equineTailCounter > 0) --m.equineTailCounter;
				else if (rng.nextInt(200) == 0) m.equineTailCounter = 16;
			}
		}
		if (m.isBaby && m.babyTimer > 0.0f) {
			m.babyTimer = std::max(0.0f, m.babyTimer - dt);
			if (m.babyTimer <= 0.0f) {
				m.isBaby = false;
				triggerMobEvent(m, "minecraft:ageable_grow_up", rng);
			}
		}
		if (m.inLoveTimer > 0.0f) {
			m.inLoveTimer = std::max(0.0f, m.inLoveTimer - dt);
			m.heartParticleTimer -= dt;
			if (m.heartParticleTimer <= 0.0f) {
				m.heartParticleTimer = 0.8f; // 16 ticks in Animal::aiStep
				if (onHearts) onHearts(m.pos, m.halfWidth(), m.height(), 1);
			}
		}
		if (m.eatTimer > 0.0f) {
			m.eatTimer = std::max(0.0f, m.eatTimer - dt);
			if (m.eatTimer <= 0.0f && m.type == MobType::Sheep) {
				m.isSheared = false; // Sheep::ate() regrows wool
				SoundEngine::playBlockSound("break", "grass", m.pos.x, m.pos.y, m.pos.z);
			}
		}

		// Wolf wet / shaking / begging behavior
		if (m.type == MobType::Wolf) {
			m.begAnim = m.isBegging ? std::min(1.0f, m.begAnim + dt * 5.0f) : std::max(0.0f, m.begAnim - dt * 5.0f);
			if (m.inWater) {
				m.isWet = true;
				m.isShaking = false;
				m.shakeAnim = 0.0f;
			} else if (m.isWet && !m.isShaking) {
				m.isShaking = true;
				m.shakeAnim = 0.0f;
				SoundEngine::playEntitySound("shake", "wolf", m.pos.x, m.pos.y + 0.5f, m.pos.z, m.isBaby);
			} else if (m.isShaking) {
				m.shakeAnim += dt * 1.0f;
				if (onSpawnMobParticle && rng.nextFloat() < dt * 20.0f) {
					for (int sp = 0; sp < 2; ++sp) {
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.7f,
						                        m.pos.y + 0.25f + rng.nextFloat() * 0.45f,
						                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.7f), 7);
					}
				}
				if (m.shakeAnim >= 1.0f) {
					m.isWet = false;
					m.isShaking = false;
					m.shakeAnim = 0.0f;
				}
			}
		}

		// MCPE 0.8.1 Mob::baseTick() L527-555: 20-tick (1.0s) death fall-over animation, then 20 PT_EXPLODE particles
		if (m.isDying) {
			if (m.type == MobType::WitherBoss) {
				m.deathTimer += dt;
				m.desiredSpeed = 0.0f;
				m.vel = Vec3(0.0f, 0.25f, 0.0f);
				m.pos += m.vel * dt;
				m.aiTickAccum += dt;
				while (m.aiTickAccum >= 0.05f) {
					m.aiTickAccum -= 0.05f;
					++m.witherDeathTicks;
					if (onSpawnMobParticle && (m.witherDeathTicks & 1) == 0) {
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 2.0f,
						                        m.pos.y + rng.nextFloat() * 3.0f,
						                        m.pos.z + (rng.nextFloat() - 0.5f) * 2.0f), 1);
					}
					if (m.witherDeathTicks >= 200) {
						if (onExplosion) onExplosion(m.pos + Vec3(0.0f, 1.5f, 0.0f), 7.0f);
						SoundEngine::playEntitySound("death", "wither", m.pos.x, m.pos.y + 1.5f, m.pos.z, false);
						if (!m.hasDroppedExperience) {
							m.hasDroppedExperience = true;
							ExperienceOrb::spawnOrbs(region, m.pos, 50, nullptr);
						}
						spawnDropsForMob(m, onDropItem);
						if (onDeathPoof) onDeathPoof(m.pos, m.halfWidth(), m.height());
						mobs[i] = std::move(mobs.back());
						mobs.pop_back();
						goto next_mob_iter;
					}
				}
				++i;
			next_mob_iter:;
				continue;
			}
			if (m.type == MobType::EnderDragon) {
				m.deathTimer += dt;
				m.dragonPhase = 8;
				m.dragonHasHealBeam = false;
				m.desiredSpeed = 0.0f;
				m.yaw = wrapDegrees(m.yaw + dt * 45.0f);
				m.dragonOldFlapTime = m.dragonFlapTime;
				m.dragonFlapTime += dt * 0.35f;
				m.aiTickAccum += dt;
				while (m.aiTickAccum >= 0.05f) {
					m.aiTickAccum -= 0.05f;
					++m.dragonDeathTicks;
					if (m.dragonDeathTicks == 1) {
						SoundEngine::playEntitySound("end", "enderdragon", m.pos.x, m.pos.y, m.pos.z, false);
					}
					const Vec3 dieTarget(0.0f, 76.0f + static_cast<float>(m.dragonDeathTicks) * 0.08f, 0.0f);
					Vec3 toDie = dieTarget - m.pos;
					float dLen = toDie.length();
					if (dLen > 0.2f) {
						m.pos += (toDie / dLen) * std::min(dLen, 0.5f);
					}
					if (onDeathPoof && (m.dragonDeathTicks % 5) == 0) {
						onDeathPoof(m.pos + Vec3((rng.nextFloat() - 0.5f) * 6.0f, (rng.nextFloat() - 0.5f) * 4.0f, (rng.nextFloat() - 0.5f) * 6.0f), 2.5f, 2.5f);
					}
					if (m.dragonDeathTicks > 150 && m.dragonDeathTicks <= 200) {
						const int totalXp = dragonPreviouslyKilled ? 500 : 12000;
						const int chunkXp = totalXp / 50;
						ExperienceOrb::spawnOrbs(region, m.pos, chunkXp, nullptr);
					}
					if (m.dragonDeathTicks >= 200) {
						dragonPreviouslyKilled = true;
						Vec3 killPos = m.pos;
						if (onDragonKilled) onDragonKilled(killPos);
						mobs[i] = std::move(mobs.back());
						mobs.pop_back();
						goto next_mob_dragon_iter;
					}
				}
				++i;
			next_mob_dragon_iter:;
				continue;
			}
			m.deathTimer += dt;
			m.desiredSpeed = 0.0f;
			m.wantsJump = false;
			moveMobWithPhysics(m, dt, region);
			if (m.deathTimer >= 1.0f) {
				if (!m.hasDroppedExperience) {
					m.hasDroppedExperience = true;
					int xpReward = getExperienceRewardForMob(m, rng);
					if (xpReward > 0) {
						ExperienceOrb::spawnOrbs(region, m.pos, xpReward, nullptr);
					}
				}
				if (onDeathPoof) {
					onDeathPoof(m.pos, m.halfWidth(), m.height());
				}
				if ((m.type == MobType::Slime || m.type == MobType::LavaSlime) && m.slimeSize > 1) {
					int childSize = m.slimeSize / 2;
					int count = 2 + rng.nextInt(3);
					for (int sc = 0; sc < count; ++sc) {
						WorldMobEntity child;
						child.id = mNextId++;
						child.type = m.type;
						child.slimeSize = childSize;
						child.pos = m.pos + Vec3((static_cast<float>(sc % 2) - 0.5f) * 0.5f, 0.2f, (static_cast<float>(sc / 2) - 0.5f) * 0.5f);
						child.lastStuckPos = child.pos;
						child.yaw = wrapDegrees(rng.nextFloat() * 360.0f - 180.0f);
						child.headYaw = child.yaw;
						child.vel = Vec3((rng.nextFloat() - 0.5f) * 3.0f, 3.0f, (rng.nextFloat() - 0.5f) * 3.0f);
						initializeMobAI(child, &region, &child.pos);
						newbornBabies.push_back(std::move(child));
					}
				}
				mobs[i] = std::move(mobs.back());
				mobs.pop_back();
				continue;
			}
			++i;
			continue;
		}

		// Ambient vocalization (1:1 Mob::baseTick)
		m.ambientTickAccum += dt;
		while (m.ambientTickAccum >= 0.05f) {
			m.ambientTickAccum -= 0.05f;
			if (((m.ambientSoundTime++ & 15) == 0) && rng.nextInt(1000) < m.ambientSoundTime) {
				m.ambientSoundTime = m.isEquine() ? -400 : -160;
				playMobAmbientSound(m);
			}
		}

		// Fire / Lava / Sunlight burn / Drowning / SnowGolem heat (BreathableComponent 0x00b06bf9)
		m.isBurning = false;
		bool tookHazardDamage = false;
		if (m.lavaHurtCooldown > 0.0f) m.lavaHurtCooldown = std::max(0.0f, m.lavaHurtCooldown - dt);
		{
			bool lavaSub = false;
			AABB mbbLava = m.getAABB();
			float ldx = std::min(0.1f, std::max(0.0f, (mbbLava.max.x - mbbLava.min.x) * 0.25f));
			float ldy = std::min(0.4f, std::max(0.0f, (mbbLava.max.y - mbbLava.min.y) * 0.25f));
			AABB lavaProbe(mbbLava.min.x + ldx, mbbLava.min.y + ldy, mbbLava.min.z + ldx,
			               mbbLava.max.x - ldx, std::max(mbbLava.min.y + ldy + 0.01f, mbbLava.max.y - ldy), mbbLava.max.z - ldx);
			m.inLava = !isFireImmuneMobType(m.type) &&
			           checkAABBAnyLiquid(region, lavaProbe, MaterialType::Lava, lavaSub,
			                              m.pos.y + m.height() * 0.42f);
		}
		bool inLava = !isFireImmuneMobType(m.type) && m.inLava;
		bool inFire = false;
		if (!isFireImmuneMobType(m.type)) {
			AABB mbb = m.getAABB();
			int x0 = Math::floor(mbb.min.x);
			int x1 = Math::floor(mbb.max.x);
			int y0 = Math::floor(mbb.min.y);
			int y1 = Math::floor(mbb.max.y);
			int z0 = Math::floor(mbb.min.z);
			int z1 = Math::floor(mbb.max.z);
			for (int bx = x0; bx <= x1; ++bx) {
				for (int by = y0; by <= y1; ++by) {
					for (int bz = z0; bz <= z1; ++bz) {
						BlockID bid = region.getBlockID(BlockPos(bx, by, bz));
						if (Block::mFire && bid == Block::mFire->mID) inFire = true;
					}
				}
			}
		}
		if (inFire) m.onFireTicks = std::max(m.onFireTicks, 300);
		if (inLava) {
			m.onFireTicks = std::max(m.onFireTicks, 600);
			if (m.lavaHurtCooldown <= 0.0f) {
				m.lavaHurtCooldown = 0.5f;
				m.health -= 4;
				m.hurtTimer = 0.50f;
				tookHazardDamage = true;
			}
		}
		if (m.inWater) {
			if (m.onFireTicks > 0 && !inLava) {
				SoundEngine::playEntitySound("fizz", getMobEntityName(m.type),
				                             m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z, m.isBaby);
			}
			m.onFireTicks = 0;
		}

		// SnowGolem snow trail & water/rain/heat damage
		if (m.type == MobType::SnowGolem) {
			BlockPos feetBp(Math::floor(m.pos.x), Math::floor(m.pos.y + 0.05f), Math::floor(m.pos.z));
			Biome& gBiome = region.getBiome(feetBp);
			if (m.onGround && gBiome.mTemperature < 0.81f && Block::mTopSnow &&
			    region.getBlockID(feetBp) == BlockID::AIR &&
			    region.isSolidBlockingBlock(feetBp.below())) {
				region.setBlockAndData(feetBp, FullBlock(Block::mTopSnow->mID, 0), Block::UPDATE_ALL);
			}
			const BlockPos headBp(Math::floor(m.pos.x), Math::floor(m.pos.y + 1.5f), Math::floor(m.pos.z));
			const bool inRain = (region.getDimension().getId() == DimensionId::Overworld) &&
			                    region.getLevel().getLevelData().isRaining() &&
			                    !gBiome.canHaveSnowfall() &&
			                    region.canSeeSky(headBp);
			if (m.inWater || inRain || gBiome.mTemperature > 1.0f) {
				m.snowHeatTimer += dt;
				if (m.snowHeatTimer >= 1.0f) {
					m.snowHeatTimer -= 1.0f;
					m.health -= 1;
					m.hurtTimer = 0.50f;
					tookHazardDamage = true;
				}
			} else {
				m.snowHeatTimer = 0.0f;
			}
		}

		// BreathableComponent: Squid breathes water & drowns in air; Guardian/ElderGuardian/IronGolem immune to drowning; others breathe air
		m.airTickAccum += dt;
		while (m.airTickAccum >= 0.05f) {
			m.airTickAccum -= 0.05f;
			if (m.type == MobType::Guardian || m.type == MobType::ElderGuardian || m.type == MobType::IronGolem) {
				m.airSupply = 300;
			} else if (m.type == MobType::Squid) {
				if (!m.inWater) {
					--m.airSupply;
					if (m.airSupply <= -20) {
						m.airSupply = 0;
						m.health -= 2;
						m.hurtTimer = 0.50f;
						tookHazardDamage = true;
					}
				} else {
					m.airSupply = 300;
				}
			} else if (m.headInWater) {
				--m.airSupply;
				if (m.airSupply <= -20) {
					m.airSupply = 0;
					m.health -= 2;
					m.hurtTimer = 0.50f;
					tookHazardDamage = true;
				}
			} else {
				m.airSupply = 300;
			}
		}
		if (m.burnsInDaylight && sunFactor > 0.68f && !m.inWater) {
			const bool isRaining = (region.getDimension().getId() == DimensionId::Overworld) &&
			                       region.getLevel().getLevelData().isRaining();
			if (!isRaining) {
				BlockPos headPos(Math::floor(m.pos.x), Math::floor(m.pos.y + 1.5f), Math::floor(m.pos.z));
				if (region.canSeeSky(headPos)) {
					if (m.armorSlots[0].isNull()) {
						m.onFireTicks = std::max(m.onFireTicks, 160);
					} else {
						// MCPE 1.0.2.1: helmet absorbs sunlight and periodically loses durability
						short maxDmg = m.armorSlots[0].getMaxDamage();
						if (maxDmg > 0 && rng.nextFloat() < dt * 1.5f) {
							short nextAux = static_cast<short>(m.armorSlots[0].getAuxValue() + 1 + rng.nextInt(2));
							if (nextAux >= maxDmg) {
								m.armorSlots[0].setNull();
							} else {
								m.armorSlots[0].setAuxValue(nextAux);
							}
						}
					}
				}
			}
		}
		if (m.type == MobType::Blaze) {
			const BlockPos headBp(Math::floor(m.pos.x), Math::floor(m.pos.y + m.height() * 0.85f), Math::floor(m.pos.z));
			const bool inRain = (region.getDimension().getId() == DimensionId::Overworld) &&
			                    region.getLevel().getLevelData().isRaining() &&
			                    region.canSeeSky(headBp);
			if (m.inWater || inRain) {
				m.snowHeatTimer += dt;
				if (m.snowHeatTimer >= 1.0f) {
					m.snowHeatTimer -= 1.0f;
					m.health -= 1;
					m.hurtTimer = 0.50f;
					tookHazardDamage = true;
				}
			} else {
				m.snowHeatTimer = 0.0f;
			}
			m.blazeParticleAccum += dt;
			if (m.blazeParticleAccum >= 0.25f) {
				m.blazeParticleAccum = 0.0f;
				if (onSpawnMobParticle) {
					onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.6f,
					                        m.pos.y + rng.nextFloat() * m.height(),
					                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.6f), 1);
					if (rng.nextInt(3) == 0) {
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.5f,
						                        m.pos.y + m.height() * 0.6f,
						                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.5f), 0);
					}
				}
			}
		}
		if (m.type == MobType::Witch) {
			m.witchParticleAccum += dt;
			if (m.witchParticleAccum >= 0.35f) {
				m.witchParticleAccum = 0.0f;
				if (onSpawnMobParticle) {
					onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.6f,
					                        m.pos.y + m.height() * 0.8f,
					                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.6f), 2);
				}
			}
		}
		if (m.type == MobType::ZombieVillager && m.isConverting) {
			m.convertTimer -= dt;
			// zombie_villager.json block_assist: beds & iron_bars within radius 4 speed up curing
			if (rng.nextFloat() < dt * 0.2f) {
				const int bx = Math::floor(m.pos.x);
				const int by = Math::floor(m.pos.y);
				const int bz = Math::floor(m.pos.z);
				int assistCount = 0;
				for (int dx = -4; dx <= 4 && assistCount < 14; ++dx) {
					for (int dy = -4; dy <= 4 && assistCount < 14; ++dy) {
						for (int dz = -4; dz <= 4 && assistCount < 14; ++dz) {
							BlockID bid = region.getBlockID(bx + dx, by + dy, bz + dz);
							if ((Block::mBed && bid == Block::mBed->mID) ||
							    (Block::mIronFence && bid == Block::mIronFence->mID)) {
								++assistCount;
								if (rng.nextFloat() < 0.3f) {
									m.convertTimer -= 1.0f;
								}
							}
						}
					}
				}
			}
			if (rng.nextFloat() < dt * 3.0f && onSpawnMobParticle) {
				onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.6f,
				                        m.pos.y + rng.nextFloat() * m.height(),
				                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.6f), 2);
			}
			if (m.convertTimer <= 0.0f) {
				const int savedVariant = m.variant;
				const bool savedIsBaby = m.isBaby;
				m.type = MobType::Villager;
				m.isConverting = false;
				m.hasWeakness = false;
				m.activeGroups.clear();
				m.activeGroups.push_back(savedIsBaby ? "baby" : "adult");
				m.variant = savedVariant;
				m.isBaby = savedIsBaby;
				SoundEngine::playEvent("mob.zombie.unfect", m.pos.x, m.pos.y + 1.0f, m.pos.z, 1.0f, 1.0f);
				initializeMobAI(m, &region, &m.pos);
				m.variant = savedVariant;
			}
		}
		if (m.onFireTicks > 0) {
			m.isBurning = true;
			m.burnTimer += dt;
			while (m.burnTimer >= 1.0f && m.onFireTicks > 0) {
				m.burnTimer -= 1.0f;
				m.onFireTicks = std::max(0, m.onFireTicks - 20);
				m.health -= 1;
				m.hurtTimer = 0.50f;
				tookHazardDamage = true;
			}
		}
		if (m.slownessTimer > 0.0f) {
			m.slownessTimer = std::max(0.0f, m.slownessTimer - dt);
			if (m.slownessTimer <= 0.0f) m.slownessAmplifier = 0;
		}
		if (m.poisonTimer > 0.0f) {
			if (!canBeAffectedByPotion(m.type, MobEffect::POISON ? MobEffect::POISON->getId() : 19)) {
				m.poisonTimer = 0.0f;
				m.poisonTickAccum = 0.0f;
			} else {
				m.poisonTimer = std::max(0.0f, m.poisonTimer - dt);
				m.poisonTickAccum += dt;
				const float poisonInterval = std::max(0.05f, static_cast<float>(std::max(1, 25 >> m.poisonAmplifier)) * 0.05f);
				while (m.poisonTickAccum >= poisonInterval) {
					m.poisonTickAccum -= poisonInterval;
					if (m.health > 1) {
						m.health -= 1;
						m.hurtTimer = 0.50f;
						tookHazardDamage = true;
					}
				}
				if (m.poisonTimer <= 0.0f) {
					m.poisonTickAccum = 0.0f;
					m.poisonAmplifier = 0;
				}
			}
		}
		if (m.health <= 0) {
			m.isDying = true;
			m.deathTimer = 0.0f;
			m.desiredSpeed = 0.0f;
			playMobHurtOrDeathSound(m, true);
			spawnDropsForMob(m, onDropItem);
			++i;
			continue;
		} else if (tookHazardDamage) {
			playMobHurtOrDeathSound(m, false);
		}

		if (m.type == MobType::EnderMan && m.endermanNeedsTeleport) {
			m.endermanNeedsTeleport = false;
			teleportEnderman(m, region, nullptr, rng, 16, onSpawnMobParticle);
		}
		if (m.type == MobType::Shulker && m.shulkerNeedsTeleport) {
			m.shulkerNeedsTeleport = false;
			teleportShulkerSomewhere(m, region, rng, onSpawnMobParticle);
		}
		if ((m.type == MobType::Guardian || m.type == MobType::ElderGuardian) && m.guardianThornsPending) {
			m.guardianThornsPending = false;
			if (onDamagePlayer && !isCreative && allowCombat) {
				onDamagePlayer(2, Vec3::ZERO, EntityDamageCause::Thorns, true);
			}
		}

		// Soft mob-to-mob & mob-to-player separation push (Bat, Shulker, EnderDragon & ridden Horse isPushable = false)
		if (m.type != MobType::Bat && m.type != MobType::Shulker && m.type != MobType::EnderDragon && !m.riddenByPlayer) {
			AABB pushBox = m.getAABB().expanded(Vec3(0.2f, 0.0f, 0.2f));
			float tickScale = dt * 20.0f;
			for (size_t j = 0; j < mobs.size(); ++j) {
				if (i == j || mobs[j].isDying || mobs[j].type == MobType::Bat || mobs[j].type == MobType::Shulker) continue;
				const WorldMobEntity& other = mobs[j];
				if (!other.getAABB().intersects(pushBox)) continue;
				float dx = other.pos.x - m.pos.x;
				float dz = other.pos.z - m.pos.z;
				float maxAxis = std::max(std::abs(dx), std::abs(dz));
				if (maxAxis >= 0.01f) {
					float d = std::sqrt(maxAxis);
					float inv = std::min(1.0f, 1.0f / d);
					float px = (dx / d) * inv * 0.05f * 20.0f * tickScale;
					float pz = (dz / d) * inv * 0.05f * 20.0f * tickScale;
					m.vel.x -= px;
					m.vel.z -= pz;
				}
			}
			if (playerBB.intersects(pushBox)) {
				float dx = playerFeet.x - m.pos.x;
				float dz = playerFeet.z - m.pos.z;
				float maxAxis = std::max(std::abs(dx), std::abs(dz));
				if (maxAxis >= 0.01f) {
					float d = std::sqrt(maxAxis);
					float inv = std::min(1.0f, 1.0f / d);
					float px = (dx / d) * inv * 0.05f * 20.0f * tickScale;
					float pz = (dz / d) * inv * 0.05f * 20.0f * tickScale;
					m.vel.x -= px;
					m.vel.z -= pz;
				}
			}
		}

		// Bat/Ghast 3D flight & Squid 3D swim animation
		if (m.type == MobType::Ghast) {
			m.ghastWaypointTimer -= dt;
			if (m.ghastWaypointTimer <= 0.0f || (m.ghastTargetPos - m.pos).lengthSquared() < 4.0f) {
				m.ghastWaypointTimer = 2.5f + rng.nextFloat() * 2.5f;
				m.ghastTargetPos = m.pos + Vec3(static_cast<float>(rng.nextInt(33) - 16),
				                                static_cast<float>(rng.nextInt(15) - 7),
				                                static_cast<float>(rng.nextInt(33) - 16));
				if (m.ghastTargetPos.y < 12.0f) m.ghastTargetPos.y = 14.0f + rng.nextFloat() * 10.0f;
			}
			Vec3 toT = m.ghastTargetPos - m.pos;
			float hLen = std::sqrt(toT.x * toT.x + toT.z * toT.z);
			if (hLen > 0.1f) {
				m.moveDirX = toT.x / hLen;
				m.moveDirZ = toT.z / hLen;
				m.desiredSpeed = m.baseMoveSpeed * 20.0f;
			}
			Vec3 eyePos(m.pos.x, m.pos.y + 2.0f, m.pos.z);
			Vec3 toP = playerEyePos - eyePos;
			float distPlayer = toP.length();
			bool canSeeP = allowCombat && !isCreative && distPlayer < 64.0f &&
			               !region.clip(eyePos, playerEyePos, false, true, 64, false).isHit();
			if (canSeeP) {
				float pYaw = dirToMcpeYaw(toP.x, toP.z);
				m.targetBodyYaw = pYaw;
				m.targetHeadYaw = pYaw;
				m.targetHeadPitch = std::clamp(-std::atan2(toP.y, std::max(0.5f, std::sqrt(toP.x * toP.x + toP.z * toP.z))) * kRadToDeg, -38.0f, 38.0f);
				bool wasCharging = m.isCharging;
				m.chargeTimer += dt;
				m.isCharging = (m.chargeTimer >= 1.0f);
				if (!wasCharging && m.isCharging) {
					SoundEngine::playEntitySound("warn", "ghast", eyePos.x, eyePos.y, eyePos.z, false);
				}
				if (m.chargeTimer >= 2.0f) {
					m.chargeTimer = 0.0f;
					m.isCharging = false;
					if (onThrowFireball && distPlayer > 0.5f) {
						Vec3 dir = toP / distPlayer;
						onThrowFireball(eyePos + dir * 2.2f, dir, true);
					}
					SoundEngine::playEntitySound("shoot", "ghast", eyePos.x, eyePos.y, eyePos.z, false);
				}
			} else {
				m.chargeTimer = std::max(0.0f, m.chargeTimer - dt * 0.5f);
				m.isCharging = (m.chargeTimer >= 1.0f);
				m.targetHeadPitch = 0.0f;
				if (hLen > 0.1f) {
					m.targetBodyYaw = dirToMcpeYaw(m.moveDirX, m.moveDirZ);
					m.targetHeadYaw = m.targetBodyYaw;
				}
			}
		} else if (m.type == MobType::Bat) {
			BlockPos aboveBp(Math::floor(m.pos.x), Math::floor(m.pos.y + 1.05f), Math::floor(m.pos.z));
			bool ceilingSolid = region.isSolidBlockingBlock(aboveBp);
			bool playerNear = (distSq < 16.0f); // < 4m
			if (m.isResting) {
				if (!ceilingSolid || playerNear || rng.nextInt(200) == 0) {
					m.isResting = false;
					SoundEngine::playEntitySound("takeoff", "bat", m.pos.x, m.pos.y + 0.5f, m.pos.z, false);
				}
			} else {
				m.batChangeTargetTimer -= dt;
				if (m.batChangeTargetTimer <= 0.0f || (m.batTargetPos - m.pos).lengthSquared() < 1.5f) {
					m.batChangeTargetTimer = 1.5f;
					m.batTargetPos = m.pos + Vec3(static_cast<float>(rng.nextInt(15) - 7),
					                              static_cast<float>(rng.nextInt(7) - 3),
					                              static_cast<float>(rng.nextInt(15) - 7));
				}
				if (ceilingSolid && !playerNear && m.vel.y >= -0.5f && rng.nextInt(30) == 0) {
					m.isResting = true;
					m.desiredSpeed = 0.0f;
				} else {
					Vec3 toT = m.batTargetPos - m.pos;
					float hLen = std::sqrt(toT.x * toT.x + toT.z * toT.z);
					if (hLen > 0.05f) {
						m.moveDirX = toT.x / hLen;
						m.moveDirZ = toT.z / hLen;
						m.desiredSpeed = m.baseMoveSpeed * 20.0f;
						m.targetBodyYaw = dirToMcpeYaw(m.moveDirX, m.moveDirZ);
						m.targetHeadYaw = m.targetBodyYaw;
					}
				}
			}
		} else if (m.type == MobType::Squid) {
			m.oldTentacleAngle = m.tentacleAngle;
			if (m.squidInkPending) {
				m.squidInkPending = false;
				if (onSpawnMobParticle) {
					for (int ip = 0; ip < 12; ++ip) {
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.9f,
						                        m.pos.y + 0.25f + rng.nextFloat() * 0.6f,
						                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.9f), 1);
					}
				} else if (onSmoke) {
					onSmoke(m.pos, m.halfWidth(), m.height());
				}
			}
			if (m.squidFleeTimer > 0.0f) {
				m.squidFleeTimer = std::max(0.0f, m.squidFleeTimer - dt);
			}
			if (m.inWater) {
				m.squidPhase += dt * (m.squidFleeTimer > 0.0f ? 6.5f : 3.8f);
				if (m.squidPhase > kPi * 2.0f) {
					m.squidPhase -= kPi * 2.0f;
					if (m.squidFleeTimer <= 0.0f && (rng.nextInt(10) == 0 || m.squidSwimDir.lengthSquared() < 0.01f)) {
						float ang = rng.nextFloat() * kPi * 2.0f;
						m.squidSwimDir = Vec3(std::cos(ang) * 0.6f, -0.2f + rng.nextFloat() * 0.4f, std::sin(ang) * 0.6f);
					}
				}
				m.tentacleAngle = std::abs(std::sin(m.squidPhase)) * kPi * 0.25f;
				float hLen = std::sqrt(m.squidSwimDir.x * m.squidSwimDir.x + m.squidSwimDir.z * m.squidSwimDir.z);
				if (hLen > 0.01f) {
					m.moveDirX = m.squidSwimDir.x / hLen;
					m.moveDirZ = m.squidSwimDir.z / hLen;
					m.desiredSpeed = m.baseMoveSpeed * (m.squidFleeTimer > 0.0f ? 36.0f : 20.0f);
					m.targetBodyYaw = dirToMcpeYaw(m.moveDirX, m.moveDirZ);
				}
				m.xBodyRot += (-std::atan2(hLen, m.squidSwimDir.y) * kRadToDeg - m.xBodyRot) * std::min(1.0f, dt * 4.0f);
				m.zBodyRot += dt * 15.0f;
			} else {
				m.tentacleAngle = 0.0f;
				m.desiredSpeed = 0.0f;
				m.xBodyRot += (0.0f - m.xBodyRot) * std::min(1.0f, dt * 5.0f);
			}
		} else if (m.type == MobType::Shulker) {
			BlockPos sup = m.shulkerAttachPos.neighbor(m.shulkerAttachFace);
			bool inLavaBlock = region.getMaterial(m.shulkerAttachPos).isType(MaterialType::Lava);
			if (!region.isSolidBlockingBlock(sup) || inLavaBlock) {
				teleportShulkerSomewhere(m, region, rng, onSpawnMobParticle);
			}
			m.pos = Vec3(static_cast<float>(m.shulkerAttachPos.x) + 0.5f,
			             static_cast<float>(m.shulkerAttachPos.y),
			             static_cast<float>(m.shulkerAttachPos.z) + 0.5f);
			m.vel = Vec3::ZERO;
			m.desiredSpeed = 0.0f;

			Vec3 shulkerCenter(m.pos.x, m.pos.y + 0.5f, m.pos.z);
			Vec3 toP = playerEyePos - shulkerCenter;
			float distP = toP.length();
			if (!isCreative && allowCombat && distP <= 15.0f &&
			    !region.clip(shulkerCenter, playerEyePos, false, true, 16, false).isHit()) {
				m.hasTarget = true;
				m.shulkerTargetPeek = 1.0f;
				m.targetHeadYaw = dirToMcpeYaw(toP.x, toP.z);
				m.targetHeadPitch = std::clamp(-std::atan2(toP.y, std::max(0.1f, std::hypot(toP.x, toP.z))) * kRadToDeg, -40.0f, 40.0f);
			} else {
				m.hasTarget = false;
				m.targetHeadPitch = 0.0f;
				m.shulkerPeekTimer -= dt;
				if (m.shulkerPeekTimer <= 0.0f) {
					m.shulkerPeekTimer = 2.0f + rng.nextFloat() * 3.0f;
					m.shulkerTargetPeek = (m.shulkerTargetPeek > 0.1f) ? 0.0f : 0.3f;
				}
			}
			m.shulkerOldPeek = m.shulkerPeek;
			if (m.shulkerPeek < m.shulkerTargetPeek) {
				m.shulkerPeek = std::min(m.shulkerTargetPeek, m.shulkerPeek + 2.5f * dt);
			} else if (m.shulkerPeek > m.shulkerTargetPeek) {
				m.shulkerPeek = std::max(m.shulkerTargetPeek, m.shulkerPeek - 2.5f * dt);
			}
			if (m.shulkerOldPeek <= 0.01f && m.shulkerPeek > 0.01f) {
				SoundEngine::playEntitySound("shulker.open", "shulker", shulkerCenter.x, shulkerCenter.y, shulkerCenter.z, false);
			} else if (m.shulkerOldPeek > 0.01f && m.shulkerPeek <= 0.01f) {
				SoundEngine::playEntitySound("shulker.close", "shulker", shulkerCenter.x, shulkerCenter.y, shulkerCenter.z, false);
			}
			if (m.hasTarget && m.shulkerPeek >= 0.85f) {
				m.shulkerShootTimer -= dt;
				if (m.shulkerShootTimer <= 0.0f) {
					m.shulkerShootTimer = 1.0f + rng.nextFloat() * 2.0f;
					if (onShootShulkerBullet) {
						int initAxis = 1;
						if (m.shulkerAttachFace == Facing::NORTH || m.shulkerAttachFace == Facing::SOUTH) initAxis = 2;
						else if (m.shulkerAttachFace == Facing::WEST || m.shulkerAttachFace == Facing::EAST) initAxis = 0;
						onShootShulkerBullet(shulkerCenter, initAxis, true, playerEyePos, -1);
					}
					SoundEngine::playEntitySound("shoot", "shulker", shulkerCenter.x, shulkerCenter.y, shulkerCenter.z, false);
				}
			}
		} else if (m.type == MobType::Guardian || m.type == MobType::ElderGuardian) {
			const bool isElder = (m.type == MobType::ElderGuardian);
			const Vec3 gEye(m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z);

			if (!isElder) {
				if (m.guardianPassiveTimer > 0.0f) {
					m.guardianPassiveTimer = std::max(0.0f, m.guardianPassiveTimer - dt);
				} else if (!isCreative && allowCombat && (playerEyePos - gEye).lengthSquared() < 9.0f) {
					m.guardianPassiveTimer = 1.0f + rng.nextFloat() * 2.0f;
					m.guardianLaserActive = false;
					m.guardianAttackTicks = 0;
				}
			}

			if (!m.inWater && m.onGround) {
				m.aiTimer -= dt;
				if (m.aiTimer <= 0.0f) {
					m.aiTimer = 0.5f + rng.nextFloat() * 0.7f;
					m.vel.y = 8.0f;
					m.vel.x = (rng.nextFloat() * 2.0f - 1.0f) * 4.0f;
					m.vel.z = (rng.nextFloat() * 2.0f - 1.0f) * 4.0f;
					m.onGround = false;
					SoundEngine::playEntitySound("guardian.flop", "guardian", gEye.x, gEye.y, gEye.z, false);
				}
				m.guardianMoving = false;
				m.guardianTailSpeed = 0.05f;
				m.guardianSpikesAnim = std::min(1.0f, m.guardianSpikesAnim + dt * 4.0f);
			} else if (m.inWater) {
				if (!isElder && m.guardianPassiveTimer > 0.0f && (playerEyePos - gEye).lengthSquared() < 64.0f) {
					Vec3 away = gEye - playerEyePos;
					float awayLen = away.length();
					if (awayLen > 0.05f) {
						Vec3 awayDir = away / awayLen;
						m.moveDirX = awayDir.x;
						m.moveDirZ = awayDir.z;
						m.desiredSpeed = m.baseMoveSpeed * 20.0f;
						m.vel += awayDir * (m.baseMoveSpeed * 8.0f * dt);
						m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(awayDir.x, awayDir.z);
						m.guardianMoving = true;
						m.guardianTailSpeed = 1.0f;
						m.guardianSpikesAnim = std::max(0.0f, m.guardianSpikesAnim - dt * 4.0f);
						if (rng.nextFloat() < dt * 4.0f && onSpawnMobParticle) {
							onSpawnMobParticle(gEye + Vec3((rng.nextFloat() - 0.5f) * 0.6f, (rng.nextFloat() - 0.5f) * 0.6f, (rng.nextFloat() - 0.5f) * 0.6f), 5);
						}
					}
				} else {
					m.aiTimer -= dt;
					if (m.aiTimer <= 0.0f || (m.batTargetPos - m.pos).lengthSquared() < 2.25f) {
						m.aiTimer = 2.0f + rng.nextFloat() * 3.0f;
						Vec3 cand = m.pos + Vec3(static_cast<float>(rng.nextInt(13) - 6),
						                         static_cast<float>(rng.nextInt(7) - 3),
						                         static_cast<float>(rng.nextInt(13) - 6));
						BlockPos candBp(Math::floor(cand.x), Math::floor(cand.y), Math::floor(cand.z));
						if (region.getMaterial(candBp).isLiquid()) {
							m.batTargetPos = cand;
						} else {
							m.batTargetPos = m.pos;
						}
					}
					Vec3 swimDelta = m.batTargetPos - m.pos;
					float swimDist = swimDelta.length();
					if (!m.guardianLaserActive && swimDist > 1.0f) {
						Vec3 swimDir = swimDelta / swimDist;
						m.moveDirX = swimDir.x;
						m.moveDirZ = swimDir.z;
						m.desiredSpeed = m.baseMoveSpeed * 20.0f;
						m.vel += swimDir * (m.baseMoveSpeed * 8.0f * dt);
						m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(swimDir.x, swimDir.z);
						m.guardianMoving = true;
						m.guardianTailSpeed = 1.0f;
						m.guardianSpikesAnim = std::max(0.0f, m.guardianSpikesAnim - dt * 4.0f);
						if (rng.nextFloat() < dt * 4.0f && onSpawnMobParticle) {
							onSpawnMobParticle(gEye + Vec3((rng.nextFloat() - 0.5f) * 0.6f, (rng.nextFloat() - 0.5f) * 0.6f, (rng.nextFloat() - 0.5f) * 0.6f), 5);
						}
					} else {
						m.desiredSpeed = 0.0f;
						m.guardianMoving = false;
						m.guardianTailSpeed = 0.05f;
						m.guardianSpikesAnim = std::min(1.0f, m.guardianSpikesAnim + dt * 4.0f);
					}
				}
			} else {
				m.desiredSpeed = 0.0f;
				m.guardianMoving = false;
				m.guardianTailSpeed = 0.05f;
			}
			m.guardianTailAnim += m.guardianTailSpeed * dt * 20.0f * 0.25f;

			m.aiTickAccum += dt;
			while (m.aiTickAccum >= 0.05f) {
				m.aiTickAccum -= 0.05f;
				if (isElder) {
					--m.elderCurseCooldown;
					if (m.elderCurseCooldown <= 0) {
						m.elderCurseCooldown = 1200;
						if (!isCreative && allowCombat && (playerFeet - m.pos).lengthSquared() < 2500.0f) {
							if (onApplyPlayerEffect && MobEffect::DIG_SLOWDOWN) {
								onApplyPlayerEffect(MobEffect::DIG_SLOWDOWN->getId(), 6000, 2);
							}
							SoundEngine::playEntitySound("curse", "elderguardian", playerEyePos.x, playerEyePos.y, playerEyePos.z, false);
							if (onElderCurse) onElderCurse();
						}
					}
				}

				if (!isElder && m.guardianPassiveTimer > 0.0f) {
					m.guardianLaserActive = false;
					m.guardianAttackTicks = 0;
					continue;
				}

				if (m.guardianLaserCooldown > 0) {
					--m.guardianLaserCooldown;
					m.guardianLaserActive = false;
					m.guardianAttackTicks = 0;
					continue;
				}

				Vec3 targetPos = playerEyePos;
				int targetMob = -1;
				float bestDistSq = 256.0f; // 16m^2
				bool hasCand = (!isCreative && allowCombat && (playerEyePos - gEye).lengthSquared() <= 256.0f);
				if (hasCand) {
					bestDistSq = (playerEyePos - gEye).lengthSquared();
				}
				if (!hasCand) {
					for (const auto& peer : mobs) {
						if (peer.isDying || peer.type != MobType::Squid) continue;
						Vec3 sCenter(peer.pos.x, peer.pos.y + peer.height() * 0.5f, peer.pos.z);
						float ds = (sCenter - gEye).lengthSquared();
						if (ds <= bestDistSq) {
							bestDistSq = ds;
							targetPos = sCenter;
							targetMob = peer.id;
							hasCand = true;
						}
					}
				}

				if (hasCand && !region.clip(gEye, targetPos, false, true, 30, false).isHit()) {
					m.guardianLaserActive = true;
					m.guardianLaserTarget = targetPos;
					m.guardianLaserTargetMobId = targetMob;
					m.hasTarget = true;
					m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(targetPos.x - m.pos.x, targetPos.z - m.pos.z);
					++m.guardianAttackTicks;
					const int duration = isElder ? 60 : 80;
					if (m.guardianAttackTicks >= duration) {
						const int attackDmg = isElder ? 8 : 6;
						if (targetMob < 0) {
							if (onDamagePlayer) {
								onDamagePlayer(1, Vec3::ZERO, EntityDamageCause::Magic, true);
								onDamagePlayer(attackDmg, Vec3::ZERO, EntityDamageCause::EntityAttack, true);
							}
						} else {
							pendingMobHits.push_back({ targetMob, attackDmg + 1, Vec3::ZERO, false, m.id });
						}
						m.guardianAttackTicks = 0;
						m.guardianLaserCooldown = 20;
						m.guardianLaserActive = false;
					}
				} else {
					m.guardianLaserActive = false;
					m.guardianAttackTicks = 0;
				}
			}
		} else if (m.type == MobType::WitherBoss) {
			m.aiTickAccum += dt;
			while (m.aiTickAccum >= 0.05f) {
				m.aiTickAccum -= 0.05f;
				if (m.witherInvulnTicks > 0) {
					--m.witherInvulnTicks;
					m.vel = Vec3(0.0f, 0.3f, 0.0f);
					if (onSpawnMobParticle && (m.witherInvulnTicks & 1) == 0) {
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 1.5f, m.pos.y + rng.nextFloat() * 3.0f, m.pos.z + (rng.nextFloat() - 0.5f) * 1.5f), 1);
						onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 1.5f, m.pos.y + rng.nextFloat() * 3.0f, m.pos.z + (rng.nextFloat() - 0.5f) * 1.5f), 2);
					}
					if (m.witherInvulnTicks == 0) {
						if (onExplosion) onExplosion(m.pos + Vec3(0.0f, 1.5f, 0.0f), 7.0f);
						SoundEngine::playEntitySound("spawn", "wither", m.pos.x, m.pos.y + 1.5f, m.pos.z, false);
					}
					continue;
				}

				++m.witherRegenTicks;
				if (m.witherRegenTicks >= 20) {
					m.witherRegenTicks = 0;
					if (m.health < m.maxHealth) ++m.health;
				}

				if (m.witherPhase == 1 && m.health <= m.maxHealth / 2) {
					m.witherPhase = 2;
					m.isPowered = true;
					if (onExplosion) onExplosion(m.pos + Vec3(0.0f, 1.5f, 0.0f), 7.0f);
					if (difficulty >= 2 && !m.witherSummonedSkeletons) {
						m.witherSummonedSkeletons = true;
						for (int sk = 0; sk < 3; ++sk) {
							float ang = static_cast<float>(sk) * (2.0f * kPi / 3.0f);
							WorldMobEntity ws;
							ws.id = mNextId++;
							ws.type = MobType::WitherSkeleton;
							ws.pos = m.pos + Vec3(std::cos(ang) * 3.0f, 0.0f, std::sin(ang) * 3.0f);
							ws.lastStuckPos = ws.pos;
							ws.yaw = wrapDegrees(rng.nextFloat() * 360.0f);
							ws.headYaw = ws.yaw;
							ws.health = ws.maxHealth = 20;
							initializeMobAI(ws, &region, &ws.pos);
							newbornBabies.push_back(std::move(ws));
						}
					}
				}

				if (m.witherDestroyBlocksTimer > 0) {
					--m.witherDestroyBlocksTimer;
					if ((m.witherDestroyBlocksTimer % 5) == 0) {
						int wx = Math::floor(m.pos.x), wy = Math::floor(m.pos.y), wz = Math::floor(m.pos.z);
						for (int ox = -1; ox <= 1; ++ox) {
							for (int oy = 0; oy <= 3; ++oy) {
								for (int oz = -1; oz <= 1; ++oz) {
									BlockPos bp(wx + ox, wy + oy, wz + oz);
									BlockID bid = region.getBlockID(bp);
									if (bid > 0 && isWitherDestructible(Block::mBlocks[bid])) {
										region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
									}
								}
							}
						}
					}
				}

				// Find main target (player or nearest non-undead mob in 70m)
				Vec3 mainTarget = playerEyePos;
				bool hasTarget = (!isCreative && allowCombat && (playerEyePos - m.pos).lengthSquared() <= 4900.0f);
				if (!hasTarget) {
					float bestSq = 4900.0f;
					for (const auto& peer : mobs) {
						if (peer.isDying || peer.id == m.id || peer.type == MobType::WitherBoss || peer.type == MobType::EnderDragon) continue;
						EntityType pet = mobTypeToEntityType(peer.type);
						if (EntityClassTree::isTypeInstanceOf(pet, EntityType::UndeadMob)) continue;
						float ds = (peer.pos - m.pos).lengthSquared();
						if (ds <= bestSq) {
							bestSq = ds;
							mainTarget = peer.pos + Vec3(0.0f, peer.height() * 0.5f, 0.0f);
							hasTarget = true;
						}
					}
				}

				// Flight hover / Phase 2 dash
				if (hasTarget) {
					Vec3 hoverGoal = mainTarget + Vec3(0.0f, (m.witherPhase == 2) ? 3.0f : 7.5f, 0.0f);
					Vec3 toGoal = hoverGoal - m.pos;
					float gd = toGoal.length();
					if (m.witherPhase == 2) {
						--m.witherDashCooldown;
						if (m.witherDashCooldown <= 0) {
							m.witherDashCooldown = 100 + rng.nextInt(41);
							if (gd > 1.0f) {
								m.vel = (toGoal / gd) * 16.0f;
							}
						}
						if (m.witherDashCooldown > 80) {
							int wx = Math::floor(m.pos.x), wy = Math::floor(m.pos.y), wz = Math::floor(m.pos.z);
							for (int ox = -1; ox <= 1; ++ox) {
								for (int oy = 0; oy <= 3; ++oy) {
									for (int oz = -1; oz <= 1; ++oz) {
										BlockPos bp(wx + ox, wy + oy, wz + oz);
										BlockID bid = region.getBlockID(bp);
										if (bid > 0 && isWitherDestructible(Block::mBlocks[bid])) {
											region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
										}
									}
								}
							}
						}
					}
					if (gd > 8.0f) {
						Vec3 dir = toGoal / gd;
						m.vel.x += (dir.x * 8.0f - m.vel.x) * 0.15f;
						m.vel.y += (dir.y * 6.0f - m.vel.y) * 0.15f;
						m.vel.z += (dir.z * 8.0f - m.vel.z) * 0.15f;
					} else {
						m.vel.y += (toGoal.y * 3.0f - m.vel.y) * 0.12f;
					}
					m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(mainTarget.x - m.pos.x, mainTarget.z - m.pos.z);
					m.targetHeadPitch = std::clamp(-std::atan2(mainTarget.y - (m.pos.y + 2.5f), std::max(0.5f, std::hypot(mainTarget.x - m.pos.x, mainTarget.z - m.pos.z))) * kRadToDeg, -40.0f, 40.0f);
				} else {
					m.targetHeadPitch = 0.0f;
					m.vel.x *= 0.9f;
					m.vel.z *= 0.9f;
					m.vel.y += (std::sin(m.age * 2.0f) * 1.2f - m.vel.y) * 0.1f;
				}

				// 3 heads firing WitherSkull
				for (int h = 0; h < 3; ++h) {
					--m.witherHeadCooldown[h];
					if (m.witherHeadCooldown[h] <= 0 && hasTarget) {
						m.witherHeadCooldown[h] = (h == 0) ? 40 : (20 + rng.nextInt(21));
						Vec3 aimPos = mainTarget;
						if (h > 0) {
							for (const auto& peer : mobs) {
								if (peer.isDying || peer.id == m.id || peer.type == MobType::WitherBoss || peer.type == MobType::EnderDragon) continue;
								EntityType pet = mobTypeToEntityType(peer.type);
								if (EntityClassTree::isTypeInstanceOf(pet, EntityType::UndeadMob)) continue;
								if ((peer.pos - m.pos).lengthSquared() <= 900.0f && rng.nextInt(2) == 0) {
									aimPos = peer.pos + Vec3(0.0f, peer.height() * 0.5f, 0.0f);
									break;
								}
							}
						}
						const float yRad = m.yaw * kDegToRad;
						const float rX = -std::cos(yRad), rZ = -std::sin(yRad);
						const float sideOff = (h == 0) ? 0.0f : (h == 1 ? -1.1f : 1.1f);
						const Vec3 headOrigin(m.pos.x + rX * sideOff, m.pos.y + (h == 0 ? 2.5f : 2.25f), m.pos.z + rZ * sideOff);
						if (h > 0) {
							m.witherHeadYaw[h - 1] = dirToMcpeYaw(aimPos.x - headOrigin.x, aimPos.z - headOrigin.z);
							m.witherHeadPitch[h - 1] = std::clamp(-std::atan2(aimPos.y - headOrigin.y, std::max(0.5f, std::hypot(aimPos.x - headOrigin.x, aimPos.z - headOrigin.z))) * kRadToDeg, -40.0f, 40.0f);
						}
						Vec3 sDir = aimPos - headOrigin;
						if (sDir.lengthSquared() > 0.01f) {
							const bool dangerous = (m.witherMissedShots[h] >= 3 || rng.nextInt(100) == 0);
							m.witherMissedShots[h] = dangerous ? 0 : (m.witherMissedShots[h] + 1);
							if (onShootWitherSkull) onShootWitherSkull(headOrigin, sDir.normalized(), dangerous);
							SoundEngine::playEvent("mob.wither.shoot", headOrigin.x, headOrigin.y, headOrigin.z, 3.0f, 1.0f);
						}
					}
				}
			}
		} else if (m.type == MobType::EnderDragon) {
			m.dragonOldFlapTime = m.dragonFlapTime;
			m.dragonFlapTime += dt * ((m.dragonPhase == 4 || m.dragonPhase == 5) ? 0.35f : 0.70f);
			m.aiTickAccum += dt;
			while (m.aiTickAccum >= 0.05f) {
				m.aiTickAccum -= 0.05f;
				if (!m.dragonHistoryInit) {
					m.dragonHistoryInit = true;
					for (int hi = 0; hi < 64; ++hi) {
						m.dragonPosHistory[hi] = m.pos;
						m.dragonYawHistory[hi] = m.yaw;
					}
				}
				m.dragonHistoryIdx = (m.dragonHistoryIdx + 1) & 63;
				m.dragonPosHistory[m.dragonHistoryIdx] = m.pos;
				m.dragonYawHistory[m.dragonHistoryIdx] = m.yaw;

				// MCPE 1.0.2.1 EnderDragon::checkCrystals (0x00b8ae08):
				// - Maintain mNearestCrystal if still alive & within HEAL_DISTANCE (32.0f)
				// - Heal +1 HP every 10 ticks while tethered
				// - Re-scan for nearest crystal within 32.0f if none or with 1/10 chance per tick
				if (endCrystalPositions && !endCrystalPositions->empty()) {
					if (m.dragonHasHealBeam) {
						bool foundExisting = false;
						for (size_t ci = 0; ci < endCrystalPositions->size(); ++ci) {
							const Vec3& cp = (*endCrystalPositions)[ci];
							if ((cp - m.dragonHealCrystalPos).lengthSquared() <= 2.25f &&
							    (cp - m.pos).lengthSquared() <= 32.0f * 32.0f) {
								m.dragonHealCrystalIdx = static_cast<int>(ci);
								m.dragonHealCrystalPos = cp;
								foundExisting = true;
								break;
							}
						}
						if (!foundExisting) {
							m.dragonHasHealBeam = false;
						}
					}

					if (m.dragonHasHealBeam) {
						++m.dragonHealTicks;
						if (m.dragonHealTicks >= 10) {
							m.dragonHealTicks = 0;
							if (m.health < m.maxHealth) ++m.health;
						}
					}

					if (!m.dragonHasHealBeam || (std::rand() % 10) == 0) {
						float bestCSq = 32.0f * 32.0f;
						int bestCIdx = -1;
						Vec3 bestCPos = Vec3::ZERO;
						for (size_t ci = 0; ci < endCrystalPositions->size(); ++ci) {
							float ds = ((*endCrystalPositions)[ci] - m.pos).lengthSquared();
							if (ds < bestCSq) {
								bestCSq = ds;
								bestCIdx = static_cast<int>(ci);
								bestCPos = (*endCrystalPositions)[ci];
							}
						}
						if (bestCIdx >= 0) {
							m.dragonHasHealBeam = true;
							m.dragonHealCrystalIdx = bestCIdx;
							m.dragonHealCrystalPos = bestCPos;
						} else {
							m.dragonHasHealBeam = false;
						}
					}
				} else {
					m.dragonHasHealBeam = false;
				}

				// checkWalls: break destructible blocks in dragon flight box
				{
					const int minBx = Math::floor(m.pos.x - 3.5f), maxBx = Math::floor(m.pos.x + 3.5f);
					const int minBy = Math::floor(m.pos.y),        maxBy = Math::floor(m.pos.y + 4.0f);
					const int minBz = Math::floor(m.pos.z - 3.5f), maxBz = Math::floor(m.pos.z + 3.5f);
					for (int bx = minBx; bx <= maxBx; ++bx) {
						for (int by = minBy; by <= maxBy; ++by) {
							for (int bz = minBz; bz <= maxBz; ++bz) {
								BlockPos bp(bx, by, bz);
								BlockID bid = region.getBlockID(bp);
								if (bid > 0 && isDragonDestructible(Block::mBlocks[bid])) {
									region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
								}
							}
						}
					}
				}

				++m.dragonPhaseTicks;
				const float pDist = (playerEyePos - m.pos).length();
				const bool playerInRange = (!isCreative && allowCombat && pDist <= 150.0f);
				const Vec3 podiumCenter(0.5f, 65.0f, 0.5f);

				switch (m.dragonPhase) {
				case 0: { // HoldingPattern
					m.dragonOrbitAngle += (m.dragonClockwise ? 1.0f : -1.0f) * 0.025f;
					m.dragonTargetPos = Vec3(std::cos(m.dragonOrbitAngle) * 42.0f, 82.0f + std::sin(m.dragonOrbitAngle * 2.0f) * 6.0f, std::sin(m.dragonOrbitAngle) * 42.0f);
					if (m.dragonPhaseTicks >= 140) {
						m.dragonPhaseTicks = 0;
						const int crystalCount = endCrystalPositions ? static_cast<int>(endCrystalPositions->size()) : 0;
						if (crystalCount <= 2 || rng.nextInt(4) == 0) {
							m.dragonPhase = 2; // LandingApproach
						} else if (playerInRange) {
							m.dragonPhase = 1; // StrafePlayer
						}
					}
					break;
				}
				case 1: { // StrafePlayer
					if (!playerInRange) {
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
						break;
					}
					m.dragonTargetPos = playerEyePos + Vec3(0.0f, 12.0f, 0.0f);
					if (m.dragonPhaseTicks == 20) {
						const float yawRad = m.yaw * kDegToRad;
						const Vec3 headPos = m.pos + Vec3(-std::sin(yawRad), 0.0f, std::cos(yawRad)) * 4.5f + Vec3(0.0f, 1.0f, 0.0f);
						Vec3 fDir = playerEyePos - headPos;
						if (fDir.lengthSquared() > 0.01f && onShootDragonFireball) {
							onShootDragonFireball(headPos, fDir.normalized());
						}
					}
					if (m.dragonPhaseTicks >= 45) {
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
					}
					break;
				}
				case 2: { // LandingApproach
					m.dragonTargetPos = podiumCenter + Vec3(0.0f, 6.0f, 0.0f);
					if ((m.pos - m.dragonTargetPos).lengthSquared() < 36.0f || m.dragonPhaseTicks >= 160) {
						m.dragonPhase = 3;
						m.dragonPhaseTicks = 0;
					}
					break;
				}
				case 3: { // Landing
					m.dragonTargetPos = podiumCenter;
					if ((m.pos - podiumCenter).lengthSquared() < 9.0f || m.dragonPhaseTicks >= 80) {
						m.pos = podiumCenter;
						m.vel = Vec3::ZERO;
						m.dragonPhase = 4;
						m.dragonPhaseTicks = 0;
						m.dragonSittingDamage = 0;
						m.dragonFlameCount = 0;
					}
					break;
				}
				case 4: { // SittingScanning
					m.vel = Vec3::ZERO;
					m.dragonTargetPos = podiumCenter;
					if (playerInRange) {
						m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(playerEyePos.x - m.pos.x, playerEyePos.z - m.pos.z);
						if (pDist < 20.0f && m.dragonFlameCount < 4) {
							m.dragonPhase = 5;
							m.dragonPhaseTicks = 0;
							break;
						}
					}
					if (m.dragonPhaseTicks >= 100) {
						m.dragonPhase = (playerInRange && pDist < 150.0f) ? 7 : 6;
						m.dragonPhaseTicks = 0;
					}
					break;
				}
				case 5: { // SittingFlaming (WARMUP 10t, ROAR 40t, FLAME 200t, max 4)
					m.vel = Vec3::ZERO;
					m.dragonTargetPos = podiumCenter;
					if (playerInRange) {
						m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(playerEyePos.x - m.pos.x, playerEyePos.z - m.pos.z);
					}
					if (m.dragonPhaseTicks == 10) {
						SoundEngine::playEntitySound("growl", "enderdragon", m.pos.x, m.pos.y + 2.0f, m.pos.z, false);
					}
					if (m.dragonPhaseTicks >= 10 && m.dragonPhaseTicks <= 90) {
						const float yawRad = m.yaw * kDegToRad;
						const Vec3 breathPos = m.pos + Vec3(-std::sin(yawRad), 0.0f, std::cos(yawRad)) * 5.0f;
						if (onSpawnMobParticle) {
							for (int p = 0; p < 8; ++p) {
								onSpawnMobParticle(breathPos + Vec3((rng.nextFloat() - 0.5f) * 3.0f, rng.nextFloat() * 1.5f, (rng.nextFloat() - 0.5f) * 3.0f), 6);
							}
						}
						if (m.dragonPhaseTicks == 20 && onSpawnDragonBreath) {
							onSpawnDragonBreath(breathPos, 5.0f, 10.0f);
						}
					}
					if (m.dragonPhaseTicks >= 100) {
						++m.dragonFlameCount;
						m.dragonPhase = (m.dragonFlameCount >= 4) ? 6 : 4;
						m.dragonPhaseTicks = 0;
					}
					break;
				}
				case 6: { // Takeoff
					m.dragonTargetPos = Vec3(std::cos(m.dragonOrbitAngle) * 42.0f, 84.0f, std::sin(m.dragonOrbitAngle) * 42.0f);
					if (m.dragonPhaseTicks >= 40) {
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
						m.dragonSittingDamage = 0;
						m.dragonFlameCount = 0;
					}
					break;
				}
				case 7: { // ChargePlayer
					if (!playerInRange) {
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
						break;
					}
					m.dragonTargetPos = playerEyePos;
					if (pDist < 5.5f && onDamagePlayer) {
						Vec3 kd = playerEyePos - m.pos;
						kd.y = 0.0f;
						float kl = kd.length();
						Vec3 kDir = (kl > 0.01f) ? (kd / kl * 3.0f) : Vec3(1.0f, 0.0f, 0.0f);
						onDamagePlayer(10, kDir, EntityDamageCause::EntityAttack, true);
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
					} else if (m.dragonPhaseTicks >= 100) {
						m.dragonPhase = 0;
						m.dragonPhaseTicks = 0;
					}
					break;
				}
				default:
					m.dragonPhase = 0;
					break;
				}

				if (m.dragonPhase != 4 && m.dragonPhase != 5) {
					Vec3 toT = m.dragonTargetPos - m.pos;
					float td = toT.length();
					if (td > 0.25f) {
						const float flySpd = (m.dragonPhase == 7) ? 22.0f : 14.0f;
						Vec3 desiredVel = (toT / td) * flySpd;
						m.vel += (desiredVel - m.vel) * 0.12f;
						m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(toT.x, toT.z);
					}
				}
			}
		}

		// Player riding control (Pig with CarrotOnAStick; tamed+saddled Equine with WASD+Space; untamed Equine bucking)
		if (m.riddenByPlayer) {
			if (m.isEquine() && m.inWater &&
			    region.getMaterial(Math::floor(m.pos.x), Math::floor(m.pos.y + 1.0f), Math::floor(m.pos.z)).isLiquid()) {
				// MCPE 1.0.2.1: equines dismount rider in water >= 2 blocks deep
				m.riddenByPlayer = false;
			}
		}
		if (m.riddenByPlayer) {
			if (m.isEquine() && !m.isTamed) {
				m.buckTimer += dt;
				m.isStanding = (m.buckTimer > 1.2f);
				if (m.buckTimer >= 2.0f) {
					m.buckTimer = 0.0f;
					if (rng.nextInt(100) < m.horseTameCounter) {
						m.isStanding = false;
						m.isTamed = true;
						triggerMobEvent(m, "minecraft:on_tame", rng);
						if (onHearts) onHearts(m.pos, m.halfWidth(), m.height(), 7);
					} else {
						m.horseTameCounter = std::min(100, m.horseTameCounter + 5);
						m.equineMouthAnim = 1.0f;
						m.isStanding = true;
						SoundEngine::playEntitySound("mad", getMobEntityName(m.type), m.pos.x, m.pos.y + 1.0f, m.pos.z, false);
						if (onSmoke) onSmoke(m.pos, m.halfWidth(), m.height());
						m.vel.y = std::max(m.vel.y, 7.0f);
						m.riddenByPlayer = false;
					}
				}
			} else if ((m.type == MobType::Pig && m.isSaddled && playerHeld && !playerHeld->isNull() &&
			            Item::mCarrotOnAStick && playerHeld->getItem() == Item::mCarrotOnAStick) ||
			           (m.isEquine() && m.isTamed && m.isSaddled)) {
				if (m.pigBoostTimer > 0.0f) {
					m.pigBoostTimer = std::max(0.0f, m.pigBoostTimer - dt);
				}
				float yawRad = (riderYawDeg) * kDegToRad;
				float fwdX = std::cos(yawRad);
				float fwdZ = std::sin(yawRad);
				float rightX = -fwdZ;
				float rightZ = fwdX;
				float effFwd = (m.isEquine() && riderForward < 0.0f) ? (riderForward * 0.25f) : riderForward;
				float effStrafe = m.isEquine() ? (riderStrafe * 0.5f) : riderStrafe;
				float dirX = fwdX * effFwd + rightX * effStrafe;
				float dirZ = fwdZ * effFwd + rightZ * effStrafe;
				float dLen = std::sqrt(dirX * dirX + dirZ * dirZ);
				if (m.type == MobType::Pig && m.pigBoostTimer > 0.0f) {
					m.moveDirX = fwdX;
					m.moveDirZ = fwdZ;
					m.desiredSpeed = m.baseMoveSpeed * 20.0f * 1.85f;
					m.targetBodyYaw = dirToMcpeYaw(fwdX, fwdZ);
					m.targetHeadYaw = m.targetBodyYaw;
				} else if (dLen > 0.05f) {
					m.moveDirX = dirX / dLen;
					m.moveDirZ = dirZ / dLen;
					if (m.isEquine()) {
						// Compensate ground drag (0.546) so stationary speed = 43.0 * baseMoveSpeed (4.84..14.5 m/s)
						m.desiredSpeed = m.baseMoveSpeed * (43.0f / 0.546f) * std::min(1.0f, dLen);
						m.targetBodyYaw = dirToMcpeYaw(fwdX, fwdZ);
						m.targetHeadYaw = m.targetBodyYaw;
					} else {
						m.desiredSpeed = m.baseMoveSpeed * 20.0f * 1.15f;
						m.targetBodyYaw = dirToMcpeYaw(m.moveDirX, m.moveDirZ);
						m.targetHeadYaw = m.targetBodyYaw;
					}
				} else {
					m.desiredSpeed = 0.0f;
					m.targetBodyYaw = dirToMcpeYaw(fwdX, fwdZ);
					m.targetHeadYaw = m.targetBodyYaw;
				}
				if (riderJumpScale > 0.0f && m.onGround && m.isEquine()) {
					m.vel.y = m.jumpStrength * riderJumpScale * 20.0f;
					m.onGround = false;
					m.isStanding = true;
					SoundEngine::playEntitySound("jump", getMobEntityName(m.type), m.pos.x, m.pos.y, m.pos.z, false);
				} else if (m.onGround) {
					m.isStanding = false;
				}
			}
		} else {
			m.buckTimer = 0.0f;
		}

		// AI (GoalSelector + PathNavigation 20 Hz tick, exact to MCPE 1.0.2.1 Mob::aiStep)
		if (!m.goalSelector) {
			initializeMobAI(m, &region, &m.pos);
		}

		const bool allowAIWhileRidden = (m.isEquine() && (!m.isTamed || !m.isSaddled));
		if (m.type != MobType::Bat && m.type != MobType::Squid && m.type != MobType::Ghast &&
		    m.type != MobType::Shulker && m.type != MobType::Guardian && m.type != MobType::ElderGuardian &&
		    m.type != MobType::WitherBoss && m.type != MobType::EnderDragon &&
		    (!m.riddenByPlayer || allowAIWhileRidden)) {
			std::vector<MobPeerSnapshot> peerSnapshots;
			peerSnapshots.reserve(mobs.size());
			for (const auto& pm : mobs) {
				MobPeerSnapshot snap;
				snap.id = pm.id;
				snap.entityType = mobTypeToEntityType(pm.type);
				if (pm.aiContext) snap.families = pm.aiContext->typeFamilies;
				snap.pos = pm.pos;
				snap.halfWidth = pm.halfWidth();
				snap.height = pm.height();
				snap.isBaby = pm.isBaby;
				snap.isDying = pm.isDying;
				snap.inLove = (pm.inLoveTimer > 0.0f);
				snap.isTamed = pm.isTamed;
				snap.hasTarget = pm.hasTarget;
				snap.isHostile = pm.isHostile();
				peerSnapshots.push_back(std::move(snap));
			}

			bool explodedAndRemoved = false;
			m.aiTickAccum += dt;
			while (m.aiTickAccum >= 0.05f) {
				m.aiTickAccum -= 0.05f;
				if (m.hurtByPlayerTicks > 0) --m.hurtByPlayerTicks;

				MobAIContext& ctx = *m.aiContext;
				ctx.region = &region;
				ctx.nav = m.navigation.get();
				ctx.rng = &rng;
				ctx.selfId = m.id;
				ctx.selfIndex = static_cast<int>(i);
				ctx.entityType = mobTypeToEntityType(m.type);
				ctx.pos = m.pos;
				ctx.vel = m.vel;
				ctx.bodyYaw = m.yaw;
				ctx.headYaw = m.headYaw;
				ctx.halfWidth = m.halfWidth();
				ctx.height = m.height();
				{
					const float slowScale = (m.slownessTimer > 0.0f)
						? std::max(0.1f, 1.0f - 0.15f * static_cast<float>(m.slownessAmplifier + 1))
						: 1.0f;
					ctx.baseMoveSpeed = m.baseMoveSpeed * slowScale;
				}
				ctx.attackDamage = m.attackDamage;
				ctx.onGround = m.onGround;
				ctx.inWater = m.inWater;
				ctx.inLava = m.inLava;
				ctx.isBaby = m.isBaby;
				ctx.isSheared = m.isSheared;
				ctx.isTamed = m.isTamed;
				ctx.isSitting = m.isSitting;
				ctx.isAngry = m.isAngry;
				ctx.isCreatedByPlayer = m.isCreatedByPlayer;
				ctx.hasPlayerRider = m.riddenByPlayer;
				ctx.burnsInDaylight = m.burnsInDaylight;
				ctx.onFire = (m.isBurning || m.onFireTicks > 0);
				ctx.panicTimer = m.panicTimer;
				ctx.inLoveTimer = m.inLoveTimer;
				ctx.breedCooldown = m.breedCooldown;
				ctx.hurtByPlayerTicks = m.hurtByPlayerTicks;
				ctx.silverfishWakeFriendsTicks = m.silverfishWakeFriendsTicks;
				ctx.lastHurtByMobId = m.lastHurtByMobId;
				ctx.lastPlayerAttackedMobId = lastPlayerAttackedMobId;
				ctx.lastMobHurtPlayerId = lastMobHurtPlayerId;
				ctx.spawnOrigin = m.spawnOrigin;
				ctx.ownerPos = playerFeet;
				ctx.hasOwner = m.isTamed;
				ctx.playerFeet = playerFeet;
				ctx.playerEyePos = playerEyePos;
				ctx.playerBB = playerBB;
				ctx.sunFactor = sunFactor;
				ctx.isCreative = isCreative;
				ctx.allowCombat = allowCombat;
				ctx.difficulty = peaceful ? 0 : difficulty;
				ctx.playerHeld = playerHeld;
				ctx.dt = 0.05f;
				ctx.peers = peerSnapshots;
				ctx.fuseProgress = m.fuseTimer;
				ctx.hasRangedWeapon = (m.type == MobType::Skeleton || m.type == MobType::Stray)
					? (!m.heldItem.isNull() && Item::mBow && m.heldItem.getItem() == Item::mBow)
					: true;
				ctx.resetTickOutputs();
				ctx.targetBodyYaw = m.targetBodyYaw;
				ctx.targetHeadYaw = m.targetHeadYaw;
				// Match MCPE LookControl::tick(): return head pitch to level (0 deg) unless an active look/attack goal sets one this tick
				ctx.targetHeadPitch = 0.0f;

				bool wasSwell = ctx.isSwellActive;
				bool hadTarget = m.hasTarget;

				const EntityDefinitionData* def = EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(m.type));
				EntityComponentSet eff;
				if (def) {
					std::vector<std::string> prevGroups = m.activeGroups;
					eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
					if (!eff.environmentSensors.empty()) {
						BlockPos envBp(Math::floor(m.pos.x), Math::floor(m.pos.y + 0.5f), Math::floor(m.pos.z));
						float regionBri = region.getBrightness(envBp);
						float blkLight = static_cast<float>(static_cast<uint8_t>(region.getBrightness(LightLayer::BLOCK, envBp))) / 15.0f;
						float envBri = std::min(regionBri, std::max(sunFactor, blkLight));
						for (const EnvironmentSensorRule& rule : eff.environmentSensors) {
							bool match = (!rule.hasBrightnessLess || envBri < rule.brightnessLess) &&
							             (!rule.hasBrightnessGreater || envBri > rule.brightnessGreater);
							if (match) {
								EntityDefinitionRegistry::getInstance().executeEvent(*def, rule.eventName, m.activeGroups, rng);
							}
						}
					}
					if (m.hurtByPlayerTicks > 0 && !eff.onHurtByPlayerEvent.empty()) {
						EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.onHurtByPlayerEvent, m.activeGroups, rng);
					}
					if (eff.hasAngry) {
						if (m.angryTimer <= 0.0f) {
							m.angryTimer = eff.angryDuration;
						} else {
							if (m.type == MobType::EnderMan && m.isAngry && !isCreative && allowCombat && distSq < 16.0f * 16.0f) {
								m.angryTimer = std::max(m.angryTimer, eff.angryDuration);
							}
							m.angryTimer -= 0.05f;
							if (m.angryTimer <= 0.0f && !eff.calmEvent.empty()) {
								EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.calmEvent, m.activeGroups, rng);
								if (m.type == MobType::EnderMan || m.type == MobType::PigZombie) {
									m.isAngry = false;
									m.hasTarget = false;
									ctx.hasTargetPlayer = false;
									if (m.type == MobType::EnderMan) {
										m.endermanPlayedStare = false;
										m.endermanStareTimer = 0.0f;
									}
								}
							}
						}
					} else if (m.type != MobType::EnderMan || !m.isAngry) {
						m.angryTimer = 0.0f;
					}
					if (m.activeGroups != prevGroups) {
						eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
						applyMobComponentsAndGoals(m, eff, false);
					}
				}

				bool endermanPlayerLookingNow = false;
				float endermanEyeDist = 999.0f;
				int endermanBestEmIdx = -1;
				if (m.type == MobType::EnderMan) {
					if (!isCreative && allowCombat && !playerHasPumpkinHelmet) {
						const Vec3 eEye(m.pos.x, m.pos.y + 2.55f, m.pos.z);
						const Vec3 toEye = eEye - playerEyePos;
						endermanEyeDist = toEye.length();
						if (endermanEyeDist <= 64.0f && endermanEyeDist > 0.1f) {
							const Vec3 dirToEnderman = toEye / endermanEyeDist;
							const float lookDot = playerLookDir.x * dirToEnderman.x +
							                      playerLookDir.y * dirToEnderman.y +
							                      playerLookDir.z * dirToEnderman.z;
							if (lookDot > (1.0f - 0.025f / endermanEyeDist) &&
							    !region.clip(playerEyePos, eEye, false, true, 64, false).isHit()) {
								endermanPlayerLookingNow = true;
								m.endermanStareTimer += 0.05f;
								if (m.endermanStareTimer >= 0.10f) {
									m.isAngry = true;
									m.angryTimer = 25.0f;
									if (!m.endermanPlayedStare) {
										m.endermanPlayedStare = true;
										SoundEngine::playEntitySound("stare", "enderman", eEye.x, eEye.y, eEye.z, false);
									}
								}
							}
						}
					}
					if (!endermanPlayerLookingNow) {
						m.endermanStareTimer = std::max(0.0f, m.endermanStareTimer - 0.05f);
					}

					float bestEmSq = 256.0f;
					for (size_t pi = 0; pi < peerSnapshots.size(); ++pi) {
						const auto& peer = peerSnapshots[pi];
						if (peer.isDying || peer.entityType != EntityType::Endermite) continue;
						float ds = (peer.pos - m.pos).lengthSquared();
						if (ds <= bestEmSq) {
							bestEmSq = ds;
							endermanBestEmIdx = static_cast<int>(pi);
						}
					}
					if (endermanBestEmIdx >= 0) {
						m.targetMobId = peerSnapshots[static_cast<size_t>(endermanBestEmIdx)].id;
						m.isAngry = true;
						m.angryTimer = 25.0f;
					} else {
						m.targetMobId = -1;
					}

					if (def && m.isAngry && !eff.hasAngry) {
						std::vector<std::string> prevG = m.activeGroups;
						EntityDefinitionRegistry::getInstance().executeEvent(*def, "minecraft:become_angry", m.activeGroups, rng);
						if (m.activeGroups != prevG) {
							eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
							applyMobComponentsAndGoals(m, eff, false);
							if (eff.hasAngry && m.angryTimer <= 0.0f) {
								m.angryTimer = eff.angryDuration;
							}
						}
					}
				}

				m.targetSelector->tick();
				if (m.type == MobType::EnderMan) {
					if (endermanBestEmIdx >= 0) {
						ctx.targetMobIndex = endermanBestEmIdx;
						ctx.hasTargetPlayer = false;
					} else if (m.isAngry && !isCreative && allowCombat && distSq <= 64.0f * 64.0f) {
						ctx.hasTargetPlayer = true;
						ctx.isAngry = true;
					} else if (m.isAngry && (isCreative || !allowCombat || distSq > 64.0f * 64.0f)) {
						m.isAngry = false;
						m.angryTimer = 0.0f;
						m.endermanPlayedStare = false;
						ctx.hasTargetPlayer = false;
						if (def && eff.hasAngry && !eff.calmEvent.empty()) {
							std::vector<std::string> prevG = m.activeGroups;
							EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.calmEvent, m.activeGroups, rng);
							if (m.activeGroups != prevG) {
								eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
								applyMobComponentsAndGoals(m, eff, false);
							}
						}
					}
				}
				bool hasTargetNow = ctx.hasTargetPlayer || (ctx.targetMobIndex >= 0);
				if (def) {
					std::vector<std::string> prevGroups = m.activeGroups;
					if (!hadTarget && hasTargetNow && !eff.onTargetAcquiredEvent.empty()) {
						EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.onTargetAcquiredEvent, m.activeGroups, rng);
					} else if (hadTarget && !hasTargetNow && !eff.onTargetEscapeEvent.empty()) {
						EntityDefinitionRegistry::getInstance().executeEvent(*def, eff.onTargetEscapeEvent, m.activeGroups, rng);
					}
					if (m.activeGroups != prevGroups) {
						eff = EntityDefinitionRegistry::getInstance().buildEffectiveComponents(*def, m.activeGroups);
						applyMobComponentsAndGoals(m, eff, false);
						if (eff.hasAngry) {
							m.angryTimer = eff.angryDuration;
						}
					}
				}

				m.goalSelector->tick();

				if (!hadTarget && ctx.hasTargetPlayer && m.type == MobType::PigZombie) {
					SoundEngine::playEntitySound("mad", "pigzombie", m.pos.x, m.pos.y + m.height() * 0.85f, m.pos.z, m.isBaby);
				}
				if (!hadTarget && ctx.hasTargetPlayer && m.type == MobType::PolarBear && !m.isBaby && !m.isAngry) {
					m.isAngry = true;
					SoundEngine::playEntitySound("mob.warning", "polarbear", m.pos.x, m.pos.y + m.height(), m.pos.z, false);
				}
				if (!wasSwell && ctx.isSwellActive && m.type == MobType::Creeper) {
					SoundEngine::playEntitySound("fuse", "creeper", m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z, m.isBaby);
				}

				if (ctx.teleportToOwnerRequested && m.isTamed && !m.isSitting) {
					BlockPos tp(Math::floor(playerFeet.x), Math::floor(playerFeet.y), Math::floor(playerFeet.z));
					if (region.isSolidBlockingBlock(tp.below()) && !region.isSolidBlockingBlock(tp)) {
						m.pos = playerFeet;
						m.vel = Vec3::ZERO;
					}
				}

				m.hasTarget = ctx.hasTargetPlayer || (ctx.targetMobIndex >= 0);
				m.targetMobId = (ctx.targetMobIndex >= 0 && ctx.targetMobIndex < static_cast<int>(peerSnapshots.size()))
					? peerSnapshots[static_cast<size_t>(ctx.targetMobIndex)].id
					: -1;
				m.isClimbing = ctx.isClimbing;
				if (!m.isEquine()) m.isStanding = ctx.standingActive;
				m.isBegging = ctx.isBegging;
				m.isSittingOnBlock = ctx.isSittingOnBlock;
				m.moveDirX = ctx.moveDirX;
				m.moveDirZ = ctx.moveDirZ;
				m.wantsJump = ctx.wantsJump;
				m.desiredSpeed = (m.isSitting || m.isSittingOnBlock) ? 0.0f : ctx.desiredSpeed;
				m.targetBodyYaw = ctx.targetBodyYaw;
				m.targetHeadYaw = ctx.targetHeadYaw;
				m.targetHeadPitch = ctx.targetHeadPitch;
				if (m.igniteForced && m.type == MobType::Creeper) {
					m.fuseTimer += 0.05f;
					if (m.fuseTimer >= 1.5f) {
						ctx.explodeTriggered = true;
					}
				} else if (m.type == MobType::Creeper) {
					if (!ctx.isSwellActive && !wasSwell && ctx.fuseProgress > 0.0f) {
						ctx.fuseProgress = std::max(0.0f, ctx.fuseProgress - 0.05f);
					}
					m.fuseTimer = ctx.fuseProgress;
				} else {
					m.fuseTimer = ctx.fuseProgress;
				}

				if (m.type == MobType::IronGolem && m.offerFlowerTicks <= 0 && rng.nextInt(400) == 0) {
					for (const auto& peer : peerSnapshots) {
						if (peer.entityType == EntityType::Villager && (peer.pos - m.pos).lengthSquared() < 36.0f) {
							m.offerFlowerTicks = 400;
							break;
						}
					}
				}

				if (ctx.attackTriggered) {
					if (m.targetMobId > 0) {
						Vec3 tPos = m.pos;
						for (const auto& peer : peerSnapshots) {
							if (peer.id == m.targetMobId) { tPos = peer.pos; break; }
						}
						Vec3 kdir(tPos.x - m.pos.x, 0.0f, tPos.z - m.pos.z);
						int hitDmg = (m.type == MobType::IronGolem) ? (7 + rng.nextInt(15)) : m.attackDamage;
						bool isGolem = (m.type == MobType::IronGolem);
						if (isGolem) {
							m.attackAnimTicks = 10;
							SoundEngine::playEntitySound("throw", "irongolem", m.pos.x, m.pos.y + 1.5f, m.pos.z, false);
						}
						m.attackSwing = 1.0f;
						pendingMobHits.push_back({ m.targetMobId, hitDmg, kdir, isGolem, m.id });
					} else if (onDamagePlayer) {
						float invD = std::sqrt(dxP * dxP + dzP * dzP);
						float dirX = (invD > 0.001f) ? (dxP / invD) : 0.0f;
						float dirZ = (invD > 0.001f) ? (dzP / invD) : 0.0f;
						m.attackSwing = 1.0f;
						int hitDmg = m.attackDamage;
						float knockY = 0.0f;
						if (m.type == MobType::IronGolem) {
							hitDmg = 7 + rng.nextInt(15);
							knockY = 0.4f;
							m.attackAnimTicks = 10;
							SoundEngine::playEntitySound("throw", "irongolem", m.pos.x, m.pos.y + 1.5f, m.pos.z, false);
						}
						lastMobHurtPlayerId = m.id;
						onDamagePlayer(hitDmg, Vec3(dirX, knockY, dirZ), EntityDamageCause::EntityAttack, true);
						if (onApplyPlayerEffect) {
							if (m.type == MobType::CaveSpider && MobEffect::POISON && difficulty >= 2) {
								onApplyPlayerEffect(MobEffect::POISON->getId(), difficulty >= 3 ? 300 : 140, 0);
							} else if (m.type == MobType::Husk && MobEffect::HUNGER) {
								onApplyPlayerEffect(MobEffect::HUNGER->getId(), 140 * std::max(1, difficulty), 0);
							} else if (m.type == MobType::WitherSkeleton && MobEffect::WITHER) {
								onApplyPlayerEffect(MobEffect::WITHER->getId(), 200, 0);
							}
						}
					}
				}

				if (ctx.rangedShotTriggered) {
					Vec3 eyeFrom(m.pos.x, m.pos.y + m.height() * 0.85f, m.pos.z);
					Vec3 targetAim = (m.targetMobId > 0 || ctx.rangedTargetPos.lengthSquared() > 0.001f) ? ctx.rangedTargetPos : playerEyePos;
					Vec3 aimVec = targetAim - eyeFrom;
					float aimDist = aimVec.length();
					if (aimDist > 0.1f) {
						Vec3 dirNorm = aimVec / aimDist;
						if (m.type == MobType::SnowGolem) {
							if (onThrowSnowball) {
								Vec3 shotDir(dirNorm.x + nextGaussian(rng) * 0.04f,
								             dirNorm.y + nextGaussian(rng) * 0.04f + aimDist * 0.03f,
								             dirNorm.z + nextGaussian(rng) * 0.04f);
								onThrowSnowball(eyeFrom + dirNorm * 0.5f, shotDir);
							}
							SoundEngine::playEntitySound("shoot", "snowgolem", eyeFrom.x, eyeFrom.y, eyeFrom.z, false);
						} else if (m.type == MobType::Blaze) {
							if (onThrowFireball) {
								Vec3 shotDir(dirNorm.x + nextGaussian(rng) * 0.045f,
								             dirNorm.y + nextGaussian(rng) * 0.03f,
								             dirNorm.z + nextGaussian(rng) * 0.045f);
								onThrowFireball(eyeFrom + dirNorm * 0.5f, shotDir, false);
							}
							m.blazeBurstLeft = 2;
							m.blazeBurstTimer = 0.30f;
							SoundEngine::playEntitySound("shoot", "blaze", eyeFrom.x, eyeFrom.y, eyeFrom.z, false);
						} else if (m.type == MobType::Witch) {
							int potAux = 23; // Harming
							if (aimDist >= 8.0f) {
								potAux = (rng.nextInt(3) == 0) ? 17 : 25; // Slowness or Poison
							} else if (aimDist < 3.0f && rng.nextInt(4) == 0) {
								potAux = 34; // Weakness
							}
							if (onThrowPotion) {
								Vec3 shotDir(dirNorm.x, dirNorm.y + 0.12f + aimDist * 0.035f, dirNorm.z);
								onThrowPotion(eyeFrom + dirNorm * 0.5f, shotDir, potAux);
							}
							SoundEngine::playEntitySound("throw", "witch", eyeFrom.x, eyeFrom.y, eyeFrom.z, false);
						} else {
							WorldArrowEntity arrow;
							arrow.pos = eyeFrom + dirNorm * 0.45f;
							float uncertainty = std::max(0.0f, 16.0f - 4.0f * static_cast<float>(difficulty));
							float spreadScale = 0.0075f * uncertainty;
							float arrowSpeed = 32.0f;
							arrow.vel = Vec3((dirNorm.x + nextGaussian(rng) * spreadScale) * arrowSpeed,
							                 (dirNorm.y + nextGaussian(rng) * spreadScale) * arrowSpeed + aimDist * 0.20f,
							                 (dirNorm.z + nextGaussian(rng) * spreadScale) * arrowSpeed);
							float hVel = std::sqrt(arrow.vel.x * arrow.vel.x + arrow.vel.z * arrow.vel.z);
							arrow.yaw = std::atan2(arrow.vel.x, arrow.vel.z) * kRadToDeg;
							arrow.pitch = std::atan2(arrow.vel.y, hVel) * kRadToDeg;
							arrow.damage = 1;
							arrow.hasSlowness = (m.type == MobType::Stray);
							const bool hasFlameBow = (getMobItemEnchantLevel(m.heldItem, 21) > 0);
							const bool burningHard = ((m.isBurning || m.onFireTicks > 0) && difficulty >= 3);
							arrow.onFire = (hasFlameBow || burningHard);
							arrow.shooterMobId = m.id;
							arrow.shooterType = m.type;
							arrows.push_back(arrow);
							SoundEngine::playIndividualEvent("bow", arrow.pos.x, arrow.pos.y, arrow.pos.z);
						}
					}
				}

				if (ctx.explodeTriggered && m.type == MobType::Creeper) {
					Vec3 expPos(m.pos.x, m.pos.y + 0.7f, m.pos.z);
					const float R = m.isPowered ? 6.0f : 3.0f;
					constexpr float playerRadius = 0.9f;
					constexpr float creeperRadius = 0.9f;
					float fullDist = (playerFeet - expPos).length();
					float distAdj = std::max(0.0f, fullDist - playerRadius - creeperRadius);
					float distRatio = distAdj / (2.0f * R);
					float invD = std::sqrt(dxP * dxP + dzP * dzP);
					float dirX = (invD > 0.001f) ? (dxP / invD) : 0.0f;
					float dirZ = (invD > 0.001f) ? (dzP / invD) : 0.0f;
					if (onDamagePlayer && distRatio <= 1.0f) {
						float seenPercent = calcExplosionSeenPercent(region, expPos, playerBB);
						float impact = (1.0f - distRatio) * seenPercent;
						int expDmg = static_cast<int>((impact * impact + impact) * (8.0f * R) + 1.0f);
						onDamagePlayer(expDmg, Vec3(dirX * 2.2f, 0.0f, dirZ * 2.2f), EntityDamageCause::EntityExplosion, true);
					}
					applyExplosionDamage(expPos, R, creeperRadius, region, onDropItem, static_cast<int>(i), m.isPowered);
					if (onExplosion) onExplosion(expPos, R);
					mobs[i] = std::move(mobs.back());
					mobs.pop_back();
					explodedAndRemoved = true;
					break;
				}

				if (ctx.hasAteGrass && m.type == MobType::Sheep) {
					m.eatTimer = 2.0f;
					m.isSheared = false;
					if (const EntityDefinitionData* sheepDef = EntityDefinitionRegistry::getInstance().getDefinition(EntityType::Sheep)) {
						EntityDefinitionRegistry::getInstance().executeEvent(*sheepDef, "minecraft:on_eat_block", m.activeGroups, rng);
					}
					if (Block::mTallgrass && region.getBlockID(ctx.ateGrassBlockPos) == Block::mTallgrass->mID) {
						region.setBlock(ctx.ateGrassBlockPos, BlockID::AIR, Block::UPDATE_ALL);
					} else if (Block::mGrass && Block::mDirt && region.getBlockID(ctx.ateGrassBlockPos) == Block::mGrass->mID) {
						region.setBlock(ctx.ateGrassBlockPos, Block::mDirt->mID, Block::UPDATE_ALL);
					}
					SoundEngine::playBlockSound("break", "grass", m.pos.x, m.pos.y, m.pos.z);
				}

				if (ctx.breedPartnerIndex >= 0 && ctx.breedPartnerIndex < static_cast<int>(mobs.size())) {
					WorldMobEntity& partner = mobs[static_cast<size_t>(ctx.breedPartnerIndex)];
					m.inLoveTimer = 0.0f;
					partner.inLoveTimer = 0.0f;
					m.breedProgress = 0.0f;
					partner.breedProgress = 0.0f;
					m.breedCooldown = 300.0f;
					partner.breedCooldown = 300.0f;

					WorldMobEntity baby;
					baby.id = mNextId++;
					baby.type = (m.type == MobType::Horse && partner.type == MobType::Donkey) ? MobType::Mule
					          : ((m.type == MobType::Donkey && partner.type == MobType::Horse) ? MobType::Mule : m.type);
					baby.pos = m.pos;
					baby.lastStuckPos = m.pos;
					baby.yaw = m.yaw;
					baby.headYaw = m.yaw;
					baby.health = baby.maxHealth = getMaxHealthForType(baby.type);
					baby.isBaby = true;
					baby.babyTimer = baby.isEquine() ? 1200.0f : 120.0f;
					baby.woolColor = (rng.nextInt(2) == 0) ? m.woolColor : partner.woolColor;
					baby.variant = (rng.nextInt(2) == 0) ? m.variant : partner.variant;
					baby.markVariant = (rng.nextInt(2) == 0) ? m.markVariant : partner.markVariant;
					baby.isTamed = baby.isEquine() ? false : (m.isTamed || partner.isTamed);
					baby.collarColor = m.collarColor;
					initializeMobAI(baby, &region, &m.pos);
					if (baby.type == MobType::Rabbit) {
						// rabbit.json: inherit parent variant with mutation_factor 0.2
						baby.variant = (rng.nextInt(2) == 0) ? m.variant : partner.variant;
						if (rng.nextFloat() < 0.2f) {
							baby.variant = rng.nextInt(6);
						}
					}
					if (baby.isEquine()) {
						int randHp = 15 + rng.nextInt(8) + rng.nextInt(9);
						float randSpd = (rng.nextFloat() + rng.nextFloat() + rng.nextFloat()) * 0.075f + 0.1125f;
						float randJmp = (rng.nextFloat() + rng.nextFloat() + rng.nextFloat()) * 0.20f + 0.40f;
						baby.maxHealth = static_cast<int>(std::round((static_cast<float>(m.maxHealth + partner.maxHealth + randHp)) / 3.0f));
						baby.health = baby.maxHealth;
						baby.baseMoveSpeed = (m.baseMoveSpeed + partner.baseMoveSpeed + randSpd) / 3.0f;
						baby.jumpStrength = (m.jumpStrength + partner.jumpStrength + randJmp) / 3.0f;
						if (baby.type == MobType::Horse) {
							int rv = rng.nextInt(9);
							baby.variant = (rv < 4) ? m.variant : ((rv < 8) ? partner.variant : rng.nextInt(7));
							int rm = rng.nextInt(9);
							baby.markVariant = (rm < 4) ? m.markVariant : ((rm < 8) ? partner.markVariant : rng.nextInt(5));
						}
					}
					newbornBabies.push_back(std::move(baby));
					ExperienceOrb::spawnOrbs(region, m.pos, 1, 7, nullptr);
					if (onHearts) onHearts(m.pos, m.halfWidth(), m.height(), 7);
				}

				if (ctx.alertSameTypeRequested) {
					for (size_t j = 0; j < mobs.size(); ++j) {
						if (j == i || mobs[j].isDying || mobs[j].type != m.type) continue;
						if (mobs[j].type == MobType::Wolf && mobs[j].isTamed) continue;
						if ((mobs[j].pos - m.pos).lengthSquared() <= 400.0f) {
							mobs[j].hurtByPlayerTicks = 100;
							if (mobs[j].type == MobType::Wolf) {
								mobs[j].isAngry = true;
								mobs[j].wolfAngryTimer = 25.0f;
							}
							if (mobs[j].aiContext) mobs[j].aiContext->hasTargetPlayer = true;
						}
					}
				}

				if (m.silverfishWakeFriendsTicks > 0) {
					--m.silverfishWakeFriendsTicks;
				}
				if (ctx.silverfishWakeFriendsRequested && m.type == MobType::Silverfish && Block::mMonsterStoneEgg) {
					const BlockPos center(Math::floor(m.pos.x), Math::floor(m.pos.y), Math::floor(m.pos.z));
					int wokenCount = 0;
					bool stopWake = false;
					for (int dy = 0; !stopWake && dy <= 5 && dy >= -5; dy = (dy <= 0 ? 1 - dy : -dy)) {
						for (int dx = 0; !stopWake && dx <= 10 && dx >= -10; dx = (dx <= 0 ? 1 - dx : -dx)) {
							for (int dz = 0; !stopWake && dz <= 10 && dz >= -10; dz = (dz <= 0 ? 1 - dz : -dz)) {
								BlockPos bp(center.x + dx, center.y + dy, center.z + dz);
								if (region.getBlockID(bp) == Block::mMonsterStoneEgg->mID) {
									region.setBlock(bp, BlockID::AIR, Block::UPDATE_ALL);
									SoundEngine::playBlockSound("break", "stone", bp.x + 0.5f, bp.y + 0.5f, bp.z + 0.5f);
									WorldMobEntity friendMob;
									friendMob.id = mNextId++;
									friendMob.type = MobType::Silverfish;
									friendMob.pos = Vec3(bp.x + 0.5f, static_cast<float>(bp.y), bp.z + 0.5f);
									friendMob.lastStuckPos = friendMob.pos;
									friendMob.yaw = rng.nextFloat() * 360.0f - 180.0f;
									friendMob.headYaw = friendMob.yaw;
									friendMob.health = friendMob.maxHealth = getMaxHealthForType(MobType::Silverfish);
									initializeMobAI(friendMob, &region, &friendMob.pos);
									friendMob.hurtByPlayerTicks = m.hurtByPlayerTicks;
									friendMob.hasTarget = m.hasTarget;
									if (friendMob.aiContext) {
										friendMob.aiContext->hasTargetPlayer = ctx.hasTargetPlayer;
									}
									newbornBabies.push_back(std::move(friendMob));
									++wokenCount;
									if (wokenCount >= 8 || rng.nextInt(2) == 0) {
										stopWake = true;
									}
								}
							}
						}
					}
				}

				if (ctx.silverfishMergeRequested && m.type == MobType::Silverfish && Block::mMonsterStoneEgg) {
					FullBlock hostFb = region.getBlockAndData(ctx.silverfishMergeBlockPos);
					if (MonsterEggBlock::isCompatibleHostBlock(hostFb.id, hostFb.data)) {
						region.setBlockAndData(ctx.silverfishMergeBlockPos,
						                       FullBlock(Block::mMonsterStoneEgg->mID, static_cast<DataID>(ctx.silverfishMergeBlockData)),
						                       Block::UPDATE_ALL);
						if (onSpawnMobParticle) {
							onSpawnMobParticle(Vec3(m.pos.x, m.pos.y + 0.2f, m.pos.z), 1);
						}
						mobs[i] = std::move(mobs.back());
						mobs.pop_back();
						explodedAndRemoved = true;
						break;
					}
				}

				if (m.type == MobType::EnderMan) {
					if (onSpawnMobParticle) {
						for (int p = 0; p < 2; ++p) {
							onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.7f,
							                        m.pos.y + rng.nextFloat() * 2.8f,
							                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.7f), 4);
						}
					}

					const bool freezeFromStare = endermanPlayerLookingNow && m.endermanStareTimer >= 0.10f &&
					                             endermanEyeDist > 4.0f && m.hurtByPlayerTicks <= 0 && m.targetMobId <= 0;
					if (freezeFromStare) {
						m.desiredSpeed = 0.0f;
						if (m.navigation) m.navigation->stop();
						const float faceYaw = MobAIContext::dirToMcpeYaw(playerEyePos.x - m.pos.x, playerEyePos.z - m.pos.z);
						m.targetBodyYaw = faceYaw;
						m.targetHeadYaw = faceYaw;
					}

					m.baseMoveSpeed = (m.hasTarget || m.isAngry) ? 0.45f : 0.30f;

					// Rain / water hurt_when_wet (1 HP per 0.50s hurtTimer) + teleport triggers
					const BlockPos headBp(Math::floor(m.pos.x), Math::floor(m.pos.y + 1.5f), Math::floor(m.pos.z));
					const bool isOverworld = (region.getDimension().getId() == DimensionId::Overworld);
					const bool inRain = isOverworld && region.getLevel().getLevelData().isRaining() && region.canSeeSky(headBp);
					bool wantTp = false;
					int tpAttempts = 32;
					const Vec3* tpTarget = nullptr;
					Vec3 combatTargetPos = playerFeet;
					if (m.inWater || inRain) {
						if (m.hurtTimer <= 0.0f) {
							m.health -= 1;
							m.hurtTimer = 0.50f;
							playMobHurtOrDeathSound(m, m.health <= 0);
							if (m.health <= 0) {
								m.isDying = true;
								m.deathTimer = 0.0f;
								m.desiredSpeed = 0.0f;
								spawnDropsForMob(m, onDropItem);
								m.carryBlockId = BlockID::AIR;
								explodedAndRemoved = true;
								break;
							}
							wantTp = true;
							tpAttempts = 64;
						}
					}
					if (m.endermanNeedsTeleport) {
						m.endermanNeedsTeleport = false;
						wantTp = true;
						tpAttempts = 32;
					}
					m.endermanTeleportTimer += 0.05f;
					if (!m.hasTarget && !m.isAngry) {
						if (m.endermanTeleportTimer >= 30.0f) {
							m.endermanTeleportTimer = 0.0f;
							wantTp = true;
						} else if (isOverworld && sunFactor > 0.68f && region.canSeeSky(headBp) && rng.nextFloat() < 0.01f) {
							wantTp = true;
							tpAttempts = 32;
						}
					} else if (!wantTp && !freezeFromStare && m.endermanTeleportTimer >= 1.5f) {
						combatTargetPos = (m.targetMobId > 0)
							? ([&]() {
								for (const auto& peer : peerSnapshots) {
									if (peer.id == m.targetMobId) return peer.pos;
								}
								return playerFeet;
							})()
							: playerFeet;
						const float cDistSq = (combatTargetPos - m.pos).lengthSquared();
						const bool stuckChasing = ((m.stuckTimer > 0.5f || (m.navigation && m.navigation->isDone())) && m.endermanTeleportTimer >= 2.0f && cDistSq > 9.0f);
						if ((cDistSq > 256.0f || stuckChasing) && rng.nextFloat() < 0.05f) {
							m.endermanTeleportTimer = 0.0f;
							wantTp = true;
							tpTarget = &combatTargetPos;
							tpAttempts = 32;
						}
					}
					if (wantTp) {
						teleportEnderman(m, region, tpTarget, rng, tpAttempts, onSpawnMobParticle);
					}

					// TakeBlock (10..25s with LOS) & LeaveBlock (25..60s) only while calm
					if (!m.isAngry && !m.hasTarget) {
						m.endermanBlockTimer += 0.05f;
						if (m.carryBlockId == BlockID::AIR && m.endermanBlockTimer >= 10.0f) {
							m.endermanBlockTimer = -(rng.nextFloat() * 15.0f);
							BlockPos pickBp(Math::floor(m.pos.x) + rng.nextInt(5) - 2,
							                Math::floor(m.pos.y) + rng.nextInt(3),
							                Math::floor(m.pos.z) + rng.nextInt(5) - 2);
							FullBlock fb = region.getBlockAndData(pickBp);
							const Vec3 eRayOrig(m.pos.x, m.pos.y + 1.5f, m.pos.z);
							const Vec3 pickCenter(pickBp.x + 0.5f, pickBp.y + 0.5f, pickBp.z + 0.5f);
							HitResult losHit = region.clip(eRayOrig, pickCenter, false, true, 8, false);
							const bool canSeeBlock = !losHit.isHit() || (losHit.isTile() && losHit.getBlock() == pickBp);
							if (isEndermanTakeableBlock(fb.id) && canSeeBlock) {
								m.carryBlockId = fb.id;
								m.carryBlockData = fb.data;
								region.setBlockAndData(pickBp, FullBlock::AIR, Block::UPDATE_ALL);
							}
						} else if (m.carryBlockId != BlockID::AIR && m.endermanBlockTimer >= 25.0f) {
							m.endermanBlockTimer = -(rng.nextFloat() * 35.0f);
							BlockPos placeBp(Math::floor(m.pos.x) + rng.nextInt(3) - 1,
							                 Math::floor(m.pos.y) + rng.nextInt(2),
							                 Math::floor(m.pos.z) + rng.nextInt(3) - 1);
							AABB blkBox(static_cast<float>(placeBp.x), static_cast<float>(placeBp.y), static_cast<float>(placeBp.z),
							            static_cast<float>(placeBp.x + 1), static_cast<float>(placeBp.y + 1), static_cast<float>(placeBp.z + 1));
							if (region.getBlockID(placeBp) == BlockID::AIR &&
							    region.isSolidBlockingBlock(placeBp.below()) &&
							    !m.getAABB().intersects(blkBox)) {
								region.setBlockAndData(placeBp, FullBlock(m.carryBlockId, m.carryBlockData), Block::UPDATE_ALL);
								m.carryBlockId = BlockID::AIR;
								m.carryBlockData = 0;
							}
						}
					}
				} else if (m.type == MobType::Endermite) {
					if (onSpawnMobParticle) {
						for (int p = 0; p < 2; ++p) {
							onSpawnMobParticle(Vec3(m.pos.x + (rng.nextFloat() - 0.5f) * 0.4f,
							                        m.pos.y + rng.nextFloat() * 0.3f,
							                        m.pos.z + (rng.nextFloat() - 0.5f) * 0.4f), 4);
						}
					}
					++m.endermiteLifeTicks;
					if (m.nameTag.empty() && m.endermiteLifeTicks >= 2400) {
						mobs[i] = std::move(mobs.back());
						mobs.pop_back();
						explodedAndRemoved = true;
						break;
					}
				}
			}

			if (explodedAndRemoved) {
				continue;
			}
		}

		// Smooth angular interpolation matching MCPE 0.8.1 MoveControl/LookControl/BodyControl
		if (m.type == MobType::Slime || m.type == MobType::LavaSlime) {
			if (m.attackDamage > 0 && m.attackCooldown <= 0.0f && !isCreative && allowCombat &&
			    m.getAABB().expanded(Vec3(0.2f, 0.1f, 0.2f)).intersects(playerBB)) {
				m.attackCooldown = 1.0f;
				float invD = std::sqrt(dxP * dxP + dzP * dzP);
				float dirX = (invD > 0.001f) ? (dxP / invD) : 0.0f;
				float dirZ = (invD > 0.001f) ? (dzP / invD) : 0.0f;
				if (onDamagePlayer) {
					onDamagePlayer(m.attackDamage, Vec3(dirX, 0.0f, dirZ), EntityDamageCause::EntityAttack, true);
				}
				SoundEngine::playEntitySound("attack", getMobEntityName(m.type), m.pos.x, m.pos.y, m.pos.z, false);
			}
		} else if (m.type == MobType::Blaze) {
			if (m.blazeBurstTimer > 0.0f) {
				m.blazeBurstTimer = std::max(0.0f, m.blazeBurstTimer - dt);
				if (m.blazeBurstTimer <= 0.0f && m.blazeBurstLeft > 0) {
					if (m.hasTarget) {
						bool haveAim = false;
						Vec3 targetAim = playerEyePos;
						if (m.targetMobId > 0) {
							for (const auto& peer : mobs) {
								if (!peer.isDying && peer.id == m.targetMobId) {
									targetAim = Vec3(peer.pos.x, peer.pos.y + peer.height() * 0.5f, peer.pos.z);
									haveAim = true;
									break;
								}
							}
						} else if (allowCombat && !isCreative) {
							haveAim = true;
						}
						if (haveAim) {
							Vec3 eyeFrom(m.pos.x, m.pos.y + m.height() * 0.85f, m.pos.z);
							Vec3 aimVec = targetAim - eyeFrom;
							float aimDist = aimVec.length();
							if (aimDist > 0.1f) {
								Vec3 dirNorm = aimVec / aimDist;
								if (onThrowFireball) {
									Vec3 shotDir(dirNorm.x + nextGaussian(rng) * 0.045f,
									             dirNorm.y + nextGaussian(rng) * 0.03f,
									             dirNorm.z + nextGaussian(rng) * 0.045f);
									onThrowFireball(eyeFrom + dirNorm * 0.5f, shotDir, false);
								}
								SoundEngine::playEntitySound("shoot", "blaze", eyeFrom.x, eyeFrom.y, eyeFrom.z, false);
							}
						}
					}
					--m.blazeBurstLeft;
					if (m.blazeBurstLeft > 0) {
						m.blazeBurstTimer = 0.30f;
					}
				}
			}
			m.blazeHeightTimer -= dt;
			if (m.blazeHeightTimer <= 0.0f) {
				m.blazeHeightTimer = 5.0f;
				m.blazeHeightOffset = 0.5f + rng.nextFloat() * 2.5f;
			}
			if (m.hasTarget && playerEyePos.y > m.pos.y + m.blazeHeightOffset) {
				m.vel.y += 4.5f * dt;
				if (m.vel.y > 4.5f) m.vel.y = 4.5f;
			}
		} else if (m.type == MobType::Witch) {
			if (m.witchSwiftnessTimer > 0.0f) {
				m.witchSwiftnessTimer = std::max(0.0f, m.witchSwiftnessTimer - dt);
			}
			if (m.witchDrinkTimer > 0.0f) {
				m.witchDrinkTimer = std::max(0.0f, m.witchDrinkTimer - dt);
				m.desiredSpeed *= 0.25f;
				if (m.witchDrinkTimer <= 0.0f) {
					if (m.witchHeldPotionAux == 12) {
						m.onFireTicks = 0;
						m.isBurning = false;
					} else if (m.witchHeldPotionAux == 19) {
						m.airSupply = 300;
					} else if (m.witchHeldPotionAux == 14) {
						m.witchSwiftnessTimer = 180.0f;
					} else {
						m.health = std::min(m.maxHealth, m.health + 6);
					}
					m.heldItem.setNull();
				}
			} else {
				if (m.witchSwiftnessTimer > 0.0f) {
					m.desiredSpeed *= 1.2f;
				}
				const bool needsSwiftness = (m.hasTarget && distSq > 11.0f * 11.0f && m.witchSwiftnessTimer <= 0.0f && rng.nextFloat() < 0.5f * dt);
				if (m.isBurning || m.inLava || m.headInWater || (m.health < m.maxHealth - 4 && rng.nextFloat() < 0.35f * dt) || needsSwiftness) {
					if (m.isBurning || m.inLava) m.witchHeldPotionAux = 12;
					else if (m.headInWater) m.witchHeldPotionAux = 19;
					else if (m.health < m.maxHealth - 4) m.witchHeldPotionAux = 21;
					else m.witchHeldPotionAux = 14;
					m.witchDrinkTimer = 1.6f;
					if (Item::mPotion) m.heldItem = ItemInstance(Item::mPotion, 1, m.witchHeldPotionAux);
					SoundEngine::playEntitySound("drink", "witch", m.pos.x, m.pos.y + m.height() * 0.85f, m.pos.z, false);
				}
			}
		}

		if (m.isLeashed) {
			Vec3 anchorPos = playerFeet;
			bool anchorValid = true;
			if (!m.leashedToPlayer) {
				BlockID abid = region.getBlockID(m.leashAnchor);
				const Block* ab = (abid > 0) ? Block::mBlocks[abid] : nullptr;
				if (!dynamic_cast<const FenceBlock*>(ab)) {
					anchorValid = false;
				} else {
					anchorPos = Vec3(m.leashAnchor.x + 0.5f, m.leashAnchor.y + 0.5f, m.leashAnchor.z + 0.5f);
				}
			}
			Vec3 toA = anchorPos - m.pos;
			float distA = toA.length();
			if (!anchorValid || distA > 10.0f) {
				m.isLeashed = false;
				m.leashedToPlayer = false;
				if (onDropItem && Item::mLead) {
					onDropItem(ItemInstance(Item::mLead, 1, 0), Vec3(m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z));
				}
			} else if (distA > 6.0f) {
				Vec3 pullDir = toA / distA;
				m.vel += pullDir * 10.0f * dt;
				m.targetBodyYaw = dirToMcpeYaw(pullDir.x, pullDir.z);
			} else if (distA > 4.0f) {
				float hD = std::sqrt(toA.x * toA.x + toA.z * toA.z);
				if (hD > 0.01f) {
					m.moveDirX = toA.x / hD;
					m.moveDirZ = toA.z / hD;
					m.desiredSpeed = std::max(m.desiredSpeed, m.baseMoveSpeed * 20.0f);
					m.targetBodyYaw = dirToMcpeYaw(m.moveDirX, m.moveDirZ);
				}
			}
		}

		float bodyTurnRate = (m.desiredSpeed > 0.0f || m.hasTarget || m.panicTimer > 0.0f) ? 360.0f : 120.0f;
		m.yaw = approachAngle(m.yaw, m.targetBodyYaw, bodyTurnRate * dt);
		m.headYaw = approachAngle(m.headYaw, m.targetHeadYaw, 220.0f * dt);
		m.headPitch += (m.targetHeadPitch - m.headPitch) * std::min(1.0f, dt * 10.0f);

		const bool wasOnGroundBefore = m.onGround;
		moveMobWithPhysics(m, dt, region);
		if ((m.type == MobType::Slime || m.type == MobType::LavaSlime) && !m.isDying) {
			const bool landed = (!wasOnGroundBefore && m.onGround);
			const bool jumped = (wasOnGroundBefore && !m.onGround && m.vel.y > 0.5f);
			if (landed || jumped) {
				if (m.type == MobType::Slime) {
					if (onSpawnMobParticle) {
						onSpawnMobParticle(m.pos, 3);
					}
					if (landed) {
						SoundEngine::playEntitySound(m.slimeSize > 1 ? "squish.big" : "squish.small",
						                             "slime", m.pos.x, m.pos.y, m.pos.z, false);
					}
				} else {
					if (onSpawnMobParticle) {
						const int flameCount = std::max(2, m.slimeSize * 2);
						for (int fp = 0; fp < flameCount; ++fp) {
							const float ang = rng.nextFloat() * 6.2831853f;
							const float rad = rng.nextFloat() * m.halfWidth();
							onSpawnMobParticle(Vec3(m.pos.x + std::cos(ang) * rad,
							                        m.pos.y + 0.1f,
							                        m.pos.z + std::sin(ang) * rad), 0);
						}
					}
					if (landed) {
						SoundEngine::playEntitySound(m.slimeSize > 1 ? "squish.big" : "squish.small",
						                             "magmacube", m.pos.x, m.pos.y, m.pos.z, false);
					}
				}
			}
		}

		// Chicken wing flap animation (matches MCPE 0.8.1/1.0 Chicken::aiStep + ChickenRenderer)
		if (m.type == MobType::Chicken) {
			float ticks = dt * 20.0f;
			m.wingFlapSpeed += (m.onGround ? -1.0f : 4.0f) * 0.3f * ticks;
			m.wingFlapSpeed = std::clamp(m.wingFlapSpeed, 0.0f, 1.0f);
			if (!m.onGround && m.wingFlapping < 1.0f) {
				m.wingFlapping = 1.0f;
			}
			m.wingFlapping *= std::pow(0.9f, ticks);
			m.wingFlapPhase += m.wingFlapping * 2.0f * ticks;
			m.wingFlap = (std::sin(m.wingFlapPhase) + 1.0f) * m.wingFlapSpeed;
		}

		++i;
	}

	for (auto& nb : newbornBabies) {
		mobs.push_back(std::move(nb));
	}

	for (const auto& hit : pendingMobHits) {
		for (size_t ti = 0; ti < mobs.size(); ++ti) {
			if (mobs[ti].id == hit.targetId) {
				if (damageMob(static_cast<int>(ti), hit.dmg, hit.dir, onDropItem, 0, 0.0f, false, hit.attackerId)) {
					if (hit.throwUp && !mobs[ti].isDying) {
						mobs[ti].vel.y += 8.0f;
						mobs[ti].onGround = false;
					}
				}
				break;
			}
		}
	}

	// Update skeleton arrows
	for (size_t i = 0; i < arrows.size(); ) {
		WorldArrowEntity& a = arrows[i];
		a.age += dt;
		if (a.age > 12.0f || a.pos.y < -32.0f) {
			arrows[i] = arrows.back();
			arrows.pop_back();
			continue;
		}
		if (!a.stuck) {
			a.vel.y -= 16.0f * dt;
			float hVel = std::sqrt(a.vel.x * a.vel.x + a.vel.z * a.vel.z);
			if (hVel > 0.001f || std::abs(a.vel.y) > 0.001f) {
				a.yaw = std::atan2(a.vel.x, a.vel.z) * kRadToDeg;
				a.pitch = std::atan2(a.vel.y, hVel) * kRadToDeg;
			}
			Vec3 nextPos = a.pos + a.vel * dt;
			if (a.onFire && onSpawnMobParticle && rng.nextFloat() < 0.45f) {
				onSpawnMobParticle(a.pos, 0);
			}

			AABB arrowBB(nextPos.x - 0.15f, nextPos.y - 0.15f, nextPos.z - 0.15f,
			             nextPos.x + 0.15f, nextPos.y + 0.15f, nextPos.z + 0.15f);

			if (!isCreative && allowCombat) {
				if (arrowBB.intersects(playerBB)) {
					SoundEngine::playIndividualEvent("bow.hit", nextPos.x, nextPos.y, nextPos.z);
					if (onDamagePlayer) {
						// ImpactDamageSubcomponent::doOnHitEffect (0x00b144a1)
						float speedPerTick = a.vel.length() / 20.0f;
						float dmgF = (2.0f * speedPerTick + 1.0f) + nextGaussian(rng) * 0.25f + static_cast<float>(difficulty) * 0.11f;
						int arrowDmg = std::max(1, static_cast<int>(dmgF));
						onDamagePlayer(arrowDmg, Vec3(a.vel.x, 0.0f, a.vel.z), EntityDamageCause::Projectile, true);
						if (a.onFire && onIgnitePlayer) {
							onIgnitePlayer(100);
						}
						if (a.hasSlowness && onApplyPlayerEffect && MobEffect::MOVEMENT_SLOWDOWN) {
							onApplyPlayerEffect(MobEffect::MOVEMENT_SLOWDOWN->getId(), 600, 0);
						}
					}
					arrows[i] = arrows.back();
					arrows.pop_back();
					continue;
				}
			}

			bool hitOtherMob = false;
			for (size_t mi = 0; mi < mobs.size(); ++mi) {
				WorldMobEntity& targetMob = mobs[mi];
				if (targetMob.isDying || targetMob.id == a.shooterMobId) continue;
				if (arrowBB.intersects(targetMob.getAABB())) {
					SoundEngine::playIndividualEvent("bow.hit", nextPos.x, nextPos.y, nextPos.z);
					float speedPerTick = a.vel.length() / 20.0f;
					float dmgF = (2.0f * speedPerTick + 1.0f) + nextGaussian(rng) * 0.25f + static_cast<float>(difficulty) * 0.11f;
					int arrowDmg = std::max(1, static_cast<int>(dmgF));
					damageMob(static_cast<int>(mi), arrowDmg, Vec3(a.vel.x, 0.0f, a.vel.z), onDropItem, 0, 0.0f, false, a.shooterMobId);
					if (a.onFire && mi < mobs.size() && !isFireImmuneMobType(mobs[mi].type)) {
						mobs[mi].onFireTicks = std::max(mobs[mi].onFireTicks, 100);
					}
					hitOtherMob = true;
					break;
				}
			}
			if (hitOtherMob) {
				arrows[i] = arrows.back();
				arrows.pop_back();
				continue;
			}

			HitResult blockHit = region.clip(a.pos, nextPos, false, true, 16, false);
			if (blockHit.isHit() && blockHit.isTile()) {
				a.pos = blockHit.getPos();
				a.vel = Vec3::ZERO;
				a.stuck = true;
				SoundEngine::playIndividualEvent("bow.hit", a.pos.x, a.pos.y, a.pos.z);
			} else {
				a.pos = nextPos;
			}
		}
		++i;
	}
}

void MobManager::render(BlockSource& region,
                        const glm::mat4& projection,
                        const glm::mat4& view,
                        float sunFactor,
                        const Vec3& playerEyePos) const {
	if (mobs.empty() && arrows.empty()) return;

	static PigModelData pigModel;
	static CowModelData cowModel;
	static SheepModelData sheepModel;
	static ChickenModelData chickenModel;
	static ZombieModelData zombieModel;
	static SkeletonModelData skeletonModel;
	static CreeperModelData creeperModel;
	static CreeperModelData creeperChargedModel(2.0f);
	static SpiderModelData spiderModel;
	static WolfModelData wolfModel;
	static OcelotModelData ocelotModel;
	static RabbitModelData rabbitModel;
	static HorseModelData horseModel;
	static SquidModelData squidModel;
	static BatModelData batModel;
	static PolarBearModelData polarBearModel;
	static VillagerModelData villagerModel;
	static IronGolemModelData ironGolemModel;
	static SnowGolemModelData snowGolemModel;
	static SlimeModelData slimeModel;
	static LavaSlimeModelData lavaSlimeModel;
	static SilverfishModelData silverfishModel;
	static ZombieVillagerModelData zombieVillagerModel;
	static WitchModelData witchModel;
	static GhastModelData ghastModel;
	static BlazeModelData blazeModel;
	static EnderManModelData enderManModel;
	static GuardianModelData guardianModel;
	static ShulkerModelData shulkerModel;
	static EndermiteModelData endermiteModel;
	static WitherBossModelData witherModel(0.0f);
	static WitherBossModelData witherArmorModel(0.5f);
	static EnderDragonModelData enderDragonModel;
	static HumanoidArmorModelData armor1Model(1.0f);
	static HumanoidArmorModelData armor2Model(0.5f);
	static HumanoidArmorModelData strayOverlayModel(0.25f);

	glUseProgram(0);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	const glm::mat4 vp = projection * view;
	glm::vec4 fPlanes[6];
	for (int i = 0; i < 4; ++i) {
		fPlanes[0][i] = vp[i][3] + vp[i][0];
		fPlanes[1][i] = vp[i][3] - vp[i][0];
		fPlanes[2][i] = vp[i][3] + vp[i][1];
		fPlanes[3][i] = vp[i][3] - vp[i][1];
		fPlanes[4][i] = vp[i][3] + vp[i][2];
		fPlanes[5][i] = vp[i][3] - vp[i][2];
	}
	for (int p = 0; p < 6; ++p) {
		const float len = std::sqrt(fPlanes[p].x * fPlanes[p].x + fPlanes[p].y * fPlanes[p].y + fPlanes[p].z * fPlanes[p].z);
		if (len > 0.0f) fPlanes[p] /= len;
	}

	const char* lastBoundTex = nullptr;
	bool lastBindOk = false;
	for (const auto& m : mobs) {
		const float cx = m.pos.x;
		const float cy = m.pos.y + m.height() * 0.5f;
		const float cz = m.pos.z;
		const float rad = (m.type == MobType::EnderDragon) ? 14.0f : std::max(m.height(), 1.5f);
		bool vis = true;
		for (int p = 0; p < 6; ++p) {
			if (fPlanes[p].x * cx + fPlanes[p].y * cy + fPlanes[p].z * cz + fPlanes[p].w < -rad) {
				vis = false;
				break;
			}
		}
		if (!vis) continue;
		const char* texPath = getMobTexturePathForEntity(m);
		if (texPath != lastBoundTex) {
			lastBoundTex = texPath;
			lastBindOk = GuiComponent::bindTexture(texPath);
		}
		if (!lastBindOk) continue;

		BlockPos samplePos(Math::floor(m.pos.x), Math::floor(m.pos.y + m.height() * 0.5f), Math::floor(m.pos.z));
		float light = WorldLighting::sampleWorldBrightness(region, samplePos, sunFactor);

		float tr = light;
		float tg = light;
		float tb = light;
		if (m.type == MobType::Wolf && m.isWet) {
			float wetShade = m.isShaking ? (0.75f + 0.25f * m.shakeAnim) : 0.75f;
			tr *= wetShade;
			tg *= wetShade;
			tb *= wetShade;
		}

		// Exact MCPE 0.8.1 MobRenderer::render transform:
		// translate(pos), rotate(180 - bodyYaw, Y), rotate(deathFlip, Z), scale(mobScale), scale(-1, -1, 1), translate(0, -24*0.0625, 0)
		glPushMatrix();
		glTranslatef(m.pos.x, m.pos.y, m.pos.z);
		if (m.type == MobType::EnderMan && (m.isAngry || m.hasTarget) && !m.isDying) {
			float jx = ((std::rand() % 100) / 50.0f - 1.0f) * 0.02f;
			float jz = ((std::rand() % 100) / 50.0f - 1.0f) * 0.02f;
			glTranslatef(jx, 0.0f, jz);
		}
		float renderYaw = m.yaw;
		if (m.type == MobType::ZombieVillager && m.isConverting) {
			renderYaw += std::sin(m.age * 35.0f) * 3.0f;
		} else if (m.type == MobType::EnderDragon && m.dragonHistoryInit) {
			renderYaw = m.dragonYawHistory[(m.dragonHistoryIdx - 7) & 63];
		}
		glRotatef(180.0f - renderYaw, 0.0f, 1.0f, 0.0f);
		if (m.type == MobType::EnderDragon && m.dragonHistoryInit) {
			const float y5 = m.dragonPosHistory[(m.dragonHistoryIdx - 5) & 63].y;
			const float y10 = m.dragonPosHistory[(m.dragonHistoryIdx - 10) & 63].y;
			const float pitchDeg = std::clamp((y5 - y10) * 10.0f, -45.0f, 45.0f);
			glRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
		}

		if (m.type == MobType::Squid) {
			glTranslatef(0.0f, 0.5f, 0.0f);
			glRotatef(m.xBodyRot, 1.0f, 0.0f, 0.0f);
			glRotatef(m.zBodyRot, 0.0f, 1.0f, 0.0f);
			glTranslatef(0.0f, -0.5f, 0.0f);
		} else if (m.type == MobType::Shulker) {
			glTranslatef(0.0f, 0.5f, 0.0f);
			switch (m.shulkerAttachFace) {
			case Facing::UP:    glRotatef(180.0f, 1.0f, 0.0f, 0.0f); break;
			case Facing::NORTH: glRotatef( 90.0f, 1.0f, 0.0f, 0.0f); break;
			case Facing::SOUTH: glRotatef(-90.0f, 1.0f, 0.0f, 0.0f); break;
			case Facing::WEST:  glRotatef(-90.0f, 0.0f, 0.0f, 1.0f); break;
			case Facing::EAST:  glRotatef( 90.0f, 0.0f, 0.0f, 1.0f); break;
			default: break;
			}
			glTranslatef(0.0f, -0.5f, 0.0f);
		} else if (m.type == MobType::EnderMan && m.carryBlockId != BlockID::AIR && !m.isDying) {
			glPushMatrix();
			glTranslatef(0.0f, 0.6875f, -0.75f);
			glScalef(0.5f, 0.5f, 0.5f);
			GuiComponent::drawBlock3DModel(ItemInstance(m.carryBlockId, 1, m.carryBlockData), light, false);
			glPopMatrix();
			lastBoundTex = nullptr;
			GuiComponent::bindTexture(texPath);
		} else if (m.type == MobType::Bat) {
			if (!m.isResting) {
				glTranslatef(0.0f, -0.1f + std::cos(m.age * 6.0f) * 0.1f, 0.0f);
			}
		} else if (m.type == MobType::Ghast) {
			glTranslatef(0.0f, 1.8f, 0.0f);
		} else if (m.type == MobType::IronGolem && m.walkSpeedVis >= 0.01f) {
			float p = m.walkAnimPos + 13.0f * 0.5f;
			float tw = ((std::abs(std::fmod(p, 13.0f) - 6.5f) - 3.25f) / 3.25f);
			glRotatef(6.5f * tw * std::min(1.0f, m.walkSpeedVis), 0.0f, 0.0f, 1.0f);
		}

		// MCPE 0.8.1 MobRenderer::setupRotations L215-223: 90-degree (180 for Spider/CaveSpider/Silverfish/Endermite) lateral fall-over during 20-tick death
		if ((m.isDying || m.deathTimer > 0.0f) && m.type != MobType::WitherBoss && m.type != MobType::EnderDragon) {
			float deathTicks = m.deathTimer * 20.0f;
			float v8 = std::sqrt(std::max(0.0f, (deathTicks / 20.0f) * 1.6f));
			if (v8 > 1.0f) v8 = 1.0f;
			float flipDeg = (m.type == MobType::Spider || m.type == MobType::CaveSpider ||
			                 m.type == MobType::Silverfish || m.type == MobType::Endermite) ? 180.0f : 90.0f;
			glRotatef(v8 * flipDeg, 0.0f, 0.0f, 1.0f);
		}

		if (m.type != MobType::EnderDragon && (m.nameTag == "Dinnerbone" || m.nameTag == "Grumm")) {
			glTranslatef(0.0f, m.height() + 0.1f, 0.0f);
			glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
		}

		// Mob-specific render scales (verified 1:1 with docs/extraction/fase3b & fase3c & fase4b)
		float mobScale = 1.0f;
		if (m.type == MobType::Rabbit) mobScale = m.isBaby ? 0.4f : 0.6f;
		else if (m.type == MobType::Bat) mobScale = 0.35f;
		else if (m.type == MobType::PolarBear) mobScale = m.isBaby ? 0.6f : 1.2f;
		else if (m.type == MobType::Villager || m.type == MobType::Witch) mobScale = m.isBaby ? 0.5f : 0.9375f;
		else if (m.type == MobType::CaveSpider) mobScale = 0.7f;
		else if (m.type == MobType::Husk) mobScale = 1.0625f;
		else if (m.type == MobType::WitherSkeleton) mobScale = 1.2f;
		else if (m.type == MobType::ElderGuardian) mobScale = 2.35f;
		else if (m.type == MobType::Ghast) mobScale = 4.5f;
		else if (m.type == MobType::WitherBoss) {
			mobScale = 2.0f;
			if (m.witherInvulnTicks > 0) {
				mobScale -= (static_cast<float>(m.witherInvulnTicks) / 220.0f) * 0.5f;
			}
		}
		else if (m.type == MobType::Donkey) mobScale = m.getEquineAgeScale() * 0.87f;
		else if (m.type == MobType::Mule) mobScale = m.getEquineAgeScale() * 0.92f;
		else if (m.isEquine()) mobScale = m.getEquineAgeScale();
		else if (m.type == MobType::Squid && m.isBaby) mobScale = 0.5f;
		if (m.type == MobType::Slime || m.type == MobType::LavaSlime) {
			float sSz = static_cast<float>(std::max(1, m.slimeSize));
			float sq = std::clamp(m.squish / (sSz * 0.5f + 1.0f), -0.45f, 0.8f);
			float f3 = 1.0f / (sq + 1.0f);
			glScalef(f3 * sSz, (1.0f / f3) * sSz, f3 * sSz);
		} else if (mobScale != 1.0f) {
			glScalef(mobScale, mobScale, mobScale);
		}

		bool creeperWhiteFlash = false;
		float creeperFlashAlpha = 0.0f;
		if (m.type == MobType::Creeper && m.fuseTimer > 0.0f) {
			float sw = std::clamp(m.fuseTimer / 1.5f, 0.0f, 1.0f);
			float v4 = 1.0f + std::sin(sw * 100.0f) * sw * 0.01f;
			float sw4 = sw * sw * sw * sw;
			glScalef((1.0f + sw4 * 0.4f) * v4,
			         (1.0f + sw4 * 0.1f) / v4,
			         (1.0f + sw4 * 0.4f) * v4);
			if ((static_cast<int>(sw * 10.0f) & 1) != 0) {
				creeperWhiteFlash = true;
				creeperFlashAlpha = std::clamp(sw * 0.2f, 0.0f, 1.0f);
			}
		}

		glScalef(-1.0f, -1.0f, 1.0f);
		glTranslatef(0.0f, -24.0f * kPxScale, 0.0f);

		float netHeadYawRad = std::clamp(wrapDegrees(m.headYaw - m.yaw), -65.0f, 65.0f) * kDegToRad;
		float headPitchRad = std::clamp(m.headPitch, -40.0f, 40.0f) * kDegToRad;
		float ageTicks = m.age * 20.0f;
		// MCPE MobRenderer::render L126-130: baby walkPos * 3.0, walkSpeed clamped to 1.0
		float walkPos = m.isBaby ? (m.walkAnimPos * 3.0f) : m.walkAnimPos;
		float walkSpd = std::min(1.0f, m.walkSpeedVis);
		float legSwingRad = std::cos(walkPos * 0.6662f) * 1.4f * walkSpd;

		auto drawCurrentMobGeometry = [&](float cr, float cg, float cb, float ca, bool flatOverlay) {
			auto renderQuadruped = [&](MobModelPart& head, MobModelPart& body,
			                           MobModelPart& l0, MobModelPart& l1, MobModelPart& l2, MobModelPart& l3,
			                           float babyHeadY, float babyHeadZ) {
				if (m.isBaby) {
					glPushMatrix();
					glTranslatef(0.0f, kPxScale * babyHeadY, kPxScale * babyHeadZ);
					head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
					glPushMatrix();
					glScalef(0.5f, 0.5f, 0.5f);
					glTranslatef(0.0f, kPxScale * 24.0f, 0.0f);
					body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
				} else {
					head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					l3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
			};

			switch (m.type) {
			case MobType::Pig: {
				pigModel.head.yRot = netHeadYawRad;
				pigModel.head.xRot = headPitchRad;
				pigModel.leg0.xRot = legSwingRad;
				pigModel.leg3.xRot = legSwingRad;
				pigModel.leg1.xRot = -legSwingRad;
				pigModel.leg2.xRot = -legSwingRad;
				renderQuadruped(pigModel.head, pigModel.body, pigModel.leg0, pigModel.leg1, pigModel.leg2, pigModel.leg3, 4.0f, 4.0f);
				break;
			}
			case MobType::Cow: {
				cowModel.head.yRot = netHeadYawRad;
				cowModel.head.xRot = headPitchRad;
				cowModel.leg0.xRot = legSwingRad;
				cowModel.leg3.xRot = legSwingRad;
				cowModel.leg1.xRot = -legSwingRad;
				cowModel.leg2.xRot = -legSwingRad;
				renderQuadruped(cowModel.head, cowModel.body, cowModel.leg0, cowModel.leg1, cowModel.leg2, cowModel.leg3, 8.0f, 6.0f);
				break;
			}
			case MobType::Sheep: {
				float eatYOff = 6.0f;
				float sheepHeadXRot = headPitchRad;
				if (m.eatTimer > 0.0f) {
					float ticksLeft = m.eatTimer * 20.0f;
					float posScale = 1.0f;
					if (ticksLeft < 4.0f) posScale = ticksLeft * 0.25f;
					else if (ticksLeft > 36.0f) posScale = (40.0f - ticksLeft) * 0.25f;
					eatYOff = 6.0f + posScale * 9.0f;

					if (ticksLeft >= 5.0f && ticksLeft <= 36.0f) {
						sheepHeadXRot = (kPi * 0.07f) * std::sin(((ticksLeft - 4.0f) * 0.03125f) * 28.7f) + (kPi * 0.2f);
					} else {
						sheepHeadXRot = kPi * 0.2f;
					}
				}
				sheepModel.head.yOffset = eatYOff;
				sheepModel.head.yRot = netHeadYawRad;
				sheepModel.head.xRot = sheepHeadXRot;
				sheepModel.leg0.xRot = legSwingRad;
				sheepModel.leg3.xRot = legSwingRad;
				sheepModel.leg1.xRot = -legSwingRad;
				sheepModel.leg2.xRot = -legSwingRad;

				if (!flatOverlay) glDisable(GL_ALPHA_TEST);
				renderQuadruped(sheepModel.head, sheepModel.body, sheepModel.leg0, sheepModel.leg1, sheepModel.leg2, sheepModel.leg3, 8.0f, 4.0f);
				if (!flatOverlay) glEnable(GL_ALPHA_TEST);

				if (!m.isSheared) {
					float fr = 1.0f, fg = 1.0f, fb = 1.0f;
					if (!flatOverlay) {
						if (m.nameTag == "jeb_") {
							float ticks = m.age * 20.0f;
							int n = static_cast<int>(ticks) / 25 + m.id;
							int c0 = ((n % 16) + 16) % 16;
							int c1 = (c0 + 1) % 16;
							float frac = std::fmod(ticks, 25.0f) * 0.04f;
							fr = kPaletteRGB[c0][0] * (1.0f - frac) + kPaletteRGB[c1][0] * frac;
							fg = kPaletteRGB[c0][1] * (1.0f - frac) + kPaletteRGB[c1][1] * frac;
							fb = kPaletteRGB[c0][2] * (1.0f - frac) + kPaletteRGB[c1][2] * frac;
						} else {
							getSheepFleeceRGB(m.woolColor, fr, fg, fb);
						}
					}
					float wr = cr * fr, wg = cg * fg, wb = cb * fb;
					sheepModel.headWool.yOffset = eatYOff;
					sheepModel.headWool.yRot = netHeadYawRad;
					sheepModel.headWool.xRot = sheepHeadXRot;
					sheepModel.leg0Wool.xRot = legSwingRad;
					sheepModel.leg3Wool.xRot = legSwingRad;
					sheepModel.leg1Wool.xRot = -legSwingRad;
					sheepModel.leg2Wool.xRot = -legSwingRad;
					renderQuadruped(sheepModel.headWool, sheepModel.bodyWool, sheepModel.leg0Wool, sheepModel.leg1Wool, sheepModel.leg2Wool, sheepModel.leg3Wool, 8.0f, 4.0f);
				}
				break;
			}
			case MobType::Chicken: {
				chickenModel.head.yRot = netHeadYawRad;
				chickenModel.head.xRot = headPitchRad;
				chickenModel.beak.yRot = netHeadYawRad;
				chickenModel.beak.xRot = headPitchRad;
				chickenModel.wattle.yRot = netHeadYawRad;
				chickenModel.wattle.xRot = headPitchRad;
				chickenModel.rightLeg.xRot = legSwingRad;
				chickenModel.leftLeg.xRot = -legSwingRad;
				chickenModel.rightWing.zRot = m.wingFlap;
				chickenModel.leftWing.zRot = -m.wingFlap;
				if (m.isBaby) {
					glPushMatrix();
					glTranslatef(0.0f, kPxScale * 5.0f, kPxScale * 2.0f);
					chickenModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.beak.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.wattle.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
					glPushMatrix();
					glScalef(0.5f, 0.5f, 0.5f);
					glTranslatef(0.0f, kPxScale * 24.0f, 0.0f);
					chickenModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.rightWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.leftWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
				} else {
					chickenModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.beak.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.wattle.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.rightWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					chickenModel.leftWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Zombie:
			case MobType::Husk:
			case MobType::PigZombie: {
				zombieModel.head.yRot = netHeadYawRad;
				zombieModel.head.xRot = headPitchRad;
				zombieModel.hat.yRot = netHeadYawRad;
				zombieModel.hat.xRot = headPitchRad;
				zombieModel.rightLeg.xRot = legSwingRad;
				zombieModel.leftLeg.xRot = -legSwingRad;

				float sw = m.attackSwing;
				float v10 = std::sin(sw * kPi);
				float v11 = std::sin((1.0f - (1.0f - sw) * (1.0f - sw)) * kPi);
				float armY = 0.1f - v10 * 0.6f;
				float armBaseX = -kPi * 0.5f - (v10 * 1.2f - v11 * 0.4f);
				float armZ = std::cos(ageTicks * 0.09f) * 0.05f + 0.05f;
				float armBobX = std::sin(ageTicks * 0.067f) * 0.05f;
				zombieModel.leftArm.yRot = armY;
				zombieModel.rightArm.yRot = -armY;
				zombieModel.rightArm.zRot = armZ;
				zombieModel.leftArm.zRot = -armZ;
				zombieModel.rightArm.xRot = armBaseX + armBobX;
				zombieModel.leftArm.xRot = armBaseX - armBobX;

				if (m.isBaby) {
					glPushMatrix();
					glScalef(0.75f, 0.75f, 0.75f);
					glTranslatef(0.0f, 16.0f * kPxScale, 0.0f);
					zombieModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (m.type != MobType::Husk) zombieModel.hat.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
					glPushMatrix();
					glScalef(0.5f, 0.5f, 0.5f);
					glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
					zombieModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (!flatOverlay) renderMobHeldItem(zombieModel.rightArm, m.heldItem, cr, cg, cb, light, lastBoundTex, ageTicks);
					glPopMatrix();
				} else {
					zombieModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (m.type != MobType::Husk) zombieModel.hat.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (!flatOverlay) renderMobHeldItem(zombieModel.rightArm, m.heldItem, cr, cg, cb, light, lastBoundTex, ageTicks);
				}
				break;
			}
			case MobType::ZombieVillager: {
				zombieVillagerModel.head.yRot = netHeadYawRad;
				zombieVillagerModel.head.xRot = headPitchRad;
				zombieVillagerModel.nose.yRot = netHeadYawRad;
				zombieVillagerModel.nose.xRot = headPitchRad;
				zombieVillagerModel.rightLeg.xRot = legSwingRad;
				zombieVillagerModel.leftLeg.xRot = -legSwingRad;
				float sw = m.attackSwing;
				float v10 = std::sin(sw * kPi);
				float v11 = std::sin((1.0f - (1.0f - sw) * (1.0f - sw)) * kPi);
				float armY = 0.1f - v10 * 0.6f;
				float armBaseX = -kPi * 0.5f - (v10 * 1.2f - v11 * 0.4f);
				float armZ = std::cos(ageTicks * 0.09f) * 0.05f + 0.05f;
				float armBobX = std::sin(ageTicks * 0.067f) * 0.05f;
				zombieVillagerModel.leftArm.yRot = armY;
				zombieVillagerModel.rightArm.yRot = -armY;
				zombieVillagerModel.rightArm.zRot = armZ;
				zombieVillagerModel.leftArm.zRot = -armZ;
				zombieVillagerModel.rightArm.xRot = armBaseX + armBobX;
				zombieVillagerModel.leftArm.xRot = armBaseX - armBobX;
				if (m.isBaby) {
					glPushMatrix();
					glScalef(0.75f, 0.75f, 0.75f);
					glTranslatef(0.0f, 16.0f * kPxScale, 0.0f);
					zombieVillagerModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
					glPushMatrix();
					glScalef(0.5f, 0.5f, 0.5f);
					glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
					zombieVillagerModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (!flatOverlay) renderMobHeldItem(zombieVillagerModel.rightArm, m.heldItem, cr, cg, cb, light, lastBoundTex, ageTicks);
					glPopMatrix();
				} else {
					zombieVillagerModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					zombieVillagerModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					if (!flatOverlay) renderMobHeldItem(zombieVillagerModel.rightArm, m.heldItem, cr, cg, cb, light, lastBoundTex, ageTicks);
				}
				break;
			}
			case MobType::Skeleton:
			case MobType::Stray:
			case MobType::WitherSkeleton: {
				skeletonModel.head.yRot = netHeadYawRad;
				skeletonModel.head.xRot = headPitchRad;
				skeletonModel.rightLeg.xRot = legSwingRad;
				skeletonModel.leftLeg.xRot = -legSwingRad;

				ItemInstance effectiveHeld = m.heldItem;
				if (effectiveHeld.isNull() || effectiveHeld.getStackSize() <= 0) {
					if (m.type == MobType::WitherSkeleton && Item::mSword_stone) {
						effectiveHeld = ItemInstance(Item::mSword_stone, 1, 0);
					} else if (Item::mBow) {
						effectiveHeld = ItemInstance(Item::mBow, 1, 0);
					}
				}
				const bool holdingBow = (Item::mBow && !effectiveHeld.isNull() && effectiveHeld.getItem() == Item::mBow);

				float armZ = std::cos(ageTicks * 0.09f) * 0.05f + 0.05f;
				float armBobX = std::sin(ageTicks * 0.067f) * 0.05f;
				if (!holdingBow) {
					float sw = m.attackSwing;
					float v10 = std::sin(sw * kPi);
					float v11 = std::sin((1.0f - (1.0f - sw) * (1.0f - sw)) * kPi);
					float armY = 0.1f - v10 * 0.6f;
					skeletonModel.rightArm.yRot = -armY;
					skeletonModel.leftArm.yRot = armY;
					skeletonModel.rightArm.zRot = armZ;
					skeletonModel.leftArm.zRot = -armZ;
					skeletonModel.rightArm.xRot = std::cos(walkPos * 0.6662f + kPi) * 2.0f * walkSpd * 0.5f - (v10 * 1.2f - v11 * 0.4f) + armBobX;
					skeletonModel.leftArm.xRot = std::cos(walkPos * 0.6662f) * 2.0f * walkSpd * 0.5f - armBobX;
				} else {
					skeletonModel.rightArm.yRot = netHeadYawRad - 0.1f;
					skeletonModel.leftArm.yRot = netHeadYawRad + 0.5f;
					skeletonModel.rightArm.zRot = armZ;
					skeletonModel.leftArm.zRot = -armZ;
					skeletonModel.rightArm.xRot = headPitchRad - kPi * 0.5f + armBobX;
					skeletonModel.leftArm.xRot = headPitchRad - kPi * 0.5f - armBobX;
				}

				skeletonModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				skeletonModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				skeletonModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				skeletonModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				skeletonModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				skeletonModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);

				if (m.type == MobType::Stray && !flatOverlay && GuiComponent::bindTexture("textures/entity/skeleton/stray_overlay.png")) {
					lastBoundTex = nullptr;
					strayOverlayModel.head.yRot = skeletonModel.head.yRot;
					strayOverlayModel.head.xRot = skeletonModel.head.xRot;
					strayOverlayModel.rightLeg.xRot = skeletonModel.rightLeg.xRot;
					strayOverlayModel.leftLeg.xRot = skeletonModel.leftLeg.xRot;
					strayOverlayModel.rightArm.yRot = skeletonModel.rightArm.yRot;
					strayOverlayModel.leftArm.yRot = skeletonModel.leftArm.yRot;
					strayOverlayModel.rightArm.zRot = skeletonModel.rightArm.zRot;
					strayOverlayModel.leftArm.zRot = skeletonModel.leftArm.zRot;
					strayOverlayModel.rightArm.xRot = skeletonModel.rightArm.xRot;
					strayOverlayModel.leftArm.xRot = skeletonModel.leftArm.xRot;
					strayOverlayModel.head.render(kPxScale, cr, cg, cb, ca, false);
					strayOverlayModel.body.render(kPxScale, cr, cg, cb, ca, false);
					strayOverlayModel.rightArm.render(kPxScale, cr, cg, cb, ca, false);
					strayOverlayModel.leftArm.render(kPxScale, cr, cg, cb, ca, false);
					strayOverlayModel.rightLeg.render(kPxScale, cr, cg, cb, ca, false);
					strayOverlayModel.leftLeg.render(kPxScale, cr, cg, cb, ca, false);
				}

				if (!flatOverlay) {
					renderMobHeldItem(skeletonModel.rightArm, effectiveHeld, cr, cg, cb, light, lastBoundTex, ageTicks);
				}
				break;
			}
			case MobType::Creeper: {
				creeperModel.head.yRot = netHeadYawRad;
				creeperModel.head.xRot = headPitchRad;
				creeperModel.leg0.xRot = legSwingRad;
				creeperModel.leg3.xRot = legSwingRad;
				creeperModel.leg1.xRot = -legSwingRad;
				creeperModel.leg2.xRot = -legSwingRad;
				creeperModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				creeperModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				creeperModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				creeperModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				creeperModel.leg2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				creeperModel.leg3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::Spider:
			case MobType::CaveSpider: {
				spiderModel.head.yRot = netHeadYawRad;
				spiderModel.head.xRot = headPitchRad;

				constexpr float sr = kPi * 0.25f;
				constexpr float srMid = kPi * 0.185f;
				constexpr float yrOuter = kPi * 0.25f;
				constexpr float yrInner = kPi * 0.125f;

				float c0 = -std::cos(walkPos * 1.3324f) * 0.4f * walkSpd;
				float c1 = -std::cos(walkPos * 1.3324f + kPi) * 0.4f * walkSpd;
				float c2 = -std::cos(walkPos * 1.3324f + kPi * 0.5f) * 0.4f * walkSpd;
				float c3 = -std::cos(walkPos * 1.3324f + kPi * 1.5f) * 0.4f * walkSpd;
				float s0 = std::abs(std::sin(walkPos * 0.6662f) * 0.4f) * walkSpd;
				float s1 = std::abs(std::sin(walkPos * 0.6662f + kPi) * 0.4f) * walkSpd;
				float s2 = std::abs(std::sin(walkPos * 0.6662f + kPi * 0.5f) * 0.4f) * walkSpd;
				float s3 = std::abs(std::sin(walkPos * 0.6662f + kPi * 1.5f) * 0.4f) * walkSpd;

				spiderModel.leg0.zRot = -sr + s0;    spiderModel.leg1.zRot =  sr - s0;
				spiderModel.leg2.zRot = -srMid + s1; spiderModel.leg3.zRot =  srMid - s1;
				spiderModel.leg4.zRot = -srMid + s2; spiderModel.leg5.zRot =  srMid - s2;
				spiderModel.leg6.zRot = -sr + s3;    spiderModel.leg7.zRot =  sr - s3;

				spiderModel.leg0.yRot =  yrOuter + c0; spiderModel.leg1.yRot = -yrOuter - c0;
				spiderModel.leg2.yRot =  yrInner + c1; spiderModel.leg3.yRot = -yrInner - c1;
				spiderModel.leg4.yRot = -yrInner + c2; spiderModel.leg5.yRot =  yrInner - c2;
				spiderModel.leg6.yRot = -yrOuter + c3; spiderModel.leg7.yRot =  yrOuter - c3;

				if (!flatOverlay) glDisable(GL_ALPHA_TEST);
				spiderModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.body0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.body1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg4.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg5.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg6.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				spiderModel.leg7.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				if (!flatOverlay) glEnable(GL_ALPHA_TEST);
				if (!flatOverlay && !m.isDying) {
					glDepthFunc(GL_LEQUAL);
					glDepthMask(GL_FALSE);
					glEnable(GL_POLYGON_OFFSET_FILL);
					glPolygonOffset(-1.0f, -1.0f);
					glEnable(GL_ALPHA_TEST);
					glAlphaFunc(GL_LESS, 0.5f);
					glEnable(GL_BLEND);
					glBlendFunc(GL_ONE, GL_ONE);
					spiderModel.head.render(kPxScale, 1.0f, 1.0f, 1.0f, 1.0f, true);
					glDisable(GL_POLYGON_OFFSET_FILL);
					glDepthMask(GL_TRUE);
					glDepthFunc(GL_LESS);
					glAlphaFunc(GL_GREATER, 0.1f);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_BLEND);
				}
				break;
			}
			case MobType::Wolf: {
				auto getWolfShakeRoll = [&](float offset) -> float {
					float f = std::clamp(m.shakeAnim + offset, 0.0f, 1.0f);
					return std::sin(f * kPi) * std::sin(f * kPi * 11.0f) * 0.15f * kPi;
				};
				wolfModel.head.yRot = netHeadYawRad;
				wolfModel.head.xRot = headPitchRad;
				wolfModel.head.zRot = m.begAnim * 0.35f + (m.isShaking ? getWolfShakeRoll(0.0f) : 0.0f);
				wolfModel.upperBody.zRot = m.isShaking ? getWolfShakeRoll(-0.08f) : 0.0f;
				wolfModel.body.zRot = m.isShaking ? getWolfShakeRoll(-0.16f) : 0.0f;
				wolfModel.tail.zRot = m.isShaking ? getWolfShakeRoll(-0.20f) : 0.0f;
				if (m.isSitting) {
					wolfModel.upperBody.setPos(-1.0f, 16.0f, -3.0f);
					wolfModel.upperBody.xRot = kPi * 0.4f;
					wolfModel.upperBody.yRot = 0.0f;
					wolfModel.body.setPos(0.0f, 18.0f, 0.0f);
					wolfModel.body.xRot = kPi * 0.25f;
					wolfModel.tail.setPos(-1.0f, 21.0f, 6.0f);
					wolfModel.leg0.setPos(-2.5f, 22.0f, 2.0f);
					wolfModel.leg0.xRot = kPi * 1.5f;
					wolfModel.leg1.setPos(0.5f, 22.0f, 2.0f);
					wolfModel.leg1.xRot = kPi * 1.5f;
					wolfModel.leg2.setPos(-2.49f, 17.0f, -4.0f);
					wolfModel.leg2.xRot = 1.85f * kPi;
					wolfModel.leg3.setPos(0.51f, 17.0f, -4.0f);
					wolfModel.leg3.xRot = 1.85f * kPi;
				} else {
					wolfModel.upperBody.setPos(-1.0f, 14.0f, 2.0f);
					wolfModel.upperBody.xRot = kPi * 0.5f;
					wolfModel.body.setPos(0.0f, 14.0f, 2.0f);
					wolfModel.body.xRot = kPi * 0.5f;
					wolfModel.tail.setPos(-1.0f, 12.0f, 8.0f);
					wolfModel.leg0.setPos(-2.5f, 16.0f, 7.0f);
					wolfModel.leg1.setPos(0.5f, 16.0f, 7.0f);
					wolfModel.leg2.setPos(-2.5f, 16.0f, -4.0f);
					wolfModel.leg3.setPos(0.5f, 16.0f, -4.0f);
					wolfModel.leg0.xRot = legSwingRad;
					wolfModel.leg3.xRot = legSwingRad;
					wolfModel.leg1.xRot = -legSwingRad;
					wolfModel.leg2.xRot = -legSwingRad;
				}
				float healthRatio = (m.maxHealth > 0) ? static_cast<float>(m.health) / static_cast<float>(m.maxHealth) : 1.0f;
				wolfModel.tail.xRot = m.isTamed ? (0.55f + healthRatio * 1.15f) : (kPi * 0.25f);
				wolfModel.tail.yRot = m.isAngry ? 0.0f : (std::cos(walkPos * 0.6662f) * 1.4f * walkSpd);

				auto renderWolfParts = [&](float r, float g, float b, float a, bool flat, bool collarOnly) {
					if (m.isBaby) {
						glPushMatrix();
						glTranslatef(0.0f, 5.0f * kPxScale, 2.0f * kPxScale);
						wolfModel.head.render(kPxScale, r, g, b, a, flat);
						glPopMatrix();
						glPushMatrix();
						glScalef(0.5f, 0.5f, 0.5f);
						glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
						wolfModel.body.render(kPxScale, r, g, b, a, flat);
						wolfModel.upperBody.render(kPxScale, r, g, b, a, flat);
						if (!collarOnly) {
							wolfModel.leg0.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg1.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg2.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg3.render(kPxScale, r, g, b, a, flat);
							wolfModel.tail.render(kPxScale, r, g, b, a, flat);
						}
						glPopMatrix();
					} else {
						wolfModel.head.render(kPxScale, r, g, b, a, flat);
						wolfModel.body.render(kPxScale, r, g, b, a, flat);
						wolfModel.upperBody.render(kPxScale, r, g, b, a, flat);
						if (!collarOnly) {
							wolfModel.leg0.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg1.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg2.render(kPxScale, r, g, b, a, flat);
							wolfModel.leg3.render(kPxScale, r, g, b, a, flat);
							wolfModel.tail.render(kPxScale, r, g, b, a, flat);
						}
					}
				};

				if (!flatOverlay && m.isTamed) glDisable(GL_ALPHA_TEST);
				renderWolfParts(cr, cg, cb, ca, flatOverlay, false);
				if (!flatOverlay && m.isTamed) {
					glEnable(GL_ALPHA_TEST);
					glAlphaFunc(GL_GREATER, 0.5f);
					glEnable(GL_POLYGON_OFFSET_FILL);
					glPolygonOffset(-1.0f, -1.0f);
					int ci = m.collarColor & 15;
					float colR = light * kPaletteRGB[ci][0];
					float colG = light * kPaletteRGB[ci][1];
					float colB = light * kPaletteRGB[ci][2];
					renderWolfParts(colR, colG, colB, 1.0f, false, true);
					glDisable(GL_POLYGON_OFFSET_FILL);
					glAlphaFunc(GL_GREATER, 0.1f);
				}
				break;
			}
			case MobType::Ocelot: {
				ocelotModel.head.yRot = netHeadYawRad;
				ocelotModel.head.xRot = headPitchRad;
				if (m.isSitting || m.isSittingOnBlock) {
					ocelotModel.body.xRot = kPi * 0.25f;
					ocelotModel.body.setPos(0.0f, 14.0f, -8.0f);
					ocelotModel.head.setPos(0.0f, 14.0f, -8.0f);
					ocelotModel.tail1.setPos(0.0f, 18.0f, 8.0f);
					ocelotModel.tail1.xRot = 1.727f;
					ocelotModel.tail2.setPos(0.0f, 20.8f, 14.0f);
					ocelotModel.tail2.xRot = 2.67f;
					ocelotModel.frontLegL.setPos(1.2f, 16.0f, -4.0f);
					ocelotModel.frontLegR.setPos(-1.2f, 16.0f, -4.0f);
					ocelotModel.frontLegL.xRot = -0.157f;
					ocelotModel.frontLegR.xRot = -0.157f;
					ocelotModel.backLegL.setPos(1.1f, 21.0f, 1.0f);
					ocelotModel.backLegR.setPos(-1.1f, 21.0f, 1.0f);
					ocelotModel.backLegL.xRot = -kPi * 0.5f;
					ocelotModel.backLegR.xRot = -kPi * 0.5f;
				} else {
					ocelotModel.body.xRot = kPi * 0.5f;
					ocelotModel.body.setPos(0.0f, 12.0f, -10.0f);
					ocelotModel.head.setPos(0.0f, 15.0f, -9.0f);
					ocelotModel.tail1.setPos(0.0f, 15.0f, 8.0f);
					ocelotModel.tail1.xRot = 0.9f;
					ocelotModel.tail2.setPos(0.0f, 20.0f, 13.0f);
					ocelotModel.tail2.xRot = 1.7f + std::cos(walkPos * 0.6662f) * 0.3f * walkSpd;
					ocelotModel.frontLegL.setPos(1.2f, 13.8f, -5.0f);
					ocelotModel.frontLegR.setPos(-1.2f, 13.8f, -5.0f);
					ocelotModel.backLegL.setPos(1.1f, 18.0f, 5.0f);
					ocelotModel.backLegR.setPos(-1.1f, 18.0f, 5.0f);
					ocelotModel.backLegL.xRot = legSwingRad;
					ocelotModel.frontLegR.xRot = legSwingRad;
					ocelotModel.backLegR.xRot = -legSwingRad;
					ocelotModel.frontLegL.xRot = -legSwingRad;
				}
				if (m.isBaby) {
					glPushMatrix();
					glScalef(0.75f, 0.75f, 0.75f);
					glTranslatef(0.0f, 10.0f * kPxScale, 4.0f * kPxScale);
					ocelotModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
					glPushMatrix();
					glScalef(0.5f, 0.5f, 0.5f);
					glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
					ocelotModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.tail1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.tail2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.backLegL.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.backLegR.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.frontLegL.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.frontLegR.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
				} else {
					ocelotModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.tail1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.tail2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.backLegL.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.backLegR.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.frontLegL.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					ocelotModel.frontLegR.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Rabbit: {
				float j = std::sin(m.jumpCompletion * kPi);
				rabbitModel.head.yRot = netHeadYawRad;
				rabbitModel.head.xRot = headPitchRad;
				rabbitModel.nose.yRot = netHeadYawRad;
				rabbitModel.nose.xRot = headPitchRad;
				rabbitModel.earLeft.yRot = netHeadYawRad + 15.0f * kDegToRad;
				rabbitModel.earLeft.xRot = headPitchRad;
				rabbitModel.earRight.yRot = netHeadYawRad - 15.0f * kDegToRad;
				rabbitModel.earRight.xRot = headPitchRad;
				rabbitModel.body.xRot = -20.0f * kDegToRad;
				rabbitModel.tail.xRot = -20.0f * kDegToRad;
				rabbitModel.haunchLeft.xRot = (-20.0f + 50.0f * j) * kDegToRad;
				rabbitModel.haunchRight.xRot = (-20.0f + 50.0f * j) * kDegToRad;
				rabbitModel.rearFootLeft.xRot = (-40.0f * j) * kDegToRad;
				rabbitModel.rearFootRight.xRot = (-40.0f * j) * kDegToRad;
				rabbitModel.frontLegLeft.xRot = (-10.0f - 21.0f * j) * kDegToRad;
				rabbitModel.frontLegRight.xRot = (-10.0f - 21.0f * j) * kDegToRad;

				rabbitModel.rearFootLeft.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.rearFootRight.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.haunchLeft.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.haunchRight.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.frontLegLeft.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.frontLegRight.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.earRight.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.earLeft.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.tail.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				rabbitModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::Horse:
			case MobType::Donkey:
			case MobType::Mule:
			case MobType::SkeletonHorse:
			case MobType::ZombieHorse: {
				// MCPE 1.0.2.1 HorseModel::prepareMobModel: clamp head/neck yaw to [-20, +20] deg
				float horseHeadYawRad = std::clamp(wrapDegrees(m.headYaw - m.yaw), -20.0f, 20.0f) * kDegToRad;
				float rear = m.standingAnim;
				float eat = (1.0f - rear) * m.equineEatAnim;
				float mouth = m.equineMouthAnim;
				float bodyPitch = -rear * 0.7854f; // -45 deg at full rear
				float headPitchEq = (30.0f * kDegToRad + headPitchRad) * (1.0f - rear - eat) +
				                    rear * (15.0f * kDegToRad) +
				                    eat * (120.0f * kDegToRad);
				float cosB = std::cos(bodyPitch);
				float sinB = std::sin(bodyPitch);
				auto attachToBody = [&](MobModelPart& part, float baseX, float baseY, float baseZ, float baseXRot) {
					float dy = baseY - 11.0f;
					float dz = baseZ - 9.0f;
					part.xOffset = baseX;
					part.yOffset = 11.0f + dy * cosB - dz * sinB;
					part.zOffset = 9.0f + dy * sinB + dz * cosB;
					part.xRot = baseXRot + bodyPitch;
				};

				horseModel.body.xRot = bodyPitch;

				// Tail follows body pitch/pivot + swishes on tailCounter or walking
				float tailSwishZ = (m.equineTailCounter > 0)
					? (std::cos(ageTicks * 0.8f) * 0.35f)
					: (std::cos(walkPos * 0.6662f) * 0.15f * walkSpd);
				attachToBody(horseModel.tailA, 0.0f, 3.0f, 14.0f, -65.0f * kDegToRad);
				attachToBody(horseModel.tailB, 0.0f, 3.0f, 14.0f, -65.0f * kDegToRad);
				attachToBody(horseModel.tailC, 0.0f, 3.0f, 14.0f, -80.34f * kDegToRad);
				horseModel.tailA.zRot = tailSwishZ;
				horseModel.tailB.zRot = tailSwishZ;
				horseModel.tailC.zRot = tailSwishZ;

				// Saddle & chest bags follow body pitch/pivot
				attachToBody(horseModel.bag1, -7.5f, 3.0f, 10.0f, 0.0f);
				attachToBody(horseModel.bag2,  4.5f, 3.0f, 10.0f, 0.0f);
				attachToBody(horseModel.saddle,   0.0f, 2.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleB,  0.0f, 2.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleC,  0.0f, 2.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleL,  5.0f, 3.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleL2, 5.0f, 3.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleR, -5.0f, 3.0f, 2.0f, 0.0f);
				attachToBody(horseModel.saddleR2,-5.0f, 3.0f, 2.0f, 0.0f);

				// Neck / head / ears / mane / bridle pivot interpolation for rearing and grazing
				float neckY = rear * -6.0f + eat * 11.0f + (1.0f - rear - eat) * 4.0f;
				float neckZ = rear * -1.0f + eat * -12.0f + (1.0f - rear - eat) * -10.0f;
				auto setNeckPart = [&](MobModelPart& part, float yAdj, float xRotVal) {
					part.yOffset = neckY + yAdj;
					part.zOffset = neckZ;
					part.xRot = xRotVal;
					part.yRot = horseHeadYawRad;
				};
				setNeckPart(horseModel.neck, 0.0f, headPitchEq);
				setNeckPart(horseModel.head, 0.0f, headPitchEq);
				setNeckPart(horseModel.uMouth, -0.05f, headPitchEq - mouth * 0.12f);
				setNeckPart(horseModel.lMouth, 0.0f, headPitchEq + mouth * 0.25f);
				setNeckPart(horseModel.mane, 0.0f, headPitchEq);
				setNeckPart(horseModel.ear1, 0.0f, headPitchEq);
				setNeckPart(horseModel.ear2, 0.0f, headPitchEq);
				setNeckPart(horseModel.muleEarL, 0.0f, headPitchEq);
				setNeckPart(horseModel.muleEarR, 0.0f, headPitchEq);
				horseModel.muleEarL.zRot = 15.0f * kDegToRad;
				horseModel.muleEarR.zRot = -15.0f * kDegToRad;
				setNeckPart(horseModel.saddleMouthL, 0.0f, headPitchEq);
				setNeckPart(horseModel.saddleMouthR, 0.0f, headPitchEq);
				// Reins base rotation is [0, 0, 0] in mobs.json (not +30 deg)
				setNeckPart(horseModel.saddleMouthLine,  0.0f, headPitchEq - 30.0f * kDegToRad);
				setNeckPart(horseModel.saddleMouthLineR, 0.0f, headPitchEq - 30.0f * kDegToRad);
				setNeckPart(horseModel.headSaddle, 0.0f, headPitchEq);

				// Leg animation with knee flexion during walk and rearing kick
				float legBack = std::cos(walkPos * 0.6662f) * 0.8f * walkSpd;
				float legFront = -legBack;
				float sinWalk = std::sin(walkPos * 0.6662f);
				float kneeBack1  = std::max(0.0f,  sinWalk) * 0.55f * walkSpd;
				float kneeBack2  = std::max(0.0f, -sinWalk) * 0.55f * walkSpd;
				float kneeFront1 = std::max(0.0f, -sinWalk) * 0.65f * walkSpd;
				float kneeFront2 = std::max(0.0f,  sinWalk) * 0.65f * walkSpd;
				float rearKick = std::sin(ageTicks * 0.6f) * 0.25f * rear;

				const float frontLegY = -2.0f * rear + 9.0f * (1.0f - rear);
				const float frontLegZ = -2.0f * rear - 8.0f * (1.0f - rear);
				horseModel.leg3A.yOffset = frontLegY;
				horseModel.leg3A.zOffset = frontLegZ;
				horseModel.leg4A.yOffset = frontLegY;
				horseModel.leg4A.zOffset = frontLegZ;

				horseModel.leg1A.xRot = legBack * (1.0f - rear) + rear * 0.35f;
				horseModel.leg1B.xRot = kneeBack1 * (1.0f - rear);
				horseModel.leg1C.xRot = horseModel.leg1B.xRot;
				horseModel.leg2A.xRot = -legBack * (1.0f - rear) + rear * 0.35f;
				horseModel.leg2B.xRot = kneeBack2 * (1.0f - rear);
				horseModel.leg2C.xRot = horseModel.leg2B.xRot;
				horseModel.leg3A.xRot = legFront * (1.0f - rear) - rear * 1.047f + rearKick;
				horseModel.leg3B.xRot = kneeFront1 * (1.0f - rear) + rear * 1.57f;
				horseModel.leg3C.xRot = horseModel.leg3B.xRot;
				horseModel.leg4A.xRot = -legFront * (1.0f - rear) - rear * 1.047f - rearKick;
				horseModel.leg4B.xRot = kneeFront2 * (1.0f - rear) + rear * 1.57f;
				horseModel.leg4C.xRot = horseModel.leg4B.xRot;

				auto renderEquinePass = [&](float pr, float pg, float pb, float pa, bool isOverlay, bool onlyArmorSaddle) {
					auto renderEquineLeg = [&](MobModelPart& upper, MobModelPart& lower, MobModelPart& hoof) {
						glPushMatrix();
						if (m.isBaby) {
							// MCPE 1.0.2.1: foals have slightly taller legs relative to torso
							glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
							glScalef(1.0f, 1.15f, 1.0f);
							glTranslatef(0.0f, -24.0f * kPxScale, 0.0f);
						}
						upper.render(kPxScale, pr, pg, pb, pa, isOverlay);
						glPushMatrix();
						upper.translateTo(kPxScale);
						const float oldBX = lower.xOffset, oldBY = lower.yOffset, oldBZ = lower.zOffset;
						const float oldCX = hoof.xOffset, oldCY = hoof.yOffset, oldCZ = hoof.zOffset;
						lower.xOffset = 0.0f; lower.yOffset = 7.0f; lower.zOffset = 0.0f;
						hoof.xOffset = 0.0f;  hoof.yOffset = 7.0f;  hoof.zOffset = 0.0f;
						lower.render(kPxScale, pr, pg, pb, pa, isOverlay);
						hoof.render(kPxScale, pr, pg, pb, pa, isOverlay);
						lower.xOffset = oldBX; lower.yOffset = oldBY; lower.zOffset = oldBZ;
						hoof.xOffset = oldCX;  hoof.yOffset = oldCY;  hoof.zOffset = oldCZ;
						glPopMatrix();
						glPopMatrix();
					};
					horseModel.body.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.tailA.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.tailB.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.tailC.render(kPxScale, pr, pg, pb, pa, isOverlay);
					renderEquineLeg(horseModel.leg1A, horseModel.leg1B, horseModel.leg1C);
					renderEquineLeg(horseModel.leg2A, horseModel.leg2B, horseModel.leg2C);
					renderEquineLeg(horseModel.leg3A, horseModel.leg3B, horseModel.leg3C);
					renderEquineLeg(horseModel.leg4A, horseModel.leg4B, horseModel.leg4C);
					horseModel.neck.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.head.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.uMouth.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.lMouth.render(kPxScale, pr, pg, pb, pa, isOverlay);
					horseModel.mane.render(kPxScale, pr, pg, pb, pa, isOverlay);
					if (m.type == MobType::Donkey || m.type == MobType::Mule) {
						horseModel.muleEarL.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.muleEarR.render(kPxScale, pr, pg, pb, pa, isOverlay);
					} else {
						horseModel.ear1.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.ear2.render(kPxScale, pr, pg, pb, pa, isOverlay);
					}
					if (!onlyArmorSaddle && m.isChested) {
						horseModel.bag1.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.bag2.render(kPxScale, pr, pg, pb, pa, isOverlay);
					}
					if (!onlyArmorSaddle && m.isSaddled) {
						horseModel.saddle.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleB.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleC.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleL.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleL2.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleR.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleR2.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleMouthL.render(kPxScale, pr, pg, pb, pa, isOverlay);
						horseModel.saddleMouthR.render(kPxScale, pr, pg, pb, pa, isOverlay);
						if (m.riddenByPlayer) {
							horseModel.saddleMouthLine.render(kPxScale, pr, pg, pb, pa, isOverlay);
							horseModel.saddleMouthLineR.render(kPxScale, pr, pg, pb, pa, isOverlay);
						}
						horseModel.headSaddle.render(kPxScale, pr, pg, pb, pa, isOverlay);
					}
				};

				renderEquinePass(cr, cg, cb, ca, flatOverlay, false);
				if (!flatOverlay && m.type == MobType::Horse) {
					if (m.markVariant > 0 && m.markVariant <= 4) {
						static const char* kMarkTex[5] = {
							"textures/entity/horse/horse_markings_none.png",
							"textures/entity/horse/horse_markings_white.png",
							"textures/entity/horse/horse_markings_whitefield.png",
							"textures/entity/horse/horse_markings_whitedots.png",
							"textures/entity/horse/horse_markings_blackdots.png"
						};
						if (GuiComponent::bindTexture(kMarkTex[m.markVariant])) {
							lastBoundTex = nullptr;
							glEnable(GL_BLEND);
							glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
							glEnable(GL_POLYGON_OFFSET_FILL);
							glPolygonOffset(-1.0f, -1.0f);
							renderEquinePass(cr, cg, cb, 1.0f, false, true);
							glDisable(GL_POLYGON_OFFSET_FILL);
							glDisable(GL_BLEND);
						}
					}
					if (m.horseArmorTier >= 1 && m.horseArmorTier <= 4) {
						static const char* kArmorTex[5] = {
							"",
							"textures/entity/horse/armor/horse_armor_leather.tga",
							"textures/entity/horse/armor/horse_armor_iron.png",
							"textures/entity/horse/armor/horse_armor_gold.png",
							"textures/entity/horse/armor/horse_armor_diamond.png"
						};
						if (GuiComponent::bindTexture(kArmorTex[m.horseArmorTier])) {
							lastBoundTex = nullptr;
							float ar = cr, ag = cg, ab = cb;
							if (m.horseArmorTier == 1) {
								ar *= static_cast<float>((m.horseArmorRgb >> 16) & 0xFF) / 255.0f;
								ag *= static_cast<float>((m.horseArmorRgb >> 8) & 0xFF) / 255.0f;
								ab *= static_cast<float>(m.horseArmorRgb & 0xFF) / 255.0f;
								glAlphaFunc(GL_GREATER, 0.5f);
							}
							glEnable(GL_POLYGON_OFFSET_FILL);
							glPolygonOffset(-2.0f, -2.0f);
							renderEquinePass(ar, ag, ab, 1.0f, false, true);
							glDisable(GL_POLYGON_OFFSET_FILL);
							if (m.horseArmorTier == 1) glAlphaFunc(GL_GREATER, 0.1f);
						}
					}
				}
				break;
			}
			case MobType::MushroomCow: {
				cowModel.head.yRot = netHeadYawRad;
				cowModel.head.xRot = headPitchRad;
				cowModel.leg0.xRot = legSwingRad;
				cowModel.leg3.xRot = legSwingRad;
				cowModel.leg1.xRot = -legSwingRad;
				cowModel.leg2.xRot = -legSwingRad;
				renderQuadruped(cowModel.head, cowModel.body, cowModel.leg0, cowModel.leg1, cowModel.leg2, cowModel.leg3, 8.0f, 6.0f);

				if (!m.isBaby && !flatOverlay && GuiComponent::bindTexture("textures/blocks/mushroom_red.png")) {
					lastBoundTex = nullptr;
					auto drawRedMushroom = [&](float mx, float my, float mz, float rotY) {
						glPushMatrix();
						glTranslatef(mx, my, mz);
						glRotatef(rotY, 0.0f, 1.0f, 0.0f);
						glScalef(0.65f, -0.65f, 0.65f);
						glColor4f(light, light, light, 1.0f);
						glBegin(GL_QUADS);
						glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, 0.0f, -0.5f);
						glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.5f, 0.0f,  0.5f);
						glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.5f, 1.0f,  0.5f);
						glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 1.0f, -0.5f);

						glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, 0.0f,  0.5f);
						glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.5f, 0.0f, -0.5f);
						glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.5f, 1.0f, -0.5f);
						glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 1.0f,  0.5f);
						glEnd();
						glPopMatrix();
					};
					// 2 mushrooms on back
					drawRedMushroom( 0.2f,  2.0f * kPxScale,  0.35f,  45.0f);
					drawRedMushroom(-0.1f,  2.0f * kPxScale, -0.10f,  15.0f);
					// 1 mushroom on head
					glPushMatrix();
					cowModel.head.translateTo(kPxScale);
					drawRedMushroom(0.0f, -4.0f * kPxScale, -3.0f * kPxScale, 30.0f);
					glPopMatrix();
				}
				break;
			}
			case MobType::Squid: {
				squidModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				for (int ti = 0; ti < 8; ++ti) {
					squidModel.tentacles[ti].xRot = m.tentacleAngle;
					squidModel.tentacles[ti].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Bat: {
				if (m.isResting) {
					batModel.body.xRot = kPi;
					batModel.body.yOffset = 0.0f;
					batModel.head.yRot = kPi - netHeadYawRad;
					batModel.head.xRot = headPitchRad;
					batModel.head.zRot = kPi;
					batModel.head.setPos(0.0f, -2.0f, 0.0f);
					batModel.rightEar.setPos(0.0f, -2.0f, 0.0f);
					batModel.leftEar.setPos(0.0f, -2.0f, 0.0f);
					batModel.rightEar.zRot = kPi;
					batModel.leftEar.zRot = kPi;
					batModel.rightWing.yRot = 1.25f;
					batModel.leftWing.yRot = -1.25f;
					batModel.rightWingTip.yRot = 0.6f;
					batModel.leftWingTip.yRot = -0.6f;
				} else {
					batModel.head.yRot = netHeadYawRad;
					batModel.head.xRot = headPitchRad;
					batModel.head.zRot = 0.0f;
					batModel.head.setPos(0.0f, 0.0f, 0.0f);
					batModel.rightEar.setPos(0.0f, 0.0f, 0.0f);
					batModel.leftEar.setPos(0.0f, 0.0f, 0.0f);
					batModel.rightEar.zRot = 0.0f;
					batModel.leftEar.zRot = 0.0f;
					batModel.body.yOffset = 0.0f;
					batModel.body.xRot = 0.785f + std::cos(m.age * 6.0f) * 0.15f;
					float flap = std::cos(m.age * 26.0f) * kPi * 0.25f;
					batModel.rightWing.yRot = flap;
					batModel.leftWing.yRot = -flap;
					batModel.rightWingTip.yRot = flap * 0.5f;
					batModel.leftWingTip.yRot = -flap * 0.5f;
				}
				batModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				batModel.rightEar.yRot = batModel.head.yRot;
				batModel.rightEar.xRot = batModel.head.xRot;
				batModel.leftEar.yRot = batModel.head.yRot;
				batModel.leftEar.xRot = batModel.head.xRot;
				batModel.rightEar.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				batModel.leftEar.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				batModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);

				glPushMatrix();
				batModel.body.translateTo(kPxScale);
				batModel.rightWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPushMatrix();
				batModel.rightWing.translateTo(kPxScale);
				batModel.rightWingTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPopMatrix();

				batModel.leftWing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPushMatrix();
				batModel.leftWing.translateTo(kPxScale);
				batModel.leftWingTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPopMatrix();
				glPopMatrix();
				break;
			}
			case MobType::PolarBear: {
				float st = m.standingAnim * m.standingAnim;
				float invSt = 1.0f - st;
				polarBearModel.head.yRot = netHeadYawRad;
				polarBearModel.head.xRot = headPitchRad + st * 0.15f * kPi;
				polarBearModel.head.setPos(0.0f, 10.0f * invSt - 12.0f * st, -16.0f * invSt - 3.0f * st);
				polarBearModel.body.setPos(-2.0f, 9.0f * invSt + 11.0f * st, 12.0f);
				polarBearModel.body.xRot = kPi * (0.5f - 0.35f * st);
				polarBearModel.leg0.xRot = legSwingRad;
				polarBearModel.leg1.xRot = -legSwingRad;
				polarBearModel.leg2.setPos(-3.5f, 14.0f * invSt - 6.0f * st, -8.0f * invSt - 4.0f * st);
				polarBearModel.leg3.setPos( 3.5f, 14.0f * invSt - 6.0f * st, -8.0f * invSt - 4.0f * st);
				polarBearModel.leg2.xRot = -legSwingRad - st * 0.45f * kPi;
				polarBearModel.leg3.xRot =  legSwingRad - st * 0.45f * kPi;

				polarBearModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				polarBearModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				polarBearModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				polarBearModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				polarBearModel.leg2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				polarBearModel.leg3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::Villager: {
				villagerModel.head.yRot = netHeadYawRad;
				villagerModel.head.xRot = headPitchRad;
				villagerModel.nose.yRot = netHeadYawRad;
				villagerModel.nose.xRot = headPitchRad;
				villagerModel.leg0.xRot = std::cos(walkPos * 0.6662f) * 0.7f * walkSpd;
				villagerModel.leg1.xRot = -villagerModel.leg0.xRot;
				if (m.isBaby) {
					glPushMatrix();
					glScalef(1.35f, 1.35f, 1.35f);
					villagerModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					villagerModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();
				} else {
					villagerModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					villagerModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				villagerModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				villagerModel.arms.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				villagerModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				villagerModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::IronGolem: {
				ironGolemModel.head.yRot = netHeadYawRad;
				ironGolemModel.head.xRot = headPitchRad;
				float legTw = ((std::abs(std::fmod(walkPos, 13.0f) - 6.5f) - 3.25f) / 3.25f) * walkSpd;
				ironGolemModel.leg0.xRot = -1.5f * legTw;
				ironGolemModel.leg1.xRot =  1.5f * legTw;
				if (m.attackAnimTicks > 0) {
					float tAtk = ((std::abs(std::fmod(static_cast<float>(m.attackAnimTicks), 10.0f) - 5.0f) - 2.5f) / 2.5f);
					ironGolemModel.arm0.xRot = -2.0f + 1.5f * tAtk;
					ironGolemModel.arm1.xRot = -2.0f + 1.5f * tAtk;
				} else if (m.offerFlowerTicks > 0) {
					ironGolemModel.arm0.xRot = -0.8f;
					ironGolemModel.arm1.xRot = 0.0f;
				} else {
					ironGolemModel.arm0.xRot = (-0.2f + 1.5f * legTw);
					ironGolemModel.arm1.xRot = (-0.2f - 1.5f * legTw);
				}
				ironGolemModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				ironGolemModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				ironGolemModel.arm0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				ironGolemModel.arm1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				ironGolemModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				ironGolemModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);

				if (m.offerFlowerTicks > 0 && !flatOverlay && GuiComponent::bindTexture("textures/blocks/flower_rose.png")) {
					lastBoundTex = nullptr;
					glPushMatrix();
					ironGolemModel.arm0.translateTo(kPxScale);
					glTranslatef(-11.0f * kPxScale, 25.0f * kPxScale, -2.0f * kPxScale);
					glScalef(0.55f, -0.55f, 0.55f);
					glColor4f(light, light, light, 1.0f);
					glBegin(GL_QUADS);
					glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, 0.0f, -0.5f);
					glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.5f, 0.0f,  0.5f);
					glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.5f, 1.0f,  0.5f);
					glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 1.0f, -0.5f);
					glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f, 0.0f,  0.5f);
					glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.5f, 0.0f, -0.5f);
					glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.5f, 1.0f, -0.5f);
					glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f, 1.0f,  0.5f);
					glEnd();
					glPopMatrix();
				}
				break;
			}
			case MobType::SnowGolem: {
				snowGolemModel.head.yRot = netHeadYawRad;
				snowGolemModel.head.xRot = headPitchRad;
				snowGolemModel.piece1.yRot = netHeadYawRad * 0.25f;
				snowGolemModel.arm1.yRot = snowGolemModel.piece1.yRot;
				snowGolemModel.arm2.yRot = snowGolemModel.piece1.yRot + kPi;

				snowGolemModel.piece2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				snowGolemModel.piece1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				snowGolemModel.arm1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				snowGolemModel.arm2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				snowGolemModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);

				if (!m.isSheared && !flatOverlay && Block::mPumpkin) {
					lastBoundTex = nullptr;
					glPushMatrix();
					snowGolemModel.head.translateTo(kPxScale);
					glTranslatef(0.0f, -4.0f * kPxScale, 0.0f);
					glScalef(0.625f, -0.625f, 0.625f);
					GuiComponent::drawBlock3DModel(ItemInstance(Block::mPumpkin, 1, 0), light, false);
					glPopMatrix();
				}
				break;
			}
			case MobType::Slime: {
				slimeModel.inner.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				slimeModel.eye0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				slimeModel.eye1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				slimeModel.mouth.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				if (!flatOverlay) {
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDepthMask(GL_FALSE);
					slimeModel.outer.render(kPxScale, cr, cg, cb, 0.75f, false);
					glDepthMask(GL_TRUE);
					glDisable(GL_BLEND);
				}
				break;
			}
			case MobType::LavaSlime: {
				float sep = !m.onGround ? 0.55f : std::max(0.0f, -m.squish * 0.4f);
				for (int k = 0; k < 8; ++k) {
					lavaSlimeModel.bodyCubes[k].yOffset = -static_cast<float>(7 - k) * sep;
					lavaSlimeModel.bodyCubes[k].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				lavaSlimeModel.insideCube.render(kPxScale, flatOverlay ? cr : 1.0f, flatOverlay ? cg : 1.0f, flatOverlay ? cb : 1.0f, ca, flatOverlay);
				break;
			}
			case MobType::Silverfish: {
				for (int k = 0; k < 7; ++k) {
					float ph = ageTicks * 0.9f + static_cast<float>(k) * 0.15f * kPi;
					silverfishModel.bodyParts[k].yRot = std::cos(ph) * kPi * 0.05f * static_cast<float>(1 + std::abs(k - 2));
					silverfishModel.bodyParts[k].xOffset = std::sin(ph) * 0.35f * static_cast<float>(std::abs(k - 2));
					silverfishModel.bodyParts[k].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				silverfishModel.bodyLayers[0].yRot = silverfishModel.bodyParts[2].yRot;
				silverfishModel.bodyLayers[0].xOffset = silverfishModel.bodyParts[2].xOffset;
				silverfishModel.bodyLayers[1].yRot = silverfishModel.bodyParts[4].yRot;
				silverfishModel.bodyLayers[1].xOffset = silverfishModel.bodyParts[4].xOffset;
				silverfishModel.bodyLayers[2].yRot = silverfishModel.bodyParts[1].yRot;
				silverfishModel.bodyLayers[2].xOffset = silverfishModel.bodyParts[1].xOffset;
				for (int l = 0; l < 3; ++l) {
					silverfishModel.bodyLayers[l].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Witch: {
				witchModel.head.yRot = netHeadYawRad;
				witchModel.head.xRot = headPitchRad;
				witchModel.nose.yRot = netHeadYawRad;
				witchModel.nose.xRot = headPitchRad + ((m.witchDrinkTimer > 0.0f) ? -0.9f : 0.0f);
				witchModel.leg0.xRot = std::cos(walkPos * 0.6662f) * 0.7f * walkSpd;
				witchModel.leg1.xRot = -witchModel.leg0.xRot;
				glPushMatrix();
				witchModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.head.translateTo(kPxScale);
				witchModel.hat.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.hat.translateTo(kPxScale);
				witchModel.hat2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.hat2.translateTo(kPxScale);
				witchModel.hat3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.hat3.translateTo(kPxScale);
				witchModel.hat4.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPopMatrix();
				witchModel.nose.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPushMatrix();
				witchModel.nose.translateTo(kPxScale);
				witchModel.wart.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPopMatrix();
				witchModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.arms.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.leg0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witchModel.leg1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				if (m.witchDrinkTimer > 0.0f && !flatOverlay) {
					lastBoundTex = nullptr;
					std::string potTex = "textures/items/potion_bottle_drinkable.png";
					uint32_t potTint = 0xFFFFFFu;
					if (!m.heldItem.isNull() && m.heldItem.getStackSize() > 0) {
						GuiComponent::getItemSpritePathAndTint(m.heldItem, potTex, potTint);
					}
					glPushMatrix();
					witchModel.nose.translateTo(kPxScale);
					glTranslatef(0.0625f, 0.25f, 0.0f);
					glRotatef(30.0f, 1.0f, 0.0f, 0.0f);
					glRotatef(-5.0f, 0.0f, 1.0f, 0.0f);
					glScalef(0.375f, -0.375f, 0.375f);
					drawMobExtrudedSprite3D(potTex,
					                        cr * (((potTint >> 16) & 0xFF) / 255.0f),
					                        cg * (((potTint >> 8) & 0xFF) / 255.0f),
					                        cb * ((potTint & 0xFF) / 255.0f));
					glPopMatrix();
				}
				break;
			}
			case MobType::Ghast: {
				float gr = flatOverlay ? cr : 1.0f;
				float gg = flatOverlay ? cg : 1.0f;
				float gb = flatOverlay ? cb : 1.0f;
				ghastModel.body.render(kPxScale, gr, gg, gb, ca, flatOverlay);
				for (int t = 0; t < 9; ++t) {
					ghastModel.tentacles[t].xRot = 0.2f * std::sin(ageTicks * 0.3f + static_cast<float>(t)) + 0.4f;
					ghastModel.tentacles[t].render(kPxScale, gr, gg, gb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Blaze: {
				float br = flatOverlay ? cr : 1.0f;
				float bg = flatOverlay ? cg : 1.0f;
				float bb = flatOverlay ? cb : 1.0f;
				blazeModel.head.yRot = netHeadYawRad;
				blazeModel.head.xRot = headPitchRad;
				blazeModel.head.render(kPxScale, br, bg, bb, ca, flatOverlay);
				for (int r = 0; r < 12; ++r) {
					float ringAngle = 0.0f;
					float radius = 9.0f;
					float ry = 2.0f;
					if (r < 4) {
						ringAngle = ageTicks * 0.1f + static_cast<float>(r) * (kPi * 0.5f);
						radius = 9.0f;
						ry = -2.0f + std::cos((static_cast<float>(r) * 2.0f + ageTicks) * 0.25f);
					} else if (r < 8) {
						ringAngle = ageTicks * -0.1f + static_cast<float>(r) * (kPi * 0.5f) + 1.0f;
						radius = 7.0f;
						ry = 2.0f + std::cos((static_cast<float>(r) * 2.0f + ageTicks) * 0.25f);
					} else {
						ringAngle = ageTicks * 0.1f + static_cast<float>(r) * (kPi * 0.5f) + 0.5f;
						radius = 5.0f;
						ry = 11.0f + std::cos((static_cast<float>(r) * 1.5f + ageTicks) * 0.25f);
					}
					blazeModel.upperBodyParts[r].xOffset = std::cos(ringAngle) * radius;
					blazeModel.upperBodyParts[r].zOffset = std::sin(ringAngle) * radius;
					blazeModel.upperBodyParts[r].yOffset = ry;
					blazeModel.upperBodyParts[r].render(kPxScale, br, bg, bb, ca, flatOverlay);
				}
				break;
			}
			case MobType::EnderMan: {
				enderManModel.head.yRot = netHeadYawRad;
				enderManModel.head.xRot = headPitchRad;
				enderManModel.head.yOffset = (m.hasTarget || m.isAngry) ? -19.0f : -14.0f;
				enderManModel.hat.yRot = netHeadYawRad;
				enderManModel.hat.xRot = headPitchRad;
				enderManModel.hat.yOffset = -14.0f;
				if (m.carryBlockId != BlockID::AIR) {
					enderManModel.rightArm.xRot = -0.5f;
					enderManModel.leftArm.xRot = -0.5f;
					enderManModel.rightArm.zRot = 0.05f;
					enderManModel.leftArm.zRot = -0.05f;
				} else {
					enderManModel.rightArm.xRot = -legSwingRad * 0.5f;
					enderManModel.leftArm.xRot = legSwingRad * 0.5f;
					enderManModel.rightArm.zRot = 0.0f;
					enderManModel.leftArm.zRot = 0.0f;
				}
				enderManModel.rightLeg.xRot = legSwingRad * 0.5f;
				enderManModel.leftLeg.xRot = -legSwingRad * 0.5f;
				if (!flatOverlay) glDisable(GL_ALPHA_TEST);
				enderManModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				if (!flatOverlay) glEnable(GL_ALPHA_TEST);
				enderManModel.hat.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				enderManModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				enderManModel.rightArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				enderManModel.leftArm.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				enderManModel.rightLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				enderManModel.leftLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				if (!flatOverlay) {
					glDepthFunc(GL_LEQUAL);
					glDepthMask(GL_FALSE);
					glEnable(GL_POLYGON_OFFSET_FILL);
					glPolygonOffset(-1.0f, -1.0f);
					glEnable(GL_ALPHA_TEST);
					glAlphaFunc(GL_LESS, 0.5f);
					glEnable(GL_BLEND);
					glBlendFunc(GL_ONE, GL_ONE);
					enderManModel.head.render(kPxScale, 1.0f, 1.0f, 1.0f, 1.0f, true);
					glDisable(GL_POLYGON_OFFSET_FILL);
					glDepthMask(GL_TRUE);
					glDepthFunc(GL_LESS);
					glAlphaFunc(GL_GREATER, 0.1f);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_BLEND);
				}
				break;
			}
			case MobType::Guardian:
			case MobType::ElderGuardian: {
				float swimWag = std::sin(m.guardianTailAnim);
				guardianModel.tail0.yRot = swimWag * kPi * 0.05f;
				guardianModel.tail1.yRot = swimWag * kPi * 0.1f;
				guardianModel.tail2.yRot = swimWag * kPi * 0.15f;

				const Vec3 lookT = m.guardianLaserActive ? m.guardianLaserTarget : playerEyePos;
				const Vec3 gEye(m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z);
				const Vec3 d = lookT - gEye;
				const float dLen = d.length();
				if (dLen > 0.05f) {
					const float rRad = renderYaw * kDegToRad;
					const float rightX = -std::cos(rRad);
					const float rightZ = -std::sin(rRad);
					const float rightDot = (d.x * rightX + d.z * rightZ) / dLen;
					const float upDot = d.y / dLen;
					guardianModel.eye.xOffset = std::clamp(rightDot * 1.5f, -1.5f, 1.5f);
					guardianModel.eye.yOffset = std::clamp(-upDot * 1.0f, -1.0f, 1.0f);
				} else {
					guardianModel.eye.xOffset = 0.0f;
					guardianModel.eye.yOffset = 0.0f;
				}

				guardianModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				guardianModel.eye.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				guardianModel.tail0.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPushMatrix();
				guardianModel.tail0.translateTo(kPxScale);
				guardianModel.tail1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				guardianModel.tail1.translateTo(kPxScale);
				guardianModel.tail2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				glPopMatrix();

				static const float kSpikePosX[12] = { 0.0f, 0.0f, 8.0f, -8.0f, -8.0f, 8.0f, 8.0f, -8.0f, 0.0f, 0.0f, 8.0f, -8.0f };
				static const float kSpikePosY[12] = { -8.0f, -8.0f, -8.0f, -8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 8.0f, 8.0f, 8.0f };
				static const float kSpikePosZ[12] = { 8.0f, -8.0f, 0.0f, 0.0f, -8.0f, -8.0f, 8.0f, 8.0f, 8.0f, -8.0f, 0.0f, 0.0f };
				const float baseExt = 1.0f + (m.guardianSpikesAnim - 1.0f) * 0.55f;
				for (int si = 0; si < 12; ++si) {
					float factor = baseExt + std::sin(ageTicks * 1.5f + static_cast<float>(si)) * 0.01f;
					guardianModel.spikepart[si].setPos(kSpikePosX[si] * factor, 16.0f + kSpikePosY[si] * factor, kSpikePosZ[si] * factor);
					guardianModel.spikepart[si].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::Shulker: {
				float peek = m.shulkerPeek;
				shulkerModel.base.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				shulkerModel.head.yRot = netHeadYawRad;
				shulkerModel.head.xRot = headPitchRad;
				shulkerModel.head.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				shulkerModel.lid.yOffset = 24.0f - peek * 8.0f;
				shulkerModel.lid.yRot = (peek > 0.3f) ? ((peek - 0.3f) * kPi) : 0.0f;
				shulkerModel.lid.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::Endermite: {
				for (int bp = 0; bp < 4; ++bp) {
					endermiteModel.bodyParts[bp].yRot = std::cos(ageTicks * 0.9f + bp * 0.15f * kPi) * kPi * 0.05f * static_cast<float>(1 + std::abs(bp - 1));
					endermiteModel.bodyParts[bp].xOffset = std::sin(ageTicks * 0.9f + bp * 0.15f * kPi) * kPi * 0.05f * static_cast<float>(std::abs(bp - 1));
					endermiteModel.bodyParts[bp].render(kPxScale, cr, cg, cb, ca, flatOverlay);
				}
				break;
			}
			case MobType::WitherBoss: {
				const float f = std::cos(ageTicks * 0.1f);
				witherModel.upperBodyPart2.xRot = (0.065f + 0.05f * f) * kPi;
				witherModel.upperBodyPart3.setPos(-2.0f,
				                                  6.9f + std::cos(witherModel.upperBodyPart2.xRot) * 10.0f,
				                                  -0.5f + std::sin(witherModel.upperBodyPart2.xRot) * 10.0f);
				witherModel.upperBodyPart3.xRot = (0.265f + 0.1f * f) * kPi;
				witherModel.head1.yRot = netHeadYawRad;
				witherModel.head1.xRot = headPitchRad;
				witherModel.head2.yRot = wrapDegrees(m.witherHeadYaw[0] - renderYaw) * kDegToRad;
				witherModel.head2.xRot = m.witherHeadPitch[0] * kDegToRad;
				witherModel.head3.yRot = wrapDegrees(m.witherHeadYaw[1] - renderYaw) * kDegToRad;
				witherModel.head3.xRot = m.witherHeadPitch[1] * kDegToRad;

				witherModel.upperBodyPart1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witherModel.upperBodyPart2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witherModel.upperBodyPart3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witherModel.head1.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witherModel.head2.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				witherModel.head3.render(kPxScale, cr, cg, cb, ca, flatOverlay);
				break;
			}
			case MobType::EnderDragon: {
				struct DragonLatencySample {
					float yaw;
					float y;
				};
				auto getDragonLatency = [&](int stepsBack) -> DragonLatencySample {
					if (!m.dragonHistoryInit) return { m.yaw, m.pos.y };
					const int idx = (m.dragonHistoryIdx - stepsBack) & 63;
					return { m.dragonYawHistory[idx], m.dragonPosHistory[idx].y };
				};

				const float flap = m.dragonFlapTime * kPi * 2.0f;
				const float openJaw = (m.dragonPhase == 5 || m.dragonPhase == 1) ? 0.35f : 0.0f;
				enderDragonModel.jaw.xRot = openJaw + (std::sin(flap) + 1.0f) * 0.2f;

				const float bounce = (std::sin(flap - 1.0f) + 1.0f) * (std::sin(flap - 1.0f) + 3.0f);
				const bool isPerched = (m.dragonPhase == 4 || m.dragonPhase == 5);
				const float bobY = isPerched ? 0.0f : (bounce * 0.05f - 0.35f);

				const DragonLatencySample latStart = getDragonLatency(5);
				const DragonLatencySample lat10 = getDragonLatency(10);
				const DragonLatencySample lat0 = getDragonLatency(0);
				const float rotStart = latStart.yaw;
				const float tiltDeg = std::clamp(wrapDegrees(latStart.yaw - lat10.yaw), -35.0f, 35.0f);
				const float headYOffBase = isPerched ? 0.0f : (latStart.y - lat0.y);

				glPushMatrix();
				glTranslatef(0.0f, bobY, 0.0f);

				// 1. Neck: 5 segments chained cumulatively from (0, 20, -12) (0x112f168..0x112f388)
				float xx = 0.0f;
				float yy = 20.0f;
				float zz = -12.0f;
				for (int ni = 0; ni < 5; ++ni) {
					const DragonLatencySample p1 = getDragonLatency(5 - ni);
					const float yWave = std::cos(static_cast<float>(ni) * 0.45f + flap) * 0.15f;
					const float dYawSeg = wrapDegrees(p1.yaw - rotStart);
					enderDragonModel.neck.yRot = dYawSeg * kDegToRad * 1.5f;
					enderDragonModel.neck.xRot = yWave + std::clamp((p1.y - latStart.y) * 0.08f, -0.45f, 0.45f);
					enderDragonModel.neck.zRot = -dYawSeg * kDegToRad * 1.5f;
					enderDragonModel.neck.setPos(xx, yy, zz);
					enderDragonModel.neck.render(kPxScale, cr, cg, cb, ca, flatOverlay);

					yy += std::sin(enderDragonModel.neck.xRot) * 10.0f;
					zz -= std::cos(enderDragonModel.neck.yRot) * std::cos(enderDragonModel.neck.xRot) * 10.0f;
					xx -= std::sin(enderDragonModel.neck.yRot) * std::cos(enderDragonModel.neck.xRot) * 10.0f;
				}

				// 2. Head + articulated child Jaw at tip of 5th neck segment (0x112f38e..0x112f4bc)
				const float headDYaw = wrapDegrees(lat0.yaw - rotStart);
				enderDragonModel.head.setPos(xx, yy, zz);
				enderDragonModel.head.yRot = headDYaw * kDegToRad * 1.5f;
				enderDragonModel.head.xRot = std::clamp(headYOffBase * 0.08f, -0.5f, 0.5f);
				enderDragonModel.head.zRot = -headDYaw * kDegToRad * 1.5f;

				auto drawDragonHeadAndJaw = [&](float dr, float dg, float db, float da, bool flat) {
					enderDragonModel.head.render(kPxScale, dr, dg, db, da, flat);
					glPushMatrix();
					enderDragonModel.head.translateTo(kPxScale);
					enderDragonModel.jaw.render(kPxScale, dr, dg, db, da, flat);
					glPopMatrix();
				};
				drawDragonHeadAndJaw(cr, cg, cb, ca, flatOverlay);

				// 3. Body + Wings + Legs with lateral roll/banking (-tiltDeg * 1.5f) (0x112f4e0..0x112f744)
				glPushMatrix();
				glTranslatef(0.0f, 1.0f, 0.0f);
				glRotatef(-tiltDeg * 1.5f, 0.0f, 0.0f, 1.0f);
				glTranslatef(0.0f, -1.0f, 0.0f);

				enderDragonModel.body.zRot = 0.0f;
				enderDragonModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);

				const float legWave = isPerched ? 0.0f : (std::sin(flap) * 0.2f);
				for (int side = 0; side < 2; ++side) {
					glPushMatrix();
					if (side == 1) glScalef(-1.0f, 1.0f, 1.0f);

					// Wing + WingTip
					enderDragonModel.wing.xRot = 0.125f - std::cos(flap) * 0.2f;
					enderDragonModel.wing.yRot = 0.25f;
					enderDragonModel.wing.zRot = (std::sin(flap) + 0.125f) * 0.8f;
					enderDragonModel.wing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPushMatrix();
					enderDragonModel.wing.translateTo(kPxScale);
					enderDragonModel.wingSkin.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					enderDragonModel.wingTip.zRot = -(std::sin(flap + 2.0f) + 0.5f) * 0.75f;
					enderDragonModel.wingTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					enderDragonModel.wingTip.translateTo(kPxScale);
					enderDragonModel.wingTipSkin.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();

					// Rear Leg (mirrored automatically by side == 1)
					enderDragonModel.rearLeg.setPos(-16.0f, 16.0f, 42.0f);
					enderDragonModel.rearLeg.xRot = (isPerched ? 0.6f : 1.0f) + legWave;
					enderDragonModel.rearLegTip.xRot = isPerched ? 0.9f : 0.5f;
					enderDragonModel.rearFoot.xRot = 0.75f;
					enderDragonModel.rearLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPushMatrix();
					enderDragonModel.rearLeg.translateTo(kPxScale);
					enderDragonModel.rearLegTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					enderDragonModel.rearLegTip.translateTo(kPxScale);
					enderDragonModel.rearFoot.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();

					// Front Leg (mirrored automatically by side == 1)
					enderDragonModel.frontLeg.setPos(-12.0f, 20.0f, 2.0f);
					enderDragonModel.frontLeg.xRot = (isPerched ? 0.9f : 1.3f) + legWave;
					enderDragonModel.frontLegTip.xRot = isPerched ? -0.3f : -0.5f;
					enderDragonModel.frontFoot.xRot = 0.75f;
					enderDragonModel.frontLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPushMatrix();
					enderDragonModel.frontLeg.translateTo(kPxScale);
					enderDragonModel.frontLegTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					enderDragonModel.frontLegTip.translateTo(kPxScale);
					enderDragonModel.frontFoot.render(kPxScale, cr, cg, cb, ca, flatOverlay);
					glPopMatrix();

					glPopMatrix();
				}
				glPopMatrix(); // end body/wings/legs roll

				// 4. Tail: 12 segments chained cumulatively from (0, 10, 60) (0x112f752..0x112f91a)
				float txx = 0.0f;
				float tyy = 10.0f;
				float tzz = 60.0f;
				const DragonLatencySample tailBase = getDragonLatency(11);
				for (int ti = 0; ti < 12; ++ti) {
					const DragonLatencySample tp = getDragonLatency(12 + ti * 2);
					const float tWave = std::cos(static_cast<float>(ti) * 0.45f + flap) * 0.05f;
					const float tDYaw = wrapDegrees(tp.yaw - rotStart);
					enderDragonModel.tail.yRot = tDYaw * kDegToRad * 1.5f;
					enderDragonModel.tail.xRot = std::clamp((tp.y - tailBase.y) * 0.08f, -0.45f, 0.45f) + tWave;
					enderDragonModel.tail.zRot = -tDYaw * kDegToRad * 1.5f;
					enderDragonModel.tail.setPos(txx, tyy, tzz);
					enderDragonModel.tail.render(kPxScale, cr, cg, cb, ca, flatOverlay);

					tyy += std::sin(enderDragonModel.tail.xRot) * 10.0f;
					tzz += std::cos(enderDragonModel.tail.yRot) * std::cos(enderDragonModel.tail.xRot) * 10.0f;
					txx += std::sin(enderDragonModel.tail.yRot) * std::cos(enderDragonModel.tail.xRot) * 10.0f;
				}

				// 5. Emissive eyes pass (with GL_LEQUAL + polygon offset so depth test passes)
				if (!flatOverlay && !m.isDying && GuiComponent::bindTexture("textures/entity/dragon/dragon_eyes.png")) {
					lastBoundTex = nullptr;
					glDepthFunc(GL_LEQUAL);
					glDepthMask(GL_FALSE);
					glEnable(GL_POLYGON_OFFSET_FILL);
					glPolygonOffset(-1.0f, -1.0f);
					glEnable(GL_BLEND);
					glBlendFunc(GL_ONE, GL_ONE);
					drawDragonHeadAndJaw(1.0f, 1.0f, 1.0f, 1.0f, true);
					glDisable(GL_POLYGON_OFFSET_FILL);
					glDepthMask(GL_TRUE);
					glDepthFunc(GL_LESS);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_BLEND);
				}

				glPopMatrix(); // end bobY

				// Death prismatic beams (0x01213ab1)
				if (!flatOverlay && m.isDying && m.dragonDeathTicks > 0) {
					const float dtFrac = std::clamp(static_cast<float>(m.dragonDeathTicks) / 200.0f, 0.0f, 1.0f);
					const int rayCount = static_cast<int>(dtFrac * 24.0f) + 6;
					glDisable(GL_TEXTURE_2D);
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE);
					glDepthMask(GL_FALSE);
					for (int ri = 0; ri < rayCount; ++ri) {
						glPushMatrix();
						glRotatef(m.age * 40.0f + ri * 47.0f, 0.0f, 1.0f, 0.0f);
						glRotatef(ri * 31.0f + m.age * 25.0f, 1.0f, 0.0f, 1.0f);
						const float rLen = 6.0f + dtFrac * 14.0f;
						const float rW = 0.8f + dtFrac * 1.5f;
						glBegin(GL_TRIANGLES);
						glColor4f(1.0f, 1.0f, 1.0f, 0.6f * (1.0f - dtFrac * 0.4f));
						glVertex3f(0.0f, 0.0f, 0.0f);
						glColor4f(1.0f, 0.0f, 1.0f, 0.0f);
						glVertex3f(-rW, rLen, 0.0f);
						glVertex3f(rW, rLen, 0.0f);
						glEnd();
						glPopMatrix();
					}
					glDepthMask(GL_TRUE);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_BLEND);
					glEnable(GL_TEXTURE_2D);
				}
				break;
			}
			}
		};

		// Pass 1: Textured model
		drawCurrentMobGeometry(tr, tg, tb, 1.0f, false);

		// HumanoidMobRenderer armor layer passes (armor1 inflate=+1.0, armor2 inflate=+0.5, leather tint & glint)
		if (isHumanoidMobType(m.type)) {
			const bool isSkel = (m.type == MobType::Skeleton || m.type == MobType::Stray || m.type == MobType::WitherSkeleton);
			const bool isZv = (m.type == MobType::ZombieVillager);
			auto copyPose = [&](HumanoidArmorModelData& am, const MobModelPart& h, const MobModelPart& b,
			                    const MobModelPart& ra, const MobModelPart& la, const MobModelPart& rl, const MobModelPart& ll) {
				am.head.yRot = h.yRot; am.head.xRot = h.xRot;
				am.body.yRot = b.yRot; am.body.xRot = b.xRot;
				am.rightArm.xRot = ra.xRot; am.rightArm.yRot = ra.yRot; am.rightArm.zRot = ra.zRot;
				am.leftArm.xRot = la.xRot; am.leftArm.yRot = la.yRot; am.leftArm.zRot = la.zRot;
				am.rightLeg.xRot = rl.xRot; am.leftLeg.xRot = ll.xRot;
			};
			auto syncArmorModel = [&](HumanoidArmorModelData& am) {
				if (isSkel) {
					copyPose(am, skeletonModel.head, skeletonModel.body, skeletonModel.rightArm, skeletonModel.leftArm, skeletonModel.rightLeg, skeletonModel.leftLeg);
				} else if (isZv) {
					copyPose(am, zombieVillagerModel.head, zombieVillagerModel.body, zombieVillagerModel.rightArm, zombieVillagerModel.leftArm, zombieVillagerModel.rightLeg, zombieVillagerModel.leftLeg);
				} else {
					copyPose(am, zombieModel.head, zombieModel.body, zombieModel.rightArm, zombieModel.leftArm, zombieModel.rightLeg, zombieModel.leftLeg);
				}
			};
			for (int slot = 0; slot < 4; ++slot) {
				const ItemInstance& armInst = m.armorSlots[slot];
				if (armInst.isNull() || armInst.getStackSize() <= 0) continue;
				std::string armTex = getMobArmorTexturePath(armInst, slot == 2);
				if (armTex.empty() || !GuiComponent::bindTexture(armTex)) continue;
				lastBoundTex = nullptr;
				float ar = tr, ag = tg, ab = tb;
				if (const ArmorItem* armPtr = dynamic_cast<const ArmorItem*>(armInst.getItem())) {
					if (armPtr->mModelIndex == 0) {
						Color lc = armPtr->getColor(armInst);
						ar *= lc.r; ag *= lc.g; ab *= lc.b;
					}
				}
				HumanoidArmorModelData& am = (slot == 2) ? armor2Model : armor1Model;
				syncArmorModel(am);
				auto drawSlot = [&](float cr, float cg, float cb, bool flat) {
					if (slot == 0) {
						if (m.isBaby) {
							glPushMatrix();
							glScalef(0.75f, 0.75f, 0.75f);
							glTranslatef(0.0f, 16.0f * kPxScale, 0.0f);
							am.head.render(kPxScale, cr, cg, cb, 1.0f, flat);
							glPopMatrix();
						} else {
							am.head.render(kPxScale, cr, cg, cb, 1.0f, flat);
						}
					} else {
						if (m.isBaby) {
							glPushMatrix();
							glScalef(0.5f, 0.5f, 0.5f);
							glTranslatef(0.0f, 24.0f * kPxScale, 0.0f);
						}
						if (slot == 1) {
							am.body.render(kPxScale, cr, cg, cb, 1.0f, flat);
							am.rightArm.render(kPxScale, cr, cg, cb, 1.0f, flat);
							am.leftArm.render(kPxScale, cr, cg, cb, 1.0f, flat);
						} else if (slot == 2) {
							am.body.render(kPxScale, cr, cg, cb, 1.0f, flat);
							am.rightLeg.render(kPxScale, cr, cg, cb, 1.0f, flat);
							am.leftLeg.render(kPxScale, cr, cg, cb, 1.0f, flat);
						} else if (slot == 3) {
							am.rightLeg.render(kPxScale, cr, cg, cb, 1.0f, flat);
							am.leftLeg.render(kPxScale, cr, cg, cb, 1.0f, flat);
						}
						if (m.isBaby) glPopMatrix();
					}
				};
				drawSlot(ar, ag, ab, false);
				if (armInst.isEnchanted()) {
					renderEnchantGlintOverlay([&]() { drawSlot(0.38f, 0.19f, 0.608f, true); }, ageTicks);
				}
			}
		}

		// Creeper charged armor layer (0x0121217d: geometry.creeper.charged inflate 2.0 + creeper_armor.png)
		if (m.type == MobType::Creeper && m.isPowered) {
			if (GuiComponent::bindTexture("textures/entity/creeper/creeper_armor.png")) {
				lastBoundTex = nullptr;
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
				creeperChargedModel.head.yRot = netHeadYawRad;
				creeperChargedModel.head.xRot = headPitchRad;
				creeperChargedModel.leg0.xRot = legSwingRad;
				creeperChargedModel.leg3.xRot = legSwingRad;
				creeperChargedModel.leg1.xRot = -legSwingRad;
				creeperChargedModel.leg2.xRot = -legSwingRad;

				float uvOff = std::fmod((m.age * 20.0f) * 0.01f, 1.0f);
				glMatrixMode(GL_TEXTURE);
				glPushMatrix();
				glLoadIdentity();
				glTranslatef(uvOff, uvOff, 0.0f);
				glMatrixMode(GL_MODELVIEW);

				glEnable(GL_BLEND);
				glBlendFunc(GL_ONE, GL_ONE);
				glDepthMask(GL_FALSE);
				glDisable(GL_ALPHA_TEST);

				creeperChargedModel.head.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				creeperChargedModel.body.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				creeperChargedModel.leg0.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				creeperChargedModel.leg1.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				creeperChargedModel.leg2.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				creeperChargedModel.leg3.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);

				glMatrixMode(GL_TEXTURE);
				glPopMatrix();
				glMatrixMode(GL_MODELVIEW);
				glDepthMask(GL_TRUE);
				glDisable(GL_BLEND);
				glEnable(GL_ALPHA_TEST);
			}
		}

		// WitherBoss Phase 2 armor shield (wither_armor.png, 0x0123f0f5)
		if (m.type == MobType::WitherBoss && m.isPowered) {
			if (GuiComponent::bindTexture("textures/entity/wither_boss/wither_armor.png")) {
				lastBoundTex = nullptr;
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
				const float f = std::cos(ageTicks * 0.1f);
				witherArmorModel.upperBodyPart2.xRot = (0.065f + 0.05f * f) * kPi;
				witherArmorModel.upperBodyPart3.setPos(-2.0f,
				                                       6.9f + std::cos(witherArmorModel.upperBodyPart2.xRot) * 10.0f,
				                                       -0.5f + std::sin(witherArmorModel.upperBodyPart2.xRot) * 10.0f);
				witherArmorModel.upperBodyPart3.xRot = (0.265f + 0.1f * f) * kPi;
				witherArmorModel.head1.yRot = netHeadYawRad;
				witherArmorModel.head1.xRot = headPitchRad;
				witherArmorModel.head2.yRot = wrapDegrees(m.witherHeadYaw[0] - renderYaw) * kDegToRad;
				witherArmorModel.head2.xRot = m.witherHeadPitch[0] * kDegToRad;
				witherArmorModel.head3.yRot = wrapDegrees(m.witherHeadYaw[1] - renderYaw) * kDegToRad;
				witherArmorModel.head3.xRot = m.witherHeadPitch[1] * kDegToRad;

				const float uOff = std::fmod(std::cos(ageTicks * 0.02f) * 3.0f, 1.0f);
				const float vOff = std::fmod(ageTicks * 0.01f, 1.0f);
				glMatrixMode(GL_TEXTURE);
				glPushMatrix();
				glLoadIdentity();
				glTranslatef(uOff, vOff, 0.0f);
				glMatrixMode(GL_MODELVIEW);

				glEnable(GL_BLEND);
				glBlendFunc(GL_ONE, GL_ONE);
				glDepthMask(GL_FALSE);
				glDisable(GL_ALPHA_TEST);

				witherArmorModel.upperBodyPart1.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				witherArmorModel.upperBodyPart2.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				witherArmorModel.upperBodyPart3.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				witherArmorModel.head1.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				witherArmorModel.head2.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);
				witherArmorModel.head3.render(kPxScale, 0.5f, 0.5f, 0.5f, 1.0f, true);

				glMatrixMode(GL_TEXTURE);
				glPopMatrix();
				glMatrixMode(GL_MODELVIEW);
				glDepthMask(GL_TRUE);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glDisable(GL_BLEND);
				glEnable(GL_ALPHA_TEST);
			}
		}

		// Pass 2: Exact MCPE 0.8.1 MobRenderer::render L163-198 GL_EQUAL untextured color overlay
		// - Hurt or dying: Color4(brightness, 0.0, 0.0, 0.6)
		// - Burning: Color4(0.8, 0.256, 0.0, 0.45)
		// - Creeper fuse flash: Color4(1.0, 1.0, 1.0, creeperFlashAlpha)
		bool hasHurtOrDeathOverlay = (m.hurtTimer > 0.0f || m.isDying);
		if (hasHurtOrDeathOverlay || m.isBurning || creeperWhiteFlash) {
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glDisable(GL_TEXTURE_2D);
			glDisable(GL_ALPHA_TEST);
			glDepthFunc(GL_EQUAL);

			if (m.isBurning) {
				drawCurrentMobGeometry(0.80f, 0.256f, 0.0f, 0.45f, true);
			} else if (hasHurtOrDeathOverlay) {
				drawCurrentMobGeometry(light, 0.0f, 0.0f, 0.60f, true);
			}
			if (creeperWhiteFlash) {
				drawCurrentMobGeometry(1.0f, 1.0f, 1.0f, creeperFlashAlpha, true);
			}

			glDepthFunc(GL_LEQUAL);
			glEnable(GL_ALPHA_TEST);
			glEnable(GL_TEXTURE_2D);
			glDisable(GL_BLEND);
		}

		// EntityRenderer::renderFlame 1:1
		if (m.isBurning) {
			GuiTextureInfo fireTex = GuiComponent::loadTexture("textures/blocks/fire_0.png");
			if (fireTex.id != 0) {
				lastBoundTex = nullptr;
				glPushMatrix();
				glTranslatef(m.pos.x, m.pos.y, m.pos.z);
				float s = m.halfWidth() * 2.0f * 1.4f;
				glScalef(s, s, s);
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, fireTex.id);
				glEnable(GL_ALPHA_TEST);
				glAlphaFunc(GL_GREATER, 0.1f);
				glDisable(GL_CULL_FACE);
				glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				int frame = sAnimateTextures ? (static_cast<int>(m.age * 20.0f) & 31) : 0;
				float v0 = static_cast<float>(frame) / 32.0f;
				float v1 = static_cast<float>(frame + 1) / 32.0f;
				float h = (m.height() / std::max(0.1f, s));
				for (int k = 0; k < 2; ++k) {
					glPushMatrix();
					glRotatef(k * 90.0f, 0.0f, 1.0f, 0.0f);
					glBegin(GL_QUADS);
					glTexCoord2f(0.0f, v1); glVertex3f(-0.5f, 0.0f, 0.0f);
					glTexCoord2f(1.0f, v1); glVertex3f( 0.5f, 0.0f, 0.0f);
					glTexCoord2f(1.0f, v0); glVertex3f( 0.5f, h,    0.0f);
					glTexCoord2f(0.0f, v0); glVertex3f(-0.5f, h,    0.0f);
					glEnd();
					glPopMatrix();
				}
				glPopMatrix();
			}
		}

		glPopMatrix();
	}

	// Render arrows (preserve yaw/pitch when stuck)
	if (!arrows.empty() && GuiComponent::bindTexture("textures/entity/arrows.png")) {
		for (const auto& a : arrows) {
			glPushMatrix();
			glTranslatef(a.pos.x, a.pos.y, a.pos.z);
			glRotatef(a.yaw, 0.0f, 1.0f, 0.0f);
			glRotatef(-a.pitch, 1.0f, 0.0f, 0.0f);
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 0.0f);         glVertex3f(0.0f, -0.09f, -0.45f);
			glTexCoord2f(0.5f, 0.0f);         glVertex3f(0.0f, -0.09f,  0.45f);
			glTexCoord2f(0.5f, 5.0f / 32.0f); glVertex3f(0.0f,  0.09f,  0.45f);
			glTexCoord2f(0.0f, 5.0f / 32.0f); glVertex3f(0.0f,  0.09f, -0.45f);

			glTexCoord2f(0.0f, 0.0f);         glVertex3f(-0.09f, 0.0f, -0.45f);
			glTexCoord2f(0.5f, 0.0f);         glVertex3f(-0.09f, 0.0f,  0.45f);
			glTexCoord2f(0.5f, 5.0f / 32.0f); glVertex3f( 0.09f, 0.0f,  0.45f);
			glTexCoord2f(0.0f, 5.0f / 32.0f); glVertex3f( 0.09f, 0.0f, -0.45f);
			glEnd();
			glPopMatrix();
		}
	}

	glDisable(GL_ALPHA_TEST);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}


namespace {
void putItemList(CompoundTag& tag, const char* key, const ItemInstance* items, int n) {
	auto list = make_unique<ListTag>();
	for (int i = 0; i < n; ++i) {
		ItemInstance it = items[i];
		if (it.isNull() || it.getStackSize() <= 0) continue;
		auto t = it.save();
		if (!t) continue;
		t->putByte("Slot", static_cast<char>(i));
		list->add(std::move(t));
	}
	tag.put(key, std::move(list));
}
void getItemList(const CompoundTag& tag, const char* key, ItemInstance* items, int n) {
	const ListTag* list = tag.getList(key);
	if (!list) return;
	for (size_t i = 0; i < list->size(); ++i) {
		const CompoundTag* t = list->getCompound(i);
		if (!t) continue;
		const int slot = static_cast<uint8_t>(t->getByte("Slot"));
		if (slot < 0 || slot >= n) continue;
		ItemInstance inst;
		inst.load(*t);
		if (!inst.isNull() && inst.isValid() && inst.getStackSize() > 0) items[slot] = inst;
	}
}
} // namespace

bool MobManager::saveMobTag(const WorldMobEntity& m, CompoundTag& tag) {
	if (m.isDying || m.health <= 0) return false;
	tag.putInt("id", 1000);
	tag.putInt("MobType", static_cast<int>(m.type));
	tag.put("Pos", ListTagFloatAdder(m.pos.x)(m.pos.y)(m.pos.z).done());
	tag.put("Motion", ListTagFloatAdder(m.vel.x)(m.vel.y)(m.vel.z).done());
	tag.put("Rotation", ListTagFloatAdder(m.yaw)(m.headPitch).done());
	tag.putFloat("HeadYaw", m.headYaw);
	tag.putInt("Health", m.health);
	tag.putInt("MaxHealth", m.maxHealth);
	tag.putBoolean("IsBaby", m.isBaby);
	tag.putFloat("BabyTimer", m.babyTimer);
	tag.putBoolean("IsTamed", m.isTamed);
	tag.putBoolean("Sitting", m.isSitting);
	tag.putBoolean("IsAngry", m.isAngry);
	tag.putFloat("AngryTime", m.angryTimer);
	tag.putFloat("WolfAngry", m.wolfAngryTimer);
	tag.putInt("Variant", m.variant);
	tag.putInt("MarkVariant", m.markVariant);
	tag.putByte("Color", static_cast<char>(m.woolColor));
	tag.putByte("ShulkerColor", static_cast<char>(m.shulkerColor));
	tag.putByte("CollarColor", static_cast<char>(m.collarColor));
	tag.putBoolean("Sheared", m.isSheared);
	tag.putBoolean("Powered", m.isPowered);
	tag.putBoolean("Saddled", m.isSaddled);
	tag.putBoolean("Chested", m.isChested);
	tag.putInt("ArmorTier", m.horseArmorTier);
	tag.putInt("ArmorRgb", static_cast<int>(m.horseArmorRgb));
	tag.putFloat("JumpStrength", m.jumpStrength);
	tag.putInt("Temper", m.horseTameCounter);
	tag.putFloat("BaseSpeed", m.baseMoveSpeed);
	tag.putString("CustomName", m.nameTag);
	tag.putBoolean("PlayerCreated", m.isCreatedByPlayer);
	tag.putInt("Size", m.slimeSize);
	tag.putBoolean("IsConverting", m.isConverting);
	tag.putFloat("ConvertTime", m.convertTimer);
	tag.putInt("Carried", static_cast<int>(m.carryBlockId));
	tag.putInt("CarriedData", static_cast<int>(m.carryBlockData));
	tag.putByte("AttachFace", static_cast<char>(m.shulkerAttachFace));
	tag.putInt("APX", m.shulkerAttachPos.x);
	tag.putInt("APY", m.shulkerAttachPos.y);
	tag.putInt("APZ", m.shulkerAttachPos.z);
	tag.putInt("Fire", m.onFireTicks);
	tag.putInt("Air", m.airSupply);
	tag.putFloat("FallDistance", m.fallDistance);
	tag.putBoolean("Leashed", m.isLeashed && !m.leashedToPlayer);
	tag.putInt("LeashX", m.leashAnchor.x);
	tag.putInt("LeashY", m.leashAnchor.y);
	tag.putInt("LeashZ", m.leashAnchor.z);
	tag.putInt("Invul", m.witherInvulnTicks);
	tag.putInt("WitherPhase", m.witherPhase);
	tag.putInt("DragonPhase", m.dragonPhase);
	tag.putFloat("OrbitAngle", m.dragonOrbitAngle);
	tag.putBoolean("Clockwise", m.dragonClockwise);
	tag.putFloat("BreedCooldown", m.breedCooldown);
	tag.putFloat("InLove", m.inLoveTimer);
	tag.putFloat("EggTime", m.eggTimer);
	putItemList(tag, "ChestItems", m.chestSlots.data(), 15);
	putItemList(tag, "Armor", m.armorSlots, 4);
	putItemList(tag, "Mainhand", &m.heldItem, 1);
	return true;
}

bool MobManager::loadMobTag(const CompoundTag& tag) {
	const ListTag* posList = tag.getList("Pos");
	if (!posList || posList->size() < 3) return false;
	WorldMobEntity m;
	m.id = mNextId++;
	m.type = static_cast<MobType>(tag.getInt("MobType"));
	m.pos = Vec3(posList->getFloat(0), posList->getFloat(1), posList->getFloat(2));
	m.lastStuckPos = m.pos;
	if (const ListTag* v = tag.getList("Motion"); v && v->size() >= 3) {
		m.vel = Vec3(v->getFloat(0), v->getFloat(1), v->getFloat(2));
	}
	if (const ListTag* r = tag.getList("Rotation"); r && r->size() >= 2) {
		m.yaw = r->getFloat(0);
		m.headPitch = r->getFloat(1);
	}
	m.headYaw = tag.getFloat("HeadYaw");
	m.maxHealth = std::max(1, tag.getInt("MaxHealth"));
	m.health = std::max(1, tag.getInt("Health"));
	m.isBaby = tag.getBoolean("IsBaby");
	m.babyTimer = tag.getFloat("BabyTimer");
	m.isTamed = tag.getBoolean("IsTamed");
	m.isSitting = tag.getBoolean("Sitting");
	m.isAngry = tag.getBoolean("IsAngry");
	m.angryTimer = tag.getFloat("AngryTime");
	m.wolfAngryTimer = tag.getFloat("WolfAngry");
	m.variant = tag.getInt("Variant");
	m.markVariant = tag.getInt("MarkVariant");
	m.woolColor = static_cast<uint8_t>(tag.getByte("Color"));
	m.shulkerColor = static_cast<uint8_t>(tag.getByte("ShulkerColor"));
	m.collarColor = static_cast<uint8_t>(tag.getByte("CollarColor"));
	m.isSheared = tag.getBoolean("Sheared");
	m.isPowered = tag.getBoolean("Powered");
	m.isSaddled = tag.getBoolean("Saddled");
	m.isChested = tag.getBoolean("Chested");
	m.horseArmorTier = tag.getInt("ArmorTier");
	m.horseArmorRgb = static_cast<uint32_t>(tag.getInt("ArmorRgb"));
	m.jumpStrength = tag.getFloat("JumpStrength");
	m.horseTameCounter = tag.getInt("Temper");
	m.nameTag = stripColorCodes(tag.getString("CustomName"));
	m.isCreatedByPlayer = tag.getBoolean("PlayerCreated");
	m.slimeSize = std::max(1, tag.getInt("Size"));
	m.isConverting = tag.getBoolean("IsConverting");
	m.convertTimer = tag.getFloat("ConvertTime");
	m.carryBlockId = static_cast<BlockID>(tag.getInt("Carried"));
	m.carryBlockData = static_cast<DataID>(tag.getInt("CarriedData"));
	m.shulkerAttachFace = static_cast<FacingID>(tag.getByte("AttachFace"));
	m.shulkerAttachPos = BlockPos(tag.getInt("APX"), tag.getInt("APY"), tag.getInt("APZ"));
	m.onFireTicks = tag.getInt("Fire");
	m.airSupply = tag.contains("Air") ? tag.getInt("Air") : 300;
	m.fallDistance = tag.getFloat("FallDistance");
	if (tag.getBoolean("Leashed")) {
		m.isLeashed = true;
		m.leashedToPlayer = false;
		m.leashAnchor = BlockPos(tag.getInt("LeashX"), tag.getInt("LeashY"), tag.getInt("LeashZ"));
	}
	m.witherInvulnTicks = tag.getInt("Invul");
	if (tag.contains("WitherPhase")) m.witherPhase = tag.getInt("WitherPhase");
	m.dragonPhase = tag.getInt("DragonPhase");
	m.dragonOrbitAngle = tag.getFloat("OrbitAngle");
	m.dragonClockwise = tag.getBoolean("Clockwise");
	m.breedCooldown = tag.getFloat("BreedCooldown");
	m.inLoveTimer = tag.getFloat("InLove");
	m.eggTimer = tag.contains("EggTime") ? tag.getFloat("EggTime") : -1.0f;
	getItemList(tag, "ChestItems", m.chestSlots.data(), 15);
	getItemList(tag, "Armor", m.armorSlots, 4);
	getItemList(tag, "Mainhand", &m.heldItem, 1);
	m.age = 1.0f;
	initializeMobAI(m);
	if (tag.contains("MaxHealth")) m.maxHealth = std::max(1, tag.getInt("MaxHealth"));
	if (tag.contains("Health")) m.health = std::clamp(tag.getInt("Health"), 1, m.maxHealth);
	m.isBaby = tag.getBoolean("IsBaby");
	m.babyTimer = tag.getFloat("BabyTimer");
	m.isTamed = tag.getBoolean("IsTamed");
	m.variant = tag.getInt("Variant");
	m.markVariant = tag.getInt("MarkVariant");
	if (tag.contains("JumpStrength")) m.jumpStrength = tag.getFloat("JumpStrength");
	if (tag.contains("BaseSpeed")) m.baseMoveSpeed = tag.getFloat("BaseSpeed");
	if (tag.contains("Invul")) m.witherInvulnTicks = tag.getInt("Invul");
	m.spawnOrigin = m.pos;
	mobs.push_back(std::move(m));
	return true;
}

bool MobManager::spawnMobAt(MobType type, float x, float y, float z, bool isBaby, bool createdByPlayer) {
	static Random eggRng;
	WorldMobEntity m;
	m.id = mNextId++;
	m.type = type;
	m.pos = Vec3(x, y, z);
	m.lastStuckPos = m.pos;
	m.yaw = eggRng.nextFloat() * 360.0f;
	m.headYaw = m.yaw;
	m.headPitch = 0.0f;
	m.maxHealth = getMaxHealthForType(type);
	m.health = m.maxHealth;
	m.isBaby = isBaby;
	m.isCreatedByPlayer = createdByPlayer;
	if (isBaby) m.babyTimer = 1200.0f;
	if (type == MobType::Sheep) {
		m.woolColor = pickRandomSheepColor(eggRng);
	} else if (type == MobType::Slime || type == MobType::LavaSlime) {
		m.slimeSize = 1 << eggRng.nextInt(3);
	}
	initializeMobAI(m);
	SoundEngine::playEntitySound(m.isBaby ? "ambient.baby" : "ambient", getMobEntityName(m.type),
	                             x, y + m.height() * 0.85f, z, m.isBaby);
	mobs.push_back(std::move(m));
	return true;
}

int MobManager::hitchLeashesToFence(const BlockPos& fencePos) {
	int hitched = 0;
	for (auto& m : mobs) {
		if (!m.isDying && m.isLeashed && m.leashedToPlayer) {
			m.leashedToPlayer = false;
			m.leashAnchor = fencePos;
			++hitched;
		}
	}
	return hitched;
}

bool MobManager::releaseLeashesAtFence(const BlockPos& fencePos,
                                       const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem) {
	bool any = false;
	Random& rng = mobRng();
	for (auto& m : mobs) {
		if (m.isLeashed && !m.leashedToPlayer && m.leashAnchor == fencePos) {
			m.isLeashed = false;
			triggerMobEvent(m, "minecraft:on_unleash", rng);
			any = true;
			if (onDropItem && Item::mLead) {
				onDropItem(ItemInstance(Item::mLead, 1, 0),
				           Vec3(fencePos.x + 0.5f, fencePos.y + 0.5f, fencePos.z + 0.5f));
			}
		}
	}
	return any;
}

bool MobManager::hasLeashedToPlayer() const {
	for (const auto& m : mobs) {
		if (!m.isDying && m.isLeashed && m.leashedToPlayer) return true;
	}
	return false;
}

bool MobManager::hasLeashAtFence(const BlockPos& fencePos) const {
	for (const auto& m : mobs) {
		if (!m.isDying && m.isLeashed && !m.leashedToPlayer && m.leashAnchor == fencePos) return true;
	}
	return false;
}

void MobManager::renderEnchantGlintOverlay(const std::function<void()>& drawPass, float ageTicks) {
	if (!drawPass || !GuiComponent::bindTexture("textures/misc/enchanted_item_glint.png")) return;
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_COLOR, GL_ONE);
	glDepthFunc(GL_EQUAL);
	glDepthMask(GL_FALSE);
	glDisable(GL_ALPHA_TEST);

	for (int p = 0; p < 2; ++p) {
		float speed = (p == 0) ? 0.008f : -0.011f;
		float off = std::fmod(ageTicks * speed, 1.0f);
		glMatrixMode(GL_TEXTURE);
		glPushMatrix();
		glLoadIdentity();
		glScalef(0.333f, 0.333f, 0.333f);
		glRotatef(p == 0 ? 30.0f : -50.0f, 0.0f, 0.0f, 1.0f);
		glTranslatef(0.0f, off, 0.0f);
		glMatrixMode(GL_MODELVIEW);
		drawPass();
		glMatrixMode(GL_TEXTURE);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}

	glDepthMask(GL_TRUE);
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
}

void MobManager::renderElytra(bool sneaking, bool gliding, const Vec3& vel, float walkAge, float light, bool enchanted, const std::string& capeTexturePath) {
	static ElytraModelData elytraModel;
	static float sCurXRot = 0.2617994f;
	static float sCurYRot = 0.0f;
	static float sCurZRot = -0.2617994f;
	bool boundCustom = false;
	if (!capeTexturePath.empty()) {
		GuiTextureInfo capeTex = GuiComponent::loadTexture(capeTexturePath);
		if (capeTex.id != 0 && capeTex.hasElytraTexture) {
			glBindTexture(GL_TEXTURE_2D, capeTex.id);
			boundCustom = true;
		}
	}
	if (!boundCustom && !GuiComponent::bindTexture("textures/models/armor/elytra.png")) return;

	// Exact 1:1 ElytraModel::prepareMobModel (0x0112cefc..0x0112d0c4)
	float targetX = 0.2617994f;  // +15 deg
	float targetY = 0.0f;
	float targetZ = -0.2617994f; // -15 deg
	float yOff = 0.0f;
	if (gliding) {
		float k = 1.0f;
		if (vel.y < 0.0f) {
			float len = vel.length();
			if (len > 0.0001f) {
				float ny = vel.y / len;
				k = 1.0f - std::pow(-ny, 1.5f);
			}
		}
		targetX = k * 0.34906585f + (1.0f - k) * 0.2617994f;   // 20 deg / 15 deg
		targetY = 0.0f;
		targetZ = k * -1.57079633f + (1.0f - k) * -0.2617994f; // -90 deg / -15 deg
	} else if (sneaking) {
		yOff = 3.0f;
		targetX = 0.6981317f;  // 40 deg
		targetY = 0.0872665f;  // 5 deg
		targetZ = -0.785398f;  // -45 deg
	}
	sCurXRot += (targetX - sCurXRot) * 0.1f;
	sCurYRot += (targetY - sCurYRot) * 0.1f;
	sCurZRot += (targetZ - sCurZRot) * 0.1f;

	elytraModel.leftWing.yOffset = yOff;
	elytraModel.rightWing.yOffset = yOff;
	elytraModel.leftWing.xRot = sCurXRot;
	elytraModel.leftWing.yRot = sCurYRot;
	elytraModel.leftWing.zRot = sCurZRot;
	elytraModel.rightWing.xRot = sCurXRot;
	elytraModel.rightWing.yRot = -sCurYRot;
	elytraModel.rightWing.zRot = -sCurZRot;

	glPushMatrix();
	glTranslatef(0.0f, 0.0f, 0.125f);
	elytraModel.leftWing.render(kPxScale, light, light, light, 1.0f, false);
	elytraModel.rightWing.render(kPxScale, light, light, light, 1.0f, false);
	if (enchanted) {
		renderEnchantGlintOverlay([&]() {
			elytraModel.leftWing.render(kPxScale, 0.38f, 0.19f, 0.608f, 1.0f, true);
			elytraModel.rightWing.render(kPxScale, 0.38f, 0.19f, 0.608f, 1.0f, true);
		}, walkAge);
	}
	glPopMatrix();
}

void MobManager::renderLeashes(BlockSource& region,
                               const glm::mat4& projection,
                               const glm::mat4& view,
                               const Vec3& playerLeashAnchor,
                               float sunFactor) const {
	bool any = false;
	for (const auto& m : mobs) {
		if (!m.isDying && m.isLeashed) { any = true; break; }
	}
	if (!any) return;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	bool hasTex = GuiComponent::bindTexture("textures/entity/lead_rope.png");

	for (const auto& m : mobs) {
		if (m.isDying || !m.isLeashed) continue;
		Vec3 a(m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z);
		Vec3 b = m.leashedToPlayer
			? playerLeashAnchor
			: Vec3(m.leashAnchor.x + 0.5f, m.leashAnchor.y + 0.5f, m.leashAnchor.z + 0.5f);
		Vec3 d = b - a;
		float len = d.length();
		if (len < 0.01f) continue;
		Vec3 perp(-d.z, 0.0f, d.x);
		float pLen = std::sqrt(perp.x * perp.x + perp.z * perp.z);
		if (pLen > 0.0001f) perp = perp * (1.0f / pLen);
		else perp = Vec3(1.0f, 0.0f, 0.0f);
		constexpr float kHalfW = 0.025f;
		Vec3 offA = perp * kHalfW;
		Vec3 offB(0.0f, kHalfW, 0.0f);

		float light = WorldLighting::sampleWorldBrightness(region, BlockPos(Math::floor(a.x), Math::floor(a.y), Math::floor(a.z)), sunFactor);
		glBegin(GL_TRIANGLE_STRIP);
		for (int s = 0; s <= 24; ++s) {
			float t = static_cast<float>(s) / 24.0f;
			float sag = std::sin(t * kPi) * std::min(0.45f, len * 0.06f);
			Vec3 pt = a + d * t - Vec3(0.0f, sag, 0.0f);
			float shade = ((s & 1) == 0) ? 0.5f : 0.35f;
			float cr = (hasTex ? light : 0.45f * light) * shade * 2.0f;
			float cg = (hasTex ? light : 0.35f * light) * shade * 2.0f;
			float cb = (hasTex ? light : 0.22f * light) * shade * 2.0f;
			glColor4f(std::min(1.0f, cr), std::min(1.0f, cg), std::min(1.0f, cb), 1.0f);
			glTexCoord2f(0.0f, t); glVertex3f(pt.x - offA.x, pt.y, pt.z - offA.z);
			glTexCoord2f(1.0f, t); glVertex3f(pt.x + offA.x, pt.y, pt.z + offA.z);
		}
		glEnd();
		glBegin(GL_TRIANGLE_STRIP);
		for (int s = 0; s <= 24; ++s) {
			float t = static_cast<float>(s) / 24.0f;
			float sag = std::sin(t * kPi) * std::min(0.45f, len * 0.06f);
			Vec3 pt = a + d * t - Vec3(0.0f, sag, 0.0f);
			float shade = ((s & 1) == 0) ? 0.5f : 0.35f;
			float cr = (hasTex ? light : 0.45f * light) * shade * 2.0f;
			float cg = (hasTex ? light : 0.35f * light) * shade * 2.0f;
			float cb = (hasTex ? light : 0.22f * light) * shade * 2.0f;
			glColor4f(std::min(1.0f, cr), std::min(1.0f, cg), std::min(1.0f, cb), 1.0f);
			glTexCoord2f(0.0f, t); glVertex3f(pt.x, pt.y - offB.y, pt.z);
			glTexCoord2f(1.0f, t); glVertex3f(pt.x, pt.y + offB.y, pt.z);
		}
		glEnd();
	}

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

void MobManager::renderGuardianBeams(const glm::mat4& projection,
                                     const glm::mat4& view) const {
	bool anyBeam = false;
	for (const auto& m : mobs) {
		if (!m.isDying && (m.type == MobType::Guardian || m.type == MobType::ElderGuardian) &&
		    m.guardianLaserActive && m.guardianAttackTicks > 0) {
			anyBeam = true;
			break;
		}
	}
	if (!anyBeam) return;
	if (!GuiComponent::bindTexture("textures/entity/guardian_beam.png")) return;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glEnable(GL_TEXTURE_2D);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDisable(GL_CULL_FACE);
	glDepthMask(GL_FALSE);

	for (const auto& m : mobs) {
		if (m.isDying || (m.type != MobType::Guardian && m.type != MobType::ElderGuardian)) continue;
		if (!m.guardianLaserActive || m.guardianAttackTicks <= 0) continue;

		const float duration = (m.type == MobType::ElderGuardian) ? 60.0f : 80.0f;
		const float scale = std::clamp(static_cast<float>(m.guardianAttackTicks) / duration, 0.0f, 1.0f);
		const float cr = 0.25f + scale * 0.75f;
		const float cg = 0.125f + scale * 0.75f;
		const float cb = 0.50f - scale * 0.45f;

		const Vec3 src(m.pos.x, m.pos.y + m.height() * 0.5f, m.pos.z);
		const Vec3 dst = m.guardianLaserTarget;
		const Vec3 d = dst - src;
		const float len = d.length();
		if (len < 0.05f) continue;

		const Vec3 fwd = d / len;
		const Vec3 refUp = (std::abs(fwd.y) < 0.9f) ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(1.0f, 0.0f, 0.0f);
		const Vec3 u0 = fwd.cross(refUp).normalized();
		const Vec3 v0 = fwd.cross(u0).normalized();

		const float rot = m.age * 3.0f;
		const float cR = std::cos(rot), sR = std::sin(rot);
		const Vec3 axisA = (u0 * cR + v0 * sR) * 0.12f;
		const Vec3 axisB = (u0 * (-sR) + v0 * cR) * 0.12f;
		const float vScroll = -m.age * 1.5f;
		const float vEnd = vScroll + len * 0.5f;

		glColor4f(cr, cg, cb, 0.85f);
		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, vScroll); glVertex3f(src.x - axisA.x, src.y - axisA.y, src.z - axisA.z);
		glTexCoord2f(1.0f, vScroll); glVertex3f(src.x + axisA.x, src.y + axisA.y, src.z + axisA.z);
		glTexCoord2f(1.0f, vEnd);    glVertex3f(dst.x + axisA.x, dst.y + axisA.y, dst.z + axisA.z);
		glTexCoord2f(0.0f, vEnd);    glVertex3f(dst.x - axisA.x, dst.y - axisA.y, dst.z - axisA.z);

		glTexCoord2f(0.0f, vScroll); glVertex3f(src.x - axisB.x, src.y - axisB.y, src.z - axisB.z);
		glTexCoord2f(1.0f, vScroll); glVertex3f(src.x + axisB.x, src.y + axisB.y, src.z + axisB.z);
		glTexCoord2f(1.0f, vEnd);    glVertex3f(dst.x + axisB.x, dst.y + axisB.y, dst.z + axisB.z);
		glTexCoord2f(0.0f, vEnd);    glVertex3f(dst.x - axisB.x, dst.y - axisB.y, dst.z - axisB.z);
		glEnd();
	}

	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

// MCPE 1.0.2.1 EnderCrystalRenderer::tessellateCrystalBeam (0x01212a48) + entity_beam material:
// Tapered 8-sided cylinder (radius 0.15 black at start -> radius 0.75 white at end), ALPHA_TEST > 0.5, no blend, scrolling V.
void MobManager::drawCrystalBeam(const Vec3& start, const Vec3& end, float ageSeconds) {
	const Vec3 d = end - start;
	const float len = d.length();
	if (len < 0.0001f) return;

	const Vec3 dir = d / len;
	const Vec3 refUp(0.0f, 1.0f, 0.0f);
	const Vec3 tmp = refUp.cross(dir);
	Vec3 u = tmp.cross(dir);
	if (u.length() < 0.0001f) {
		u = Vec3(1.0f, 0.0f, 0.0f);
	} else {
		u = u.normalized();
	}
	Vec3 v = u.cross(dir);
	if (v.length() < 0.0001f) {
		v = Vec3(0.0f, 0.0f, 1.0f);
	} else {
		v = v.normalized();
	}

	constexpr float kRadiusEnd = 0.75f;
	constexpr float kStartTaper = 0.2f; // 0.75 * 0.2 = 0.15 at dragon/target end
	constexpr float kTwoPi = 6.283185307f;
	const float vAnim = (ageSeconds * 20.0f) * 0.01f; // EnderDragonRenderer::renderEffects: (tickCount + a) * 0.01f

	glBegin(GL_TRIANGLE_STRIP);
	for (int i = 0; i <= 8; ++i) {
		const float angle = static_cast<float>(i & 7) * (kTwoPi * 0.125f);
		const float ca = std::cos(angle) * kRadiusEnd;
		const float sa = std::sin(angle) * kRadiusEnd;
		const Vec3 radial = u * ca + v * sa;
		const float uCoord = static_cast<float>(i) * 0.125f;

		glColor4f(0.0f, 0.0f, 0.0f, 1.0f);
		glTexCoord2f(uCoord, vAnim);
		glVertex3f(start.x + radial.x * kStartTaper,
		           start.y + radial.y * kStartTaper,
		           start.z + radial.z * kStartTaper);

		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glTexCoord2f(uCoord, 1.0f + vAnim);
		glVertex3f(end.x + radial.x,
		           end.y + radial.y,
		           end.z + radial.z);
	}
	glEnd();
}

void MobManager::renderDragonHealBeams(const glm::mat4& projection,
                                       const glm::mat4& view,
                                       const std::vector<Vec3>& crystalCenters,
                                       const std::vector<std::pair<Vec3, Vec3>>& extraCrystalBeams,
                                       float extraBeamAgeSeconds) const {
	bool anyBeam = !extraCrystalBeams.empty();
	if (!anyBeam) {
		for (const auto& m : mobs) {
			if (!m.isDying && m.type == MobType::EnderDragon && m.dragonHasHealBeam) {
				anyBeam = true;
				break;
			}
		}
	}
	if (!anyBeam) return;
	if (!GuiComponent::bindTexture("textures/entity/endercrystal/endercrystal_beam.png")) return;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glEnable(GL_TEXTURE_2D);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	// Match entity_beam:entity_nocull (ALPHA_TEST + COLOR_BASED, depth writes enabled, no blend)
	glDisable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.5f);
	glDisable(GL_CULL_FACE);
	glDepthMask(GL_TRUE);
	glShadeModel(GL_SMOOTH);

	for (const auto& m : mobs) {
		if (m.isDying || m.type != MobType::EnderDragon || !m.dragonHasHealBeam) continue;
		const Vec3 start = m.pos + Vec3(0.0f, 1.0f, 0.0f);
		Vec3 end = m.dragonHealCrystalPos + Vec3(0.0f, 1.15f, 0.0f);
		for (const Vec3& cc : crystalCenters) {
			const float dx = cc.x - m.dragonHealCrystalPos.x;
			const float dz = cc.z - m.dragonHealCrystalPos.z;
			if (dx * dx + dz * dz <= 2.25f) {
				end = cc;
				break;
			}
		}
		drawCrystalBeam(start, end, m.age);
	}

	for (const auto& beam : extraCrystalBeams) {
		drawCrystalBeam(beam.first, beam.second, extraBeamAgeSeconds);
	}

	glDisable(GL_ALPHA_TEST);
	glEnable(GL_CULL_FACE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}
