#pragma once

#include <algorithm>
#include <cmath>
#include <vector>
#include <glad/glad.h>
#include "common/client/gui/GuiComponent.h"
#include "client/game/WorldLighting.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "world/level/material/Material.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"
#include "util/Math.h"

namespace BoatSystem {

struct BoatEntity {
	int entityId = 1;
	int woodType = 0; // 0..5: oak, spruce, birch, jungle, acacia, darkoak
	float posX = 0.0f, posY = 0.0f, posZ = 0.0f;
	float prevPosX = 0.0f, prevPosY = 0.0f, prevPosZ = 0.0f;
	float motionX = 0.0f, motionY = 0.0f, motionZ = 0.0f;
	float yaw = 0.0f, prevYaw = 0.0f;
	float damage = 0.0f;
	int hurtTime = 0;
	bool onGround = false;
	bool inWater = false;
	bool riderIsPlayer = false;
	AABB bb;

	void setPos(float x, float y, float z) {
		posX = x;
		posY = y;
		posZ = z;
		bb.set(x - 0.7f, y, z - 0.7f, x + 0.7f, y + 0.6f, z + 0.7f);
	}

	float getRideHeight() const {
		return 0.1f;
	}

	void tick(BlockSource& region, float riderForward, float riderStrafe) {
		prevPosX = posX;
		prevPosY = posY;
		prevPosZ = posZ;
		prevYaw = yaw;
		if (hurtTime > 0) --hurtTime;
		if (damage > 0.0f) damage = std::max(0.0f, damage - 1.0f);

		BlockPos center(Math::floor(posX), Math::floor(posY + 0.1f), Math::floor(posZ));
		inWater = region.getMaterial(center).isType(MaterialType::Water);
		bool waterAbove = region.getMaterial(BlockPos(Math::floor(posX), Math::floor(posY + 0.45f), Math::floor(posZ))).isType(MaterialType::Water);

		if (riderIsPlayer) {
			yaw -= riderStrafe * 3.8f;
			if (std::abs(riderForward) > 0.05f) {
				float rad = yaw * (3.14159265f / 180.0f);
				float accel = inWater ? 0.055f : 0.020f;
				motionX += -std::sin(rad) * riderForward * accel;
				motionZ += std::cos(rad) * riderForward * accel;
			}
		}

		if (waterAbove) {
			motionY += 0.06f;
		} else if (inWater) {
			float targetY = static_cast<float>(center.y) + 0.76f;
			motionY += (targetY - posY) * 0.25f;
			motionY *= 0.6f;
		} else {
			motionY -= 0.04f;
		}

		float drag = inWater ? 0.90f : (onGround ? 0.50f : 0.96f);
		motionX *= drag;
		motionZ *= drag;
		motionY *= 0.95f;

		float dx = motionX, dy = motionY, dz = motionZ;
		std::vector<AABB>& boxes = region.fetchCollisionShapes(region, bb.expanded(Vec3(dx, dy, dz)), nullptr, false, nullptr);
		for (const auto& box : boxes) dy = box.clipYCollide(bb, dy);
		bb.move(0.0f, dy, 0.0f);
		onGround = (motionY != dy && motionY < 0.0f);
		if (motionY != dy) motionY = 0.0f;

		for (const auto& box : boxes) dx = box.clipXCollide(bb, dx);
		bb.move(dx, 0.0f, 0.0f);
		if (motionX != dx) motionX = 0.0f;

		for (const auto& box : boxes) dz = box.clipZCollide(bb, dz);
		bb.move(0.0f, 0.0f, dz);
		if (motionZ != dz) motionZ = 0.0f;

		posX = (bb.min.x + bb.max.x) * 0.5f;
		posY = bb.min.y;
		posZ = (bb.min.z + bb.max.z) * 0.5f;
	}
};

inline std::vector<BoatEntity>& getBoats() {
	static std::vector<BoatEntity> boats;
	return boats;
}

inline int& getNextBoatId() {
	static int nextId = 1;
	return nextId;
}

inline void clear() {
	getBoats().clear();
	getNextBoatId() = 1;
}

inline BoatEntity& spawnBoat(float x, float y, float z, int woodType = 0, float yawDeg = 0.0f) {
	BoatEntity b;
	b.entityId = getNextBoatId()++;
	b.woodType = std::clamp(woodType, 0, 5);
	b.yaw = b.prevYaw = yawDeg;
	b.setPos(x, y, z);
	b.prevPosX = x; b.prevPosY = y; b.prevPosZ = z;
	getBoats().push_back(b);
	return getBoats().back();
}

inline BoatEntity* findById(int id) {
	if (id <= 0) return nullptr;
	for (auto& b : getBoats()) {
		if (b.entityId == id) return &b;
	}
	return nullptr;
}

inline int raycastBoat(const Vec3& origin, const Vec3& dir, float maxDist, float& outDist) {
	const auto& boats = getBoats();
	float bestT = maxDist;
	int bestIdx = -1;
	for (size_t i = 0; i < boats.size(); ++i) {
		const AABB& b = boats[i].bb;
		float tmin = 0.0f, tmax = bestT;
		for (int a = 0; a < 3; ++a) {
			float o = (a == 0) ? origin.x : (a == 1 ? origin.y : origin.z);
			float d = (a == 0) ? dir.x : (a == 1 ? dir.y : dir.z);
			float bmin = (a == 0) ? b.min.x : (a == 1 ? b.min.y : b.min.z);
			float bmax = (a == 0) ? b.max.x : (a == 1 ? b.max.y : b.max.z);
			if (std::abs(d) < 1e-6f) {
				if (o < bmin || o > bmax) { tmin = 1e9f; break; }
			} else {
				float inv = 1.0f / d;
				float t1 = (bmin - o) * inv;
				float t2 = (bmax - o) * inv;
				if (t1 > t2) std::swap(t1, t2);
				tmin = std::max(tmin, t1);
				tmax = std::min(tmax, t2);
				if (tmin > tmax) { tmin = 1e9f; break; }
			}
		}
		if (tmin < bestT && tmin >= 0.0f) {
			bestT = tmin;
			bestIdx = static_cast<int>(i);
		}
	}
	outDist = bestT;
	return bestIdx;
}

inline void tickAll(BlockSource& region, int& ridingBoatId, float riderForward, float riderStrafe) {
	auto& boats = getBoats();
	for (size_t i = 0; i < boats.size();) {
		BoatEntity& b = boats[i];
		b.riderIsPlayer = (ridingBoatId == b.entityId);
		b.tick(region, b.riderIsPlayer ? riderForward : 0.0f, b.riderIsPlayer ? riderStrafe : 0.0f);
		if (b.posY < -64.0f) {
			if (ridingBoatId == b.entityId) ridingBoatId = 0;
			boats[i] = boats.back();
			boats.pop_back();
			continue;
		}
		++i;
	}
}

inline const char* getBoatTexturePath(int woodType) {
	static const char* kTex[6] = {
		"textures/entity/boat/boat_oak.png",
		"textures/entity/boat/boat_spruce.png",
		"textures/entity/boat/boat_birch.png",
		"textures/entity/boat/boat_jungle.png",
		"textures/entity/boat/boat_acacia.png",
		"textures/entity/boat/boat_darkoak.png"
	};
	return kTex[std::clamp(woodType, 0, 5)];
}

inline void drawBoatPart(float x0, float y0, float z0, float x1, float y1, float z1,
                         int u, int v, int sizeX, int sizeY, int sizeZ, float light) {
	const float texW = 128.0f, texH = 64.0f;
	const float sx = static_cast<float>(sizeX);
	const float sy = static_cast<float>(sizeY);
	const float sz = static_cast<float>(sizeZ);
	const float fu = static_cast<float>(u);
	const float fv = static_cast<float>(v);
	auto q = [](float ax, float ay, float az, float bx, float by, float bz,
	            float cx, float cy, float cz, float dx, float dy, float dz,
	            float u0, float v0, float u1, float v1) {
		glTexCoord2f(u0, v0); glVertex3f(ax, ay, az);
		glTexCoord2f(u1, v0); glVertex3f(bx, by, bz);
		glTexCoord2f(u1, v1); glVertex3f(cx, cy, cz);
		glTexCoord2f(u0, v1); glVertex3f(dx, dy, dz);
	};
	glBegin(GL_QUADS);
	// +Y
	glColor4f(light, light, light, 1.0f);
	q(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1,
	  (fu + sz) / texW, fv / texH, (fu + sz + sx) / texW, (fv + sz) / texH);
	// -Y
	glColor4f(light * 0.70f, light * 0.70f, light * 0.70f, 1.0f);
	q(x0, y0, z1, x1, y0, z1, x1, y0, z0, x0, y0, z0,
	  (fu + sz + sx) / texW, fv / texH, (fu + sz + sx + sx) / texW, (fv + sz) / texH);
	// -Z
	glColor4f(light * 0.90f, light * 0.90f, light * 0.90f, 1.0f);
	q(x1, y1, z0, x0, y1, z0, x0, y0, z0, x1, y0, z0,
	  (fu + sz + sx + sz) / texW, (fv + sz) / texH, (fu + sz + sx + sz + sx) / texW, (fv + sz + sy) / texH);
	// +Z
	glColor4f(light * 0.90f, light * 0.90f, light * 0.90f, 1.0f);
	q(x0, y1, z1, x1, y1, z1, x1, y0, z1, x0, y0, z1,
	  (fu + sz) / texW, (fv + sz) / texH, (fu + sz + sx) / texW, (fv + sz + sy) / texH);
	// -X
	glColor4f(light * 0.82f, light * 0.82f, light * 0.82f, 1.0f);
	q(x0, y1, z0, x0, y1, z1, x0, y0, z1, x0, y0, z0,
	  fu / texW, (fv + sz) / texH, (fu + sz) / texW, (fv + sz + sy) / texH);
	// +X
	glColor4f(light * 0.82f, light * 0.82f, light * 0.82f, 1.0f);
	q(x1, y1, z1, x1, y1, z0, x1, y0, z0, x1, y0, z1,
	  (fu + sz + sx) / texW, (fv + sz) / texH, (fu + sz + sx + sz) / texW, (fv + sz + sy) / texH);
	glEnd();
}

inline void renderAll(BlockSource& region, float alpha, float sunFactor) {
	const auto& boats = getBoats();
	if (boats.empty()) return;
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);
	glDisable(GL_CULL_FACE);

	const float s = 1.0f / 16.0f;
	for (const auto& b : boats) {
		if (!GuiComponent::bindTexture(getBoatTexturePath(b.woodType))) continue;
		float ix = b.prevPosX + (b.posX - b.prevPosX) * alpha;
		float iy = b.prevPosY + (b.posY - b.prevPosY) * alpha;
		float iz = b.prevPosZ + (b.posZ - b.prevPosZ) * alpha;
		float yawDiff = b.yaw - b.prevYaw;
		while (yawDiff < -180.0f) yawDiff += 360.0f;
		while (yawDiff >= 180.0f) yawDiff -= 360.0f;
		float ryaw = b.prevYaw + yawDiff * alpha;
		float light = std::clamp(WorldLighting::sampleWorldBrightness(
			region, BlockPos(Math::floor(ix), Math::floor(iy + 0.3f), Math::floor(iz)), sunFactor), 0.25f, 1.0f);

		glPushMatrix();
		glTranslatef(ix, iy, iz);
		glRotatef(90.0f - ryaw, 0.0f, 1.0f, 0.0f);
		// MCPE 1.0.2.1 BoatModel (128x64): bottom (28x3x16), front/back (18x6x2), left/right (28x6x2)
		drawBoatPart(-14.0f * s, 0.0f, -8.0f * s, 14.0f * s, 3.0f * s, 8.0f * s, 0, 0, 28, 3, 16, light);
		// Back (-X) & Front (+X)
		glPushMatrix();
		glTranslatef(-15.0f * s, 3.0f * s, 0.0f);
		glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
		drawBoatPart(-9.0f * s, 0.0f, -1.0f * s, 9.0f * s, 6.0f * s, 1.0f * s, 0, 19, 18, 6, 2, light);
		glPopMatrix();

		glPushMatrix();
		glTranslatef(15.0f * s, 3.0f * s, 0.0f);
		glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
		drawBoatPart(-9.0f * s, 0.0f, -1.0f * s, 9.0f * s, 6.0f * s, 1.0f * s, 0, 27, 18, 6, 2, light);
		glPopMatrix();

		// Right (-Z) & Left (+Z)
		drawBoatPart(-14.0f * s, 3.0f * s, -10.0f * s, 14.0f * s, 9.0f * s, -8.0f * s, 0, 35, 28, 6, 2, light);
		drawBoatPart(-14.0f * s, 3.0f * s,   8.0f * s, 14.0f * s, 9.0f * s, 10.0f * s, 0, 43, 28, 6, 2, light);
		glPopMatrix();
	}

	glDisable(GL_ALPHA_TEST);
	glEnable(GL_CULL_FACE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace BoatSystem
